#include "NativeWadMovement.h"

#include "Components/PrimitiveComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "NativeWadLevel.h"
#include "NativeWadPlayer.h"
#include "EngineUtils.h"

bool NativeWadMovementRules::ConstrainVirtualCeiling(ANativeWadPlayer& Player,const ANativeWadLevel& Level,
    const FVector& OldLocation,FVector& Velocity)
{
    if(Level.SourceCeilingLimits.IsEmpty()) { return false; }
    const auto* Capsule=Player.GetCapsuleComponent();
    TArray<int32> Footprint;Level.GetOverlappingWadSectors(Player.GetActorLocation(),Capsule->GetScaledCapsuleRadius(),Footprint);
    double Ceiling=DBL_MAX,Floor=-DBL_MAX;
    for(int32 Sector:Footprint)
    {
        FVector2D Heights;if(!Level.GetSectorSurfaceHeights(Sector,Heights)) { continue; }
        Floor=FMath::Max(Floor,Level.GetWalkingHeight(Sector));
        if(Level.SourceCeilingLimits.Contains(Sector)) { Ceiling=FMath::Min(Ceiling,Level.GetSourceMovementCeiling(Sector)); }
    }
    if(Ceiling==DBL_MAX) { return false; }
    const double Bottom=FMath::FloorToDouble(Player.GetActorLocation().Z-Level.GetActorLocation().Z-Capsule->GetScaledCapsuleHalfHeight());
    if(Bottom+60.0<=Ceiling) { return false; }
    if(Floor+60.0>Ceiling)
    {
        // Reject entry into a virtual volume which cannot contain the original
        // player, rather than putting his capsule below the sector's floor.
        Player.SetActorLocation(OldLocation,false,nullptr,ETeleportType::TeleportPhysics);
        Velocity=FVector::ZeroVector;
    }
    else
    {
        FVector Position=Player.GetActorLocation();
        Position.Z=Level.GetActorLocation().Z+Ceiling-60.0+Capsule->GetScaledCapsuleHalfHeight();
        Player.SetActorLocation(Position,false,nullptr,ETeleportType::TeleportPhysics);
        Velocity.Z=FMath::Min(0.0,Velocity.Z);
    }
    return true;
}

void UNativeWadMovement::OnMovementUpdated(float DeltaSeconds,const FVector& OldLocation,const FVector& OldVelocity)
{
    Super::OnMovementUpdated(DeltaSeconds,OldLocation,OldVelocity);
    if(auto* Player=Cast<ANativeWadPlayer>(CharacterOwner))
    { for(TActorIterator<ANativeWadLevel> Level(GetWorld());Level;++Level)
      { if(NativeWadMovementRules::ConstrainVirtualCeiling(*Player,**Level,OldLocation,Velocity)) { break; } } }
}

void UNativeWadMovement::PhysFalling(float DeltaTime, int32 Iterations)
{
    TrySourceAirborneClimb(DeltaTime);
    Super::PhysFalling(DeltaTime, Iterations);
}

