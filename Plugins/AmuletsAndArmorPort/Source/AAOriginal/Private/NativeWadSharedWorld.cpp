#include "NativeWadLevel.h"
#include "NativeWadBillboard.h"
#include "NativeWadPlayer.h"
#include "NativeWadEncounter.h"
#include "NativeWadImpact.h"
#include "NativeWadMapHazard.h"
#include "NativeWadHudData.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"

void ANativeWadLevel::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ANativeWadLevel, SharedPlanes);
    DOREPLIFETIME(ANativeWadLevel, SharedWalls);
    DOREPLIFETIME(ANativeWadLevel, SharedLocks);
    DOREPLIFETIME(ANativeWadLevel, SharedLights);
    DOREPLIFETIME(ANativeWadLevel, SharedHour);
    DOREPLIFETIME(ANativeWadLevel, SharedOutside);
    DOREPLIFETIME_CONDITION(ANativeWadLevel, SharedScroll, COND_InitialOnly);
}

void ANativeWadLevel::PreReplication(IRepChangedPropertyTracker& Tracker)
{
    Super::PreReplication(Tracker);
    if (!HasAuthority() || GetNetMode() == NM_Standalone) { return; }
    SharedHour = bRunDayClock ? FMath::FloorToInt(TimeOfDayHours * 3600.) / 3600.f : -1.f;
    SharedOutside = OutsideLight;
    SharedScroll = float(SurfaceScrollSeconds);
    // Stable indices allow Unreal to send just the changed entries on each update.
    SharedLocks.SetNum(Doors.Num());
    for (int32 I = 0; I < Doors.Num(); ++I)
    {
        const int32 Sector = Doors[I].Sector;
        SharedLocks[I] = FIntPoint(Sector, GetDoorLockStrength(Sector));
    }
    SharedLights.SetNumUninitialized(Sectors.Num());
    for (int32 I = 0; I < Sectors.Num(); ++I)
    {
        SharedLights[I] = uint8(FMath::Clamp(GetSectorLightLevel(I), 0, 255));
    }
}

void ANativeWadLevel::RecordWadPlane(int32 Sector)
{
    if (!HasAuthority() || GetNetMode() == NM_Standalone) { return; }
    auto* Entry = SharedPlanes.FindByPredicate([Sector](const auto& P){ return P.Sector == Sector; });
    if (!Entry) { Entry = &SharedPlanes.AddDefaulted_GetRef(); Entry->Sector = Sector; }
    Entry->Floor = Heights[Sector].Floor;
    Entry->Ceiling = Heights[Sector].Ceiling;
}

void ANativeWadLevel::OnRep_WadPlanes()
{
    if (!HasActorBegunPlay() || HasAuthority()) { return; }
    // Same ordering as restoring a checkpoint. A single packet can carry
    // both sides of a lift past their previous height without clamping either
    // plane to the old gap or running the server's push/crush simulation again.
    TGuardValue<bool> Applying(bRestoringCheckpointGeometry, true);
    for (const auto& P : SharedPlanes)
    {
        if (!Heights.IsValidIndex(P.Sector) || P.Floor > P.Ceiling) { continue; }
        if (P.Ceiling > Heights[P.Sector].Ceiling) { SetSectorHeight(P.Sector, P.Ceiling, true); }
        SetSectorHeight(P.Sector, P.Floor, false);
        SetSectorHeight(P.Sector, P.Ceiling, true);
    }
}

void ANativeWadLevel::RecordWadWall(int32 Side, FName Texture, bool bUp)
{
    if (!HasAuthority() || GetNetMode() == NM_Standalone) { return; }
    auto* Entry = SharedWalls.FindByPredicate([Side](const auto& P){ return P.Side == Side; });
    if (!Entry) { Entry = &SharedWalls.AddDefaulted_GetRef(); Entry->Side = Side; }
    Entry->Texture = Texture;
    Entry->bUp = bUp;
}

void ANativeWadLevel::OnRep_WadWalls()
{
    if (!HasActorBegunPlay() || HasAuthority()) { return; }
    for (const auto& Wall : SharedWalls)
    {
        if (Wall.Texture.IsNone()) { SetActivitySwitch(Wall.Side, Wall.bUp); }
        else { SetActivityWallTexture(Wall.Side, Wall.Texture); }
    }
}

void ANativeWadLevel::OnRep_WadLocks()
{
    if (!HasActorBegunPlay() || HasAuthority()) { return; }
    DoorLockStrengths.Reset();
    for (const auto& Lock : SharedLocks) { DoorLockStrengths.Add(Lock.X, Lock.Y); }
}

void ANativeWadLevel::OnRep_WadLights()
{
    if (!HasActorBegunPlay() || HasAuthority() || SharedLights.Num() != Sectors.Num()) { return; }
    for (int32 I = 0; I < SharedLights.Num(); ++I) { ApplySectorLight(I, SharedLights[I]); }
}

void ANativeWadLevel::OnRep_WadClock()
{
    if (!HasActorBegunPlay() || HasAuthority()) { return; }
    if (SharedHour >= 0) { SetTimeOfDayHours(SharedHour); }
    else if (SharedOutside >= 0) { SetOutsideLightLevel(SharedOutside); }
    // Only the initial packet carries the phase. Keep scrolling locally on
    // every rendered frame without rewinding it on each sky update.
    SurfaceScrollSeconds = FMath::Max(SurfaceScrollSeconds, double(SharedScroll));
}

