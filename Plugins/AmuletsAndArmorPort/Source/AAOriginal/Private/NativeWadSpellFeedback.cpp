#include "NativeWadSpellFeedback.h"
#include "NativeWadSourceAudio.h"
#include "NativeWadAreaSound.h"
#include "NativeWadLevel.h"
#include "EngineUtils.h"

#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/Paths.h"
#include "NativeWadHudData.h"
#include "NativeWadOptions.h"
#include "NativeWadPlayer.h"
#include "NativeWadScript.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundWaveProcedural.h"
#include "TimerManager.h"

namespace
{
 // CSYNCPCK.C PLAYER_ACTION_AREA_SOUND: ONCE at integer source XY,
 // supplied radius, max255. CRELOGIC.C impact voices use radius800.
 void PresentSourceArea(ANativeWadPlayer& Receiver,const FWadSoundSample& Sample,
     const NativeWadSpellFeedback::FCue& Cue,const FVector& Position,float Pitch)
 {
  struct FAreaVoice
  {
   TWeakObjectPtr<ANativeWadPlayer> Listener;TWeakObjectPtr<ANativeWadLevel> Level;
   TWeakObjectPtr<UWorld> World;TWeakObjectPtr<UAudioComponent> Audio;
   FTransform FallbackFrame=FTransform::Identity;FIntPoint Source;
   FWadSoundSample PendingSample;FTimerHandle Update;int32 Radius=0,Volume=255;
   float Pitch=1;bool bStarted=false,bFinished=false;
  };
  auto Voice=MakeShared<FAreaVoice>();Voice->Listener=&Receiver;Voice->World=Receiver.GetWorld();
  for(TActorIterator<ANativeWadLevel> It(Receiver.GetWorld());It;++It)
  {
   if(!Voice->Level.IsValid()){Voice->Level=*It;}
   const FVector Local=It->GetActorTransform().InverseTransformPosition(Receiver.GetActorLocation());
   if(It->FindWadSector(FVector2D(Local))!=INDEX_NONE){Voice->Level=*It;break;}
  }
  if(const auto* Level=Voice->Level.Get()){Voice->FallbackFrame=Level->GetActorTransform();}
  const FVector LocalPosition=Voice->FallbackFrame.InverseTransformPosition(Position);
  Voice->Source={int16(FMath::FloorToInt(LocalPosition.X)),int16(FMath::FloorToInt(LocalPosition.Y))};
  Voice->PendingSample=Sample;Voice->Radius=Cue.AreaRadius;Voice->Volume=Cue.Volume;Voice->Pitch=Pitch;
  const auto Update=[Voice]()
  {
   auto* World=Voice->World.Get();auto* Listener=Voice->Listener.Get();auto* Audio=Voice->Audio.Get();if(!World){return;}
   const auto Finish=[&](){Voice->bFinished=true;Voice->PendingSample.UnsignedSamples.Reset();if(Audio){Audio->Stop();}World->GetTimerManager().ClearTimer(Voice->Update);};
   if(!Listener||(Voice->bStarted&&(!Audio||!Audio->IsPlaying()))){Finish();return;}
   const FTransform Frame=Voice->Level.IsValid()?Voice->Level->GetActorTransform():Voice->FallbackFrame;
   const int32 Gain=NativeWadAreaSound::Volume(Voice->Source,Voice->Radius,Voice->Volume,Frame.InverseTransformPosition(Listener->GetActorLocation()));
   if(Voice->bStarted&&Gain==0){Finish();return;}
   if(!Voice->bStarted)
   {
    // Original unassigned zero-volume area waits without occupying a channel.
    if(Gain==0){return;}
    auto* Wave=NativeWadSourceAudio::Make(Voice->PendingSample,false,NativeWadSourceAudio::ForListener(Voice->Source,Frame,*Listener));
    if(!Wave){Finish();return;}
    Audio=UGameplayStatics::SpawnSound2D(World,Wave,NativeWadOptions::EffectiveVolume(NativeWadOptions::EAudioChannel::Effects,Gain/255.f),Voice->Pitch);
    Voice->Audio=Audio;Voice->bStarted=true;Voice->PendingSample.UnsignedSamples.Reset();
    if(!Audio){Finish();return;}
    NativeWadOptions::TrackAudio(Audio,NativeWadOptions::EAudioChannel::Effects,Gain/255.f);
    if(!Audio->IsPlaying()){Finish();return;} // Source failed ONCE admission is destroyed.
    FTimerHandle Stop;World->GetTimerManager().SetTimer(Stop,FTimerDelegate::CreateUObject(Audio,&UAudioComponent::Stop),Wave->Duration/Voice->Pitch+.05f,false);
   }
   NativeWadSourceAudio::Update(Audio,Voice->Source,Frame,*Listener);
   NativeWadOptions::TrackAudio(Audio,NativeWadOptions::EAudioChannel::Effects,Gain/255.f);
  };
  Update();
  if(!Voice->bFinished){Receiver.GetWorldTimerManager().SetTimer(Voice->Update,FTimerDelegate::CreateLambda(Update),.05f,true);}
 }
}

