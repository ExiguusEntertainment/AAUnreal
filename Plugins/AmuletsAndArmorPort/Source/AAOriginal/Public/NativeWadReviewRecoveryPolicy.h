#pragma once

#include "CoreTypes.h"

namespace NativeWadReviewRecoveryPolicy
{
    constexpr int32 FinalConcealmentDoses(bool bPaladin)
    { return bPaladin ? 2 : 1; }

    // Review supply choice only: keep the extra Paladin return dose and do not
    // refresh concealment while an actually covered rest can finish unaided.
    constexpr bool CanSpendConcealmentReserve(int32 Owned, int32 BaseReserve, bool bPaladin, bool bCoveredRest)
    {
        return !bCoveredRest && Owned > 0 && BaseReserve >= 0
            && int64(Owned) > int64(BaseReserve) + FinalConcealmentDoses(bPaladin) - 1;
    }

    // Observe only actual owned supplies. The caller still readies and consumes
    // the chosen object through ordinary input; this policy changes no state.
    template <typename FCountOwned>
    int32 SelectOwnedNourishment(int32 Food, int32 Water, int32 Threshold, const FCountOwned& CountOwned)
    {
        if (Water < Threshold && CountOwned(246) > 0) { return 246; }
        if (Food < Threshold)
        {
            // Preserve the existing recovery order before considering the other
            // source starter foods, whose USE effects only restore food.
            constexpr int32 Foods[] = {249, 247, 251, 244, 19, 243, 245, 248};
            for (const int32 Type : Foods)
            { if (CountOwned(Type) > 0) { return Type; } }
        }
        return 0;
    }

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
