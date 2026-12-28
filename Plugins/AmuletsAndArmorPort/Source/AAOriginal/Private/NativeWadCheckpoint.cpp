#include "NativeWadCreatureFlight.h"
#include "NativeWadCoop.h"
#include "NativeWadMapHazard.h"
#include "NativeWadCheckpoint.h"
#include "NativeWadCharacters.h"
#include "NativeWadPersistenceRetry.h"

#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/AssetManager.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"
#include "NativeWadEncounter.h"
#include "NativeWadHudData.h"
#include "NativeWadBagState.h"
#include "NativeWadCarriedObjectState.h"
#include "NativeWadLevel.h"
#include "NativeWadOptions.h"
#include "NativeWadPlayer.h"
#include "NativeWadPickupMetadata.h"
#include "NativeWadFlightOwners.h"
#include "NativeWadScenery.h"
#include "NativeWadTown.h"
#include "TimerManager.h"
#include "Sound/SoundWave.h"
#include "UObject/Package.h"
#include "Misc/ScopeExit.h"

namespace
{
    FString CheckpointMap(const UWorld& World)
    {
        return FPackageName::GetLongPackagePath(World.GetOutermost()->GetName()) / World.RemovePIEPrefix(World.GetMapName());
    }
    FString LegacyLevelRngIdentity(const FWadLevelCheckpoint& Save,const FString& Map)
    {
        // Frozen v1 migration inputs: no reflection field order, pointers,
        // clocks, process names or newly added checkpoint fields.
        FString Key=Map+TEXT("|vars:");for(int32 V:Save.Variables){Key+=FString::FromInt(V)+TEXT(",");}
        Key+=TEXT("|flags:");for(uint8 V:Save.Flags){Key+=FString::FromInt(V)+TEXT(",");}
        TArray<FName> Tags;Save.Encounters.GetKeys(Tags);Tags.Sort([](FName A,FName B){return A.LexicalLess(B);});
        for(FName Tag:Tags){const auto& E=Save.Encounters.FindChecked(Tag);Key+=FString::Printf(TEXT("|%s:%d:%d"),*Tag.ToString(),E.Health,E.CreatureLife);}
        Tags=Save.RemainingPickups;Tags.Sort([](FName A,FName B){return A.LexicalLess(B);});for(FName Tag:Tags){Key+=TEXT("|pickup:")+Tag.ToString();}
        return Key;
    }

    bool IsValidCheckpoint(const UNativeWadCheckpoint* Save)
    {
        if (!Save || Save->Version < 1 || Save->Version > UNativeWadCheckpoint::CurrentVersion) { return false; }
        if(!Save->TownGameplayRng.IsValid()||(!Save->bTown&&!Save->Level.GameplayRng.IsValid())){return false;}
        if(Save->Version>=5&&(Save->bTown?Save->TownGameplayRng.Version:Save->Level.GameplayRng.Version)!=UNativeWadGameplayRng::CurrentVersion){return false;}
        if(Save->GameplayRngCacheVersion<0||Save->GameplayRngCacheVersion>1||!FMath::IsFinite(Save->GameplayConcealmentWait)
            ||Save->GameplayConcealmentWait<0||Save->GameplayConcealmentWait>3
            ||(Save->Version>=5&&Save->GameplayRngCacheVersion!=1)){return false;}
        const auto ValidDeaths=[](const FWadLevelCheckpoint& L)
        {for(const auto& E:L.Encounters){if(!NativeWadCreatureDeath::Validate(E.Value.SourceDeath,E.Value.Health==0)){return false;}}return true;};
        if(!ValidDeaths(Save->Level)){return false;}
        for(const auto& P:Save->VisitedLevels){if(!P.Value.GameplayRng.IsValid()||!ValidDeaths(P.Value)){return false;}}
        const FURL URL(nullptr, *(Save->LevelPackage + TEXT("?") + Save->PlayerOptions), TRAVEL_Absolute);
        if (const TCHAR* Defeated = URL.GetOption(TEXT("WadDefeated="), nullptr);
            Defeated && FCString::Strcmp(Defeated, TEXT("0")) != 0 && FCString::Strcmp(Defeated, TEXT("1")) != 0) { return false; }
        if(const TCHAR* Timing=URL.GetOption(TEXT("WadDeathTiming="),nullptr);
            Timing&&FCString::Strcmp(Timing,TEXT("1"))!=0){return false;}
        if (const TCHAR* Payload = URL.GetOption(TEXT("WadFlightOwners="), nullptr))
        {
            TArray<int32> Owners;
            if (!NativeWadFlightOwners::Decode(Payload, Owners)) { return false; }
        }
        if (const TCHAR* Payload = URL.GetOption(TEXT("WadOwnedEffects="), nullptr))
        {
            FWadPlayerEffects Effects;
            if (!Effects.Decode(Payload)) { return false; }
        }
        // Version4 writers always record both aligned payloads. A stripped
        // modern field cannot masquerade as legacy migration or grant overflow.
        if(Save->Version>=4&&(!URL.GetOption(TEXT("WadObjectData="),nullptr)
            ||!URL.GetOption(TEXT("WadBagLayout="),nullptr))){return false;}
        return NativeWadCarriedObjectState::ValidateOptions(URL)
            && NativeWadBagState::ValidateOptions(URL,NativeWadBagState::CatalogRule);
    }

    UNativeWadCheckpoint* ReadCheckpoint(const FString& Slot)
    {
        auto* Save = Cast<UNativeWadCheckpoint>(UGameplayStatics::LoadGameFromSlot(
            Slot.IsEmpty() ? UNativeWadCheckpoint::Slot : Slot, 0));
        return IsValidCheckpoint(Save) ? Save : nullptr;
    }
}

UNativeWadCheckpoint* NativeWadCharacters::ReadValidatedCheckpoint(const FString& Slot)
{
    return ReadCheckpoint(Slot);
}

