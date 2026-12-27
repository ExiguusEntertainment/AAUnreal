#include "NativeWadMovement.h"

#include "Components/PrimitiveComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Engine/ScopedMovementUpdate.h"
#include "NativeWadLevel.h"
#include "NativeWadEncounter.h"
#include "NativeWadCreaturePhysics.h"
#include "NativeWadPlayer.h"
#include "EngineUtils.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace
{
    bool IsWadWallBase(const UPrimitiveComponent* Base)
    {
        return IsValid(Base) && Base->IsA<UBoxComponent>() && Cast<ANativeWadLevel>(Base->GetOwner());
    }
}

void UNativeWadMovement::UpdateBasedMovement(float DeltaSeconds)
{
    // A capsule can stand on the lip of a wall. UpdateLineCollision resizes
    // its box around a changing midpoint and can reuse the same component
    // for the upper wall when the lower span vanishes. Neither transform is
    // a platform translation. Recheck support in world space instead.
    if (HasValidData() && IsWadWallBase(CharacterOwner->GetMovementBase()))
    {
        bForceNextFloorCheck = true;
        return;
    }
    Super::UpdateBasedMovement(DeltaSeconds);
}

FVector UNativeWadMovement::GetImpartedMovementBaseVelocity() const
{
    if (HasValidData() && IsWadWallBase(CharacterOwner->GetMovementBase()))
    {
        return FVector::ZeroVector;
    }
    return Super::GetImpartedMovementBaseVelocity();
}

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

bool NativeWadMovementRules::ConstrainPhysicalCeiling(ANativeWadPlayer& Player,const ANativeWadLevel& Level,
    FVector& Velocity)
{
    const auto* Capsule=Player.GetCapsuleComponent();
    const FTransform Map=Level.GetActorTransform();
    TArray<int32> Footprint,CenterSectors;
    Level.GetOverlappingWadSectors(Player.GetActorLocation(),Capsule->GetScaledCapsuleRadius(),Footprint);
    Level.GetOverlappingWadSectors(Player.GetActorLocation(),0.0,CenterSectors);
    double Ceiling=DBL_MAX,Floor=-DBL_MAX;
    for(int32 Sector:Footprint)
    {
        FVector2D Heights;if(!Level.GetSectorSurfaceHeights(Sector,Heights)) { continue; }
        const double WalkingFloor=Level.GetWalkingHeight(Sector);
        // As with source crush detection, merely touching the outside of a
        // sealed door is not occupancy of its zero-height volume.
        if(Heights.Y<=WalkingFloor&&!CenterSectors.Contains(Sector)) { continue; }
        Floor=FMath::Max(Floor,WalkingFloor);
        Ceiling=FMath::Min(Ceiling,FMath::FloorToDouble(Heights.Y));
    }
    constexpr double SourcePlayerHeight=60.0; // PLAYER.H PLAYER_OBJECT_HEIGHT.
    const FVector Feet=Map.InverseTransformPosition(Player.GetActorLocation()
        -FVector(0,0,Capsule->GetScaledCapsuleHalfHeight()));
    if(Ceiling==DBL_MAX||FMath::FloorToDouble(Feet.Z)+SourcePlayerHeight<=Ceiling) { return false; }
    // OBJMOVE.C clamps source feet to ceiling-height, but never below the
    // highest floor. Leave an actually insufficient interval to ordinary
    // collision and source crush damage; it cannot be made safe by movement.
    if(Floor+SourcePlayerHeight>Ceiling) { return false; }
    FVector SafeFeet=Feet;SafeFeet.Z=Ceiling-SourcePlayerHeight;
    const FVector Target=Map.TransformPosition(SafeFeet)+FVector(0,0,Capsule->GetScaledCapsuleHalfHeight());
    FHitResult Hit;
    // Preserve the physical capsule and all intervening collisions. This is
    // an ordinary swept correction, never a teleport through an obstruction.
    const FVector Before=Player.GetActorLocation();
    Player.SetActorLocation(Target,true,&Hit,ETeleportType::None);
    if(FParse::Param(FCommandLine::Get(),TEXT("WadReviewProgress")))
    {
        const FVector After=Player.GetActorLocation();
        const double AfterSourceHead=FMath::FloorToDouble(Map.InverseTransformPosition(After
            -FVector(0,0,Capsule->GetScaledCapsuleHalfHeight())).Z)+SourcePlayerHeight;
        if(AfterSourceHead>Ceiling)
        {
            const auto VectorText=[](const FVector& V)
            { return FString::Printf(TEXT("(%.9f,%.9f,%.9f)"),V.X,V.Y,V.Z); };
            FString Sectors;
            for(int32 Sector:Footprint)
            {
                if(!Sectors.IsEmpty()) { Sectors+=TEXT(","); }
                Sectors+=FString::FromInt(Sector);
            }
            UE_LOG(LogTemp,Display,TEXT("WAD SourceHeadroomBlocked world=%.9f level=%s before=%s target=%s after=%s floor=%.9f ceiling=%.9f sourceHead=%.9f sectors=[%s] hitActor=%s hitComponent=%s blocking=%d penetrating=%d depth=%.9f distance=%.9f normal=%s impactNormal=%s"),
                Player.GetWorld()->GetTimeSeconds(),*Level.GetPathName(),*VectorText(Before),*VectorText(Target),*VectorText(After),
                Floor,Ceiling,AfterSourceHead,*Sectors,*GetPathNameSafe(Hit.GetActor()),*GetPathNameSafe(Hit.GetComponent()),
                int32(Hit.bBlockingHit),int32(Hit.bStartPenetrating),double(Hit.PenetrationDepth),double(Hit.Distance),
                *VectorText(Hit.Normal),*VectorText(Hit.ImpactNormal));
        }
    }
    Velocity.Z=FMath::Min(0.0,Velocity.Z);
    return true;
}