namespace NativeWadSpellFeedback
{
    // SPELTYPE.H's complete shipped SPELDESC catalog has zero filter/sound fields.
    // These cues are the live EFFECT.C/STATS.C handlers, not disabled SPELLS.C chants.
    TArray<FCue> CastResult(ECastResult Result)
    {
        switch (Result)
        {
        case ECastResult::Fizzle: return {{TEXT("Your spell fizzled"), {10,10,-10}, 2013, 255, false}};
        case ECastResult::Exhausted: return {{TEXT("^003You are too exhausted to cast this spell.")}};
        case ECastResult::Invalid: return {{TEXT("^003You feel something is just not right.")}};
        case ECastResult::Paused: return {{TEXT("Cannot cast spells while paused.")}};
        case ECastResult::Defeated: return {{TEXT("Dead players do not cast spells.")}};
        }
        return {};
    }

    TArray<FCue> PlayerEffectStarted(int32 Type, int32 Power)
    {
        switch (Type)
        {
        case 1: return {{TEXT("^009You feel invulnerable!!!"), {20,20,20}, 2016}};
        case 2: return {{TEXT("^009You feel as light as the air around you!"), {0,0,20}, 2015}};
        case 6: return {{TEXT("^009You feel less weighty."), {0,0,20}, 2008},
                       {TEXT("^009Your feet feel cold for some reason."), {0,0,20}, 2009}};
        case 3: return {{TEXT("^009Your feet feel cold for some reason."), {0,0,20}, 2009}};
        case 4: return {{TEXT("^009Your feet feel warm and tingly."), {20,0,0}, 2010}};
        case 5: return {{TEXT("^009You feel light headed."), {20,20,0}, 2011}};
        case 7: return {{TEXT("^009Your feet are sticking to the ground!"), {20,20,20}, 2012}};
        case 8: return {{TEXT("^009You lose your fear of heights."), {20,0,-20}, 2014}};
        case 9: return {{Power > 0 ? TEXT("^009You feel protected!") : TEXT(""), {20,20,-20}, 2014}};
        case 10: case 11: case 12: case 28: case 29: case 30:
            return {{TEXT("^009You feel protected."), {20,20,20}, 2015}};
        case 13: return {{Power > 0 ? TEXT("^009You feel a surge of strength!") : TEXT(""), {20,0,20}, 2001}};
        case 14: return {{Power > 0 ? TEXT("^009Your senses sharpen and things come into focus.") : TEXT(""), {20,0,20}, 2001}};
        case 15: return {{Power > 0 ? TEXT("^009The world seems to be moving more slowly about you.") : TEXT(""), {20,0,20}, 2001}};
        case 16: return {{Power > 0 ? TEXT("^009You feel hardier!") : TEXT(""), {20,0,20}, 2001}};
        case 17: return {{Power > 0 ? TEXT("^009Your mind clears and you feel more focused") : TEXT(""), {20,0,20}, 2001}};
        case 18: return {{Power > 0 ? TEXT("^009You feel like you are being watched") : TEXT(""), {20,0,20}, 2001}};
        case 19: return {{TEXT("^009A wonderful feeling courses through your body."), {20,0,20}, 2002}};
        case 20: return {{TEXT("^009You feel a surge of power!"), {20,0,20}, 2002}};
        case 22: case 23: return {{TEXT("^009You feel airy."), {-20,-20,-20}, 2004}};
        case 24: return {{TEXT(""), {-30,-30,-30}, 2005}};
        case 21: return {{TEXT(""), {20,20,20}, 2004}};
        case 39: return {{TEXT("^009Your legs feel much stronger!"), {20,-20,20}, 2005}};
        case 25: case 37: case 38: return {{TEXT("^009You feel sustained."), {0,20,0}, 2006}};
        case 31: return {{TEXT("^009A green mist begins to emanate from your hands."), {0,0,20}, 2007}};
        case 32: return {{TEXT("^009A yellow aura surrounds your hands."), {0,0,20}, 2007}};
        case 33: return {{TEXT("^009A blue aura envelops your hands."), {0,0,20}, 2007}};
        case 34: return {{TEXT("^009A purple liquid drips from your fingertips."), {0,0,20}, 2007}};
        case 35: return {{TEXT("^009Your hands begin to glow red hot!!"), {0,0,20}, 2007}};
        case 36: return {{TEXT("^009A white froth bubbles from your palms!"), {0,0,20}, 2007}};
        case 40: return {{TEXT("^009You feel all warm inside."), {0,0,20}, 2008}};
        case 41: return {{TEXT("^009You feel an energy surge!"), {20,20,20}, 2009}};
        }
        return {};
    }

