#pragma once
#include "CoreMinimal.h"
#include "NativeWadMagicMap.h"
class AActor;
namespace NativeWadMagicMapActors
{
 // Server identity and creature extraData are distinct original predicates.
 AAORIGINAL_API bool MakeMarker(int32 FullType,FVector Position,FVector Origin,bool HasServerId,bool HasCreatureState,FWadMagicMap::FMarker& Out);
}
