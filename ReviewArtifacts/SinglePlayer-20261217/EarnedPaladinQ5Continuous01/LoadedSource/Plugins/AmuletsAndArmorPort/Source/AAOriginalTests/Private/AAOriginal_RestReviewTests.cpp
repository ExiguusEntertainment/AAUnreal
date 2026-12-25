#include "Misc/AutomationTest.h"
#include "../../AAOriginal/Private/NativeWadRestReview.h"
#include <limits>

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalHealingRestProgress,
    "AAOriginal.WAD.Review.HealingRestProgress",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAAOriginalHealingRestProgress::RunTest(const FString& Parameters)
{
    using namespace NativeWadRestReview;
    FHealingWait Wait;
    int32 Health = 522, Mana = 12, Casts = 0;
    TestTrue(TEXT("Earned low Paladin vitals begin an observed healing wait"),
        Wait.Begin(0.0, Health, Mana, 2050) == EResult::Waiting);
    // Six-second needs ticks, modest natural healing and a depleted-water mana
    // rate. Rejuvenate spends 1000 mana for 500 health; no vitals are supplied.
    for (int32 Tick = 1; Tick <= 43; ++Tick)
    {
        Health += 20;
        Mana += 47;
        if (Mana >= 1000 && Health < 2050)
        { Mana -= 1000; Health += 500; ++Casts; }
        const EResult Result = Wait.Observe(Tick * 6.0, Health, Mana);
        TestTrue(FString::Printf(TEXT("Ordinary healing tick %d keeps its correct readiness"), Tick),
            Result == (Tick == 43 ? EResult::Ready : EResult::Waiting));
        if (Tick == 40)
        {
            TestEqual(TEXT("A fixed 240-second cutoff interrupts real unfinished healing"), Health, 1822);
            TestTrue(TEXT("Progress remains valid after 240 seconds"), Result == EResult::Waiting);
        }
    }
    TestEqual(TEXT("The target is reached after two paid Rejuvenate casts"), Casts, 2);
    TestEqual(TEXT("Recovery reaches the health target after 258 seconds"), Health, 2382);
    TestEqual(TEXT("Mana accounting retains only the genuinely regenerated remainder"), Mana, 33);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalHealingRestBounds,
    "AAOriginal.WAD.Review.HealingRestBounds",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAAOriginalHealingRestBounds::RunTest(const FString& Parameters)
{
    using namespace NativeWadRestReview;
    FHealingWait Wait;
    Wait.Begin(0.0, 500, 1000, 2050);
    TestTrue(TEXT("A successful heal resets the mana high to its spent pool"),
        Wait.Observe(6.0, 1000, 0) == EResult::Waiting);
    TestEqual(TEXT("Mana high follows actual post-heal remainder"), Wait.HighestManaSinceHealthProgress, 0);
    for (int32 Tick = 2; Tick <= 7; ++Tick)
    {
        TestTrue(TEXT("New mana toward the next cast counts after a real heal"),
            Wait.Observe(Tick * 6.0, 1000, (Tick - 1) * 50) == EResult::Waiting);
    }
    Wait.Observe(48.0, 900, 0);
    Wait.Observe(54.0, 1000, 100);
    Wait.Observe(60.0, 1000, 200);
    TestTrue(TEXT("Recovering lost health or old mana cannot prolong a stalled objective"),
        Wait.Observe(72.0, 1000, 300) == EResult::NoProgress);
    Wait.Begin(0.0, 1, 0, 10000);
    for (int32 Tick = 1; Tick < 300; ++Tick)
    {
        if (Wait.Observe(Tick * 6.0, Tick + 1, 0) != EResult::Waiting)
        { AddError(TEXT("Genuine health progress stopped before its finite total bound")); return false; }
    }
    TestTrue(TEXT("Even continuous health progress stops at 1800 seconds"),
        Wait.Observe(1800.0, 301, 0) == EResult::BudgetExpired);
    TestTrue(TEXT("An achieved target is ready before timeout checks"),
        Wait.Observe(1800.0, 10000, 0) == EResult::Ready);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalHealingRestValidation,
    "AAOriginal.WAD.Review.HealingRestValidation",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAAOriginalHealingRestValidation::RunTest(const FString& Parameters)
{
    using namespace NativeWadRestReview;
    FHealingWait Wait;
    const double NaN = std::numeric_limits<double>::quiet_NaN();
    const double Infinity = std::numeric_limits<double>::infinity();
    TestTrue(TEXT("Observation requires a valid beginning"), Wait.Observe(0, 100, 0) == EResult::InvalidTarget);
    TestTrue(TEXT("A positive health target is required"), Wait.Begin(0, 100, 0, 0) == EResult::InvalidTarget);
    TestTrue(TEXT("A nonfinite beginning is refused"), Wait.Begin(NaN, 100, 0, 200) == EResult::InvalidTarget);
    TestTrue(TEXT("Negative health is refused"), Wait.Begin(0, -1, 0, 200) == EResult::InvalidTarget);
    TestTrue(TEXT("Negative mana is refused"), Wait.Begin(0, 100, -1, 200) == EResult::InvalidTarget);
    Wait.Begin(10, 100, 0, 200);
    TestTrue(TEXT("A nonfinite observation is refused"), Wait.Observe(Infinity, 100, 0) == EResult::InvalidTarget);
    TestTrue(TEXT("The observation clock cannot run backward"), Wait.Observe(9, 100, 0) == EResult::InvalidTarget);
    TestTrue(TEXT("Invalid observations do not corrupt the clock"), Wait.Observe(10, 100, 0) == EResult::Waiting);
    TestTrue(TEXT("An already achieved valid target passes immediately"), Wait.Begin(0, 200, 0, 200) == EResult::Ready);
    return true;
}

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
