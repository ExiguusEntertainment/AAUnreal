#pragma once

#include "CoreMinimal.h"

// Review-controller policy only. It observes ordinary regeneration; it never
// changes a player vital, clock, food, water, or gameplay regeneration rate.
namespace NativeWadRestReview
{
    inline int32 ManaTarget(int32 Requested, int32 Maximum)
    {
        return Requested > 0 ? FMath::Min(Requested, Maximum) : Maximum;
    }

    enum class EResult : uint8
    {
        Waiting, Ready, InvalidTarget, NoRegeneration, NoProgress, BudgetExpired
    };

    struct FWait
    {
        static constexpr double NeedsPeriod = 6.0;
        static constexpr double ProgressGrace = 30.0;
        static constexpr double MaximumDuration = 1800.0;

        double Started = 0.0;
        double LastProgress = 0.0;
        double Deadline = 0.0;
        int32 HighestMana = 0;
        int32 Target = 0;

        EResult Begin(double Now, int32 Mana, int32 Desired, int32 MaxMana, int32 RecoveryPerTick)
        {
            Started = LastProgress = Now;
            HighestMana = Mana;
            Target = Desired;
            Deadline = Now;
            if (Target <= 0 || Target > MaxMana) { return EResult::InvalidTarget; }
            return Observe(Now, Mana, MaxMana, RecoveryPerTick);
        }

        EResult Observe(double Now, int32 Mana, int32 MaxMana, int32 RecoveryPerTick)
        {
            if (Target <= 0 || Target > MaxMana) { return EResult::InvalidTarget; }
            if (Mana >= Target) { return EResult::Ready; }
            if (RecoveryPerTick <= 0) { return EResult::NoRegeneration; }
            if (Now - Started >= MaximumDuration) { return EResult::BudgetExpired; }
            const bool bAdvanced = Mana > HighestMana;
            if (bAdvanced)
            {
                HighestMana = Mana;
                LastProgress = Now;
            }
            if (Now - LastProgress >= ProgressGrace) { return EResult::NoProgress; }
            // Re-estimate as water depletes or legitimate effects change. Only
            // new objective progress refreshes the watchdog; spending and then
            // recovering the same mana cannot keep this wait alive indefinitely.
            const double RequiredTicks = FMath::CeilToDouble(
                (double(Target) - Mana) / RecoveryPerTick);
            if (Deadline <= Started || bAdvanced)
            {
                Deadline = FMath::Min(Started + MaximumDuration,
                    FMath::Max(Deadline, Now + RequiredTicks * NeedsPeriod + ProgressGrace));
            }
            return Now >= Deadline ? EResult::BudgetExpired : EResult::Waiting;
        }
    };
}