bool UNativeWadMovement::TrySourceAirborneClimb(float DeltaTime)
{
    // 3D_COLLI.C Collide3dMoveToXYZ uses 8 + STATS.C ClimbHeight40 even
    // airborne. This is a collision step onto a real floor, not extra jump
    // velocity. A72-unit ledge still requires at least24 units of earned rise.
    if (!HasValidData() || !IsFalling() || DeltaTime < MIN_TICK_TIME
        || !Cast<ANativeWadPlayer>(CharacterOwner) || HasCustomGravity()) { return false; }
    FVector Horizontal(Velocity.X, Velocity.Y, 0.0);
    // Falling wall deflection can zero horizontal velocity before the next
    // frame earns enough jump rise. Use the actual pending air acceleration
    // for that frame, so holding forward still tests the wall once eligible.
    if (Horizontal.IsNearlyZero())
    {
        Horizontal = FVector(Acceleration.X, Acceleration.Y, 0.0) * DeltaTime;
    }
    if (Horizontal.IsNearlyZero()) { return false; }
    const UCapsuleComponent* Capsule = CharacterOwner->GetCapsuleComponent();
    const double Radius = Capsule->GetScaledCapsuleRadius();
    const double HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
    const FVector Start = UpdatedComponent->GetComponentLocation();
    const FVector Forward = Horizontal.GetSafeNormal();
    const FVector Delta = Forward * FMath::Max(2.0, Horizontal.Size() * double(DeltaTime));
    const FCollisionShape Shape = Capsule->GetCollisionShape();
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(WadAirborneClimb), false, CharacterOwner);
    const FCollisionResponseParams Response(Capsule->GetCollisionResponseToChannels());
    const ECollisionChannel Channel = Capsule->GetCollisionObjectType();
    FHitResult Wall;
    if (!GetWorld()->SweepSingleByChannel(Wall, Start, Start + Delta, UpdatedComponent->GetComponentQuat(),
        Channel, Shape, Query, Response) || Wall.bStartPenetrating
        || !Cast<ANativeWadLevel>(Wall.GetActor()) || FMath::Abs(Wall.ImpactNormal.Z) > 0.2) { return false; }
    constexpr double Climb = 48.0;
    constexpr double Clearance = 0.1;
    const double Feet = Start.Z - HalfHeight;
    FVector Support = Wall.ImpactPoint + Forward * (Radius + 1.0);
    FHitResult FloorHit;
    if (!GetWorld()->LineTraceSingleByChannel(FloorHit, FVector(Support.X, Support.Y, Feet + Climb + Clearance),
        FVector(Support.X, Support.Y, Feet), Channel, Query, Response)
        || FloorHit.GetActor() != Wall.GetActor() || !IsWalkable(FloorHit)) { return false; }
    const double Rise = FloorHit.ImpactPoint.Z - Feet;
    if (Rise <= 0.0 || Rise > Climb) { return false; }
    constexpr double SourcePlayerHeight = 60.0; // PLAYER.H PLAYER_OBJECT_HEIGHT.
    const auto* Level = CastChecked<ANativeWadLevel>(Wall.GetActor());
    if (!Level->GetSectors().IsEmpty())
    {
        const int32 OldSector = Level->FindWadSector(FVector2D(Start));
        const int32 NewSector = Level->FindWadSector(FVector2D(Support));
        FVector2D OldHeights, NewHeights;
        if (!Level->GetSectorSurfaceHeights(OldSector, OldHeights)
            || !Level->GetSectorSurfaceHeights(NewSector, NewHeights)) { return false; }
        const double LevelZ = Level->GetActorLocation().Z;
        const double SourceFloor = LevelZ + Level->GetWalkingHeight(NewSector);
        const double LowestCeiling = LevelZ + FMath::Min(OldHeights.Y, NewHeights.Y);
        // A same-actor walkable triangle may be the TOP of a closed door or
        // ceiling mesh. Only the destination's actual source walking floor is
        // eligible, with the original60-unit object height and strict clearance.
        if (!FMath::IsNearlyEqual(FloorHit.ImpactPoint.Z, SourceFloor, 0.1)
            || Feet + SourcePlayerHeight >= LowestCeiling
            || SourceFloor + SourcePlayerHeight >= LowestCeiling) { return false; }
    }
    // Also cover synthetic geometry without source metadata and independently
    // preserve the source60-unit height above the smaller physical UE capsule.
    FHitResult Headroom;
    if (GetWorld()->LineTraceSingleByChannel(Headroom, FVector(Start.X, Start.Y, Feet + Clearance),
            FVector(Start.X, Start.Y, Feet + SourcePlayerHeight + Clearance), Channel, Query, Response)
        || GetWorld()->LineTraceSingleByChannel(Headroom, FloorHit.ImpactPoint + FVector(0,0,Clearance),
            FloorHit.ImpactPoint + FVector(0,0,SourcePlayerHeight + Clearance), Channel, Query, Response)) { return false; }
    const FVector Raised = Start + FVector(0, 0, Rise + Clearance);
    const FVector Beyond(Support.X, Support.Y, Raised.Z);
    FHitResult Obstruction;
    // Real capsule sweeps check the old column, the destination column, walls
    // between them, and strict ceiling clearance above the proposed new feet.
    // No horizontal movement is committed by this probe; normal PhysFalling
    // below performs the player's actual horizontal displacement and gravity.
    if (GetWorld()->SweepSingleByChannel(Obstruction, Start, Raised, UpdatedComponent->GetComponentQuat(),
            Channel, Shape, Query, Response)
        || GetWorld()->SweepSingleByChannel(Obstruction, Raised, Beyond, UpdatedComponent->GetComponentQuat(),
            Channel, Shape, Query, Response)
        || GetWorld()->OverlapBlockingTestByChannel(Beyond, UpdatedComponent->GetComponentQuat(),
            Channel, Shape, Query, Response)) { return false; }
    FHitResult Moved;
    SafeMoveUpdatedComponent(Raised - Start, UpdatedComponent->GetComponentQuat(), true, Moved);
    return !Moved.bBlockingHit;
}

