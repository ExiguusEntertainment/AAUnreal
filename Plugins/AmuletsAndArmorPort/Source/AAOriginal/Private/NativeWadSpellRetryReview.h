#pragma once

#include "CoreMinimal.h"
#include "NativeWadRestReview.h"

// Review input policy for owned rune spells (1500-mana Lavawalk by default). Observes only;
// callers perform ordinary rune inputs, casts and gameplay regeneration.
namespace NativeWadSpellRetryReview
{
    enum class EDecision : uint8 { Prepare, Rest, Ready, Stop };

    struct FRetry
    {
        static constexpr double MaximumDuration = 1800.0;
        static constexpr int32 MaximumAttempts = 16;
        static constexpr int32 ManaThreshold = 1575;

        int32 Attempts = 0;
        bool bResting = false;
        FString StopReason;
        NativeWadRestReview::FWait ManaWait;

        void Begin(double Now, int32 RequiredMana = ManaThreshold)
        {
            Attempts = 0; bResting = false; StopReason.Reset();
            ManaWait = {}; Started = LastObserved = Now;
            RequiredManaThreshold = RequiredMana;
            bBegun = FMath::IsFinite(Now) && Now >= 0.0 && RequiredMana > 0;
            if (!bBegun) { StopReason = TEXT("Spell preparation began with an invalid clock or mana reserve."); }
        }

        EDecision Observe(double Now, int32 Mana, int32 MaxMana, int32 Regeneration, bool bEffectReady,
            int32 RemainingReserve = INDEX_NONE)
        {
            if (!bBegun || !FMath::IsFinite(Now) || Now < LastObserved)
            { return Stop(TEXT("Spell preparation clock is invalid or moved backwards.")); }
            LastObserved = Now;
            // A successful final ordinary cast completes the objective even
            // when that cast reaches the attempt or time budget.
            if (bEffectReady) { bResting = false; StopReason.Reset(); return EDecision::Ready; }
            if (!StopReason.IsEmpty()) { return EDecision::Stop; }
            if (Now - Started >= MaximumDuration)
            { return Stop(TEXT("Spell preparation exceeded its whole-action 1800-second budget.")); }
            if (Attempts >= MaximumAttempts)
            { return Stop(TEXT("Spell preparation exhausted sixteen ordinary cast attempts.")); }
            const int32 Reserve = RemainingReserve == INDEX_NONE ? RequiredManaThreshold : RemainingReserve;
            if (Reserve <= 0 || Reserve > RequiredManaThreshold)
            { return Stop(TEXT("Spell preparation has an invalid remaining rune-entry reserve.")); }
            if (MaxMana <= RequiredManaThreshold || Mana < 0 || Mana > MaxMana)
            { return Stop(TEXT("Spell preparation has invalid mana or insufficient maximum capacity.")); }
            if (!bResting && Mana > Reserve) { return EDecision::Prepare; }

            const auto Result = bResting ? ManaWait.Observe(Now, Mana, MaxMana, Regeneration)
                : ManaWait.Begin(Now, Mana, MaxMana, MaxMana, Regeneration);
            bResting = true;
            using NativeWadRestReview::EResult;
            switch (Result)
            {
            case EResult::Waiting: return EDecision::Rest;
            case EResult::Ready: bResting = false; return EDecision::Prepare;
            case EResult::NoRegeneration: return Stop(TEXT("Spell preparation cannot rest without actual mana regeneration."));
            case EResult::NoProgress: return Stop(TEXT("Spell preparation rest made no new mana progress for thirty seconds."));
            case EResult::BudgetExpired: return Stop(TEXT("Spell preparation mana rest exceeded its bounded recovery budget."));
            default: return Stop(TEXT("Spell preparation mana rest has an invalid target."));
            }
        }

        void RecordCast()
        {
            if (!bBegun || bResting)
            { StopReason = TEXT("Spell cast was recorded outside an admitted preparation phase."); return; }
            if (Attempts < MaximumAttempts) { ++Attempts; }
        }

    private:
        int32 RequiredManaThreshold = ManaThreshold;
        double Started = 0.0, LastObserved = 0.0;
        bool bBegun = false;
        EDecision Stop(const TCHAR* Reason)
        { StopReason = Reason; return EDecision::Stop; }
    };
}
