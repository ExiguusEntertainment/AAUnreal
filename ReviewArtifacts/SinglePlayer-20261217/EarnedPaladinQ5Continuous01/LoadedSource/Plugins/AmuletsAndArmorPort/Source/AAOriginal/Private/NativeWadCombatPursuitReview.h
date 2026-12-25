#pragma once
#include "CoreMinimal.h"
class ANativeWadLevel;
class ANativeWadPlayer;
class ANativeWadGuardian;
// Review-controller navigation only. Returns ordinary walking waypoints,
// never changes actors, geometry, collision, resources or movement permissions.
AAORIGINAL_API bool BuildWadCombatPursuitPath(const ANativeWadLevel& Level,const ANativeWadPlayer& Player,
    const ANativeWadGuardian& Enemy,TArray<FVector2D>& Out,TConstArrayView<int32> AvoidSectors={},double MinimumSourceFloor=-DBL_MAX);

class ANativeWadPickup;
AAORIGINAL_API bool BuildWadPickupApproachPath(const ANativeWadLevel& Level,const ANativeWadPlayer& Player,
    const ANativeWadPickup& Pickup,TArray<FVector2D>& Out);

class AActor;
AAORIGINAL_API bool WadReviewGroundSegmentSafe(const ANativeWadLevel& Level,const ANativeWadPlayer& Player,
    const AActor& IgnoredTarget,FVector2D To,TConstArrayView<int32> AvoidSectors={},double MinimumSourceFloor=-DBL_MAX);
// Review-only source activity footprint policy; does not change collision or scripts.
AAORIGINAL_API bool WadReviewSegmentAvoidsSectors(const ANativeWadLevel& Level,FVector2D From,FVector2D To,
    double Radius,TConstArrayView<int32> AvoidSectors);