    int32 SourcePlayerEffectType(const FWadTimedPlayerEffect& Effect)
    {
        using namespace NativeWadRules;
        switch (Effect.Kind)
        {
        case EWadTimedEffectKind::Flight: return 2;
        case EWadTimedEffectKind::WaterWalk: return 4;
        case EWadTimedEffectKind::FeatherFall: return 5;
        case EWadTimedEffectKind::ShieldPotion: return 9;
        case EWadTimedEffectKind::Status: break;
        default: return INDEX_NONE;
        }
        switch (Effect.Status)
        {
        case InvulnerableStatus:return 1; case LavaWalkStatus:return 3; case LowGravityStatus:return 6;
        case StickyFeetStatus:return 7; case ShockAbsorbStatus:return 8; case SpellShieldStatus:return 9;
        case PoisonResistStatus:return 10; case FireResistStatus:return 11; case ElectricityResistStatus:return 28;
        case StrengthStatus:return 13; case AccuracyStatus:return 14; case SpeedStatus:return 15;
        case MagicStatus:return 17; case StealthStatus:return 18; case HealthRegenStatus:return 19;
        case ManaRegenStatus:return 20; case MagicMapStatus:return 21; case TranslucentStatus:return 22;
        case InvisibleStatus:return 23; case NightVisionStatus:return 24; case EternalNourishmentStatus:return 25;
        case FoodConservationStatus:return 37; case JumpStatus:return 39; case AcidResistStatus:return 12;
        case ManaDrainResistStatus:return 29; case PiercingResistStatus:return 30; case PoisonAttackStatus:return 31;
        case ElectricityAttackStatus:return 32; case PiercingAttackStatus:return 33; case ManaDrainAttackStatus:return 34;
        case FireAttackStatus:return 35; case AcidAttackStatus:return 36; case WaterBreathingStatus:return 40;
        case WaterConservationStatus:return 38; case DeathWardStatus:return 41;
        }
        return INDEX_NONE;
    }