void UNativeWadTravelState::UpdateBackgroundMusic(UWorld& World)
{
    const UNativeWadHudData* Catalog = UNativeWadHudData::LoadCatalog();
    const FName Map(*UGameplayStatics::GetCurrentLevelName(&World, true));
    FSoftObjectPath Path = Catalog ? Catalog->MusicByMap.FindRef(Map).ToSoftObjectPath() : FSoftObjectPath();
    if (Map == FName(TEXT("WadTown")) && !Path.IsValid())
    {
        // UPDATE.C starts TITLE once at client initialization. TownUI and
        // MapUnload do not replace an already playing adventure cue.
        if (RequestedMusic.IsValid()) { return; }
        Path = FSoftObjectPath(TEXT("/Game/WadInterface/Music/TITLE.TITLE"));
    }
    if (Path == RequestedMusic)
    {
        return;
    }
    RequestedMusic = Path;
    if (BackgroundMusic)
    {
        BackgroundMusic->FadeOut(0.2f, 0.0f);
        BackgroundMusic = nullptr;
    }
    if (Path.IsValid())
    {
        TWeakObjectPtr<UWorld> PlaybackWorld(&World);
        auto Start = FStreamableDelegate::CreateWeakLambda(this, [this, PlaybackWorld, Path, Map]
        {
            USoundWave* Track = Cast<USoundWave>(Path.ResolveObject());
            if (!Track || RequestedMusic != Path)
            {
                return;
            }
            UWorld* Current = GetWorld();
            if (!Current || !Current->IsGameWorld())
            {
                Current = PlaybackWorld.Get();
            }
            if (Current)
            {
                BackgroundMusic = UGameplayStatics::SpawnSound2D(Current, Track,
                    NativeWadOptions::EffectiveVolume(NativeWadOptions::EAudioChannel::Music, 0.45f), 1.0f, 0.0f, nullptr, true);
                if (BackgroundMusic)
                {
                    NativeWadOptions::TrackAudio(BackgroundMusic, NativeWadOptions::EAudioChannel::Music, 0.45f);
                    UE_LOG(LogTemp, Display, TEXT("Started WAD music %s for %s."), *Track->GetName(), *Map.ToString());
                }
            }
        });
        UAssetManager::GetStreamableManager().RequestAsyncLoad(Path, MoveTemp(Start));
    }
}

bool UNativeWadTravelState::IsBackgroundMusicPlaying() const
{
    return IsValid(BackgroundMusic) && BackgroundMusic->IsPlaying();
}

FName UNativeWadTravelState::BackgroundMusicName() const
{
    return IsValid(BackgroundMusic) && BackgroundMusic->Sound ? BackgroundMusic->Sound->GetFName() : NAME_None;
}

bool ANativeWadLevel::WriteCheckpoint(FWadLevelCheckpoint& OutCheckpoint, bool bDiscardProjectiles) const
{
    FString LightingError;
    if(bUseSourceLightFeedback&&(SourceLightState.Version!=NativeWadLightRules::FeedbackStateVersion
        ||!ValidateSourceLightCheckpoint(SourceLightState,LightingError))){return false;}

    if (!bDiscardProjectiles && TActorIterator<ANativeWadBolt>(GetWorld()))
    {
        return false;
    }
    // Capture a replacement, never append to a caller's previous snapshot.
    // Commit only after validation so a refused save retains its prior value.
    FWadLevelCheckpoint Checkpoint;
    for(TActorIterator<ANativeWadMapHazard> It(GetWorld());It;++It)
    {
        Checkpoint.MapHazardPhases.Add(It->GetSourceThingId(),It->GetSourcePhase());
        if(It->IsConsumed()) { Checkpoint.ConsumedPushHazards.Add(It->GetSourceThingId()); }
    }
    for (int32 Sector = 0; Sector < Sectors.Num(); ++Sector)
    {
        FVector2D Values;
        if (GetSectorSurfaceHeights(Sector, Values))
        {
            Checkpoint.SectorHeights.Add(Sector, Values);
        }
    }
    Checkpoint.Variables.Append(ScriptVariables, UE_ARRAY_COUNT(ScriptVariables));
    for (bool Flag : ScriptFlags)
    {
        Checkpoint.Flags.Add(Flag);
    }
    Checkpoint.Switches = ActivitySwitchStates;
    Checkpoint.ActivityWallTextures = ActivityWallTextures;
    Checkpoint.LightLevels = LightOverrides;
    Checkpoint.SourceLighting = bUseSourceLightFeedback?SourceLightState:FWadSourceLightState{};
    Checkpoint.PendingPickupGenerators = PendingPickupGenerators;
    Checkpoint.FiredPickupGenerators = FiredPickupGenerators;
    Checkpoint.UnlockedItemDoors = UnlockedItemDoors;
    Checkpoint.ScriptLockedDoors = ScriptLockedDoors;
    Checkpoint.DoorLockStrengths = DoorLockStrengths;
    Checkpoint.CreatureGenerators = CreatureGeneratorStates;
    Checkpoint.PickupRevision = FWadLevelCheckpoint::CurrentPickupRevision;
    for (const auto& [Id, Object] : ScriptObjects)
    {
        if (IsValid(Object))
        {
            Checkpoint.ScriptObjectAngles.Add(Id, Object->GetSourceAngle());
        }
    }
    Checkpoint.Hour = GetTimeOfDayHours();
    Checkpoint.DayNightSelectionVersion=DayNightSelectionVersion;
    Checkpoint.bSourceArrivalDay=bSourceArrivalDay;
    Checkpoint.DayNightExcludedCreatures=DayNightExcludedCreatures;
    for (const FActivitySlide& Slide : ActivitySlides)
    {
        Checkpoint.Slides.Add({Slide.Sector, Slide.From, Slide.To, Slide.Duration, Slide.Elapsed,
            Slide.bCeiling, Slide.bPauseOnCrush, Slide.CompletionActivity});
    }
    for (const auto& [DoorIndex, State] : ActiveDoors)
    {
        Checkpoint.Doors.Add(Doors[DoorIndex].Sector, {uint8(State.Phase), State.StartZ, State.Elapsed});
    }
    TArray<uint64> DelayIds;
    PendingScriptDelays.GetKeys(DelayIds);
    DelayIds.Sort();
    for (uint64 Id : DelayIds)
    {
        const FPendingScriptDelay& Waiting = PendingScriptDelays.FindChecked(Id);
        const float Remaining = GetWorldTimerManager().GetTimerRemaining(Waiting.Handle);
        FWadSavedScriptDelay& Saved = Checkpoint.Delays.AddDefaulted_GetRef();
        Saved.Activity = Waiting.Activity;
        Saved.NextCommand = Waiting.NextCommand;
        Saved.SecondsRemaining = FMath::Max(0.001f, Remaining);
        Saved.bHasPlayer = Waiting.Player.IsValid();
        if (const FWadScriptActivity* Activity = FindWadActivity(Waiting.Activity))
        {
            Saved.SourceCommandOffset = Activity->LegacyResumeCommands.IsEmpty() ? INDEX_NONE
                : Activity->Commands.IsValidIndex(Waiting.NextCommand)
                ? Activity->Commands[Waiting.NextCommand].SourceOffset : MAX_int32;
        }
    }
    for (TActorIterator<ANativeWadPickup> Item(GetWorld()); Item; ++Item)
    {
        if (Item->IsDropped())
        {
            NativeWadPickupMetadata::WriteSavedDrop(**Item, Checkpoint.DroppedItems.AddDefaulted_GetRef());
        }
        else if (!Item->Tags.IsEmpty())
        {
            Checkpoint.RemainingPickups.Add(Item->Tags[0]);
        }
    }
    for (TActorIterator<ANativeWadGuardian> Encounter(GetWorld()); Encounter; ++Encounter)
    {
        // A source Hydra disappears after its sink death; retain that defeated
        // life so restoring the map cannot bring the hidden corpse back alive.
        if ((!Encounter->IsHidden()||Encounter->IsDefeated())&&!Encounter->Tags.IsEmpty())
        {
            const ANativeWadGuardian* Target = Encounter->GetBerserkTarget();
            const FName TargetTag = Target && !Target->Tags.IsEmpty() ? Target->Tags[0] : NAME_None;
            Checkpoint.Encounters.Add(Encounter->Tags[0], {Encounter->GetActorTransform(), Encounter->GetEncounterHealth(),
                Encounter->GetPoisonLevel(), Encounter->GetPoisonTime(), Encounter->GetSlowSeconds(), Encounter->GetEarthboundSeconds(),
                Encounter->GetCreatureLife(), TargetTag, Encounter->GetBerserkSeconds(), Encounter->GetBerserkTargetLife(),
                Encounter->HasBeenStolenFrom(),1,Encounter->GetGameplayRngLogicTime(),Encounter->HasAcquiredTarget(),
                1,Encounter->GetSourceSteeringCounters(),Encounter->HasSourceSteeringHeading(),Encounter->GetSourceDeathState()});
        }
    }
    Checkpoint.GameplayRng=NativeWadGameplayRng::Capture(this);
    if(Checkpoint.GameplayRng.Version!=UNativeWadGameplayRng::CurrentVersion||!Checkpoint.GameplayRng.IsValid()){return false;}
    OutCheckpoint = MoveTemp(Checkpoint);
    return true;
}

