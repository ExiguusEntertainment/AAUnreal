#include "Misc/AutomationTest.h"
#include "../../AAOriginal/Private/NativeWadPreparationPolicy.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWadBoundedPreparationPolicy,
    "AAOriginal.WAD.Campaign.BoundedPreparationPolicy",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FWadBoundedPreparationPolicy::RunTest(const FString& Parameters)
{
    using namespace NativeWadPreparationPolicy;
    FAssessment Assessment;
    Assessment.bPrerequisitesReady = true;
    Assessment.bRequiredStockAvailable = true;
    // Actual Lost City basket: nine 800-copper invisibility scrolls and two
    // 450-copper electric supplies, with existing equipment/healing retained.
    Assessment.WalletCopper = 7716;
    Assessment.MissingItemCostCopper = 9 * 800 + 2 * 450;
    auto Result = Evaluate(Assessment);
    TestTrue(TEXT("actual 384-copper shortage permits one earlier earned quest"), Result.Decision == EDecision::ReplayEarlierQuest);
    TestEqual(TEXT("actual basket deficit"), Result.DeficitCopper, int64(384));
    Assessment.PreviousDeficitCopper = Result.DeficitCopper;
    Assessment.CompletedReplays = 1;
    Assessment.bPreviousReplaySucceeded = true;
    Assessment.WalletCopper += 2000;
    TestTrue(TEXT("one actual 2000-copper return completes the basket"), Evaluate(Assessment).Decision == EDecision::Ready);

    Assessment.WalletCopper = 66;
    Assessment.MissingItemCostCopper = 450;
    Assessment.CompletedReplays = 0;
    Assessment.PreviousDeficitCopper.Reset();
    Result = Evaluate(Assessment);
    TestEqual(TEXT("partial legitimate purchases preserve the same shortage"), Result.DeficitCopper, int64(384));
    TestTrue(TEXT("partial basket still permits the needed earned return"), Result.Decision == EDecision::ReplayEarlierQuest);
    Assessment.CompletedReplays = 1;
    Assessment.PreviousDeficitCopper = 384;
    TestTrue(TEXT("a return without an earned deficit reduction stops"), Evaluate(Assessment).Decision == EDecision::StopNoProgress);
    Assessment.WalletCopper = 100;
    Assessment.bPreviousReplaySucceeded = false;
    TestTrue(TEXT("incidental cash cannot justify replaying a failed quest again"), Evaluate(Assessment).Decision == EDecision::StopNoProgress);
    Assessment.bPreviousReplaySucceeded = true;
    Assessment.WalletCopper = 2066;
    TestTrue(TEXT("partial basket plus actual reward is ready"), Evaluate(Assessment).Decision == EDecision::Ready);

    Assessment.WalletCopper = 100;
    Assessment.BankCopper = 350;
    Assessment.CompletedReplays = 0;
    TestTrue(TEXT("sufficient real bank funds require withdrawal, not replay"), Evaluate(Assessment).Decision == EDecision::WithdrawBank);
    Assessment.BankCopper = 349;
    TestEqual(TEXT("bank is included in exact shortage"), Evaluate(Assessment).DeficitCopper, int64(1));
    Assessment.bRequiredStockAvailable = false;
    TestTrue(TEXT("stock cannot be unlocked by grinding cash"), Evaluate(Assessment).Decision == EDecision::StopStockLocked);
    Assessment.WalletCopper = 10000;
    TestTrue(TEXT("cash cannot buy missing source stock"), Evaluate(Assessment).Decision == EDecision::StopStockLocked);
    Assessment.bRequiredStockAvailable = true;
    Assessment.bPrerequisitesReady = false;
    TestTrue(TEXT("money cannot substitute for required class/runes"), Evaluate(Assessment).Decision == EDecision::StopMissingPrerequisite);

    Assessment.bPrerequisitesReady = true;
    Assessment.BankCopper = 0;
    Assessment.WalletCopper = 100;
    Assessment.MissingItemCostCopper = 1000;
    Assessment.CompletedReplays = MaxEarlierQuestReplays;
    Assessment.PreviousDeficitCopper = 1000;
    TestTrue(TEXT("a positive but insufficient third replay cannot start a fourth"), Evaluate(Assessment).Decision == EDecision::StopRepeatLimit);
    Assessment.WalletCopper = 1000;
    TestTrue(TEXT("third replay reaching exact basket cost is ready before cap"), Evaluate(Assessment).Decision == EDecision::Ready);
    Assessment.WalletCopper = 0;
    Assessment.BankCopper = 1000;
    TestTrue(TEXT("third replay banked earnings are usable before cap"), Evaluate(Assessment).Decision == EDecision::WithdrawBank);
    Assessment.BankCopper = 0;
    Assessment.CompletedReplays = 1;
    Assessment.WalletCopper = 100;
    Assessment.PreviousDeficitCopper = 1000;
    TestTrue(TEXT("successful positive progress may permit a second bounded replay"), Evaluate(Assessment).Decision == EDecision::ReplayEarlierQuest);
    Assessment.WalletCopper = 0;
    Assessment.PreviousDeficitCopper = 999;
    TestTrue(TEXT("a worsening shortfall stops immediately"), Evaluate(Assessment).Decision == EDecision::StopNoProgress);
    Assessment.PreviousDeficitCopper.Reset();
    TestTrue(TEXT("a repeat cannot continue without prior progress evidence"), Evaluate(Assessment).Decision == EDecision::Invalid);

    Assessment.CompletedReplays = 0;
    Assessment.MissingItemCostCopper = 0;
    Assessment.bRequiredStockAvailable = false;
    TestTrue(TEXT("already-owned preparation needs no stock or replay"), Evaluate(Assessment).Decision == EDecision::Ready);
    Assessment.WalletCopper = -1;
    TestTrue(TEXT("negative wallet rejected"), Evaluate(Assessment).Decision == EDecision::Invalid);
    Assessment.WalletCopper = 0;
    Assessment.BankCopper = -1;
    TestTrue(TEXT("negative bank rejected"), Evaluate(Assessment).Decision == EDecision::Invalid);
    Assessment.BankCopper = 0;
    Assessment.MissingItemCostCopper = -1;
    TestTrue(TEXT("negative missing cost rejected"), Evaluate(Assessment).Decision == EDecision::Invalid);
    Assessment.MissingItemCostCopper = 0;
    Assessment.CompletedReplays = -1;
    TestTrue(TEXT("negative repeat count rejected"), Evaluate(Assessment).Decision == EDecision::Invalid);
    Assessment.CompletedReplays = MaxEarlierQuestReplays + 1;
    TestTrue(TEXT("count beyond authorized bound rejected even if basket is owned"), Evaluate(Assessment).Decision == EDecision::Invalid);
    Assessment.CompletedReplays = 0;
    Assessment.WalletCopper = MAX_int64;
    Assessment.BankCopper = 1;
    TestTrue(TEXT("combined cash overflow rejected"), Evaluate(Assessment).Decision == EDecision::Invalid);
    Assessment.BankCopper = 0;
    Assessment.MissingItemCostCopper = MAX_int64;
    Assessment.bRequiredStockAvailable = true;
    TestTrue(TEXT("largest exact affordable cost does not overflow"), Evaluate(Assessment).Decision == EDecision::Ready);
    Assessment.WalletCopper = 0;
    TestEqual(TEXT("largest actual shortage is representable"), Evaluate(Assessment).DeficitCopper, int64(MAX_int64));
    Assessment.PreviousDeficitCopper = -1;
    TestTrue(TEXT("negative historical deficit rejected"), Evaluate(Assessment).Decision == EDecision::Invalid);
    return true;
}
#endif
