#pragma once
#include "CoreMinimal.h"
class ANativeWadLevel;
class ANativeWadPlayer;
class ANativeWadGuardian;
namespace NativeWadCombatPursuitReview
{
    inline void InvalidateRejectedRoute(TArray<FVector2D>& Path,double& RetryAt,double Now)
    {
        // Arm recovery once for the rejected route. Continuing to reject a
        // direct fallback must not push its retry deadline forward each frame.
        if(!Path.IsEmpty()) { Path.Reset();RetryAt=Now+0.2; }
    }
}
// Review-controller navigation only. Returns ordinary walking waypoints,
// never changes actors, geometry, collision, resources or movement permissions.
AAORIGINAL_API bool BuildWadCombatPursuitPath(const ANativeWadLevel& Level,const ANativeWadPlayer& Player,
    const ANativeWadGuardian& Enemy,TArray<FVector2D>& Out,TConstArrayView<int32> AvoidSectors={},double MinimumSourceFloor=-DBL_MAX);
// Same bounded source/physical search, requiring the exact pending Walk endpoint.
AAORIGINAL_API bool BuildWadGroundedWalkPath(const ANativeWadLevel& Level,const ANativeWadPlayer& Player,
    FVector2D Goal,TArray<FVector2D>& Out,TConstArrayView<int32> AvoidSectors={});
struct FHitResult;
// A real low native riser belongs to ordinary CharacterMovement step-up,
// provided the source and full capsule corridor across it are also valid.
AAORIGINAL_API bool WadReviewCanWalkOverNativeStep(const ANativeWadLevel& Level,const ANativeWadPlayer& Player,
    const FHitResult& Obstacle,FVector2D Goal);

class ANativeWadPickup;
AAORIGINAL_API bool BuildWadPickupApproachPath(const ANativeWadLevel& Level,const ANativeWadPlayer& Player,
    const ANativeWadPickup& Pickup,TArray<FVector2D>& Out);

class AActor;
AAORIGINAL_API bool WadReviewGroundSegmentSafe(const ANativeWadLevel& Level,const ANativeWadPlayer& Player,
    const AActor& IgnoredTarget,FVector2D To,TConstArrayView<int32> AvoidSectors={},double MinimumSourceFloor=-DBL_MAX);
// Review-only source activity footprint policy; does not change collision or scripts.
AAORIGINAL_API bool WadReviewSegmentAvoidsSectors(const ANativeWadLevel& Level,FVector2D From,FVector2D To,
    double Radius,TConstArrayView<int32> AvoidSectors);