bool ANativeWadLevel::RestoreCheckpoint(const FWadLevelCheckpoint& Checkpoint)
{
    if(!NativeWadGameplayRng::HasAuthority(this)||!Checkpoint.GameplayRng.IsValid()){return false;}
    TMap<FName,int32> SteeringOwners;
    for(TActorIterator<ANativeWadGuardian> Creature(GetWorld());Creature;++Creature)
    {if(!Creature->Tags.IsEmpty()){SteeringOwners.Add(Creature->Tags[0],Creature->GetLookSourceType());}}
    for(const auto& P:Checkpoint.Encounters)
    {
        const auto& E=P.Value;
        if(E.RngPhaseVersion<0||E.RngPhaseVersion>1||!FMath::IsFinite(E.RngLogicTime)||E.RngLogicTime<0||E.RngLogicTime>30){return false;}
        if(E.SourceSteeringVersion<0||E.SourceSteeringVersion>1||E.Transform.ContainsNaN()){return false;}
        if(!NativeWadCreatureDeath::Validate(E.SourceDeath,E.Health==0)){return false;}
        if(E.SourceSteeringVersion==0)
        {if(E.SourceSteeringCounters!=FIntVector::ZeroValue||E.bSourceSteeringInitialized){return false;}}
        else
        {
            // Unknown retired owners are ignored later, but still receive the
            // largest supported bound. Live owners must match their own delay.
            const int32* Type=SteeringOwners.Find(P.Key);
            if(!NativeWadCreatureFlight::ValidSteeringState(Type?*Type:1010,E.SourceSteeringCounters,E.bSourceSteeringInitialized)){return false;}
        }
    }
    FString LightingError;
    // Validate before geometry, script, encounter or other checkpoint mutation.
    if(!ValidateSourceLightCheckpoint(Checkpoint.SourceLighting,LightingError)){return false;}
    if(!ValidateSourceDayNightCheckpoint(Checkpoint)){return false;}
    for(const auto& Drop:Checkpoint.DroppedItems)
    {
        if(Drop.ThrowVelocity.ContainsNaN()||!FMath::IsFinite(Drop.ThrowPhase)
            ||Drop.ThrowPhase<0||Drop.ThrowPhase>1.0/70.0) { return false; }
    }
    TMap<int32,int32> HazardTypes;
    for(TActorIterator<ANativeWadMapHazard> It(GetWorld());It;++It)
    {
        if(HazardTypes.Contains(It->GetSourceThingId())) { return false; }
        HazardTypes.Add(It->GetSourceThingId(),It->GetSourceType());
    }
    for(const auto& Phase:Checkpoint.MapHazardPhases)
    {
        if(!HazardTypes.Contains(Phase.Key)||!FMath::IsFinite(Phase.Value)||Phase.Value<0||Phase.Value>10.0/70.0) { return false; }
    }
    for(int32 Id:Checkpoint.ConsumedPushHazards)
    { const int32* Type=HazardTypes.Find(Id);if(!Type||*Type!=31||!Checkpoint.MapHazardPhases.Contains(Id)) { return false; } }


    if (Checkpoint.Variables.Num() != UE_ARRAY_COUNT(ScriptVariables) || Checkpoint.Flags.Num() != UE_ARRAY_COUNT(ScriptFlags))
    {
        return false;
    }
    InitializeTopology();
    for (const auto& [Id, Angle] : Checkpoint.ScriptObjectAngles)
    {
        if (!IsValid(ScriptObjects.FindRef(Id)))
        {
            return false;
        }
    }
    for (const auto& [Id, State] : Checkpoint.CreatureGenerators)
    {
        const FWadCreatureGenerator* Generator = CreatureGenerators.Find(Id);
        if (!Generator || State.Released < 0 || (!Generator->bInfinite && State.Released > Generator->NumReleases())
            || !FMath::IsFinite(State.Remaining) || State.Remaining < 0 || State.Remaining > Generator->Interval + Generator->RandomInterval
            || (!Generator->IsExhausted(State.Released)) != (State.Remaining > 0))
        {
            return false;
        }
    }
    for (const auto& [Id, Remaining] : Checkpoint.PendingPickupGenerators)
    {
        const FWadPickupGenerator* Generator = PickupGenerators.Find(Id);
        if (!Generator || !FMath::IsFinite(Remaining) || Remaining <= 0.0f || Remaining > Generator->Delay
            || Checkpoint.FiredPickupGenerators.Contains(Id))
        {
            return false;
        }
    }
    for (const int32 Id : Checkpoint.FiredPickupGenerators)
    {
        if (!PickupGenerators.Contains(Id))
        {
            return false;
        }
    }
    for (const int32 Sector : Checkpoint.UnlockedItemDoors)
    {
        const int32* Door = DoorBySector.Find(Sector);
        if (!Door || Doors[*Door].RequiredItem <= 0)
        {
            return false;
        }
    }
    for (const int32 Sector : Checkpoint.ScriptLockedDoors)
    {
        if (!DoorBySector.Contains(Sector))
        {
            return false;
        }
    }
    for (const auto& [Sector, Strength] : Checkpoint.DoorLockStrengths)
    {
        if (!DoorBySector.Contains(Sector) || Strength < 0 || Strength > 255) { return false; }
    }
    for (const FWadSavedSlide& Slide : Checkpoint.Slides)
    {
        FVector2D HeightsAtSave;
        if (!GetSectorSurfaceHeights(Slide.Sector, HeightsAtSave) || !FMath::IsFinite(Slide.From) || !FMath::IsFinite(Slide.To)
            || !FMath::IsFinite(Slide.Duration) || !FMath::IsFinite(Slide.Elapsed)
            || Slide.Duration <= 0.0 || Slide.Elapsed < 0.0 || Slide.Elapsed > Slide.Duration
            || (Slide.CompletionActivity != INDEX_NONE && !FindWadActivity(Slide.CompletionActivity)))
        {
            return false;
        }
    }
    for (const auto& [Side, Texture] : Checkpoint.ActivityWallTextures)
    {
        if (!FindActivitySideBand(Side) || !ActivityWallMaterials.Contains(Texture))
        {
            return false;
        }
    }
    for (const auto& [Sector, State] : Checkpoint.Doors)
    {
        if (!DoorBySector.Contains(Sector) || State.Phase > uint8(EDoorPhase::Closing)
            || !FMath::IsFinite(State.StartZ) || !FMath::IsFinite(State.Elapsed) || State.Elapsed < 0.0)
        {
            return false;
        }
        const FAAWadNativeDoor& Door = Doors[DoorBySector.FindChecked(Sector)];
        const float Duration = EDoorPhase(State.Phase) == EDoorPhase::Holding ? Door.HoldSeconds : Door.TravelSeconds;
        if (State.Elapsed > Duration)
        {
            return false;
        }
    }
    for (const FWadSavedScriptDelay& Waiting : Checkpoint.Delays)
    {
        const FWadScriptActivity* Activity = FindWadActivity(Waiting.Activity);
        if (!Activity || ResolveWadScriptContinuation(*Activity, Waiting.NextCommand, Waiting.SourceCommandOffset) == INDEX_NONE
            || !FMath::IsFinite(Waiting.SecondsRemaining) || Waiting.SecondsRemaining <= 0.0f)
        {
            return false;
        }
    }
    for (const auto& [Sector, Values] : Checkpoint.SectorHeights)
    {
        FVector2D Before;
        if (!GetSectorSurfaceHeights(Sector, Before) || Values.ContainsNaN() || Values.X > Values.Y)
        {
            return false;
        }
    }
    FString LegacyIdentity;
    if(Checkpoint.GameplayRng.Version==0){LegacyIdentity=LegacyLevelRngIdentity(Checkpoint,GetWorld()->URL.Map);}
    NativeWadGameplayRng::FRestoreTransaction RngRestore(this,Checkpoint.GameplayRng,LegacyIdentity);
    if(!RngRestore.IsValid()){return false;}
    RestoreSourceDayNightSelection(Checkpoint);
    // Restore recorded geometry before actor state; transient current actors
    // must not clamp or recursively displace the saved floor during this replay.
    TGuardValue<bool> RestoringGeometry(bRestoringCheckpointGeometry,true);
    for (const auto& [Sector, Values] : Checkpoint.SectorHeights)
    {
        FVector2D Before;
        GetSectorSurfaceHeights(Sector, Before);
        if (Values.Y > Before.Y)
        {
            SetSectorHeight(Sector, Values.Y, true);
        }
        SetSectorHeight(Sector, Values.X, false);
        SetSectorHeight(Sector, Values.Y, true);
    }
    ActivitySlides.Reset();
    for (const FWadSavedSlide& Slide : Checkpoint.Slides)
    {
        ActivitySlides.Add({Slide.Sector, Slide.From, Slide.To, Slide.Duration, Slide.Elapsed,
            Slide.bCeiling, Slide.bPauseOnCrush, Slide.CompletionActivity});
    }
    ActiveDoors.Reset();
    for (const auto& [Sector, State] : Checkpoint.Doors)
    {
        ActiveDoors.Add(DoorBySector.FindChecked(Sector), {EDoorPhase(State.Phase), State.StartZ, State.Elapsed});
    }
    // A freshly opened level also runs activity zero. Replace those initial motions and waits with the checkpoint's state.
    for (auto& [Id, Waiting] : PendingScriptDelays)
    {
        GetWorldTimerManager().ClearTimer(Waiting.Handle);
    }
    PendingScriptDelays.Reset();
    ANativeWadPlayer* Player = Cast<ANativeWadPlayer>(UGameplayStatics::GetPlayerPawn(this, 0));
    for (const FWadSavedScriptDelay& Waiting : Checkpoint.Delays)
    {
        const FWadScriptActivity* Activity = FindWadActivity(Waiting.Activity);
        ScheduleScriptContinuation(Waiting.Activity, ResolveWadScriptContinuation(*Activity, Waiting.NextCommand, Waiting.SourceCommandOffset), Waiting.bHasPlayer ? Player : nullptr,
            Waiting.SecondsRemaining);
    }
    PendingPickupGenerators = Checkpoint.PendingPickupGenerators;
    FiredPickupGenerators = Checkpoint.FiredPickupGenerators;
    UnlockedItemDoors = Checkpoint.UnlockedItemDoors;
    ScriptLockedDoors = Checkpoint.ScriptLockedDoors;
    DoorLockStrengths = Checkpoint.DoorLockStrengths;
    CreatureGeneratorStates = Checkpoint.CreatureGenerators;
    for (const auto& [Id, Angle] : Checkpoint.ScriptObjectAngles)
    {
        ScriptObjects.FindChecked(Id)->SetSourceAngle(Angle);
    }
    for (const auto& [Id, Generator] : CreatureGenerators)
    {
        if (Generator.bStartsActive && !CreatureGeneratorStates.Contains(Id))
        {
            ActivateCreatureGenerator(Id);
        }
        const int32 Released = CreatureGeneratorStates.FindRef(Id).Released;
        for (int32 Index = 0; Index < Generator.Creatures.Num(); ++Index)
        {
            if (ANativeWadGuardian* Creature = Generator.Creatures[Index]; IsValid(Creature))
            {
                Creature->SetSpawned(Index < Released);
            }
        }
    }
    if (!ActivitySlides.IsEmpty() || !ActiveDoors.IsEmpty() || !PendingPickupGenerators.IsEmpty() || HasPendingCreatureGenerators())
    {
        SetActorTickEnabled(true);
    }
    for (const auto& [Side, bUp] : Checkpoint.Switches)
    {
        SetActivitySwitch(Side, bUp);
    }
    for (const auto& [Side, Texture] : Checkpoint.ActivityWallTextures)
    {
        SetActivityWallTexture(Side, Texture);
    }
    FMemory::Memcpy(ScriptVariables, Checkpoint.Variables.GetData(), sizeof(ScriptVariables));
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(ScriptFlags); ++Index)
    {
        ScriptFlags[Index] = Checkpoint.Flags[Index] != 0;
    }
    if (HasDaySky())
    {
        SetTimeOfDayHours(Checkpoint.Hour);
    }
    LightOverrides = Checkpoint.LightLevels;
    if(!RestoreSourceLightState(Checkpoint.SourceLighting,LightingError)){return false;}
    for(TActorIterator<ANativeWadMapHazard> It(GetWorld());It;++It)
    {
        const double* Phase=Checkpoint.MapHazardPhases.Find(It->GetSourceThingId());
        It->RestoreSourcePhase(Phase?*Phase:0,Checkpoint.ConsumedPushHazards.Contains(It->GetSourceThingId()));
    }

    RefreshSectorLights();
    TSet<const ANativeWadPickup*> DormantPickups;
    for (const auto& [Id, Generator] : CreatureGenerators)
    {
        const int32 Released = CreatureGeneratorStates.FindRef(Id).Released;
        for (int32 Index = 0; Index < Generator.Pickups.Num(); ++Index)
        {
            if (ANativeWadPickup* Pickup = Generator.Pickups[Index]; IsValid(Pickup))
            {
                Pickup->SetAvailable(Index < Released);
                if (Index >= Released)
                {
                    DormantPickups.Add(Pickup);
                }
            }
        }
    }
    for (const auto& [Id, Generator] : PickupGenerators)
    {
        if (IsValid(Generator.Pickup))
        {
            const bool bFired = FiredPickupGenerators.Contains(Id);
            Generator.Pickup->SetAvailable(bFired);
            if (!bFired)
            {
                DormantPickups.Add(Generator.Pickup);
            }
        }
    }
    TArray<ANativeWadPickup*> OldDrops;
    for (TActorIterator<ANativeWadPickup> Item(GetWorld()); Item; ++Item)
    {
        if (Item->IsDropped())
        {
            OldDrops.Add(*Item);
        }
    }
    TArray<ANativeWadPickup*> RestoredDrops;
    for (const FWadSavedDrop& Drop : Checkpoint.DroppedItems)
    {
        ANativeWadPickup* Item = Drop.Position.ContainsNaN() ? nullptr : ANativeWadPickup::SpawnDropped(*this, Drop.Type, Drop.Position);
        if (!Item)
        {
            for (ANativeWadPickup* Restored : RestoredDrops)
            {
                Restored->Destroy();
            }
            return false;
        }
        NativeWadPickupMetadata::RestoreSavedDrop(Drop, *Item);
        if(!Drop.ThrowVelocity.ContainsNaN()&&!Drop.ThrowVelocity.IsNearlyZero()){Item->StartThrow(*this,Drop.ThrowVelocity,Drop.ThrowPhase);}
        RestoredDrops.Add(Item);
    }
    for (ANativeWadPickup* Item : OldDrops)
    {
        Item->Destroy();
    }
    for (TActorIterator<ANativeWadPickup> Item(GetWorld()); Item; ++Item)
    {
        if (!Item->Tags.IsEmpty() && !DormantPickups.Contains(*Item) && !Checkpoint.RemainingPickups.Contains(Item->Tags[0])
            && Item->GetCheckpointRevision() <= Checkpoint.PickupRevision)
        {
            Item->Destroy();
        }
    }
    TMap<FName, ANativeWadGuardian*> RestoredEncounters;
    for (TActorIterator<ANativeWadGuardian> Encounter(GetWorld()); Encounter; ++Encounter)
    {
        if (!Encounter->Tags.IsEmpty())
        {
            if (const FWadSavedEncounter* State = Checkpoint.Encounters.Find(Encounter->Tags[0]))
            {
                Encounter->SetActorTransform(State->Transform, false, nullptr, ETeleportType::TeleportPhysics);
                Encounter->RestoreEncounterHealth(State->Health);
                Encounter->RestorePoison(State->Poison, State->PoisonTime);
                Encounter->RestoreControlEffects(State->SlowSeconds, State->EarthboundSeconds);
                Encounter->RestoreCreatureLife(State->CreatureLife);
                Encounter->RestoreStolenFrom(State->bWasStolenFrom);
                Encounter->RestoreSourceDeathState(State->SourceDeath); // Already fully prevalidated before any mutation.
                RestoredEncounters.Add(Encounter->Tags[0], *Encounter);
            }
        }
    }
    // Resolve shared creature references after every life and health state has been restored.
    for (const auto& [Tag, Encounter] : RestoredEncounters)
    {
        const FWadSavedEncounter& State = Checkpoint.Encounters.FindChecked(Tag);
        Encounter->RestoreBerserkTarget(RestoredEncounters.FindRef(State.BerserkTarget), State.BerserkSeconds, State.BerserkTargetLife);
        if(State.RngPhaseVersion==1){Encounter->RestoreGameplayRngPhase(State.RngLogicTime,State.bRngHadTarget);}
        if(State.SourceSteeringVersion==1){Encounter->RestoreSourceSteering(State.SourceSteeringCounters,State.bSourceSteeringInitialized);}
        else{Encounter->ResetSourceSteering();}
    }
    RngRestore.Commit();
    return true;
}