    TArray<FCue> EffectStarted(const NativeWadRules::FWadSpell& Spell, int32 PoisonBefore, bool bCreatedObject)
    {
        using namespace NativeWadRules;
        switch (Spell.Effect)
        {
        case ESpellEffect::Status: case ESpellEffect::Shield: case ESpellEffect::EternalNourishment:
        case ESpellEffect::Flight: case ESpellEffect::WaterWalk: case ESpellEffect::FeatherFall:
        {
            FWadTimedPlayerEffect Effect;
            Effect.Kind = Spell.Effect == ESpellEffect::Flight ? EWadTimedEffectKind::Flight
                : Spell.Effect == ESpellEffect::WaterWalk ? EWadTimedEffectKind::WaterWalk
                : Spell.Effect == ESpellEffect::FeatherFall ? EWadTimedEffectKind::FeatherFall : EWadTimedEffectKind::Status;
            Effect.Status = Spell.Effect == ESpellEffect::Shield ? SpellShieldStatus
                : Spell.Effect == ESpellEffect::EternalNourishment ? EternalNourishmentStatus : Spell.Status;
            return PlayerEffectStarted(SourcePlayerEffectType(Effect), Spell.Power);
        }
        case ESpellEffect::Heal: return {{TEXT("^009You feel healthier!"), FIntVector(Spell.Power >> 5, Spell.Power >> 5, Spell.Power >> 5), 2012, 128, false}};
        case ESpellEffect::PurifyBlood: return {{PoisonBefore > 0 ? TEXT("^009The poison in your body is less.") : TEXT(""), {25,25,25}, 2001}};
        case ESpellEffect::Leap: return {{TEXT(""), {0,0,20}, 2000}};
        case ESpellEffect::Blink: return {{TEXT(""), {0,0,20}, 2004}};
        case ESpellEffect::CreateObject: return bCreatedObject ? TArray<FCue>{{TEXT(""), {20,10,5}, 2010}}
            : TArray<FCue>{{TEXT("Can't create while item is in hand.")}};
        case ESpellEffect::IdentifyEquipped: return {{TEXT("^009You understand your equipment better!"), {0,0,20}, 2001}};
        case ESpellEffect::IdentifyAll: return {{TEXT("^009You understand your inventory better!"), {0,0,30}, 2001}};
        case ESpellEffect::Projectile:
            switch (Spell.ProjectileIndex)
            {
            case 0: case 1:return {{TEXT(""), {15,15,15}, 1000}};
            case 2: case 3:return {{TEXT(""), {0,15,0}, 1001}};
            case 4: case 5:return {{TEXT(""), {15,0,0}, 1002}};
            case 6: case 28:return {{TEXT(""), {30,0,0}, 1003}};
            case 11: case 12:return {{TEXT(""), {15,15,-15}, 1004}};
            case 7: case 8:return {{TEXT(""), {15,15,-15}, 1005}};
            case 9: case 10:return {{TEXT(""), {-15,-15,-15}, 1006}};
            case 13: case 14:return {{TEXT(""), {15,0,15}, 1007}};
            case 15: case 16:return {{TEXT(""), {0,15,0}, 1008}};
            case 17: case 18:return {{TEXT(""), {15,20,-15}, 1009}};
            case 19: case 20:return {{TEXT(""), {15,20,-15}, 1010}};
            }
            return {};
        }
        return {};
    }

    FString PlayerEffectStopped(int32 Type, int32 Power, int32 TotalSourcePower)
    {
        // The source tests exactly1, not owner count. Attribute/regen/jump
        // messages are unconditional on total power. No stop sound/flash exists.
        switch (Type)
        {
        case 13:return Power > 0 ? TEXT("^014You feel somewhat weaker.") : TEXT("");
        case 14:return Power > 0 ? TEXT("^014You feel clumsier.") : TEXT("");
        case 15:return Power > 0 ? TEXT("^014Hmm... everything sped up for some reason.") : TEXT("");
        case 16:return Power > 0 ? TEXT("^014You feel somewhat weakened.") : TEXT("");
        case 17:return Power > 0 ? TEXT("^014The feeling of mental acuity passes.") : TEXT("");
        case 18:return Power > 0 ? TEXT("^014The jittery feeling passes.") : TEXT("");
        case 19:case 20:return Power > 0 ? TEXT("^014You feel different somehow.") : TEXT("");
        case 39:return TEXT("^014Your legs feel weaker.");
        default:break;
        }
        if (TotalSourcePower != 1) { return {}; }
        switch (Type)
        {
        case 1:return TEXT("^014The feeling of invulnerability passes.");
        case 2:case 6:return TEXT("^014You feel gravity once again take hold.");
        case 3:return TEXT("^014Your feet no longer feel cold.");
        case 4:return TEXT("^014Your feet no longer feel warm.");
        case 5:return TEXT("^014The feeling of lightheadedness passes.");
        case 7:return TEXT("^014Your feet no longer stick to everything.");
        case 8:return TEXT("^014You are once again afraid of high places.");
        case 10:case 11:case 12:case 28:case 29:case 30:return TEXT("^014You no longer feel protected.");
        case 22:case 23:return TEXT("^014The airy feeling passes.");
        case 25:case 37:case 38:return TEXT("^014You no longer feel sustained.");
        case 31:return TEXT("^014The green mist surrounding your hands fades.");
        case 32:return TEXT("^014The yellow aura dissipates.");
        case 33:return TEXT("^014The blue aura dissipates.");
        case 34:return TEXT("^014The purple liquid dries up from your fingertips.");
        case 35:return TEXT("^014Your hands stop glowing red.");
        case 36:return TEXT("^014The white froth on your hands disappears.");
        case 40:return TEXT("^014The warm feeling subsides.");
        case 41:return TEXT("^014The energy surge wears off.");
        }
        return {};
    }

    bool IsIconBright(int32 Ticks)
    {
        return Ticks >= 700 || (Ticks >= 0 && Ticks % 55 > (700 - Ticks) / 10);
    }