void UNativeWadMovement::CalcVelocity(float DeltaTime, float Friction, bool bFluid, float BrakingDeceleration)
{
    const auto* Player = Cast<ANativeWadPlayer>(CharacterOwner);
    if (!Player || !HasValidData() || !IsMovingOnGround() || DeltaTime < MIN_TICK_TIME || HasAnimRootMotion()
        || (CharacterOwner->GetLocalRole() == ROLE_SimulatedProxy && !bWasSimulatingRootMotion))
    { Super::CalcVelocity(DeltaTime, Friction, bFluid, BrakingDeceleration); return; }
    const int32 SourceFriction = Player->GetWadGroundFriction(CurrentFloor.HitResult.GetComponent());
    const double Retention = NativeWadRules::SourceGroundRetention(SourceFriction, DeltaTime);
    const double InputFactor = SourceFriction / double(NativeWadRules::SourceNormalFriction)
        * NativeWadRules::SourceGroundInputFactor(SourceFriction, DeltaTime);
    const FVector SavedAcceleration = Acceleration;
    const float SavedBrakingFriction = BrakingFriction;
    Velocity.X *= Retention;
    Velocity.Y *= Retention;
    Acceleration.X *= InputFactor;
    Acceleration.Y *= InputFactor;
    BrakingFriction = 0.0f;
    // No additional UE steering drag or constant braking deceleration. Keep its
    // collision movement, speed caps and requested movement machinery. This is a
    // continuous approximation, not original fixed-point/frame-order parity.
    Super::CalcVelocity(DeltaTime, 0.0f, false, 0.0f);
    BrakingFriction = SavedBrakingFriction;
    Acceleration = SavedAcceleration;
}

float UNativeWadMovement::GetGravityZ() const
{
    const auto* Player = Cast<ANativeWadPlayer>(CharacterOwner);
    const double Multiplier = Player && Player->HasLowGravity() ? 0.5 : 1.0;
    // Source sector gravity defaults to 1024. Custom sector gravity import and
    // its animation changes remain separate terrain work.
    return float(-NativeWadRules::SourceGravityAcceleration(NativeWadRules::SourceNormalGravity) * Multiplier);
}

FVector UNativeWadMovement::NewFallVelocity(const FVector& InitialVelocity, const FVector& Gravity, float DeltaTime) const
{
    FVector Result = Super::NewFallVelocity(InitialVelocity, Gravity, DeltaTime);
    if (const auto* Player = Cast<ANativeWadPlayer>(CharacterOwner); Player && Player->HasFeatherfall())
    {
        Result.Z = FMath::Max(Result.Z, -NativeWadRules::FeatherfallSpeed);
    }
    return Result;
}

