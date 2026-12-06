#pragma once

#include "CoreMinimal.h"

// Review preparation policy only. This does not buy, grant, price, unlock, or
// replay anything; callers supply the real missing basket and current funds.
namespace NativeWadPreparationPolicy
{
    inline constexpr int32 MaxEarlierQuestReplays = 3;

    enum class EDecision : uint8
    {
        Ready,
        WithdrawBank,
        ReplayEarlierQuest,
        StopStockLocked,
        StopMissingPrerequisite,
        StopNoProgress,
        StopRepeatLimit,
        Invalid
    };

    struct FAssessment
    {
        int64 WalletCopper = 0;
        int64 BankCopper = 0;
        int64 MissingItemCostCopper = 0;
        bool bRequiredStockAvailable = false;
        bool bPrerequisitesReady = false;
        int32 CompletedReplays = 0;
        // Set from the actual Town result, not from an increased cash balance.
        bool bPreviousReplaySucceeded = false;
        // Persist the deficit immediately before the most recent replay.
        // A purchase reduces wallet and missing cost together, so it cannot
        // masquerade as progress or erase genuine earned progress.
        TOptional<int64> PreviousDeficitCopper;
    };

    struct FResult
    {
        EDecision Decision = EDecision::Invalid;
        int64 DeficitCopper = 0;
    };

    inline FResult Evaluate(const FAssessment& Assessment)
    {
        if (Assessment.WalletCopper < 0 || Assessment.BankCopper < 0
            || Assessment.MissingItemCostCopper < 0 || Assessment.CompletedReplays < 0
            || Assessment.CompletedReplays > MaxEarlierQuestReplays
            || Assessment.WalletCopper > MAX_int64 - Assessment.BankCopper
            || (Assessment.PreviousDeficitCopper.IsSet() && Assessment.PreviousDeficitCopper.GetValue() < 0))
        {
            return {};
        }

        const int64 Cash = Assessment.WalletCopper + Assessment.BankCopper;
        const int64 Deficit = Assessment.MissingItemCostCopper > Cash
            ? Assessment.MissingItemCostCopper - Cash : 0;
        if (!Assessment.bPrerequisitesReady)
        {
            return {EDecision::StopMissingPrerequisite, Deficit};
        }
        if (Assessment.MissingItemCostCopper > 0 && !Assessment.bRequiredStockAvailable)
        {
            return {EDecision::StopStockLocked, Deficit};
        }
        // An actually sufficient earned balance wins before the replay cap or
        // progress gate. In particular, the successful third replay can finish.
        if (Assessment.MissingItemCostCopper <= Assessment.WalletCopper)
        {
            return {EDecision::Ready, 0};
        }
        if (Assessment.MissingItemCostCopper <= Cash)
        {
            return {EDecision::WithdrawBank, 0};
        }
        if (Assessment.CompletedReplays > 0)
        {
            if (!Assessment.bPreviousReplaySucceeded)
            {
                return {EDecision::StopNoProgress, Deficit};
            }
            if (!Assessment.PreviousDeficitCopper.IsSet())
            {
                return {};
            }
            if (Deficit >= Assessment.PreviousDeficitCopper.GetValue())
            {
                return {EDecision::StopNoProgress, Deficit};
            }
        }
        if (Assessment.CompletedReplays == MaxEarlierQuestReplays)
        {
            return {EDecision::StopRepeatLimit, Deficit};
        }
        return {EDecision::ReplayEarlierQuest, Deficit};
    }
}