    void PresentRemovedSpellEffects(ANativeWadPlayer& Player,
        TConstArrayView<FWadTimedPlayerEffect> Before, TConstArrayView<FWadTimedPlayerEffect> After,
        bool bEquippedEffectsUnready)
    {
        using namespace NativeWadRules;
        TArray<FWadTimedPlayerEffect> Removed;
        for (const auto& Effect : Before)
        {
            bool bRemains = false;
            for (const auto& Entry : After) { if (Entry.Owner == Effect.Owner) { bRemains = true; break; } }
            if (!bRemains) { Removed.Add(Effect); }
        }
        TMap<int32, int32> Totals;
        for (const auto& Effect : Removed)
        {
            const int32 Type = SourcePlayerEffectType(Effect);
            if (Type == INDEX_NONE || Totals.Contains(Type)) { continue; }
            int32 Remaining = 0;
            if (Effect.Kind == EWadTimedEffectKind::Status&&!bEquippedEffectsUnready)
            { Remaining = Player.GetStatusPower(EItemStatus(Effect.Status)); }
            else
            {
                for (const auto& Entry : After)
                { if (SourcePlayerEffectType(Entry) == Type) { Remaining += Entry.Power; } }
                // For these boolean source guards any remaining equipped owner
                // suffices to suppress a last-owner message. Active flight honors
                // per-object Earthbind suppression rather than mere item ownership.
                // Dispel invokes this between source UNREADY and reREADY.
                // Derived native equipment is still owned, but must not count
                // during this precise presentation phase. Ordinary expiry keeps it.
                if(!bEquippedEffectsUnready)
                {
                    if (Type == 2 && Player.CanFly()) { Remaining = FMath::Max(Remaining, 1); }
                    if (Type == 4 && Player.HasEquippedItem(WaterWalkRing)) { Remaining = FMath::Max(Remaining, 1); }
                    if (Type == 5 && Player.HasFeatherfall()) { Remaining = FMath::Max(Remaining, 1); }
                }
            }
            for (const auto& Entry : Removed)
            { if (SourcePlayerEffectType(Entry) == Type) { Remaining += Entry.Power; } }
            Totals.Add(Type, Remaining);
        }
        for (const auto& Effect : Removed)
        {
            const int32 Type = SourcePlayerEffectType(Effect);
            int32* Total = Totals.Find(Type);
            if (!Total) { continue; }
            if (Effect.Owner.StartsWith(TEXT("spell:")) || Effect.Owner.StartsWith(TEXT("item:")))
            {
                const FString Message = PlayerEffectStopped(Type, Effect.Power, *Total);
                if (!Message.IsEmpty()) { Player.ShowInteractionMessage(Message); }
            }
            *Total -= Effect.Power;
        }
    }

    void Present(ANativeWadPlayer& Player, TConstArrayView<FCue> Cues)
    { PresentAt(Player,Cues,Player.GetActorLocation()); }