UNativeWadCheckpoint* ANativeWadPlayer::CaptureWadCheckpoint() const
{
    if(!NativeWadGameplayRng::HasAuthority(this)||NativeWadGameplayRng::IsRestorePending(this)){return nullptr;}
    if(!HasValidCarriedObjectData()){return nullptr;}
    const auto& CheckedBag=GetBagLayout();const auto CheckedItems=GetBagItems();
    if(!CheckedBag.Validate(CheckedItems)||CheckedBag.Encode(CheckedItems).IsEmpty()){return nullptr;}
    UNativeWadCheckpoint* Save = NewObject<UNativeWadCheckpoint>();
    Save->Version = UNativeWadCheckpoint::CurrentVersion;
    Save->bTown = IsInWadTown();
    const ANativeWadLevel* Level = NativeLevel.Get();
    if (IsDefeated() || (!Save->bTown && (QuakeTime > 0.0 || !GetCharacterMovement()->IsMovingOnGround()
        || !Level || !Level->WriteCheckpoint(Save->Level))))
    {
        return nullptr;
    }
    Save->LevelPackage = CheckpointMap(*GetWorld());
    Save->Position = GetActorLocation();
    Save->View = GetControlRotation();
    Save->NeedsTime = NeedsTime;
    Save->PlayerOptions = MakeTravelOptions();
    Save->GameplayRngCacheVersion=1;Save->bGameplayConcealed=bConcealed;
    Save->GameplayConcealmentWait=Save->bTown?3.0:FMath::Clamp(NextConcealmentRoll-GetWorld()->GetTimeSeconds(),0.0,3.0);
    const FURL SavedOptions(nullptr,*(Save->LevelPackage+TEXT("?")+Save->PlayerOptions),TRAVEL_Absolute);
    if(!NativeWadCarriedObjectState::ValidateOptions(SavedOptions)){return nullptr;}
    if(!NativeWadBagState::ValidateOptions(SavedOptions,NativeWadBagState::CatalogRule)){return nullptr;}
    Save->bItemIdentificationRecorded = bItemIdentificationInitialized;
    Save->IdentifiedItemTypes = IdentifiedItemTypes;
    if (UNativeWadTravelState* Travel = GetGameInstance()->GetSubsystem<UNativeWadTravelState>())
    {
        Save->VisitedLevels = Travel->VisitedLevels;
        Save->CompletedLevels = Travel->CompletedLevels;
        Save->Quest = Travel->Quest;
        if (!Save->bTown) { Save->QuestStartCheckpoint = Travel->QuestStartCheckpoint; }
        Save->JournalPages = Travel->JournalPages;
        Save->PlayerNotes = Travel->PlayerNotes.Left(999);
        Save->TownGameplayRng=Save->bTown?NativeWadGameplayRng::Capture(this):Travel->TownGameplayRng;
        if(Save->bTown){Travel->TownGameplayRng=Save->TownGameplayRng;}
    }
    if(Save->bTown){Save->TownGameplayRng=NativeWadGameplayRng::Capture(this);}
    return Save;
}