void ANativeWadLevel::MulticastWadSound_Implementation(int32 Sound, bool bArea, FIntPoint Position,
    int32 Radius, int32 Volume)
{
    if (HasAuthority()) { return; }
    FWadScriptCommand Command;
    Command.Operation = bArea ? EWadScriptOperation::PlayAreaSound : EWadScriptOperation::PlaySound;
    Command.Target = Sound;
    Command.Position = FIntVector(Position.X, Position.Y, 0);
    Command.Ticks = Radius;
    Command.Value = Volume;
    PlayActivitySound(Command);
}

void ANativeWadLevel::MulticastWadImpact_Implementation(int32 Type, FVector_NetQuantize10 Position)
{
    if (!HasAuthority())
    {
        ANativeWadImpact::Present(*GetWorld(), Type, Position,
            LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane")));
    }
}

void ANativeWadLevel::MulticastWadFlash_Implementation(ANativeWadPlayer* Target, bool bAllPlayers, FIntVector RGB)
{
    // A reference to a disconnected player may arrive as null. Only a
    // genuinely unowned script event should flash every participant's screen.
    auto* Controller = NativeWadBillboard::LocalController(GetWorld());
    auto* Local = Controller ? Cast<ANativeWadPlayer>(Controller->GetPawn()) : nullptr;
    if (Local && (bAllPlayers || Target == Local)) { Local->AddWadColorFlash(RGB); }
}

void ANativeWadLevel::MulticastWadQuake_Implementation(float Duration)
{
    auto* Controller = NativeWadBillboard::LocalController(GetWorld());
    if (auto* Local = Controller ? Cast<ANativeWadPlayer>(Controller->GetPawn()) : nullptr)
    {
        Local->StartWadEarthquake(Duration);
    }
}

void ANativeWadGuardian::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ANativeWadGuardian, SharedHealth);
    DOREPLIFETIME(ANativeWadGuardian, SharedPose);
}

namespace
{
    enum EWadSharedPose : uint8 { Parked = 1, Standing, Attacking, Hurt, Downed };
}

void ANativeWadGuardian::PreReplication(IRepChangedPropertyTracker& Tracker)
{
    Super::PreReplication(Tracker);
    const double Now = GetWorld()->GetTimeSeconds();
    SharedHealth = Health;
    SharedPose = IsHidden() ? Parked : IsDefeated() ? Downed :
        Now < HurtUntil ? Hurt : Now < AttackPoseUntil ? Attacking : Standing;
}

void ANativeWadGuardian::OnRep_Encounter()
{
    if (!HasActorBegunPlay() || HasAuthority() || SharedHealth < 0 || !SharedPose) { return; }
    const bool bWasDefeated = IsDefeated();
    Health = SharedHealth;
    SetSpawned(SharedPose != Parked);
    if (SharedPose == Parked) { return; }
    if (IsDefeated() && !bWasDefeated)
    {
        SourceDeathState.Phase = EWadSourceDeathPhase::Corpse;
        ConfigureSourceCorpsePhysics();
    }
    else if (!IsDefeated() && bWasDefeated)
    {
        RestoreSourceLivingCollision();
        SourceDeathState = FWadSourceCreatureDeathState::Alive();
        GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
    }
    UMaterialInterface* Art = SharedPose == Downed ? DownedMaterial.Get()
        : SharedPose == Attacking ? AttackingMaterial.Get() : SharedPose == Hurt ? HurtMaterial.Get() : StandingMaterial.Get();
    Sprite->SetMaterial(0, Art ? Art : StandingMaterial.Get());
}

void ANativeWadBolt::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME_CONDITION(ANativeWadBolt, BoltArt, COND_InitialOnly);
    DOREPLIFETIME_CONDITION(ANativeWadBolt, SourceProjectileType, COND_InitialOnly);
}

void ANativeWadPickup::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ANativeWadPickup, SharedPresence);
    DOREPLIFETIME(ANativeWadPickup, ItemType);
    DOREPLIFETIME(ANativeWadPickup, AmmoIndex);
    DOREPLIFETIME(ANativeWadPickup, AmmoQuantity);
    DOREPLIFETIME(ANativeWadPickup, bAccessoryDataRecorded);
    DOREPLIFETIME(ANativeWadPickup, AccessoryData);
    DOREPLIFETIME(ANativeWadPickup, bDropped);
}

void ANativeWadPickup::PreReplication(IRepChangedPropertyTracker& Tracker)
{
    Super::PreReplication(Tracker);
    SharedPresence = IsAvailable() ? 1 : 2;
}

void ANativeWadScenery::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ANativeWadScenery, SharedAngle);
    DOREPLIFETIME(ANativeWadScenery, MountOffset);
    DOREPLIFETIME(ANativeWadScenery, PickupSupportLift);
}

void ANativeWadScenery::OnRep_SceneryAngle()
{
    if (SharedAngle >= 0) { SetActorRotation(FRotator(0, SharedAngle * (360.0 / 65536.0), 0)); }
}

void ANativeWadScenery::OnRep_Mount()
{
    if (HasActorBegunPlay() && !Definition.Frames.IsEmpty() && !Definition.Frames[0].Views.IsEmpty())
    {
        bHasMountedZ = false;
        UpdateElevation();
    }
}

void ANativeWadMapHazard::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ANativeWadMapHazard, bConsumed);
}

void ANativeWadMapHazard::OnRep_Consumed()
{
    RestoreSourcePhase(0, bConsumed);
}
