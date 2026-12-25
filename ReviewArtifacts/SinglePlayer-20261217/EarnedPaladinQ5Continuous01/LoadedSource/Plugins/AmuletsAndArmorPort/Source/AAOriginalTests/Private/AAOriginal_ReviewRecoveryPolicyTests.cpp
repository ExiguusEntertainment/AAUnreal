#include "Misc/AutomationTest.h"
#include "NativeWadReviewRecoveryPolicy.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWadConcealmentReserveSelection,
    "AAOriginal.WAD.Campaign.ConcealmentReserveSelection",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FWadConcealmentReserveSelection::RunTest(const FString& Parameters)
{
    using namespace NativeWadReviewRecoveryPolicy;
    int32 Owned=4;
    TestFalse(TEXT("Observed L61 four-dose Paladin stock is preserved during covered mana rest"),
        CanSpendConcealmentReserve(Owned,2,true,true));
    TestEqual(TEXT("A covered rest cannot consume or manufacture owned stock"),Owned,4);
    TestTrue(TEXT("Ordinary early L61 travel may use one of four earned doses"),
        CanSpendConcealmentReserve(Owned,2,true,false));
    --Owned;
    TestFalse(TEXT("Early travel cannot consume its three-dose Paladin reserve"),
        CanSpendConcealmentReserve(Owned,2,true,false));
    TestTrue(TEXT("The later descent may consume one dose after its base reserve decreases"),
        CanSpendConcealmentReserve(Owned,1,true,false));
    --Owned;
    TestEqual(TEXT("Two actual doses remain for the final Orb approach and return"),Owned,2);
    TestFalse(TEXT("Further expiration cannot spend either final Paladin dose"),
        CanSpendConcealmentReserve(Owned,1,true,false));
    TestEqual(TEXT("Paladin's final approach and return require two actual doses"),FinalConcealmentDoses(true),2);
    const int32 PaladinBefore=Owned;
    const int32 PaladinAfterApproach=PaladinBefore-1;
    const int32 PaladinAfterReturn=PaladinAfterApproach-1;
    TestEqual(TEXT("The same reserved two Paladin doses are legitimate final consumption, not missing inventory"),
        PaladinAfterReturn,PaladinBefore-FinalConcealmentDoses(true));
    TestEqual(TEXT("Both actually reserved Paladin doses can be consumed by the exit verification"),PaladinAfterReturn,0);
    TestTrue(TEXT("The unchanged Priest policy may use two doses down to its original one-dose reserve"),
        CanSpendConcealmentReserve(2,1,false,false));
    TestFalse(TEXT("The Priest also preserves its final original dose"),
        CanSpendConcealmentReserve(1,1,false,false));
    TestEqual(TEXT("Priest retains its original single final concealment use"),FinalConcealmentDoses(false),1);
    const int32 PriestBefore=1;
    TestEqual(TEXT("Priest final inventory still verifies one actual consumed dose"),
        PriestBefore-1,PriestBefore-FinalConcealmentDoses(false));
    TestFalse(TEXT("Even plentiful stock is retained during covered rest"),
        CanSpendConcealmentReserve(20,4,true,true));
    TestFalse(TEXT("Earlier Paladin tower travel keeps the existing base four plus its return dose"),
        CanSpendConcealmentReserve(5,4,true,false));
    TestTrue(TEXT("A sixth dose can still be used during exposed earlier tower travel"),
        CanSpendConcealmentReserve(6,4,true,false));
    TestFalse(TEXT("Missing stock cannot be spent"),CanSpendConcealmentReserve(0,0,false,false));
    TestFalse(TEXT("Invalid negative ownership is refused"),CanSpendConcealmentReserve(-1,0,true,false));
    TestFalse(TEXT("Invalid negative base reserve is refused"),CanSpendConcealmentReserve(4,-1,true,false));
    TestFalse(TEXT("Large base reserves cannot overflow into permission to spend"),
        CanSpendConcealmentReserve(MAX_int32,MAX_int32,true,false));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWadOwnedNourishmentSelection,
    "AAOriginal.WAD.Campaign.OwnedNourishmentSelection",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FWadOwnedNourishmentSelection::RunTest(const FString& Parameters)
{
    using namespace NativeWadReviewRecoveryPolicy;
    TMap<int32, int32> Owned;
    const auto Count = [&Owned](int32 Type) { return Owned.FindRef(Type); };
    Owned.Add(247, 1); Owned.Add(251, 1); Owned.Add(244, 1);
    TestEqual(TEXT("Observed Elmore food zero uses already owned meat before buying supplies"),
        SelectOwnedNourishment(0, 1699, 1000, Count), 247);
    TestEqual(TEXT("Selection retains the original meat owner"), Owned.FindRef(247), 1);
    TestEqual(TEXT("Selection neither creates nor removes inventory entries"), Owned.Num(), 3);
    constexpr int32 Foods[] = {249, 247, 251, 244, 19, 243, 245, 248};
    for (const int32 Type : Foods)
    {
        Owned.Reset(); Owned.Add(Type, 1);
        TestEqual(FString::Printf(TEXT("Owned safe food %d is recognized"), Type),
            SelectOwnedNourishment(999, 1500, 1000, Count), Type);
    }
    Owned.Reset();
    for (const int32 Type : Foods) { Owned.Add(Type, 1); }
    for (const int32 Type : Foods)
    {
        TestEqual(FString::Printf(TEXT("Source recovery preference selects %d before later foods"), Type),
            SelectOwnedNourishment(0, 1500, 1000, Count), Type);
        Owned.Remove(Type);
    }
    Owned.Add(246, 1); Owned.Add(249, 1);
    TestEqual(TEXT("Owned water takes priority when both reserves are low"),
        SelectOwnedNourishment(0, 999, 1000, Count), 246);
    TestEqual(TEXT("Only water deficit does not spend food instead"),
        SelectOwnedNourishment(1500, 999, 1000, Count), 246);
    TestEqual(TEXT("Exactly healthy threshold consumes nothing"),
        SelectOwnedNourishment(1000, 1000, 1000, Count), 0);
    TestEqual(TEXT("Healthy reserves consume nothing despite owned supplies"),
        SelectOwnedNourishment(2000, 2000, 1000, Count), 0);
    Owned.Remove(246);
    TestEqual(TEXT("Absent water permits useful owned food when both are low"),
        SelectOwnedNourishment(0, 0, 1000, Count), 249);
    TestEqual(TEXT("Food cannot hydrate an otherwise nourished character"),
        SelectOwnedNourishment(1500, 0, 1000, Count), 0);
    Owned.Reset(); Owned.Add(249, 0); Owned.Add(825, 1);
    TestEqual(TEXT("Unavailable food and unrelated harmful potion are never selected"),
        SelectOwnedNourishment(0, 0, 1000, Count), 0);
    return true;
}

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