bool ANativeWadPlayer::RememberQuestStart()
{
    auto* Travel = GetGameInstance()->GetSubsystem<UNativeWadTravelState>();
    auto* Save = CaptureWadCheckpoint();
    TArray<uint8> Checkpoint;
    if (!Travel || !Save || !Save->bTown || !UGameplayStatics::SaveGameToMemory(Save, Checkpoint))
    {
        return false;
    }
    Travel->QuestStartCheckpoint = MoveTemp(Checkpoint);
    return true;
}

bool ANativeWadPlayer::AbortWadQuest()
{
    auto* Travel = GetGameInstance()->GetSubsystem<UNativeWadTravelState>();
    if (!Travel || IsInWadTown() || GetNetMode() != NM_Standalone || Travel->Quest.Active == INDEX_NONE
        || Travel->QuestStartCheckpoint.IsEmpty() || !FPackageName::DoesPackageExist(NativeWadTown::Package))
    {
        ShowInteractionMessage(TEXT("No compatible pre-quest checkpoint."));
        return false;
    }
    auto* Save = Cast<UNativeWadCheckpoint>(UGameplayStatics::LoadGameFromMemory(Travel->QuestStartCheckpoint));
    if (!IsValidCheckpoint(Save) || !Save->bTown || Save->LevelPackage != NativeWadTown::Package
        || Save->Quest.Selected != Travel->Quest.Active || Save->Quest.Active != INDEX_NONE
        || Save->Position.ContainsNaN() || Save->View.ContainsNaN())
    {
        ShowInteractionMessage(TEXT("Invalid pre-quest checkpoint."));
        return false;
    }
    UGameplayStatics::OpenLevel(this, FName(NativeWadTown::Package), true, TEXT("WadAbortQuest"));
    return true;
}

