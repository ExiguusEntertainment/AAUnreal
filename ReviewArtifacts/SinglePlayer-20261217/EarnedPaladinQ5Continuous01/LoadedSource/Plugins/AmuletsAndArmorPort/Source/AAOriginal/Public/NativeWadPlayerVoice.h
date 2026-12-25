#pragma once
#include "CoreMinimal.h"

namespace NativeWadPlayerVoice
{
    // PLAYER.C/STATS.C: shared voicing channel, independent of ordinary effects.
    inline int32 Jump(int32 Chance, int32 Variant) { return Chance == 0 ? 9020 + FMath::Clamp(Variant,0,2) : 0; }
    inline int32 Hurt(int32 Damage,int32 Health,int32 Variant)
    { return (Damage < (Health >> 2) ? 9010 : 9014) + FMath::Clamp(Variant,0,3); }
}
