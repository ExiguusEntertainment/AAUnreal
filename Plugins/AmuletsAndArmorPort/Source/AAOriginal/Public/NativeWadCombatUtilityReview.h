#pragma once

#include "CoreMinimal.h"

// Review-only ordinary self-utility input. The caller has already applied its
// checked combat movement; this policy never releases or replaces that movement.
namespace NativeWadCombatUtilityReview
{
    enum class EInput : uint8 { None, CloseBag, ClearRunes, Rune, Cast, BudgetExhausted };
    struct FInput { EInput Kind = EInput::None; int32 Rune = 0; };

    struct FWard
    {
        int32 Failures = 0;
        bool Awaiting = false;
        int32 CastsBefore = 0;
        double RetryAt = 0.0;
        bool BudgetReported = false;

        FInput Tick(double Now, bool NeedsWard, bool EffectReady, int32 SuccessfulCasts,
            bool OwnsRunes, bool BagOpen, const FString& Runes, int32 Mana)
        {
            if (Awaiting)
            {
                Awaiting = false;
                if (SuccessfulCasts > CastsBefore && EffectReady) { Failures = 0; }
                else { ++Failures; }
            }
            if (Failures >= 3)
            {
                if (!BudgetReported) { BudgetReported = true; return {EInput::BudgetExhausted}; }
                return {};
            }
            if (!NeedsWard || !OwnsRunes || Now < RetryAt) { return {}; }
            const FString Pattern = TEXT("589");
            const bool Prefix = Runes.IsEmpty() || Pattern.StartsWith(Runes);
            // Every new native rune costs 25; the native cast requires mana
            // strictly greater than its 1000 cost. Retained full runes cost zero.
            const int32 Remaining = 1000 + 25 * (3 - (Prefix ? Runes.Len() : 0));
            if (Mana <= Remaining) { return {}; }
            if (BagOpen) { return {EInput::CloseBag}; }
            if (!Prefix) { return {EInput::ClearRunes}; }
            if (Runes.Len() < Pattern.Len()) { return {EInput::Rune, Pattern[Runes.Len()] - TEXT('0')}; }
            CastsBefore = SuccessfulCasts; Awaiting = true; RetryAt = Now + 0.75;
            return {EInput::Cast};
        }
    };
}
