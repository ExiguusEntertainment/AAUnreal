#include "Misc/AutomationTest.h"
#include "Algo/Find.h"
#include "../../AAOriginal/Private/NativeWadSpellRetryReview.h"
#include "NativeWadRules.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWadSpellRetrySourceFizzles,
    "AAOriginal.WAD.SpellRetryReview.SixSourceFizzlesRecoverThroughOrdinaryRegeneration",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FWadSpellRetrySourceFizzles::RunTest(const FString& Parameters)
{
    using namespace NativeWadSpellRetryReview;
    const NativeWadRules::FWadSpell* Lava = nullptr;
    for (const auto& Spell : NativeWadRules::SupportedSpells)
    {
        if (Spell.School == NativeWadRules::ESpellSchool::Cleric && Spell.Status == NativeWadRules::LavaWalkStatus)
        { Lava = &Spell; break; }
    }
    if (!TestNotNull(TEXT("Use the actual supported source Cleric Lavawalk definition"), Lava)) { return false; }
    TestEqual(TEXT("The ordinary spell costs 1500 mana"), Lava->Mana, 1500);
    TestEqual(TEXT("Its native half-cost fizzle loses 750 mana"), Lava->Mana / 2, 750);
    FRetry Retry;
    double Now = 10.0;
    Retry.Begin(Now);
    constexpr int32 MaximumMana = 5490, Regeneration = 45;
    int32 Mana = MaximumMana;
    for (int32 Index = 0; Index < 6; ++Index)
    {
        TestTrue(TEXT("An ordinary attempt is admitted before each observed fizzle"),
            Retry.Observe(Now, Mana, MaximumMana, Regeneration, false) == EDecision::Prepare);
        Retry.RecordCast();
        Mana -= Lava->Mana / 2;
        Now += 1.0;
    }
    TestEqual(TEXT("Six source fizzle costs leave the observed 990 mana"), Mana, 990);
    TestEqual(TEXT("All six attempts are counted"), Retry.Attempts, 6);
    TestTrue(TEXT("Insufficient mana starts actual recovery instead of another cast"),
        Retry.Observe(Now, Mana, MaximumMana, Regeneration, false) == EDecision::Rest);
    const double RestStarted = Now;
    TestEqual(TEXT("Rest targets maximum mana, not just the next spell cost"), Retry.ManaWait.Target, MaximumMana);
    while (Mana < MaximumMana)
    {
        Now += NativeWadRestReview::FWait::NeedsPeriod;
        Mana = FMath::Min(MaximumMana, Mana + Regeneration);
        const EDecision Decision = Retry.Observe(Now, Mana, MaximumMana, Regeneration, false);
        TestTrue(TEXT("Real six-second regeneration keeps the rest alive until full"),
            Decision == (Mana == MaximumMana ? EDecision::Prepare : EDecision::Rest));
    }
    TestTrue(TEXT("Legitimate recovery can take much longer than the old thirty-second action timeout"), Now - RestStarted > 30.0);
    TestFalse(TEXT("Reaching maximum mana leaves the resting phase"), Retry.bResting);
    TestEqual(TEXT("Regeneration never invents extra cast attempts"), Retry.Attempts, 6);
    TestTrue(TEXT("The observer receives the full recovered amount without writing a player resource"),
        Retry.Observe(Now, Mana, MaximumMana, Regeneration, false) == EDecision::Prepare);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWadSpellRetryLimits,
    "AAOriginal.WAD.SpellRetryReview.AttemptAndWholeActionLimitsWithReadyPrecedence",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FWadSpellRetryLimits::RunTest(const FString& Parameters)
{
    using namespace NativeWadSpellRetryReview;
    FRetry Retry;
    Retry.Begin(0.0);
    for (int32 Index = 0; Index < FRetry::MaximumAttempts; ++Index)
    {
        TestTrue(TEXT("Each of the sixteen ordinary attempts is available within the budget"),
            Retry.Observe(Index, 6000, 6000, 50, false) == EDecision::Prepare);
        Retry.RecordCast();
    }
    TestTrue(TEXT("There is no seventeenth ordinary cast admission"),
        Retry.Observe(16.0, 6000, 6000, 50, false) == EDecision::Stop);
    TestTrue(TEXT("Exhaustion has a readable diagnostic"), Retry.StopReason.Contains(TEXT("sixteen")));
    TestTrue(TEXT("An actual effect from the final cast wins over both exhausted budgets"),
        Retry.Observe(FRetry::MaximumDuration, 0, 6000, 0, true) == EDecision::Ready);

    FRetry HardBudget;
    HardBudget.Begin(0.0);
    TestTrue(TEXT("High mana alone does not require resting"), HardBudget.Observe(0.0, 6000, 6000, 0, false) == EDecision::Prepare);
    TestTrue(TEXT("A later low-mana fizzle can begin a fresh bounded rest"),
        HardBudget.Observe(1790.0, 1000, 6000, 50, false) == EDecision::Rest);
    TestTrue(TEXT("Real progress during that rest cannot reset the whole-action deadline"),
        HardBudget.Observe(1800.0, 1050, 6000, 50, false) == EDecision::Stop);
    TestTrue(TEXT("Hard timeout is reported independently of the rest watchdog"), HardBudget.StopReason.Contains(TEXT("whole-action")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWadSpellRetryRestProgress,
    "AAOriginal.WAD.SpellRetryReview.NoRegenerationAndNoProgressStopWithoutBudgetRefresh",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FWadSpellRetryRestProgress::RunTest(const FString& Parameters)
{
    using namespace NativeWadSpellRetryReview;
    FRetry NoRegeneration;
    NoRegeneration.Begin(0.0);
    TestTrue(TEXT("Low mana with no native recovery stops immediately"),
        NoRegeneration.Observe(0.0, 1000, 6000, 0, false) == EDecision::Stop);
    TestTrue(TEXT("No-regeneration refusal is readable"), NoRegeneration.StopReason.Contains(TEXT("regeneration")));

    FRetry NoProgress;
    NoProgress.Begin(0.0);
    TestTrue(TEXT("A rest with genuine potential recovery starts"), NoProgress.Observe(0.0, 1000, 6000, 50, false) == EDecision::Rest);
    TestTrue(TEXT("No progress remains bounded to thirty seconds"), NoProgress.Observe(30.0, 1000, 6000, 50, false) == EDecision::Stop);
    TestTrue(TEXT("No-progress refusal is readable"), NoProgress.StopReason.Contains(TEXT("thirty")));

    FRetry SpentAndRegained;
    SpentAndRegained.Begin(0.0);
    TestTrue(TEXT("Begin the separate bounded rest"), SpentAndRegained.Observe(0.0, 1000, 6000, 50, false) == EDecision::Rest);
    TestTrue(TEXT("A higher observed mana value is real progress"), SpentAndRegained.Observe(18.0, 1100, 6000, 50, false) == EDecision::Rest);
    TestTrue(TEXT("A later loss does not lower the progress witness"), SpentAndRegained.Observe(30.0, 1000, 6000, 50, false) == EDecision::Rest);
    TestTrue(TEXT("Regaining the same mana cannot keep rest alive indefinitely"),
        SpentAndRegained.Observe(48.0, 1100, 6000, 50, false) == EDecision::Stop);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWadSpellRetryInvalidInputs,
    "AAOriginal.WAD.SpellRetryReview.ClockCapacityAndCastPhaseGuards",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FWadSpellRetryInvalidInputs::RunTest(const FString& Parameters)
{
    using namespace NativeWadSpellRetryReview;
    FRetry Capacity;
    Capacity.Begin(0.0);
    TestTrue(TEXT("A full maximum that cannot exceed the input reserve is not an endless rest"),
        Capacity.Observe(0.0, FRetry::ManaThreshold, FRetry::ManaThreshold, 50, false) == EDecision::Stop);
    FRetry Frost;
    Frost.Begin(0.0, 1050);
    TestTrue(TEXT("An owned 1000-mana ward can be attempted without waiting for Lavawalk's larger reserve"),
        Frost.Observe(0.0, 1377, 4660, 24, false) == EDecision::Prepare);
    Frost.RecordCast();
    TestTrue(TEXT("A failed ward with insufficient actual remaining mana still enters bounded recovery"),
        Frost.Observe(1.0, 377, 4660, 24, false) == EDecision::Rest);
    TestTrue(TEXT("A caller-specific mana reserve cannot bypass the progress watchdog"),
        Frost.Observe(31.0, 377, 4660, 24, false) == EDecision::Stop);
    Frost.Begin(40.0);
    TestTrue(TEXT("Beginning again without an override restores the original Lavawalk reserve"),
        Frost.Observe(40.0, 1377, 4660, 24, false) == EDecision::Rest);
    FRetry InvalidReserve;
    InvalidReserve.Begin(0.0, 0);
    TestTrue(TEXT("A nonpositive spell reserve is rejected"),
        InvalidReserve.Observe(0.0, 6000, 6000, 24, false) == EDecision::Stop);
    FRetry Clock;
    Clock.Begin(10.0);
    TestTrue(TEXT("Backwards clock samples are rejected"), Clock.Observe(9.0, 6000, 6000, 50, false) == EDecision::Stop);
    FRetry Phase;
    Phase.Begin(0.0);
    TestTrue(TEXT("A low-mana observation enters rest"), Phase.Observe(0.0, 1000, 6000, 50, false) == EDecision::Rest);
    Phase.RecordCast();
    TestEqual(TEXT("A cast cannot be counted while waiting for real recovery"), Phase.Attempts, 0);
    TestTrue(TEXT("Out-of-phase casting is a refusal, not a rest reset"), Phase.Observe(1.0, 1000, 6000, 50, false) == EDecision::Stop);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWadSpellRetryPaidWolfRunes,
    "AAOriginal.WAD.SpellRetryReview.WolfSpeedPaidRunesKeepOneRetryBudget",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FWadSpellRetryPaidWolfRunes::RunTest(const FString& Parameters)
{
    using namespace NativeWadSpellRetryReview;
    const auto* Wolf=Algo::FindByPredicate(NativeWadRules::SupportedSpells,[](const NativeWadRules::FWadSpell& Spell)
        {return Spell.School==NativeWadRules::ESpellSchool::Cleric&&FCString::Strcmp(Spell.Runes,TEXT("432"))==0;});
    if(!TestNotNull(TEXT("Use the original Cleric Wolf Speed cost"),Wolf)){return false;}
    FRetry Retry;Retry.Begin(0.0,Wolf->Mana+75);
    // The real rune input handler debits 25 per cell. This boundary previously
    // admitted the first key, then discarded it without a refund on the next tick.
    for(int32 PaidCells=0;PaidCells<=3;++PaidCells)
    {
        TestTrue(TEXT("Each already-paid rune leaves the remaining entry and cast affordable"),
            Retry.Observe(PaidCells, Wolf->Mana+76-25*PaidCells,2870,20,false,
                Wolf->Mana+75-25*PaidCells)==EDecision::Prepare);
    }
    Retry.RecordCast();TestEqual(TEXT("Rune entry counts as one cast, not four retries"),Retry.Attempts,1);
    TestTrue(TEXT("Partial entry cannot reset the whole-action deadline"),
        Retry.Observe(FRetry::MaximumDuration,2800,2870,20,false,Wolf->Mana)==EDecision::Stop);
    FRetry Invalid;Invalid.Begin(0.0);
    TestTrue(TEXT("A remaining reserve cannot exceed the original full preparation reserve"),
        Invalid.Observe(0.0,2800,2870,20,false,1576)==EDecision::Stop);
    return true;
}
#endif
