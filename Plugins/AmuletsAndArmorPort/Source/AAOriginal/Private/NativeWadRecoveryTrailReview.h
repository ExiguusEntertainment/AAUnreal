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
    AAORIGINAL_API bool ChordFollowsTrail(TConstArrayView<FVector> Trail, int32 Pending,
        int32 TargetIndex, const FVector& Current);
    AAORIGINAL_API bool SupportAllows(double Floor, double Ceiling, double PreviousFloor,
        double CapsuleHalfHeight, double MaxStepHeight);

    struct FState
    {
        TWeakObjectPtr<ANativeWadLevel> BoundLevel;
        FVector PreviousPosition = FVector::ZeroVector;
        int32 NextIndex = 0;
        int32 TrailCount = INDEX_NONE;
        bool bHavePrevious = false;
        NativeWadRecoveryCollapseReview::FState Collapse;
        void Reset() { BoundLevel.Reset(); PreviousPosition = FVector::ZeroVector; NextIndex = 0; TrailCount = INDEX_NONE; bHavePrevious = false; Collapse={}; }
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
}