bool ANativeWadPlayer::SaveWadCheckpoint(const FString& Slot) const
{
    if (GetNetMode()!=NM_Standalone) { return SaveCoopCampaign(); }
    const FString Target = NativeWadCharacters::ResolveCheckpointSlot(*this, Slot);
    if (Target.IsEmpty()) { return false; }
    auto* Save = CaptureWadCheckpoint();
    if (!Save) { return false; }
    if (NativeWadCharacters::IsValidSlot(CharacterSlot))
    {
        FString Error;
        if (!NativeWadCharacters::WriteCanonical(*this, *Save, Error))
        { UE_LOG(LogTemp,Warning,TEXT("%s"),*Error);return false; }
    }
    if (Target != NativeWadCharacters::CanonicalSlot(CharacterSlot) && !NativeWadPersistenceRetry::SaveGame(Save, Target))
    {
        return false;
    }
    NativeWadCharacters::RecordCheckpointWrite(Target);
    UE_LOG(LogTemp, Display, TEXT("Saved WAD checkpoint in %s."), *Save->LevelPackage);
    return true;
}

void ANativeWadPlayer::WadSave()
{
    ShowInteractionMessage(SaveWadCheckpoint() ? TEXT("Checkpoint saved")
        : TEXT("Could not save. Try again on solid ground when projectiles and screen effects have cleared."));
}

