#include "Misc/AutomationTest.h"
#include "../../AAOriginal/Private/NativeWadRestReview.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalRestIntegerRecovery,
    "AAOriginal.WAD.Review.RestIntegerRecovery",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAAOriginalRestIntegerRecovery::RunTest(const FString& Parameters)
{
    using namespace NativeWadRestReview;
    FWait Wait;
    TestEqual(TEXT("L20 requests the Paladin's full pool rather than an impossible Priest target"),
        ManaTarget(3450,3300),3300);
    TestTrue(TEXT("A full Paladin pool passes the same wait monitor used by the route action"),
        Wait.Begin(0.0,3300,ManaTarget(3450,3300),3300,10)==EResult::Ready);
    TestEqual(TEXT("Priest retains the authored target when its pool supports it"),ManaTarget(3450,4470),3450);
    TestEqual(TEXT("A zero request means a full pool"),ManaTarget(0,3300),3300);
    int32 Mana = 11, Water = 610;
    const auto Recovery = [&]() { return 240 * Water / 2000; };
    TestTrue(TEXT("Earned Priest begins an ordinary rest"),
        Wait.Begin(0.0, Mana, 3300, 4470, Recovery()) == EResult::Waiting);
    for (int32 Tick = 1; Tick <= 48; ++Tick)
    {
        Mana += Recovery();
        --Water;
        const EResult Result = Wait.Observe(Tick * 6.0, Mana, 4470, Recovery());
        if (Tick == 40)
        {
            TestEqual(TEXT("Original 240-second timeout reproduces saved mana"), Mana, 2826);
            TestEqual(TEXT("Source depletion reproduces saved water"), Water, 570);
        }
        if (Tick == 47)
        {
            TestEqual(TEXT("Integer truncation leaves one mana below the target"), Mana, 3299);
        }
        TestTrue(FString::Printf(TEXT("Tick %d has the correct readiness"), Tick),
            Result == (Tick == 48 ? EResult::Ready : EResult::Waiting));
    }
    TestEqual(TEXT("Ordinary recovery reaches the target after 288 seconds"), Mana, 3366);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalRestProgressBounds,
    "AAOriginal.WAD.Review.RestProgressBounds",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAAOriginalRestProgressBounds::RunTest(const FString& Parameters)
{
    using namespace NativeWadRestReview;
    FWait Wait;
    Wait.Begin(10.0, 100, 500, 1000, 10);
    TestTrue(TEXT("Pending needs phase receives a grace period"),
        Wait.Observe(39.9, 100, 1000, 10) == EResult::Waiting);
    TestTrue(TEXT("No real progress stops at 30 seconds"),
        Wait.Observe(40.0, 100, 1000, 10) == EResult::NoProgress);
    Wait.Begin(0.0, 100, 500, 1000, 10);
    Wait.Observe(6.0, 110, 1000, 10);
    Wait.Observe(12.0, 90, 1000, 10);
    Wait.Observe(18.0, 100, 1000, 10);
    TestTrue(TEXT("Spending and recovering old mana does not count as objective progress"),
        Wait.Observe(36.0, 110, 1000, 10) == EResult::NoProgress);
    Wait.Begin(0.0, 0, 10000, 10000, 1);
    for (int32 Tick = 1; Tick < 300; ++Tick)
    {
        if (Wait.Observe(Tick * 6.0, Tick, 10000, 1) != EResult::Waiting)
        {
            AddError(TEXT("Slow genuine progress stopped before the total bound"));
            return false;
        }
    }
    TestTrue(TEXT("Even genuine progress has a finite 1800-second bound"),
        Wait.Observe(1800.0, 300, 10000, 1) == EResult::BudgetExpired);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalRestUnattainable,
    "AAOriginal.WAD.Review.RestUnattainable",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAAOriginalRestUnattainable::RunTest(const FString& Parameters)
{
    using namespace NativeWadRestReview;
    FWait Wait;
    TestTrue(TEXT("An authored target above this character maximum refuses explicitly"),
        Wait.Begin(0.0, 100, 3300, 3000, 50) == EResult::InvalidTarget);
    TestTrue(TEXT("Callers resolve a full-rest zero target before beginning"),
        Wait.Begin(0.0, 100, 0, 3000, 50) == EResult::InvalidTarget);
    TestTrue(TEXT("Zero effective recovery needs supplies rather than waiting"),
        Wait.Begin(0.0, 100, 3000, 3000, 0) == EResult::NoRegeneration);
    TestTrue(TEXT("A completed target needs no recovery"),
        Wait.Begin(0.0, 3000, 3000, 3000, 0) == EResult::Ready);
    Wait.Begin(0.0, 100, 3000, 3000, 50);
    TestTrue(TEXT("Exhausting water stops an already active wait"),
        Wait.Observe(6.0, 150, 3000, 0) == EResult::NoRegeneration);
    return true;
}
