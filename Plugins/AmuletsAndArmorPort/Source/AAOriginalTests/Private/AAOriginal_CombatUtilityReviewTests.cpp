#include "Misc/AutomationTest.h"
#include "NativeWadCombatUtilityReview.h"
#include "NativeWadPlayerEffects.h"
#include "NativeWadRules.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWadMovingOwnedWard,
    "AAOriginal.WAD.Campaign.MovingOwnedWard",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FWadMovingOwnedWard::RunTest(const FString& Parameters)
{
    using namespace NativeWadCombatUtilityReview;
    FWard Ward;
    FString Runes;
    int32 Mana = 1076, Casts = 0;
    bool Bag = true;
    FWadPlayerEffects Effects;
    const NativeWadRules::FWadSpell* Insulate = nullptr;
    for (const auto& Spell : NativeWadRules::SupportedSpells)
    { if (Spell.SourceDefinition == 96) { Insulate = &Spell; break; } }
    TestNotNull(TEXT("Uses the native Insulate definition"), Insulate);
    if (!Insulate) { return false; }
    TestEqual(TEXT("Original Insulate lasts sixty seconds, above ten-second renewal admission"),
        Insulate->DurationTicks / double(NativeWadRules::TicksPerSecond), 60.0);
    int32 RuneInputs = 0, CastInputs = 0;
    for (int32 Frame = 0; Frame < 5; ++Frame)
    {
        const auto Input = Ward.Tick(Frame * 0.1, true, false, Casts, true, Bag, Runes, Mana);
        if (Input.Kind == EInput::CloseBag) { Bag = false; }
        else if (Input.Kind == EInput::Rune) { Runes.AppendChar(TEXT('0') + Input.Rune); Mana -= 25; ++RuneInputs; }
        else if (Input.Kind == EInput::Cast)
        {
            ++CastInputs; Mana -= Insulate->Mana; ++Casts;
            Effects.Apply({TEXT("spell:96"), EWadTimedEffectKind::Status,
                NativeWadRules::ElectricityResistStatus, Insulate->Power,
                Insulate->DurationTicks / double(NativeWadRules::TicksPerSecond)});
        }
        else { AddError(TEXT("Unexpected interruption of admitted ordinary utility input sequence")); }
    }
    TestEqual(TEXT("One ordinary cast follows three paid rune entries and bag closure"), CastInputs, 1);
    TestEqual(TEXT("Each owned rune is entered once"), RuneInputs, 3);
    TestEqual(TEXT("Ordinary successful payment leaves one mana"), Mana, 1);
    Effects.Tick(0.1);
    const auto Ready = Ward.Tick(0.5, false, Effects.Remaining(TEXT("spell:96")) > 10.0,
        Casts, true, false, Runes, Mana);
    TestEqual(TEXT("Actual applied native ward ends utility input and returns control to combat"), int32(Ready.Kind), int32(EInput::None));
    TestEqual(TEXT("Actual cast observation clears failure count"), Ward.Failures, 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWadOwnedWardRefusal,
    "AAOriginal.WAD.Campaign.OwnedWardRefusal",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FWadOwnedWardRefusal::RunTest(const FString& Parameters)
{
    using namespace NativeWadCombatUtilityReview;
    for (const FString Runes : {FString(), FString(TEXT("5")), FString(TEXT("58")), FString(TEXT("589"))})
    {
        FWard Ward;
        const int32 Remaining = 1075 - 25 * Runes.Len();
        TestEqual(TEXT("Exact remaining native cost is refused before paying another rune"),
            int32(Ward.Tick(0, true, false, 0, true, false, Runes, Remaining).Kind), int32(EInput::None));
        const auto Admitted = Ward.Tick(0, true, false, 0, true, false, Runes, Remaining + 1);
        TestEqual(TEXT("One mana above exact remaining native cost admits the next rune or final cast"),
            int32(Admitted.Kind), int32(Runes.Len() < 3 ? EInput::Rune : EInput::Cast));
        if (Runes.IsEmpty())
        { TestEqual(TEXT("An empty rune buffer begins Insulate with owned rune five"), Admitted.Rune, 5); }
    }
    FWard Ward;
    TestEqual(TEXT("Missing owned rune refuses even plentiful mana"),
        int32(Ward.Tick(0, true, false, 0, false, false, TEXT("589"), 9000).Kind), int32(EInput::None));
    TestFalse(TEXT("Refusal cannot claim an attempted cast"), Ward.Awaiting);
    TestEqual(TEXT("An active ward above renewal threshold admits no repeat cast"),
        int32(Ward.Tick(0, false, true, 1, true, false, TEXT("589"), 9000).Kind), int32(EInput::None));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWadOwnedWardFailedCastBound,
    "AAOriginal.WAD.Campaign.OwnedWardFailedCastBound",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FWadOwnedWardFailedCastBound::RunTest(const FString& Parameters)
{
    using namespace NativeWadCombatUtilityReview;
    FWard Ward;
    for (int32 Attempt = 0; Attempt < 3; ++Attempt)
    {
        const double Now = Attempt;
        TestEqual(TEXT("A bounded native cast is requested"),
            int32(Ward.Tick(Now, true, false, 0, true, false, TEXT("589"), 4000).Kind), int32(EInput::Cast));
        const auto Observed = Ward.Tick(Now + 0.1, true, false, 0, true, false, TEXT("589"), 3500);
        TestEqual(TEXT("Failed roll is counted by observation, not mana spent"), Ward.Failures, Attempt + 1);
        TestEqual(TEXT("Pursuit regains control between attempts; third failure reports optional budget once"),
            int32(Observed.Kind), int32(Attempt == 2 ? EInput::BudgetExhausted : EInput::None));
    }
    for (const double Now : {3.0, 4.0, 60.0, 600.0})
    {
        TestEqual(TEXT("Exhausted optional ward never requests a fourth cast or interrupts ordinary combat"),
            int32(Ward.Tick(Now, true, false, 0, true, false, TEXT("589"), 9000).Kind), int32(EInput::None));
        TestFalse(TEXT("Exhaustion never claims a pending or successful cast"), Ward.Awaiting);
    }
    FWard FalseSuccess;
    FalseSuccess.Tick(0, true, false, 0, true, false, TEXT("589"), 4000);
    FalseSuccess.Tick(0.1, true, false, 1, true, false, TEXT("589"), 3000);
    TestEqual(TEXT("Counter increment without actual fresh ward is not successful ward verification"), FalseSuccess.Failures, 1);
    return true;
}
#endif