void ANativeWadPlayer::WadLoad()
{
    if (GetNetMode()!=NM_Standalone) { ShowInteractionMessage(TEXT("Leave and host again to resume the party save.")); return; }
    const FString Slot = NativeWadCharacters::ResolveCheckpointSlot(*this, FString());
    FString Error;
    const UNativeWadCheckpoint* Save = NativeWadCharacters::IsValidSlot(CharacterSlot)
        ? NativeWadCharacters::LoadPreview(CharacterSlot,Error) : ReadCheckpoint(Slot);
    if (Save && FPackageName::DoesPackageExist(Save->LevelPackage))
    {
        UGameplayStatics::OpenLevel(this, FName(Save->LevelPackage), true, TEXT("WadLoad=") + Slot);
        return;
    }
    ShowInteractionMessage(TEXT("No compatible checkpoint found"));
}

void ANativeWadPlayer::RestoreWadCheckpoint()
{
    const FString Requested=GetWorld()->URL.GetOption(TEXT("WadLoad="),TEXT(""));
    const bool bAborting = GetWorld()->URL.HasOption(TEXT("WadAbortQuest"));
    auto* Travel = GetGameInstance()->GetSubsystem<UNativeWadTravelState>();
    const UNativeWadCheckpoint* Save=NativeWadCoop::PendingSave(*this);
    FString CharacterError;
    bool bCharacterSlot=false;
    for (int32 Slot=0;!bAborting && Slot<NativeWadCharacters::SlotCount;++Slot)
    {
        if (Requested.Equals(NativeWadCharacters::CanonicalSlot(Slot),ESearchCase::IgnoreCase))
        { Save=NativeWadCharacters::LoadPreview(Slot,CharacterError);bCharacterSlot=true;break; }
    }
    if (bAborting && Travel)
    {
        Save = Cast<UNativeWadCheckpoint>(UGameplayStatics::LoadGameFromMemory(Travel->QuestStartCheckpoint));
    }
    else if (!Save && !bAborting && !bCharacterSlot) { Save=ReadCheckpoint(Requested); }
    ANativeWadLevel* Level = NativeLevel.Get();
    if (!Save || !IsValidCheckpoint(Save) || Save->LevelPackage != CheckpointMap(*GetWorld()) || Save->bTown != IsInWadTown()
        || Save->Position.ContainsNaN() || Save->View.ContainsNaN()
        || (!Save->bTown && (!Level || !Level->RestoreCheckpoint(Save->Level))))
    {
        UE_LOG(LogTemp, Error, TEXT("No compatible WAD checkpoint for this map."));
        return;
    }
    if(Save->bTown&&!NativeWadGameplayRng::Restore(this,Save->TownGameplayRng,Save->LevelPackage+TEXT("|")+Save->PlayerOptions)){return;}
    const FURL SavedURL(nullptr, *(Save->LevelPackage + TEXT("?") + Save->PlayerOptions), TRAVEL_Absolute);
    CarriedItems.Reset();
    CarriedObjectData=FWadCarriedObjectState();
    bCarriedObjectDataInitialized=false;bCarriedObjectDataValid=true;
    ReadTravelOptions(SavedURL);
    if(Save->GameplayRngCacheVersion==1)
    {bConcealed=Save->bGameplayConcealed;NextConcealmentRoll=GetWorld()->GetTimeSeconds()+Save->GameplayConcealmentWait;}
    else
    {
        const int32 Threshold=NativeWadRules::ConcealmentThreshold(GetEffectiveAttribute(NativeWadRules::StealthAttribute),GetStatusPower(NativeWadRules::InvisibleStatus)!=0,GetStatusPower(NativeWadRules::TranslucentStatus)!=0);
        bConcealed=uint32(UNativeWadGameplayRng::StableSeed(TEXT("LegacyConcealment:v1|")+Save->PlayerOptions))%200<uint32(Threshold);
        NextConcealmentRoll=GetWorld()->GetTimeSeconds()+3.0;
    }
    if(!SavedURL.GetOption(TEXT("WadDeathTiming="),nullptr)&&bDefeated&&Health==0)
    {
        // Older native defeated checkpoints stored zero before revival primed
        // vitals. Perform that missing transition once on actual disk restore,
        // without rerunning Defeat, item drops or defeat side effects. Modern
        // marked checkpoints retain intentional dead-time stat changes.
        Health=MaxHealth;Mana=MaxMana/2;PoisonLevel=0;
        UE_LOG(LogTemp,Display,TEXT("Migrated legacy defeated-zero checkpoint to source death-time vitals without repeating drops."));
    }
    RestoreItemIdentification(Save->IdentifiedItemTypes, Save->bItemIdentificationRecorded);
    NeedsTime = FMath::Clamp(Save->NeedsTime, 0.0, 6.0);
    SetActorLocation(Save->Position, false, nullptr, ETeleportType::TeleportPhysics);
    GetCharacterMovement()->StopMovementImmediately();
    GetController()->SetControlRotation(Save->View);

    // Arrival establishes the current sector without replaying a script that was already executed.
    if (Level)
    {
        LastActivitySector = Level->FindActivitySector(FVector2D(Save->Position), GetCapsuleComponent()->GetScaledCapsuleRadius());
        LastLevelLink = Level->FindLevelLinkAt(FVector2D(Save->Position));
        bCheckedLevelLink = true;
    }
    if (Travel)
    {
        Travel->VisitedLevels = Save->VisitedLevels;
        Travel->TownGameplayRng=Save->bTown?NativeWadGameplayRng::Capture(this):Save->TownGameplayRng;
        if(Travel->TownGameplayRng.Version==0)
        {Travel->TownGameplayRng.Version=UNativeWadGameplayRng::CurrentVersion;
            Travel->TownGameplayRng.RootSeed=UNativeWadGameplayRng::StableSeed(TEXT("NativeWadLegacyRng:v1:Town|")+Save->LevelPackage+TEXT("|")+Save->PlayerOptions);}
        Travel->CompletedLevels = Save->CompletedLevels;
        Travel->Quest = Save->Quest;
        Travel->QuestStartCheckpoint = Save->QuestStartCheckpoint;
        Travel->JournalPages = Save->JournalPages;
        Travel->PlayerNotes = Save->PlayerNotes.Left(999);
        Travel->ArrivingFromMap = 0;
    }
    if (!SavedURL.HasOption(TEXT("WadPhysicalCoins")))
    {
        MoveLegacyCoinsToPurse();
    }
    bCheckpointRestored = true;
    if (bAborting && !SaveWadCheckpoint())
    {
        ShowInteractionMessage(TEXT("Quest aborted. Could not save the restored character."));
    }
    UE_LOG(LogTemp, Display, TEXT("Restored WAD checkpoint in %s."), *Save->LevelPackage);
}