bool UNativeWadMovement::MoveUpdatedComponentImpl(const FVector& Delta,const FQuat& NewRotation,bool bSweep,
    FHitResult* OutHit,ETeleportType Teleport)
{
    FVector AdjustedDelta=Delta;
    const auto* Player=Cast<ANativeWadPlayer>(CharacterOwner);
    if(Player&&HasValidData()&&bSweep&&Teleport==ETeleportType::None&&Delta.Z>0.0&&!HasCustomGravity())
    {
        const auto* Capsule=Player->GetCapsuleComponent();
        const FVector Start=UpdatedComponent->GetComponentLocation();
        const double HalfHeight=Capsule->GetScaledCapsuleHalfHeight();
        constexpr double SourcePlayerHeight=60.0;
        for(TActorIterator<ANativeWadLevel> Level(GetWorld());Level;++Level)
        {
            const FVector Destination=Start+AdjustedDelta;
            TArray<int32> Footprint,DestinationSectors,Centers,DestinationCenters;
            Level->GetOverlappingWadSectors(Start,Capsule->GetScaledCapsuleRadius(),Footprint);
            Level->GetOverlappingWadSectors(Destination,Capsule->GetScaledCapsuleRadius(),DestinationSectors);
            Level->GetOverlappingWadSectors(Start,0.0,Centers);
            Level->GetOverlappingWadSectors(Destination,0.0,DestinationCenters);
            for(int32 Sector:DestinationSectors) { Footprint.AddUnique(Sector); }
            for(int32 Sector:DestinationCenters) { Centers.AddUnique(Sector); }
            double Ceiling=DBL_MAX,Floor=-DBL_MAX;
            for(int32 Sector:Footprint)
            {
                FVector2D Heights;if(!Level->GetSectorSurfaceHeights(Sector,Heights)) { continue; }
                const double WalkingFloor=Level->GetWalkingHeight(Sector);
                if(Heights.Y<=WalkingFloor&&!Centers.Contains(Sector)) { continue; }
                Floor=FMath::Max(Floor,WalkingFloor);
                Ceiling=FMath::Min(Ceiling,FMath::FloorToDouble(Heights.Y));
            }
            if(Ceiling==DBL_MAX||Floor+SourcePlayerHeight>Ceiling) { continue; }
            const FTransform Map=Level->GetActorTransform();
            const FVector Feet=Map.InverseTransformPosition(Start-FVector(0,0,HalfHeight));
            const double Head=FMath::FloorToDouble(Feet.Z)+SourcePlayerHeight;
            const double ProposedHead=FMath::FloorToDouble(Map.InverseTransformPosition(
                Destination-FVector(0,0,HalfHeight)).Z)+SourcePlayerHeight;
            if(Head>Ceiling||ProposedHead<=Ceiling) { continue; }
            // Source collision checks sector fit before committing object XYZ.
            // Apply that constraint to every upward sweep, including a rounded
            // creature's slide response, before it can enter the capsule's six
            // units of extra headroom. Keep both old and destination footprints
            // until a lower ceiling is fully left; never alter horizontal motion
            // or make an already insufficient sector artificially safe.
            FVector SafeFeet=Feet;SafeFeet.Z=Ceiling-SourcePlayerHeight;
            const double SafeCenterZ=Map.TransformPosition(SafeFeet).Z+HalfHeight;
            AdjustedDelta.Z=FMath::Min(AdjustedDelta.Z,FMath::Max(0.0,SafeCenterZ-Start.Z));
        }
    }
    return Super::MoveUpdatedComponentImpl(AdjustedDelta,NewRotation,bSweep,OutHit,Teleport);
}

