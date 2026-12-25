#pragma once
#include "CoreMinimal.h"
class ANativeWadPlayer;

namespace NativeWadDamageFeedback
{
    // STATS.C applies each color separately, after health loss (and death's
    // filter). Preserve per-call saturation and signed arithmetic shifts.
    AAORIGINAL_API TArray<FIntVector> TypedFlashes(int32 ResolvedHealthDamage,uint8 DamageMask);
    AAORIGINAL_API void Present(ANativeWadPlayer& Player,int32 ResolvedHealthDamage,uint8 DamageMask);
}
