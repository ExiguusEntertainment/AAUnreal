#pragma once
#include "CoreMinimal.h"
class ANativeWadLevel;
class ANativeWadPlayer;
class ANativeWadGuardian;
// Review-controller navigation only. Returns ordinary walking waypoints,
// never changes actors, geometry, collision, resources or movement permissions.
AAORIGINAL_API bool BuildWadCombatPursuitPath(const ANativeWadLevel& Level,const ANativeWadPlayer& Player,
    const ANativeWadGuardian& Enemy,TArray<FVector2D>& Out);

class ANativeWadPickup;
AAORIGINAL_API bool BuildWadPickupApproachPath(const ANativeWadLevel& Level,const ANativeWadPlayer& Player,
    const ANativeWadPickup& Pickup,TArray<FVector2D>& Out);