bool ANativeWadPlayer::HasCompletedWadLevel(const FString& Name) const
{
    const UNativeWadTravelState* Travel = GetGameInstance()->GetSubsystem<UNativeWadTravelState>();
    return Travel && Travel->CompletedLevels.Contains(Name);
}

bool ANativeWadPlayer::OpenWadTown()
{
    if (!HasAuthority()) { return false; }
    UNativeWadTravelState* Travel = GetGameInstance()->GetSubsystem<UNativeWadTravelState>();
    if (IsDefeated() || !Travel || !FPackageName::DoesPackageExist(NativeWadTown::Package) || !ArchiveDeparture())
    {
        return false;
    }
    Travel->CompletedLevels.Add(GetWorld()->RemovePIEPrefix(GetWorld()->GetMapName()));
    Travel->ArrivingFromMap = NativeWadTown::MapNumber(CheckpointMap(*GetWorld()));
    UE_LOG(LogTemp, Display, TEXT("Entered WAD campaign form %d."), NativeWadTown::Form);
    if (GetNetMode()!=NM_Standalone) { return NativeWadCoop::Travel(*this,NativeWadTown::Package); }
    UGameplayStatics::OpenLevelBySoftObjectPtr(this, TSoftObjectPtr<UWorld>(FSoftObjectPath(NativeWadTown::ObjectPath)),
        true, MakeTravelOptions());
    return true;
}

bool ANativeWadPlayer::ArchiveDeparture()
{
    if (IsDefeated()) { return false; }
    StoreItemIdentification();
    const ANativeWadLevel* Level = NativeLevel.Get();
    UNativeWadTravelState* Travel = GetGameInstance()->GetSubsystem<UNativeWadTravelState>();
    FWadLevelCheckpoint Snapshot;
    if (Level && Travel && Level->WriteCheckpoint(Snapshot, true))
    {
        const FString Package = CheckpointMap(*GetWorld());
        Travel->VisitedLevels.Add(Package, MoveTemp(Snapshot));
        UE_LOG(LogTemp, Display, TEXT("Archived WAD level %s on departure."), *Package);
        return true;
    }
    return false;
}

void ANativeWadPlayer::RestoreVisitedLevel()
{
    const UNativeWadTravelState* Travel = GetGameInstance()->GetSubsystem<UNativeWadTravelState>();
    if (Travel && (Travel->bItemIdentificationRecorded || bWadCharacterCreated))
    { RestoreItemIdentification(Travel->IdentifiedItemTypes, Travel->bItemIdentificationRecorded); }
    ANativeWadLevel* Level = NativeLevel.Get();
    if (!Travel || !Level)
    {
        return;
    }
    const FString Package = CheckpointMap(*GetWorld());
    if (const FWadLevelCheckpoint* Snapshot = Travel->VisitedLevels.Find(Package))
    {
        // The campaign clock travels with the player and keeps advancing across map visits.
        const double ArrivalHour = Level->GetTimeOfDayHours();
        if (Level->RestoreCheckpoint(*Snapshot))
        {
            Level->SetTimeOfDayHours(ArrivalHour);
            UE_LOG(LogTemp, Display, TEXT("Restored visited WAD level %s."), *Package);
        }
    }
}