void UNativeWadMovement::OnMovementUpdated(float DeltaSeconds,const FVector& OldLocation,const FVector& OldVelocity)
{
    Super::OnMovementUpdated(DeltaSeconds,OldLocation,OldVelocity);
    if(auto* Player=Cast<ANativeWadPlayer>(CharacterOwner))
    { for(TActorIterator<ANativeWadLevel> Level(GetWorld());Level;++Level)
      {
          if(NativeWadMovementRules::ConstrainVirtualCeiling(*Player,**Level,OldLocation,Velocity)) { break; }
          if(NativeWadMovementRules::ConstrainPhysicalCeiling(*Player,**Level,Velocity)) { break; }
      } }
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
    if(auto* Creature=Cast<ANativeWadGuardian>(CharacterOwner);Creature&&HasValidData()&&DeltaTime>=MIN_TICK_TIME&&!HasAnimRootMotion()
        &&!(CharacterOwner->GetLocalRole()==ROLE_SimulatedProxy&&!bWasSimulatingRootMotion))
    {
        NativeWadCreaturePhysics::FEnvironment Environment;
        if(NativeWadCreaturePhysics::Query(*Creature,Environment))
        {
            const bool Passive=Acceleration.IsNearlyZero();const bool External=Creature->HasSourceExternalGroundMotion();
            if(IsMovingOnGround()&&Passive)
            {
                // Source discrete walking steps do not scale with terrain
                // friction. Only residual/coasting velocity uses this damping;
                // preserve normal native acceleration/caps for voluntary AI.
                const double Retention=(Environment.MoveAttributes&0x0004)?1.0:NativeWadRules::SourceGroundRetention(Environment.SourceFriction,DeltaTime);
                Velocity.X*=Retention;Velocity.Y*=Retention;
                const float SavedBrakingFriction=BrakingFriction;BrakingFriction=0;
                Super::CalcVelocity(DeltaTime,0,false,0);BrakingFriction=SavedBrakingFriction;
            }
            else{Super::CalcVelocity(DeltaTime,Friction,bFluid,BrakingDeceleration);}
            // One movement owner integrates current once per physics substep;
            // no Tick/input duplicate and no invented Z flow in this campaign.
            Velocity+=Environment.FlowAcceleration*DeltaTime;
            if(!Environment.FlowAcceleration.IsNearlyZero()||(External&&Passive&&Velocity.Size2D()>.1))
            {Creature->MarkSourceFlowMotion(Velocity.Size2D(),DeltaTime);}
            return;
        }
    }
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
    if(const auto* Creature=Cast<ANativeWadGuardian>(CharacterOwner))
    {
        NativeWadCreaturePhysics::FEnvironment Environment;
        if(!NativeWadCreaturePhysics::Query(*Creature,Environment)){return Super::GetGravityZ();}
        // Earthbind explicitly restores gravity even for an object whose
        // authored movement flags ignore it (e.g. Orange Dragon).
        if((Environment.MoveAttributes&0x0008)&&Creature->GetEarthboundSeconds()<=0){return 0;}
        const double Factor=(Environment.MoveAttributes&0x8000)?.5:1;
        return float(-NativeWadRules::SourceGravityAcceleration(NativeWadRules::SourceNormalGravity)*Factor);
    }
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


bool UNativeWadMovement::FindSourceStepFloor(const FVector& Position,FFindFloorResult& Out) const
{
    const auto* Level=SourceStepLevel.Get();const auto* Capsule=CharacterOwner?CharacterOwner->GetCapsuleComponent():nullptr;
    if(!Level||!Capsule||!IsMovingOnGround()||SourceStepDirection.IsNearlyZero()
        ||FVector2D::DistSquared(FVector2D(Position),SourceStepOrigin)>FMath::Square(Capsule->GetScaledCapsuleRadius()*2.0)) { return false; }
    const double Feet=Position.Z-Capsule->GetScaledCapsuleHalfHeight();
    const double Gap=Feet-SourceStepFloor;
    if(Gap<0||Gap>MAX_FLOOR_DIST+0.1) { return false; }
    // Source objects have a flat extent across their footprint. Probe a real
    // floor immediately inside that footprint, never beyond the capsule radius.
    const FVector Probe(Position.X+SourceStepDirection.X*(Capsule->GetScaledCapsuleRadius()-0.001),
        Position.Y+SourceStepDirection.Y*(Capsule->GetScaledCapsuleRadius()-0.001),Feet);
    FHitResult Hit;const FCollisionQueryParams Query(SCENE_QUERY_STAT(WadSourceStepFloor),false,CharacterOwner);
    const FCollisionResponseParams Response(Capsule->GetCollisionResponseToChannels());
    if(!GetWorld()->LineTraceSingleByChannel(Hit,Probe+FVector(0,0,0.01),Probe-FVector(0,0,MAX_FLOOR_DIST+0.1),
        Capsule->GetCollisionObjectType(),Query,Response)||Hit.GetActor()!=Level||!IsWalkable(Hit)
        ||!Hit.GetComponent()||!Hit.GetComponent()->CanCharacterStepUp(CharacterOwner)
        ||!FMath::IsNearlyEqual(Hit.ImpactPoint.Z,SourceStepFloor,0.1)) { return false; }
    Out.SetFromSweep(Hit,float(Feet-Hit.ImpactPoint.Z),true);return true;
}

void UNativeWadMovement::ComputeFloorDist(const FVector& Position,float LineDistance,float SweepDistance,
    FFindFloorResult& Out,float SweepRadius,const FHitResult* DownwardSweepResult) const
{
    Super::ComputeFloorDist(Position,LineDistance,SweepDistance,Out,SweepRadius,DownwardSweepResult);
    // A step-up probe bridges the interval before the capsule reaches the
    // upper tread. Once the physical sweep already supports us on that tread,
    // use its actual distance, including the rounded edge of the capsule.
    if (Out.IsWalkableFloor() && SourceStepLevel.IsValid() && Out.HitResult.GetActor() == SourceStepLevel.Get()
        && Out.HitResult.ImpactPoint.Z >= SourceStepFloor - UE_KINDA_SMALL_NUMBER)
    {
        return;
    }
    FFindFloorResult SourceFloor;
    if((FindSourceStepFloor(Position,SourceFloor)||(!Out.IsWalkableFloor()&&FindRestoredSourceStepFloor(Position,SourceFloor)))&&(!Out.IsWalkableFloor()||SourceFloor.FloorDist<Out.FloorDist)) { Out=SourceFloor; }
}


bool UNativeWadMovement::FindRestoredSourceStepFloor(const FVector& Position,FFindFloorResult& Out) const
{
    const auto* Player=Cast<ANativeWadPlayer>(CharacterOwner);
    if(!Player||!Player->HasRestoredWadCheckpoint()||!HasValidData()||!IsMovingOnGround()||HasCustomGravity()
        ||!Position.Equals(UpdatedComponent->GetComponentLocation(),0.01)) { return false; }
    const auto* Capsule=Player->GetCapsuleComponent();
    const double Radius=Capsule->GetScaledCapsuleRadius(),Half=Capsule->GetScaledCapsuleHalfHeight();
    const double Feet=Position.Z-Half;
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(WadRestoredStepFloor),false,CharacterOwner);
    const FCollisionResponseParams Response(Capsule->GetCollisionResponseToChannels());
    if(GetWorld()->OverlapBlockingTestByChannel(Position,UpdatedComponent->GetComponentQuat(),Capsule->GetCollisionObjectType(),Capsule->GetCollisionShape(),Query,Response)) { return false; }
    // Recover only existing support at these feet. No rise, Z adjustment, extra
    // XY movement or metadata-only support is granted after reopening a save.
    for(int32 Sample=0;Sample<16;++Sample)
    {
        const double Angle=Sample*(2.0*PI/16.0);
        const FVector Probe(Position.X+FMath::Cos(Angle)*(Radius-0.001),Position.Y+FMath::Sin(Angle)*(Radius-0.001),Feet);
        FHitResult Hit;
        if(!GetWorld()->LineTraceSingleByChannel(Hit,Probe+FVector(0,0,.01),Probe-FVector(0,0,MAX_FLOOR_DIST+.1),Capsule->GetCollisionObjectType(),Query,Response)
            ||!IsWalkable(Hit)||!Hit.GetComponent()||!Hit.GetComponent()->CanCharacterStepUp(CharacterOwner)) { continue; }
        const auto* Level=Cast<ANativeWadLevel>(Hit.GetActor());if(!Level) { continue; }
        int32 Sector=Level->FindWadSector(FVector2D(Hit.ImpactPoint));
        TArray<int32> MatchingSectors;MatchingSectors.Add(Sector);
        // ObjectGetX16/Y16 use signed >>16. Thin native riser collision can
        // protrude a fraction into the lower polygon; query only sectors
        // touching that exact quantized source point, not arbitrary neighbors.
        FVector Local=Level->GetActorTransform().InverseTransformPosition(Hit.ImpactPoint);
        Local.X=FMath::FloorToDouble(Local.X);Local.Y=FMath::FloorToDouble(Local.Y);
        Level->GetOverlappingWadSectors(Level->GetActorTransform().TransformPosition(Local),0,MatchingSectors);
        MatchingSectors.AddUnique(Sector);Sector=INDEX_NONE;
        for(int32 Candidate:MatchingSectors)
        { FVector2D Bounds;if(Level->GetSectorSurfaceHeights(Candidate,Bounds)
            &&FMath::IsNearlyEqual(Hit.ImpactPoint.Z,Level->GetActorLocation().Z+Level->GetWalkingHeight(Candidate),.1)) { Sector=Candidate;break; } }
        if(Sector==INDEX_NONE) { continue; }
        const double Floor=Level->GetActorLocation().Z+Level->GetWalkingHeight(Sector),Gap=Feet-Floor;
        if(Gap<0||Gap>MAX_FLOOR_DIST+.1) { continue; }
        TArray<int32> Footprint;Level->GetOverlappingWadSectors(Position,Radius,Footprint);Footprint.AddUnique(Sector);
        bool Headroom=true;for(int32 Other:Footprint)
        { if(Floor+60.0>Level->GetActorLocation().Z+Level->GetSourceMovementCeiling(Other)) { Headroom=false;break; } }
        if(!Headroom) { continue; }
        Out.SetFromSweep(Hit,float(Gap),true);return true;
    }
    return false;
}