void UNativeWadMovement::ProcessLanded(const FHitResult& Hit, float RemainingTime, int32 Iterations)
{
    // ProcessLanded runs before walking physics clears the incoming velocity.
    // Use only a real downward, walkable collision. Spawn/teleport positions and
    // depenetration corrections do not by themselves constitute a landing impact.
    if (auto* Player = Cast<ANativeWadPlayer>(CharacterOwner); Player && IsFalling() && !bJustTeleported
        && Hit.bBlockingHit && !Hit.bStartPenetrating && IsWalkable(Hit) && Velocity.Z < 0.0)
    {
        const int32 SourceZV = NativeWadRules::SourceZVelocityFromNative(Velocity.Z);
        const int32 RawDamage = NativeWadRules::SourceLandingDamage(SourceZV);
        if (RawDamage > 0)
        {
            if (Player->GetStatusPower(NativeWadRules::ShockAbsorbStatus) != 0)
            {
                UE_LOG(LogTemp, Display, TEXT("WAD Shock Absorption prevented landing impact: source ZV %d, raw normal damage %d."), SourceZV, RawDamage);
            }
            else
            {
                const int32 Before = Player->GetHealth();
                // Original StatsTakeDamage(NORMAL) still applies armor and the
                // ordinary invulnerability gate; fall damage bypasses neither.
                Player->ReceiveTypedHit(RawDamage, NativeWadRules::NormalDamage);
                UE_LOG(LogTemp, Display, TEXT("WAD landing impact: source ZV %d, raw normal damage %d, health %d -> %d."),
                    SourceZV, RawDamage, Before, Player->GetHealth());
            }
        }
    }
    Super::ProcessLanded(Hit, RemainingTime, Iterations);
}

bool UNativeWadMovement::ResolvePenetrationImpl(const FVector& Adjustment, const FHitResult& Hit, const FQuat& NewRotation)
{
    // A descending slab can overlap the capsule before the next movement tick.
    // Chaos can choose the slab's top as the shortest way out. A sector ceiling
    // can only be escaped underneath, or by stepping out when the cycle opens.
    if (Hit.bStartPenetrating && Adjustment.Z > 0.0 && UpdatedPrimitive)
    {
        if (const ANativeWadLevel* Level = Cast<ANativeWadLevel>(Hit.GetActor()))
        {
            const UPrimitiveComponent* Blocker = Hit.GetComponent();
            for (const FAAWadNativeSector& Sector : Level->GetSectors())
            {
                if (Blocker && Blocker == Sector.Ceiling.Get())
                {
                    const FVector Start = UpdatedPrimitive->GetComponentLocation();
                    const FCollisionShape Shape = UpdatedPrimitive->GetCollisionShape(0.1f);
                    FVector Below = Start;
                    Below.Z = Blocker->GetComponentLocation().Z - Shape.GetCapsuleHalfHeight() - 0.1;
                    const FVector Down = ConstrainDirectionToPlane(Below - Start);
                    if (Down.Z >= 0.0 || -Down.Z > Shape.GetCapsuleHalfHeight()
                        || OverlapTest(Start + Down, NewRotation, UpdatedPrimitive->GetCollisionObjectType(), Shape, GetOwner()))
                    {
                        return false;
                    }
                    const bool bMoved = MoveUpdatedComponent(Down, NewRotation, false, nullptr, ETeleportType::TeleportPhysics);
                    bJustTeleported |= bMoved;
                    return bMoved;
                }
            }
        }
    }
    if (Super::ResolvePenetrationImpl(Adjustment, Hit, NewRotation))
    {
        return true;
    }
    if (!Hit.bStartPenetrating || !Cast<ANativeWadLevel>(Hit.GetActor()) || !UpdatedPrimitive)
    {
        return false;
    }

    // Use only the position from immediately before this movement update. A spawn or teleport can have a stale one.
    const FVector LastLocation = GetLastUpdateLocation();
    const FVector Retreat = LastLocation - UpdatedPrimitive->GetComponentLocation();
    if (Retreat.IsNearlyZero() || Retreat.SizeSquared() > FMath::Square(UpdatedPrimitive->Bounds.SphereRadius)
        || OverlapTest(LastLocation, NewRotation, UpdatedPrimitive->GetCollisionObjectType(),
            UpdatedPrimitive->GetCollisionShape(), GetOwner()))
    {
        return false;
    }

    const bool bMoved = MoveUpdatedComponent(Retreat, NewRotation, false, nullptr, ETeleportType::TeleportPhysics);
    bJustTeleported |= bMoved;
    return bMoved;
}
