#include "NativeWadRecoveryDoorReview.h"
#include "NativeWadLevel.h"
#include "NativeWadPlayer.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace NativeWadRecoveryDoorReview
{
    bool CanReopen(const FGuard& Guard)
    {
        return Guard.Door != INDEX_NONE && Guard.Door >= 0 && Guard.ViewedDoor == Guard.Door
            && Guard.bKnownCrossed && Guard.bImported && Guard.bLevelBlock && Guard.bDoorContact
            && FMath::IsFinite(Guard.Ceiling) && FMath::IsFinite(Guard.RequiredCeiling)
            && Guard.Ceiling < Guard.RequiredCeiling && FMath::IsFinite(Guard.HitDistance)
            && Guard.HitDistance >= 0 && Guard.HitDistance < 96.0;
    }
    void FCrossingHistory::Reset()
    { Known.Reset(); BreakSegment(); }
    void FCrossingHistory::BreakSegment()
    { Previous = CandidateDoor = Entry = INDEX_NONE; bPreviousDoor = false; }
    void FCrossingHistory::SampleSector(int32 Sector, bool bAuthoredDoor)
    {
        if (Sector == INDEX_NONE) { BreakSegment(); return; }
        if (Sector == Previous) { return; }
        if (CandidateDoor != INDEX_NONE)
        {
            if (Sector != CandidateDoor && !bAuthoredDoor && Entry != INDEX_NONE && Sector != Entry)
            { Known.Add(CandidateDoor); }
            CandidateDoor = Entry = INDEX_NONE;
        }
        if (bAuthoredDoor) { CandidateDoor = Sector; Entry = bPreviousDoor ? INDEX_NONE : Previous; }
        Previous = Sector; bPreviousDoor = bAuthoredDoor;
    }
    void FCrossedDoors::Reset()
    { History.Reset(); BoundLevel.Reset(); bHavePreviousGround = false; }
    void FCrossedDoors::Observe(ANativeWadLevel& Level, const ANativeWadPlayer& Player)
    {
        if (BoundLevel.Get() != &Level) { Reset(); BoundLevel = &Level; }
        const auto* Movement = Player.GetCharacterMovement();
        if (Player.GetWorld() != Level.GetWorld() || Player.IsDefeated() || Player.CanFly()
            || !Movement || !Movement->IsMovingOnGround())
        { History.BreakSegment(); bHavePreviousGround = false; return; }
        const FVector Position = Player.GetActorLocation();
        const auto Sample = [&](const FVector& Point)
        {
            const int32 Sector = Level.FindWadSector(FVector2D(Point));
            const bool Door = Level.GetDoors().ContainsByPredicate([Sector](const FAAWadNativeDoor& Row) { return Row.Sector == Sector; });
            History.SampleSector(Sector, Door);
        };
        if (bHavePreviousGround)
        {
            const double Distance = FVector::Dist2D(Position, PreviousPosition);
            // A short actual grounded movement segment may cross a thin door
            // between endpoints. Never interpolate flight, long gaps/teleports,
            // or a large elevation change into fictional crossed-door evidence.
            if (Distance > 16.0 || FMath::Abs(Position.Z - PreviousPosition.Z) > 24.0)
            { History.BreakSegment(); }
            else
            {
                const int32 Samples = FMath::Max(1, FMath::CeilToInt(Distance / 2.0));
                for (int32 Index = 1; Index < Samples; ++Index)
                { Sample(FMath::Lerp(PreviousPosition, Position, double(Index) / Samples)); }
            }
        }
        Sample(Position); PreviousPosition = Position; bHavePreviousGround = true;
    }
    FResult Probe(ANativeWadLevel& Level, ANativeWadPlayer& Player,
        const FVector& ImmediateTarget, TConstArrayView<FVector> RemainingTrail,
        const TSet<int32>& KnownCrossed, FRetryState& State, double Now)
    {
        FResult Result;
        const auto Stop = [&](const TCHAR* Reason) { Result.Action = EAction::Stop; Result.Reason = Reason; return Result; };
        if (!FMath::IsFinite(Now) || Now < 0 || (State.LastTime >= 0 && Now < State.LastTime))
        { return Stop(TEXT("Recovery door clock is invalid or moved backwards.")); }
        if (State.Started < 0) { State.Started = Now; State.BoundLevel = &Level; }
        if (State.BoundLevel.Get() != &Level || Player.GetWorld() != Level.GetWorld())
        { return Stop(TEXT("Recovery door query changed its original live world.")); }
        State.LastTime = Now;
        // Bound the complete walk here as in the caller. It separately stops
        // after two minutes without progress, and per-door attempts are capped.
        if (Now - State.Started > 360.0) { return Stop(TEXT("Recovery door queries exceeded the six-minute walk bound.")); }
        if (Player.IsDefeated() || !Player.GetCapsuleComponent())
        { return Stop(TEXT("Recovery door query requires its actual living capsule.")); }
        if (KnownCrossed.IsEmpty()) { return Result; }
        const FVector Start = Player.GetActorLocation(), View = Player.GetPawnViewLocation();
        const auto* Capsule = Player.GetCapsuleComponent();
        const auto Shape = FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(), Capsule->GetScaledCapsuleHalfHeight());
        FCollisionQueryParams Query(SCENE_QUERY_STAT(RecoveryKnownDoor), false, &Player);
        Query.bFindInitialOverlaps = false;
        const FCollisionResponseParams Response(Capsule->GetCollisionResponseToChannels());
        FVector Previous = Start; double ArcLength = 0, LastProbeDistance = -8;
        const int32 Count = FMath::Min(RemainingTrail.Num(), 128);
        // ImmediateTarget is also checked when no future trail samples exist.
        for (int32 Index = -1; Index < Count; ++Index)
        {
            const FVector Point = Index < 0 ? ImmediateTarget : RemainingTrail[Index];
            if (Point.ContainsNaN()) { return Stop(TEXT("Recovery breadcrumb contains a nonfinite coordinate.")); }
            const double Step = FVector::Dist2D(Point, Previous);
            ArcLength += Step; Previous = Point;
            if (ArcLength > 96.0) { break; }
            const double DirectDistance = FVector::Dist2D(Start, Point);
            if (DirectDistance < 1.0 || (Index != Count - 1 && ArcLength - LastProbeDistance < 8.0)) { continue; }
            LastProbeDistance = ArcLength;
            const FVector Target(Point.X, Point.Y, Start.Z);
            FHitResult Hit;
            if (!Player.GetWorld()->SweepSingleByChannel(Hit, Start, Target, FQuat::Identity, ECC_Pawn,
                Shape, Query, Response) || Hit.GetActor() != &Level || Hit.Distance >= 96.0) { continue; }
            const FVector Direction = (FVector(Point.X, Point.Y, View.Z) - View).GetSafeNormal();
            const int32 Door = Level.FindDoorFromView(View, Direction, 112.0, &Player);
            FVector2D Heights;
            if (Door == INDEX_NONE || !Level.GetSectorSurfaceHeights(Door, Heights)) { continue; }
            FGuard Guard;
            Guard.Door = Guard.ViewedDoor = Door; Guard.bKnownCrossed = KnownCrossed.Contains(Door);
            Guard.bImported = Level.GetDoors().ContainsByPredicate([Door](const FAAWadNativeDoor& Row) { return Row.Sector == Door; });
            Guard.bLevelBlock = true; Guard.HitDistance = Hit.Distance; Guard.Ceiling = Heights.Y;
            // The ordinary E ray may pass above a short unrelated wall. Bind
            // the ACTUAL capsule contact to this same saved door footprint,
            // rather than authorizing any level-owned obstacle in front of it.
            // Native line boxes are 0.5 units thick, so move one unit inward
            // from the contact, opposite its outward collision normal.
            const FVector ContactInside = Hit.ImpactPoint - Hit.ImpactNormal.GetSafeNormal() * 1.0;
            const int32 ContactSector = Level.FindWadSector(FVector2D(ContactInside));
            Guard.bDoorContact = ContactSector == Door;
            Guard.RequiredCeiling = Level.GetActorTransform().InverseTransformPosition(Start
                + FVector::UpVector * Capsule->GetScaledCapsuleHalfHeight()).Z + 2.0;
            Result.Door = Result.ViewedDoor = Door; Result.ContactSector = ContactSector; Result.Hit = Hit;
            Result.Ceiling = Guard.Ceiling; Result.RequiredCeiling = Guard.RequiredCeiling;
            Result.AimTarget = View + Direction * 112.0;
            if (!CanReopen(Guard)) { continue; }
            if (Player.IsInventoryOpen())
            { Result.Action = EAction::Wait; Result.Reason = TEXT("Close the actual inventory normally before requesting E."); return Result; }
            const double* Next = State.NextUse.Find(Door);
            if (Next && Now < *Next)
            { Result.Action = EAction::Wait; Result.Reason = TEXT("Waiting between normal E requests for a previously crossed door."); return Result; }
            int32& Attempts = State.Attempts.FindOrAdd(Door);
            if (Attempts >= 12) { return Stop(TEXT("Previously crossed door exhausted twelve ordinary E requests.")); }
            ++Attempts; State.NextUse.Add(Door, Now + 0.4);
            Result.Attempt = Attempts; Result.Action = EAction::PressE;
            Result.Reason = TEXT("The known crossed door blocks the actual capsule and matches the normal E ray."); return Result;
        }
        return Result;
    }
}
