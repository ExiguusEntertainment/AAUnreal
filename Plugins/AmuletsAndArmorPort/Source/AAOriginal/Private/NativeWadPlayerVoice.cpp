#include "NativeWadPlayer.h"
#include "NativeWadSourceAudio.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "NativeWadHudData.h"
#include "NativeWadOptions.h"
#include "Sound/SoundWaveProcedural.h"
#include "TimerManager.h"

bool ANativeWadPlayer::MakeWadVoiceSound(int32 Sound)
{
    if (HasAuthority() && GuestState && bCoopReady) { ClientCoopVoice(Sound); return true; }
    // PLAYER.C never interrupts or queues a second hurt/jump/Leap voice.
    if(WadVoice.IsValid()&&WadVoice->IsPlaying()){return false;}
    const auto* Data=UNativeWadHudData::LoadCatalog();
    const auto* Sample=Data?Data->SpellFeedbackSounds.Find(Sound):nullptr;
    if(!Sample||Sample->UnsignedSamples.IsEmpty())
    {
        UE_LOG(LogTemp,Warning,TEXT("Missing original player voice%d; no substitute played."),Sound);return false;
    }
    auto* Wave=NewObject<USoundWaveProcedural>();
    Wave->VirtualizationMode=EVirtualizationMode::PlayWhenSilent;
    Wave->SetSampleRate(11000);Wave->NumChannels=1;
    Wave->Duration=float(Sample->UnsignedSamples.Num())/11000.0f;
    TArray<int16> PCM;PCM.Reserve(Sample->UnsignedSamples.Num());
    for(uint8 B:Sample->UnsignedSamples){PCM.Add(int16((int32(B)-128)*256));}
    Wave->QueueAudio(reinterpret_cast<const uint8*>(PCM.GetData()),PCM.Num()*sizeof(int16));
    // CSYNCPCK.C dispatches the emitting player's global voice through the
    // same local full-volume channel. Network delivery belongs to multiplayer.
    FRandomStream Cosmetic(FGuid::NewGuid().A);
    const float Pitch=NativeWadSourceAudio::Pitch(Cosmetic.GetUnsignedInt(),false);
    auto* Audio=UGameplayStatics::SpawnSound2D(this,Wave,
        NativeWadOptions::EffectiveVolume(NativeWadOptions::EAudioChannel::Effects,1.0f),Pitch);
    if(!Audio){return false;}
    WadVoice=Audio;
    NativeWadOptions::TrackAudio(Audio,NativeWadOptions::EAudioChannel::Effects,1.0f);
    FTimerHandle Timer;
    GetWorldTimerManager().SetTimer(Timer,FTimerDelegate::CreateUObject(Audio,&UAudioComponent::Stop),Wave->Duration/Pitch+0.05f,false);
    UE_LOG(LogTemp,Display,TEXT("WAD player voice%d bytes%d (single-player local voice channel)."),Sound,Sample->UnsignedSamples.Num());
    return true;
}