bool UNativeWadMovement::StepUp(const FVector& Gravity,const FVector& Delta,const FHitResult& Wall,FStepDownResult* OutStepDownResult)
{
    const auto* Player=Cast<ANativeWadPlayer>(CharacterOwner);
    auto* Level=Cast<ANativeWadLevel>(Wall.GetActor());
    // The engine's 54-unit capsule must not make a source-60 head fit under a
    // low ceiling, including when its ordinary step-up would otherwise succeed.
    if(Player&&Level&&HasValidData()&&IsMovingOnGround()&&!HasCustomGravity()&&!FVector2D(Delta).IsNearlyZero())
    {
        const auto* Shape=Player->GetCapsuleComponent();
        const FVector Probe=Wall.ImpactPoint+FVector(Delta.X,Delta.Y,0).GetSafeNormal()*(Shape->GetScaledCapsuleRadius()+1.0);
        const int32 Sector=Level->FindWadSector(FVector2D(Probe));FVector2D Heights;
        if(Level->GetSectorSurfaceHeights(Sector,Heights))
        {
            const double Floor=Level->GetActorLocation().Z+Level->GetWalkingHeight(Sector);
            const double Feet=UpdatedComponent->GetComponentLocation().Z-Shape->GetScaledCapsuleHalfHeight();
            if(Floor>Feet-CurrentFloor.FloorDist)
            {
                TArray<int32> Footprint;Level->GetOverlappingWadSectors(UpdatedComponent->GetComponentLocation(),Shape->GetScaledCapsuleRadius(),Footprint);Footprint.AddUnique(Sector);
                for(int32 Id:Footprint)
                {if(Floor+60.0>Level->GetActorLocation().Z+Level->GetSourceMovementCeiling(Id)){return false;}}
            }
        }
    }
    if(Super::StepUp(Gravity,Delta,Wall,OutStepDownResult)) { return true; }
    if(!Player||!Level||!HasValidData()||!IsMovingOnGround()||HasCustomGravity()||MaxStepHeight<=0
        ||!CanStepUp(Wall)||Wall.bStartPenetrating||FMath::Abs(Wall.ImpactNormal.Z)>0.2
        ||FVector2D(Delta).IsNearlyZero()||FMath::Abs(Delta.Z)>0.01) { return false; }
    const auto* Capsule=Player->GetCapsuleComponent();const double Half=Capsule->GetScaledCapsuleHalfHeight();
    const FVector Start=UpdatedComponent->GetComponentLocation();const FVector Direction=FVector(Delta.X,Delta.Y,0).GetSafeNormal();
    const double Feet=Start.Z-Half;
    const double Base=CurrentFloor.IsWalkableFloor()?CurrentFloor.HitResult.ImpactPoint.Z:Feet;
    const FVector LandingXY=Wall.ImpactPoint+Direction*(Capsule->GetScaledCapsuleRadius()+1.0);
    FCollisionQueryParams Query(SCENE_QUERY_STAT(WadSourceGroundStep),false,Player);
    const FCollisionResponseParams Response(Capsule->GetCollisionResponseToChannels());const auto Channel=Capsule->GetCollisionObjectType();
    FHitResult Floor;
    if(!GetWorld()->LineTraceSingleByChannel(Floor,FVector(LandingXY.X,LandingXY.Y,Base+MaxStepHeight+0.01),
        FVector(LandingXY.X,LandingXY.Y,Base),Channel,Query,Response)||Floor.GetActor()!=Level||!IsWalkable(Floor)
        ||!Floor.GetComponent()||!Floor.GetComponent()->CanCharacterStepUp(CharacterOwner)) { return false; }
    const int32 Destination=Level->FindWadSector(FVector2D(Floor.ImpactPoint));
    FVector2D Heights;if(!Level->GetSectorSurfaceHeights(Destination,Heights)) { return false; }
    const double FloorZ=Level->GetActorLocation().Z+Level->GetWalkingHeight(Destination);
    const double Rise=FloorZ-Base;
    if(Rise<=0||Rise>MaxStepHeight||!FMath::IsNearlyEqual(Floor.ImpactPoint.Z,FloorZ,0.1)) { return false; }
    TArray<int32> Footprint;Level->GetOverlappingWadSectors(Start,Capsule->GetScaledCapsuleRadius(),Footprint);Footprint.AddUnique(Destination);
    for(int32 Sector:Footprint)
    { if(FloorZ+60.0>Level->GetActorLocation().Z+Level->GetSourceMovementCeiling(Sector)) { return false; } }
    const double Gap=FMath::Clamp(double(CurrentFloor.FloorDist),double(MIN_FLOOR_DIST),double(MAX_FLOOR_DIST));
    const FVector Raised(Start.X,Start.Y,FloorZ+Half+Gap);const FVector End=Raised+Delta;
    FHitResult Hit;const auto Shape=Capsule->GetCollisionShape();
    if(GetWorld()->SweepSingleByChannel(Hit,Start,Raised,UpdatedComponent->GetComponentQuat(),Channel,Shape,Query,Response)
        ||GetWorld()->SweepSingleByChannel(Hit,Raised,End,UpdatedComponent->GetComponentQuat(),Channel,Shape,Query,Response)
        ||GetWorld()->OverlapBlockingTestByChannel(End,UpdatedComponent->GetComponentQuat(),Channel,Shape,Query,Response)) { return false; }
    // Commit only the requested XY displacement. The upward correction is
    // bounded by normal walking step height, not an extra jump or forward nudge.
    FScopedMovementUpdate Scope(UpdatedComponent,EScopedUpdate::DeferredUpdates);
    MoveUpdatedComponent(Raised-Start,UpdatedComponent->GetComponentQuat(),true,&Hit);
    if(Hit.bBlockingHit) { Scope.RevertMove();return false; }
    MoveUpdatedComponent(Delta,UpdatedComponent->GetComponentQuat(),true,&Hit);
    if(Hit.bBlockingHit) { Scope.RevertMove();return false; }
    const auto PreviousLevel=SourceStepLevel;const auto PreviousDirection=SourceStepDirection;const double PreviousFloor=SourceStepFloor;const FVector2D PreviousOrigin=SourceStepOrigin;
    SourceStepLevel=Level;SourceStepDirection=-FVector(Wall.ImpactNormal.X,Wall.ImpactNormal.Y,0).GetSafeNormal();SourceStepFloor=FloorZ;SourceStepOrigin=FVector2D(UpdatedComponent->GetComponentLocation());
    FFindFloorResult Support;
    if(!FindSourceStepFloor(UpdatedComponent->GetComponentLocation(),Support))
    { SourceStepLevel=PreviousLevel;SourceStepDirection=PreviousDirection;SourceStepFloor=PreviousFloor;SourceStepOrigin=PreviousOrigin;Scope.RevertMove();return false; }
    CurrentFloor=Support;SetBaseFromFloor(CurrentFloor);
    if(OutStepDownResult) { OutStepDownResult->bComputedFloor=true;OutStepDownResult->FloorResult=Support; }
    return true;
}