    void PresentAt(ANativeWadPlayer& Player,TConstArrayView<FCue> Cues,const FVector& Position)
    {
        const UNativeWadHudData* Catalog = UNativeWadHudData::LoadCatalog();
        TArray<FString> Messages;
        for (const FCue& Cue : Cues)
        {
            if (!Cue.Message.IsEmpty()) { Messages.Add(Cue.Message); }
            if (Cue.Flash != FIntVector::ZeroValue) { Player.AddWadColorFlash(Cue.Flash); }
            if (!Cue.Sound) { continue; }
            if (Cue.Sound == 2000) { Player.MakeWadVoiceSound(Cue.Sound); continue; }
            if (Player.HasAuthority() && Player.GetNetMode()==NM_ListenServer)
            {
                Player.MulticastCoopAudio(Cue.Sound,Cue.Volume,Cue.bAreaSound?Cue.AreaRadius:-1,Position);
                if (!Cue.bAreaSound && !Player.IsLocallyControlled()) { continue; }
            }
            const FWadSoundSample* Sample = Catalog ? Catalog->SpellFeedbackSounds.Find(Cue.Sound) : nullptr;
            if (!Sample || Sample->UnsignedSamples.IsEmpty())
            {
                if(Cue.Sound==1036)
                {UE_LOG(LogTemp, Display, TEXT("Original descriptor sound 1036 has no shipped PCM; no substitute played."));}
                else
                {UE_LOG(LogTemp, Warning, TEXT("Missing original spell feedback sample %d; no substitute played."), Cue.Sound);}
                continue;
            }
            // Only this common ONCE-area route changes; local weapon/item/voice paths retain their routing.
            if(Cue.bAreaSound)
            {
                FRandomStream Cosmetic(FGuid::NewGuid().A);
                ANativeWadPlayer* Listener=Player.GetNetMode()==NM_ListenServer ?
                    Cast<ANativeWadPlayer>(UGameplayStatics::GetPlayerPawn(&Player,0)) : &Player;
                if (Listener) { PresentSourceArea(*Listener,*Sample,Cue,Position,NativeWadSourceAudio::Pitch(Cosmetic.GetUnsignedInt(),false)); }
                continue;
            }
            // Same original unsigned8 mono/11000Hz conversion as script audio.
            USoundWaveProcedural* Wave = NewObject<USoundWaveProcedural>();
            Wave->SetSampleRate(11000);
            Wave->NumChannels = 1;
            Wave->Duration = float(Sample->UnsignedSamples.Num()) / 11000.0f;
            TArray<int16> PCM;
            PCM.Reserve(Sample->UnsignedSamples.Num());
            for (uint8 Byte : Sample->UnsignedSamples) { PCM.Add(int16((int32(Byte) - 128) * 256)); }
            Wave->QueueAudio(reinterpret_cast<const uint8*>(PCM.GetData()), PCM.Num() * sizeof(int16));
            // SOUND.C default frequency shift applies to all one-shots. This
            // independent cosmetic stream never touches saved gameplay RNG.
            FRandomStream Cosmetic(FGuid::NewGuid().A);
            const float Pitch=NativeWadSourceAudio::Pitch(Cosmetic.GetUnsignedInt(),false);
            const float AuthoredVolume = Cue.Volume / 255.0f;
            const float Volume = NativeWadOptions::EffectiveVolume(NativeWadOptions::EAudioChannel::Effects, AuthoredVolume);
            UAudioComponent* Audio=UGameplayStatics::SpawnSound2D(&Player,Wave,Volume,Pitch);
            if (Audio)
            {
                NativeWadOptions::TrackAudio(Audio, NativeWadOptions::EAudioChannel::Effects, AuthoredVolume);
                FTimerHandle Handle;
                Player.GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateUObject(Audio, &UAudioComponent::Stop),
                    Wave->Duration / Pitch + 0.05f, false);
            }
            UE_LOG(LogTemp, Display, TEXT("WAD spell feedback sound %d volume %d area %d bytes %d."),
                Cue.Sound, Cue.Volume, Cue.bAreaSound, Sample->UnsignedSamples.Num());
        }
        if (!Messages.IsEmpty()) { Player.ShowInteractionMessage(FString::Join(Messages, TEXT("\n"))); }
    }

#if WITH_EDITOR
    bool ImportCatalogSamples(UNativeWadHudData& Catalog, FOutputDevice& Output)
    {
        TSet<int32> Required;
        for (int32 Id = 1000; Id <= 1010; ++Id) { Required.Add(Id); }
        for (int32 Id = 2000; Id <= 2016; ++Id) { if (Id != 2003) { Required.Add(Id); } } //2003 has no live spell cue.
        for(int32 Id=9100;Id<=9113;++Id) { Required.Add(Id); }
        Required.Add(6005);Required.Add(6006);Required.Add(6016); // EFFECT.C item sounds and NOTES.C page withdrawal.
        Required.Add(6014); // STATS.C per-level local advancement feedback.
        for (int32 Id=9010;Id<=9017;++Id) { Required.Add(Id); }
        for (int32 Id=9020;Id<=9022;++Id) { Required.Add(Id); }
        for (int32 Id : {9030,9031,9033,9034}) { Required.Add(Id); }
        // SOUND_PLAYER_DIE9032 is named in SOUNDS.H but absent from the shipped archive.
        Output.Log(TEXT("Original voice9032 has no shipped PCM; no substitute will be imported."));
        TMap<int32, FWadSoundSample> Samples;
        const FString Archive = FPaths::ProjectDir() / TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Exe/SOUNDS.RES");
        if (!ImportWadSoundSamples(Archive, Required, Samples, Output)) { return false; }
        // Full validation before mutation. Refresh retains valid existing custom samples.
        for (const auto& Pair : Samples)
        {
            if (!Catalog.SpellFeedbackSounds.Contains(Pair.Key) || Catalog.SpellFeedbackSounds[Pair.Key].UnsignedSamples.IsEmpty())
            { Catalog.SpellFeedbackSounds.Add(Pair.Key, Pair.Value); }
        }
        return true;
    }
#endif
}
