#include "Misc/AutomationTest.h"
#include "NativeWadReviewRecoveryPolicy.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWadPoisonRecoveryConservation,
    "AAOriginal.WAD.Campaign.PoisonRecoveryConservation",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FWadPoisonRecoveryConservation::RunTest(const FString& Parameters)
{
    using namespace NativeWadReviewRecoveryPolicy;

    TestEqual(TEXT("Mild poison projects three source injuries of 44, 28 and 12"),
        ProjectedPoisonInjury(22, 33), int64(84));
    TestFalse(TEXT("The observed mild L31 poison does not spend scarce cures"),
        NeedsPoisonRecovery(2300, 22, 33, false));
    TestTrue(TEXT("The observed L22 poison requires recovery before continuing"),
        NeedsPoisonRecovery(1558, 251, 34, false));
    TestFalse(TEXT("An active poison protection effect suppresses periodic injury"),
        NeedsPoisonRecovery(1558, 251, 34, true));
    TestTrue(TEXT("Low health with substantial poison needs urgent recovery"),
        NeedsPoisonRecovery(100, 50, 33, false));
    TestFalse(TEXT("No poison requires no poison recovery"),
        NeedsPoisonRecovery(100, 0, 33, false));

    TestEqual(TEXT("Constitution below twenty still uses source minimum decay five"),
        ProjectedPoisonInjury(15, 0), int64(60));
    TestTrue(TEXT("Projected injury at exactly three quarters of health is dangerous"),
        NeedsPoisonRecovery(80, 15, 0, false));
    TestFalse(TEXT("Projected injury below three quarters preserves the cure"),
        NeedsPoisonRecovery(81, 15, 0, false));
    TestTrue(TEXT("Large input values retain the danger comparison without integer overflow"),
        NeedsPoisonRecovery(MAX_int32, MAX_int32, 0, false));

    TestTrue(TEXT("The final poison point can still threaten a character with one health"),
        NeedsPoisonRecovery(1, 1, 33, false));
    TestFalse(TEXT("A weaker cure cannot remove the final poison point, even during urgent recovery"),
        CanUseWeakerCure(1));
    TestFalse(TEXT("A weaker cure has no effect without poison"), CanUseWeakerCure(0));
    TestTrue(TEXT("A weaker cure can remove one of two poison points"), CanUseWeakerCure(2));
    TestTrue(TEXT("A weaker cure can reduce a dangerous poison dose"), CanUseWeakerCure(251));
    return true;
}
#endif
