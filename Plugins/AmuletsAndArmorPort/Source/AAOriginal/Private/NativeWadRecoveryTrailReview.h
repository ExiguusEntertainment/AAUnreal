#pragma once
#include "CoreMinimal.h"
#include "UObject/WeakObjectPtr.h"
#include "NativeWadRecoveryCollapseReview.h"

class ANativeWadLevel;
class ANativeWadPlayer;

namespace NativeWadRecoveryTrailReview
{
    // Pure geometry functions shared by the runtime planner and its regressions.
    AAORIGINAL_API int32 AdvanceReached(TConstArrayView<FVector> Trail, int32 Pending,
        const FVector& Previous, const FVector& Current, bool bHavePrevious);
    AAORIGINAL_API int32 StairApproach(TConstArrayView<FVector> Trail, int32 Pending,
        const FVector& Position, int32 Attempt);
    AAORIGINAL_API bool ChordFollowsTrail(TConstArrayView<FVector> Trail, int32 Pending,
        int32 TargetIndex, const FVector& Current);
    AAORIGINAL_API bool SupportAllows(double Floor, double Ceiling, double PreviousFloor,
        double CapsuleHalfHeight, double MaxStepHeight);

    struct FMotionSegment { FVector From=FVector::ZeroVector,To=FVector::ZeroVector; };
    struct FMotionObservation
    {
        TWeakObjectPtr<ANativeWadLevel> Level;
        FVector Position=FVector::ZeroVector,AttemptPosition=FVector::ZeroVector;
        TArray<FMotionSegment> Deferred;
        FString Error,LastReason;
        double LastSampleAt=-1,LastPlannedAt=-1;
        int32 Samples=0,PeakDeferred=0,AppliedSegments=0;
        bool bHavePosition=false,bHaveGrounded=false;
    };

    struct FState
    {
        TWeakObjectPtr<ANativeWadLevel> BoundLevel;
        FVector PreviousPosition = FVector::ZeroVector;
        int32 NextIndex = 0;
        int32 TrailCount = INDEX_NONE;
        bool bHavePrevious = false;
        int32 WatchedIndex=INDEX_NONE, ApproachIndex=INDEX_NONE, ApproachAttempts=0;
        double WatchedSince=0.;
        NativeWadRecoveryCollapseReview::FState Collapse;
        FMotionObservation Motion;
        void Reset() { BoundLevel.Reset(); PreviousPosition = FVector::ZeroVector; NextIndex = 0; TrailCount = INDEX_NONE; bHavePrevious = false;
            WatchedIndex=ApproachIndex=INDEX_NONE; ApproachAttempts=0; WatchedSince=0.; Collapse={}; Motion={}; }
    };
    struct FPlan
    {
        FVector SteeringTarget = FVector::ZeroVector;
        int32 NextIndex = 0, TargetIndex = INDEX_NONE;
        bool bBrake = true, bComplete = false, bRejected = false, bWait = false;
        bool bReleaseInputOnly = false, bGeometryEvent = false;
        FString Reason;
    };
    // Read-only against gameplay actors. State alone tracks reached samples.
    // Caller aims and holds ordinary W; it must not call generic WalkTo's
    // short-stride/arrival Stop every frame. Brake only when requested or when
    // another normal interaction needs it. Door Probe runs before this planner.
    // Reset at each actual revival/new world; supply the SAME immutable trail.
    AAORIGINAL_API FPlan Plan(ANativeWadLevel& Level, const ANativeWadPlayer& Player,
        TConstArrayView<FVector> Trail, FState& State);
    // Physical sampling is separate from cursor planning. UI/utility/door
    // handlers may defer Plan, but may not hide actual motion between ticks.
    AAORIGINAL_API bool ObserveMotion(ANativeWadLevel& Level,const ANativeWadPlayer& Player,FState& State);
}
