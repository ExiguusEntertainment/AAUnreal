#pragma once
#include "CoreMinimal.h"
class ANativeWadLevel;struct FCollisionShape;struct FHitResult;
namespace NativeWadGeometryReview
{
 // Native imported level components include walls and moving surfaces. Object
 // actors remain real obstacles for gameplay, but are not a door-state proof.
 AAORIGINAL_API bool Blocks(const ANativeWadLevel& Level,FVector Start,FVector End,const FCollisionShape& Shape,FHitResult* Out=nullptr);
}
