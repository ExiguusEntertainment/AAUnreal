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

    // Healing may spend mana before its health objective is complete. Count a
    // newly attained health high as progress, then allow honest mana recovery
    // toward the next cast. Recharging an old pool without higher health cannot
    // refresh the watchdog indefinitely.
    struct FHealingWait
    {
        static constexpr double ProgressGrace = 30.0;
        static constexpr double MaximumDuration = 1800.0;

        double Started = 0.0;
        double LastProgress = 0.0;
        double LastObserved = 0.0;
        int32 HighestHealth = 0;
        int32 HighestManaSinceHealthProgress = 0;
        int32 Target = 0;
        bool bStarted = false;

        EResult Begin(double Now, int32 Health, int32 Mana, int32 Desired)
        {
            bStarted = false;
            if (!FMath::IsFinite(Now) || Now < 0.0 || Health < 0 || Mana < 0 || Desired <= 0)
            { return EResult::InvalidTarget; }
            Started = LastProgress = LastObserved = Now;
            HighestHealth = Health;
            HighestManaSinceHealthProgress = Mana;
            Target = Desired;
            bStarted = true;
            return Observe(Now, Health, Mana);
        }

        EResult Observe(double Now, int32 Health, int32 Mana)
        {
            if (!bStarted || !FMath::IsFinite(Now) || Now < LastObserved
                || Health < 0 || Mana < 0 || Target <= 0)
            { return EResult::InvalidTarget; }
            LastObserved = Now;
            if (Health >= Target) { return EResult::Ready; }
            if (Now - Started >= MaximumDuration) { return EResult::BudgetExpired; }
            if (Health > HighestHealth)
            {
                HighestHealth = Health;
                HighestManaSinceHealthProgress = Mana;
                LastProgress = Now;
            }
            else if (Mana > HighestManaSinceHealthProgress)
            {
                HighestManaSinceHealthProgress = Mana;
                LastProgress = Now;
            }
            return Now - LastProgress >= ProgressGrace ? EResult::NoProgress : EResult::Waiting;
        }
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
