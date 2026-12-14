#pragma once

#include "CoreTypes.h"

namespace NativeWadReviewRecoveryPolicy
{
    // TickNeeds injures before reducing poison on each six-second needs tick.
    // Project that remaining injury without assuming food regeneration or a
    // future ward. This is a review decision only; it changes no player state.
    constexpr int64 ProjectedPoisonInjury(int32 Poison, int32 Constitution)
    {
        if (Poison <= 0) { return 0; }
        const int64 SourceDecay = Constitution >> 2;
        const int64 Decay = SourceDecay > 5 ? SourceDecay : 5;
        const int64 Ticks = (int64(Poison) + Decay - 1) / Decay;
        return Ticks * (int64(Poison) * 2 - (Ticks - 1) * Decay);
    }

    constexpr bool NeedsPoisonRecovery(int32 Health, int32 Poison, int32 Constitution, bool bProtected)
    {
        return Poison > 0 && !bProtected
            && ProjectedPoisonInjury(Poison, Constitution) * 4 >= int64(Health) * 3;
    }

    // Source potion 806 removes floor(poison / 2), leaving the upper half.
    // At one point it cannot help, even if the character has little health.
    constexpr bool CanUseWeakerCure(int32 Poison)
    {
        return Poison > 1;
    }
}
