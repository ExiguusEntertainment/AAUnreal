#include "Misc/AutomationTest.h"
#include "NativeWadRules.h"
#include "../../AAOriginal/Private/NativeWadCampaignPreparation.h"

#if WITH_DEV_AUTOMATION_TESTS
namespace WadCampaignPreparationBasketTests
{
    TArray<NativeWadCampaignPreparation::FItem> Catalog()
    {
        // Source catalog projection: class permission and prices are inputs,
        // as they are when the controller reads the actual imported catalogs.
        return {{201,1,200,0,15,true,true},{28873,0,600,4,35,true,true},
            {800,0,150,0,0,true,false},{801,4,300,1,0,true,false},
            {802,0,500,2,0,true,false},{361,0,800,6,0,true,false},
            {370,0,450,2,0,true,false},{362,0,150,0,0,true,false},
            {358,0,300,0,0,true,false},{246,0,10,0,0,true,false},
            {813,0,400,5,0,true,false}};
    }
    NativeWadCampaignPreparation::FItem& Item(TArray<NativeWadCampaignPreparation::FItem>& Items,int32 Type)
    {
        return *Items.FindByPredicate([&](const auto& I){return I.Type==Type;});
    }
    NativeWadPreparationPolicy::FResult Decision(const NativeWadCampaignPreparation::FBasket& B,int64 Wallet,int64 Bank=0)
    {
        NativeWadPreparationPolicy::FAssessment A;A.WalletCopper=Wallet;A.BankCopper=Bank;
        A.MissingItemCostCopper=B.CostCopper;A.bRequiredStockAvailable=B.bStockAvailable;
        A.bPrerequisitesReady=B.bValid&&B.bPrerequisitesReady;
        return NativeWadPreparationPolicy::Evaluate(A);
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWadCampaignPreparationMinimumBaskets,
    "AAOriginal.WAD.Campaign.PreparationMinimumBaskets",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FWadCampaignPreparationMinimumBaskets::RunTest(const FString& Parameters)
{
    using namespace WadCampaignPreparationBasketTests;
    using namespace NativeWadCampaignPreparation;
    auto Items=Catalog();
    auto B=BuildBasket(6,NativeWadRules::PriestClass,6,true,Items);
    TestTrue(TEXT("Lost City stock supports the source Destruction basket"),B.bValid&&B.bPrerequisitesReady&&B.bStockAvailable);
    TestEqual(TEXT("only invisibility and electric scrolls are missing"),B.Missing.Num(),2);
    TestEqual(TEXT("ten invisibility and six electric scrolls cost 10700"),B.CostCopper,int64(10700));
    TestEqual(TEXT("earned 7716 cash leaves a 2984 shortage"),Decision(B,7716).DeficitCopper,int64(2984));
    TestTrue(TEXT("shortage selects a real earlier quest"),Decision(B,7716).Decision==NativeWadPreparationPolicy::EDecision::ReplayEarlierQuest);
    Item(Items,361).Count=9;Item(Items,370).Count=1;
    B=BuildBasket(6,NativeWadRules::PriestClass,6,true,Items);
    TestEqual(TEXT("partial purchases leave two supply types"),B.Missing.Num(),2);
    TestEqual(TEXT("one invisibility and five remaining electric scrolls cost 3050"),B.CostCopper,int64(3050));
    TestEqual(TEXT("partial buying preserves the same funding deficit"),Decision(B,66).DeficitCopper,int64(2984));
    TestTrue(TEXT("two earlier rewards can fund the last supplies"),Decision(B,4066).Decision==NativeWadPreparationPolicy::EDecision::Ready);

    auto PaladinItems=Catalog();Item(PaladinItems,246).Count=1;Item(PaladinItems,370).Count=1;
    auto PaladinBasket=BuildBasket(6,NativeWadRules::PaladinClass,6,true,PaladinItems);
    TestTrue(TEXT("Earned final-quest stock supports the Paladin's extra source concealment dose"),
        PaladinBasket.bValid&&PaladinBasket.bPrerequisitesReady&&PaladinBasket.bStockAvailable);
    TestTrue(TEXT("Paladin purchases fourteen original invisibility scrolls at 800 copper and tier 6"),
        PaladinBasket.Missing.ContainsByPredicate([](const FNeed& N){return N.Type==361&&N.Count==14&&N.Price==800&&N.StockTier==6;}));
    TestTrue(TEXT("Paladin buys two source Lava Walking potions at 400 copper and tier 5"),
        PaladinBasket.Missing.ContainsByPredicate([](const FNeed& N){return N.Type==813&&N.Count==2&&N.Price==400&&N.StockTier==5;}));
    TestEqual(TEXT("Fourteen invisibility, five missing electric scrolls and two lava potions cost 14250 copper"),PaladinBasket.CostCopper,int64(14250));
    TestEqual(TEXT("The unchanged Priest ten-dose minimum costs 10250 for the same owned reserves"),
        BuildBasket(6,NativeWadRules::PriestClass,6,true,PaladinItems).CostCopper,int64(10250));
    TestFalse(TEXT("Priest retains its existing spell preparation without a lava potion purchase"),
        BuildBasket(6,NativeWadRules::PriestClass,6,true,PaladinItems).Missing.ContainsByPredicate(
            [](const FNeed& N){return N.Type==813;}));
    TestEqual(TEXT("Actual Town 5 purse of 10396 leaves an honest 3854 copper deficit"),
        Decision(PaladinBasket,10396).DeficitCopper,int64(3854));
    TestTrue(TEXT("The additional concealment dose requires real earlier quest funding"),
        Decision(PaladinBasket,10396).Decision==NativeWadPreparationPolicy::EDecision::ReplayEarlierQuest);
    NativeWadPreparationPolicy::FAssessment Funding;
    Funding.WalletCopper=12396;Funding.MissingItemCostCopper=PaladinBasket.CostCopper;
    Funding.bRequiredStockAvailable=true;Funding.bPrerequisitesReady=true;
    Funding.CompletedReplays=1;Funding.bPreviousReplaySucceeded=true;Funding.PreviousDeficitCopper=3854;
    auto Funded=NativeWadPreparationPolicy::Evaluate(Funding);
    TestEqual(TEXT("One actual 2000-copper Andrew reward reduces the deficit to 1854"),Funded.DeficitCopper,int64(1854));
    TestTrue(TEXT("A successful replay with strictly smaller deficit permits one more bounded replay"),
        Funded.Decision==NativeWadPreparationPolicy::EDecision::ReplayEarlierQuest);
    Funding.PreviousDeficitCopper=1854;
    TestTrue(TEXT("Repeating an unchanged deficit cannot authorize endless funding"),
        NativeWadPreparationPolicy::Evaluate(Funding).Decision==NativeWadPreparationPolicy::EDecision::StopNoProgress);
    Funding.WalletCopper=14396;Funding.CompletedReplays=2;
    TestTrue(TEXT("Two actual rewards fund the larger basket within the three-replay bound"),
        NativeWadPreparationPolicy::Evaluate(Funding).Decision==NativeWadPreparationPolicy::EDecision::Ready);
    TestEqual(TEXT("Normal purchases leave only the actual earned 146 copper"),
        Funding.WalletCopper-PaladinBasket.CostCopper,int64(146));
    Item(PaladinItems,361).Count=10;
    PaladinBasket=BuildBasket(6,NativeWadRules::PaladinClass,6,true,PaladinItems);
    TestTrue(TEXT("Ten actually owned concealment scrolls leave only four additional doses to purchase"),
        PaladinBasket.Missing.ContainsByPredicate([](const FNeed& N){return N.Type==361&&N.Count==4;}));
    TestEqual(TEXT("Partial purchases preserve the same real funding deficit"),
        Decision(PaladinBasket,2396).DeficitCopper,int64(3854));
    Item(PaladinItems,361).Count=14;Item(PaladinItems,370).Count=6;Item(PaladinItems,813).Count=2;
    PaladinBasket=BuildBasket(6,NativeWadRules::PaladinClass,6,true,PaladinItems);
    TestTrue(TEXT("An already owned fourteen-dose Paladin basket requires no purchase or replay"),
        PaladinBasket.Missing.IsEmpty()&&PaladinBasket.CostCopper==0
        &&Decision(PaladinBasket,0).Decision==NativeWadPreparationPolicy::EDecision::Ready);
    Item(PaladinItems,361).Count=10;Item(PaladinItems,361).StockTier=7;
    TestTrue(TEXT("A genuinely locked missing concealment doses still stops before funding or purchase"),
        Decision(BuildBasket(6,NativeWadRules::PaladinClass,6,true,PaladinItems),10396).Decision
            ==NativeWadPreparationPolicy::EDecision::StopStockLocked);
    Item(PaladinItems,361).Count=14;Item(PaladinItems,361).StockTier=6;
    Item(PaladinItems,813).Count=1;
    PaladinBasket=BuildBasket(6,NativeWadRules::PaladinClass,6,true,PaladinItems);
    TestTrue(TEXT("An owned lava potion leaves only one missing permitted source dose"),
        PaladinBasket.Missing.Num()==1&&PaladinBasket.Missing[0].Type==813&&PaladinBasket.Missing[0].Count==1);
    TestEqual(TEXT("Only the missing potion is charged at its source price"),PaladinBasket.CostCopper,int64(400));
    Item(PaladinItems,813).Price=399;
    TestEqual(TEXT("Lava potion purchases follow catalog metadata rather than a fixed subtotal"),
        BuildBasket(6,NativeWadRules::PaladinClass,6,true,PaladinItems).CostCopper,int64(399));
    Item(PaladinItems,813).Price=400;Item(PaladinItems,813).StockTier=7;
    TestTrue(TEXT("Locked lava potion stock cannot be supplied by the review"),
        Decision(BuildBasket(6,NativeWadRules::PaladinClass,6,true,PaladinItems),20000).Decision
            ==NativeWadPreparationPolicy::EDecision::StopStockLocked);
    Item(PaladinItems,813).StockTier=5;Item(PaladinItems,813).bPermitted=false;
    TestTrue(TEXT("Class-refused lava potions cannot be supplied by the review"),
        Decision(BuildBasket(6,NativeWadRules::PaladinClass,6,true,PaladinItems),20000).Decision
            ==NativeWadPreparationPolicy::EDecision::StopMissingPrerequisite);

    for(int32 Quest:{2,3})
    {
        B=BuildBasket(Quest,NativeWadRules::PriestClass,6,true,Items);
        TestEqual(FString::Printf(TEXT("quest %d funds only its missing source supplies"),Quest),B.CostCopper,int64(Quest==2?4650:600));
        TestTrue(TEXT("Elmore needs eight missing Greater while the next quest still needs only two"),
            B.Missing.ContainsByPredicate([Quest](const FNeed& N){return N.Type==801&&N.Count==(Quest==2?8:2);}));
        TestEqual(TEXT("Elmore adds seven mana and four armor supplies when electricity is already owned"),B.Missing.Num(),Quest==2?3:1);
        TestFalse(TEXT("no weapon upgrade or spare appears beside adequate owned melee"),
            B.Missing.ContainsByPredicate([](const FNeed& N){return N.Type==201||N.Type==28873;}));
    }
    B=BuildBasket(5,NativeWadRules::PriestClass,6,true,Items);
    TestEqual(TEXT("Lost City supplements four owned Greater with eight Greater and six mana"),B.CostCopper,int64(3300));
    TestEqual(TEXT("Lost City needs only its two source reserve types"),B.Missing.Num(),2);
    Item(Items,801).Count=1;Item(Items,800).Count=1;
    B=BuildBasket(1,NativeWadRules::PriestClass,6,true,Items);
    TestEqual(TEXT("Andrew keeps two owned heals and buys two source mana reserves"),B.CostCopper,int64(300));
    Item(Items,800).Count=0;
    B=BuildBasket(1,NativeWadRules::PriestClass,6,true,Items);
    TestTrue(TEXT("Andrew supplements one owned heal with one basic and two mana reserves"),B.Missing.Num()==2&&B.CostCopper==450
        &&B.Missing.ContainsByPredicate([](const FNeed& N){return N.Type==800&&N.Count==1;})
        &&B.Missing.ContainsByPredicate([](const FNeed& N){return N.Type==362&&N.Count==2;}));
    B=BuildBasket(1,NativeWadRules::PaladinClass,1,false,Items);
    TestEqual(TEXT("Pre-Rune-5 Paladin supplements one Greater with armor, water and one mana reserve"),B.CostCopper,int64(760));
    TestTrue(TEXT("Early reserve uses permitted tier-zero mana stock without requesting Rune 5"),B.bStockAvailable
        &&B.Missing.ContainsByPredicate([](const FNeed& N){return N.Type==362&&N.Count==1;})
        &&!B.Missing.ContainsByPredicate([](const FNeed& N){return N.Type==313;}));
    TestTrue(TEXT("Original first-quest reward funds the Paladin basket"),Decision(B,1116).Decision==NativeWadPreparationPolicy::EDecision::Ready);
    Item(Items,801).Count=0;
    TestEqual(TEXT("Even with no Greater the source basket fits the actual first-quest purse"),
        BuildBasket(1,NativeWadRules::PaladinClass,1,false,Items).CostCopper,int64(1060));
    B=BuildBasket(1,NativeWadRules::PaladinClass,1,true,Items);
    TestEqual(TEXT("After Rune 5 the Paladin supplements two heals, water and two mana reserves"),B.CostCopper,int64(610));
    Item(Items,246).Count=1;
    TestEqual(TEXT("An owned gourd is kept without buying another"),
        BuildBasket(1,NativeWadRules::PaladinClass,1,true,Items).CostCopper,int64(600));
    auto Early=Catalog();Item(Early,801).Count=0;
    auto EarlyPaladin=BuildBasket(1,NativeWadRules::PaladinClass,1,false,Early);
    TestTrue(TEXT("The complete pre-rune basket leaves 56 copper from the actual earned purse"),
        EarlyPaladin.CostCopper==1060&&Decision(EarlyPaladin,1116).Decision==NativeWadPreparationPolicy::EDecision::Ready);
    TestEqual(TEXT("A Rune-5 Priest can afford both healing and mana from the earned purse"),
        BuildBasket(1,NativeWadRules::PriestClass,1,true,Early).CostCopper,int64(600));
    Item(Early,801).Count=2;Item(Early,362).Count=1;
    auto Refill=BuildBasket(1,NativeWadRules::PriestClass,1,true,Early);
    TestTrue(TEXT("A repeat with two owned heals buys only its single missing mana dose"),
        Refill.CostCopper==150&&Refill.Missing.Num()==1&&Refill.Missing[0].Type==362&&Refill.Missing[0].Count==1);
    Item(Early,362).Count=2;
    TestTrue(TEXT("An already carried repeat basket is neither duplicated nor charged"),
        BuildBasket(1,NativeWadRules::PriestClass,1,true,Early).Missing.IsEmpty());
    Item(Early,362).Count=0;Item(Early,362).bPermitted=false;
    TestTrue(TEXT("A class-refused missing mana reserve stops instead of being supplied"),
        Decision(BuildBasket(1,NativeWadRules::PriestClass,1,true,Early),1116).Decision==NativeWadPreparationPolicy::EDecision::StopMissingPrerequisite);
    NativeWadPreparationPolicy::FAssessment ReserveFundingAssessment;
    ReserveFundingAssessment.WalletCopper=4666;ReserveFundingAssessment.MissingItemCostCopper=6300;ReserveFundingAssessment.CompletedReplays=1;
    ReserveFundingAssessment.PreviousDeficitCopper=2734;ReserveFundingAssessment.bPreviousReplaySucceeded=true;
    ReserveFundingAssessment.bPrerequisitesReady=true;ReserveFundingAssessment.bRequiredStockAvailable=true;
    const auto ReserveProgress=NativeWadPreparationPolicy::Evaluate(ReserveFundingAssessment);
    TestTrue(TEXT("Paid reserve consumption still measures the actual improved outer deficit"),
        ReserveProgress.Decision==NativeWadPreparationPolicy::EDecision::ReplayEarlierQuest&&ReserveProgress.DeficitCopper==1634);
    ReserveFundingAssessment.bPreviousReplaySucceeded=false;
    TestTrue(TEXT("More cash without a successful native replay is still rejected"),
        NativeWadPreparationPolicy::Evaluate(ReserveFundingAssessment).Decision==NativeWadPreparationPolicy::EDecision::StopNoProgress);
    Item(Items,801).Count=4;Item(Items,801).Price=299;
    B=BuildBasket(4,NativeWadRules::PriestClass,6,true,Items);
    TestEqual(TEXT("sixteen potions at 299 copper plus four mana scrolls at 150 cost 5384 copper"),B.CostCopper,int64(5384));
    Item(Items,201).Count=0;Item(Items,28873).Count=1;
    B=BuildBasket(5,NativeWadRules::PriestClass,6,true,Items);
    TestFalse(TEXT("owned Steel prevents unnecessary modest melee purchase"),
        B.Missing.ContainsByPredicate([](const FNeed& N){return N.Type==201||N.Type==28873;}));
    Item(Items,28873).Count=0;
    B=BuildBasket(5,NativeWadRules::PriestClass,6,true,Items);
    TestTrue(TEXT("missing melee buys one permitted modest weapon"),
        B.Missing.ContainsByPredicate([](const FNeed& N){return N.Type==201&&N.Count==1;}));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWadCampaignPreparationLostCitySupplies,
    "AAOriginal.WAD.Campaign.PreparationLostCitySupplies",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FWadCampaignPreparationLostCitySupplies::RunTest(const FString& Parameters)
{
    using namespace WadCampaignPreparationBasketTests;
    using namespace NativeWadCampaignPreparation;
    using E=NativeWadPreparationPolicy::EDecision;
    // Actual earned Town 4: 6705 copper, no Greater Healing and four mana
    // scrolls. Purchase only the missing permitted source reserves.
    auto Items=Catalog();Item(Items,801).Count=0;Item(Items,362).Count=4;
    auto B=BuildBasket(5,NativeWadRules::PriestClass,5,true,Items);
    TestTrue(TEXT("Lost City tier supports the actual healing and mana stock"),B.bValid&&B.bPrerequisitesReady&&B.bStockAvailable);
    TestEqual(TEXT("Only Greater Healing and mana scrolls are needed"),B.Missing.Num(),2);
    TestTrue(TEXT("Twelve Greater use actual source price 300 and tier 1"),
        B.Missing.ContainsByPredicate([](const FNeed& N){return N.Type==801&&N.Count==12&&N.Price==300&&N.StockTier==1;}));
    TestTrue(TEXT("Four owned mana scrolls leave only two at price 150 and tier 0"),
        B.Missing.ContainsByPredicate([](const FNeed& N){return N.Type==362&&N.Count==2&&N.Price==150&&N.StockTier==0;}));
    TestFalse(TEXT("Armor scrolls are not purchased as a piercing counter"),
        B.Missing.ContainsByPredicate([](const FNeed& N){return N.Type==358;}));
    TestEqual(TEXT("The actual missing basket costs 3900 earned copper"),B.CostCopper,int64(3900));
    TestTrue(TEXT("The actual Town 4 purse funds normal purchases without replay"),Decision(B,6705).Decision==E::Ready);
    TestEqual(TEXT("Paid purchases preserve the remaining 2805 earned copper"),int64(6705)-B.CostCopper,int64(2805));
    TestTrue(TEXT("An actual shortage still withdraws existing bank funds first"),Decision(B,1000,2900).Decision==E::WithdrawBank);
    TestEqual(TEXT("No invented funding changes the actual shortfall"),Decision(B,1000).DeficitCopper,int64(2900));

    Item(Items,801).Count=6;Item(Items,362).Count=5;
    B=BuildBasket(5,NativeWadRules::PriestClass,5,true,Items);
    TestEqual(TEXT("Partial purchases require only six Greater and one mana"),B.CostCopper,int64(1950));
    Item(Items,362).Price=149;
    TestEqual(TEXT("Mana cost follows the supplied source catalog projection"),
        BuildBasket(5,NativeWadRules::PriestClass,5,true,Items).CostCopper,int64(1949));
    Item(Items,362).Price=150;Item(Items,362).StockTier=6;
    TestTrue(TEXT("Locked missing mana stock stops despite sufficient money"),
        Decision(BuildBasket(5,NativeWadRules::PriestClass,5,true,Items),6705).Decision==E::StopStockLocked);
    Item(Items,362).StockTier=0;Item(Items,362).bPermitted=false;
    TestTrue(TEXT("Class-refused mana stock is never granted"),
        Decision(BuildBasket(5,NativeWadRules::PriestClass,5,true,Items),6705).Decision==E::StopMissingPrerequisite);
    Item(Items,362).bPermitted=true;Item(Items,801).StockTier=6;
    TestTrue(TEXT("Locked missing healing stock also stops"),
        Decision(BuildBasket(5,NativeWadRules::PriestClass,5,true,Items),6705).Decision==E::StopStockLocked);
    Item(Items,801).StockTier=1;Item(Items,801).bPermitted=false;
    TestTrue(TEXT("Class-refused healing stock is never granted"),
        Decision(BuildBasket(5,NativeWadRules::PriestClass,5,true,Items),6705).Decision==E::StopMissingPrerequisite);
    Item(Items,801).bPermitted=true;Item(Items,801).Count=12;Item(Items,362).Count=6;
    B=BuildBasket(5,NativeWadRules::PriestClass,5,true,Items);
    TestTrue(TEXT("Already-owned Lost City reserves spend nothing or request funding"),
        B.Missing.IsEmpty()&&B.CostCopper==0&&Decision(B,0).Decision==E::Ready);
    Item(Items,801).Count=13;Item(Items,362).Count=7;
    Item(Items,801).StockTier=INDEX_NONE;Item(Items,362).StockTier=INDEX_NONE;
    B=BuildBasket(5,NativeWadRules::PriestClass,0,true,Items);
    TestTrue(TEXT("Surplus reserves need neither unlocked stock nor repurchase"),
        B.Missing.IsEmpty()&&B.CostCopper==0&&Decision(B,0).Decision==E::Ready);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWadCampaignPreparationElmoreSupplies,
    "AAOriginal.WAD.Campaign.PreparationElmoreSupplies",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FWadCampaignPreparationElmoreSupplies::RunTest(const FString& Parameters)
{
    using namespace WadCampaignPreparationBasketTests;
    using namespace NativeWadCampaignPreparation;
    using E=NativeWadPreparationPolicy::EDecision;
    // Actual Fresh06 NativeWadCampaignTown1Review: Gold27+5 copper, two
    // carried Greater Healing, no mana/electric/armor scrolls, Priest, stock tier2.
    auto Items=Catalog();Item(Items,801).Count=2;
    auto B=BuildBasket(2,NativeWadRules::PriestClass,2,true,Items);
    TestTrue(TEXT("Earned Elmore tier supports all four class-permitted source supplies"),B.bValid&&B.bPrerequisitesReady&&B.bStockAvailable);
    TestEqual(TEXT("Missing-only basket contains ten Greater, seven mana, one electric and four armor supplies"),B.Missing.Num(),4);
    TestTrue(TEXT("Two owned Greater are retained rather than repurchased"),
        B.Missing.ContainsByPredicate([](const FNeed& N){return N.Type==801&&N.Count==10&&N.Price==300;}));
    TestTrue(TEXT("Seven ordinary mana scrolls use actual 150-copper tier 0 stock"),
        B.Missing.ContainsByPredicate([](const FNeed& N){return N.Type==362&&N.Count==7&&N.Price==150&&N.StockTier==0;}));
    TestTrue(TEXT("One actual electric attack scroll covers source normal-immune Elmore"),
        B.Missing.ContainsByPredicate([](const FNeed& N){return N.Type==370&&N.Count==1&&N.Price==450;}));
    TestTrue(TEXT("Four actual armor scrolls use permitted tier 0 stock at 300 copper"),
        B.Missing.ContainsByPredicate([](const FNeed& N){return N.Type==358&&N.Count==4&&N.Price==300&&N.StockTier==0;}));
    TestEqual(TEXT("Actual missing basket costs 5700 copper"),B.CostCopper,int64(5700));
    TestTrue(TEXT("Actual earned 2705 purse requires a legitimate funding replay"),Decision(B,2705).Decision==E::ReplayEarlierQuest);
    TestEqual(TEXT("Actual earned purse has an exact 2995-copper deficit"),Decision(B,2705).DeficitCopper,int64(2995));
    TestTrue(TEXT("One real 2000-copper reward still needs legitimate additional funding"),Decision(B,4705).Decision==E::ReplayEarlierQuest);
    TestEqual(TEXT("One reward reduces the unchanged basket deficit to 995 copper"),Decision(B,4705).DeficitCopper,int64(995));
    TestTrue(TEXT("Two real 2000-copper rewards fund the unchanged basket"),Decision(B,6705).Decision==E::Ready);
    TestEqual(TEXT("Normal purchases after two real rewards leave 1005 earned copper"),int64(6705)-B.CostCopper,int64(1005));
    NativeWadPreparationPolicy::FAssessment EarnedReplay;
    EarnedReplay.WalletCopper=4705;EarnedReplay.MissingItemCostCopper=B.CostCopper;
    EarnedReplay.bRequiredStockAvailable=true;EarnedReplay.bPrerequisitesReady=true;
    EarnedReplay.CompletedReplays=1;EarnedReplay.bPreviousReplaySucceeded=true;EarnedReplay.PreviousDeficitCopper=2995;
    const auto AfterFirstReplay=NativeWadPreparationPolicy::Evaluate(EarnedReplay);
    TestTrue(TEXT("A successful first replay with exact deficit improvement permits the second"),
        AfterFirstReplay.Decision==E::ReplayEarlierQuest&&AfterFirstReplay.DeficitCopper==995);
    EarnedReplay.WalletCopper=6705;EarnedReplay.CompletedReplays=2;EarnedReplay.PreviousDeficitCopper=AfterFirstReplay.DeficitCopper;
    TestTrue(TEXT("A successful second earned reward reaches Ready before the three-replay cap"),
        NativeWadPreparationPolicy::Evaluate(EarnedReplay).Decision==E::Ready);
    TestTrue(TEXT("Real shortage requests normal earned replay funding"),Decision(B,1500).Decision==E::ReplayEarlierQuest);
    TestEqual(TEXT("Real shortage is exactly 4200 copper"),Decision(B,1500).DeficitCopper,int64(4200));
    TestTrue(TEXT("Existing real bank funds take priority over a replay"),Decision(B,1500,4200).Decision==E::WithdrawBank);

    Item(Items,801).Count=4;Item(Items,362).Count=4;
    B=BuildBasket(2,NativeWadRules::PriestClass,2,true,Items);
    TestEqual(TEXT("Partial purchases require eight Greater, three mana, one electric and four armor scrolls"),B.CostCopper,int64(4500));
    TestTrue(TEXT("Partial purchases preserve the eventual earned five-copper remainder"),Decision(B,4505).Decision==E::Ready&&4505-B.CostCopper==5);
    Item(Items,362).StockTier=3;
    B=BuildBasket(2,NativeWadRules::PriestClass,2,true,Items);
    TestTrue(TEXT("Unexpected locked mana stock cannot be bought or funded by grinding"),Decision(B,10000).Decision==E::StopStockLocked);
    Item(Items,362).StockTier=0;Item(Items,362).bPermitted=false;
    B=BuildBasket(2,NativeWadRules::PriestClass,2,true,Items);
    TestTrue(TEXT("Class-refused missing mana stock is not granted"),Decision(B,10000).Decision==E::StopMissingPrerequisite);
    Item(Items,362).bPermitted=true;Item(Items,370).StockTier=3;
    B=BuildBasket(2,NativeWadRules::PriestClass,2,true,Items);
    TestTrue(TEXT("Locked electric stock stops rather than granting or grinding an unlock"),Decision(B,10000).Decision==E::StopStockLocked);
    Item(Items,370).StockTier=2;Item(Items,370).bPermitted=false;
    B=BuildBasket(2,NativeWadRules::PriestClass,2,true,Items);
    TestTrue(TEXT("Class-refused electric stock is never granted"),Decision(B,10000).Decision==E::StopMissingPrerequisite);
    Item(Items,370).bPermitted=true;Item(Items,358).StockTier=3;
    B=BuildBasket(2,NativeWadRules::PriestClass,2,true,Items);
    TestTrue(TEXT("Locked armor stock stops rather than grinding or granting protection"),Decision(B,10000).Decision==E::StopStockLocked);
    Item(Items,358).StockTier=0;Item(Items,358).bPermitted=false;
    B=BuildBasket(2,NativeWadRules::PriestClass,2,true,Items);
    TestTrue(TEXT("Class-refused armor stock cannot be granted"),Decision(B,10000).Decision==E::StopMissingPrerequisite);
    Item(Items,358).bPermitted=true;Item(Items,358).Count=4;
    Item(Items,801).Count=12;Item(Items,362).Count=7;Item(Items,370).Count=1;
    B=BuildBasket(2,NativeWadRules::PriestClass,2,true,Items);
    TestTrue(TEXT("Fully owned Elmore basket spends nothing and requests no replay"),B.Missing.IsEmpty()&&B.CostCopper==0&&Decision(B,0).Decision==E::Ready);
    Item(Items,370).Price=0;Item(Items,370).StockTier=INDEX_NONE;
    B=BuildBasket(2,NativeWadRules::PriestClass,2,true,Items);
    TestTrue(TEXT("An already owned electric scroll needs neither a new stock listing nor an invented purchase price"),
        B.Missing.IsEmpty()&&B.CostCopper==0&&Decision(B,0).Decision==E::Ready);
    Item(Items,370).Price=450;Item(Items,370).StockTier=2;
    Item(Items,801).Count=0;Item(Items,362).Count=0;Item(Items,370).Count=0;Item(Items,358).Count=0;
    B=BuildBasket(2,NativeWadRules::PriestClass,2,true,Items);
    TestEqual(TEXT("No-owned-supplies basket is twelve Greater, seven mana, one electric and four armor supplies, 6300 copper"),B.CostCopper,int64(6300));
    Item(Items,362).Price=149;
    TestEqual(TEXT("Mana costs follow projected catalog metadata rather than a hardcoded seven-scroll subtotal"),
        BuildBasket(2,NativeWadRules::PriestClass,2,true,Items).CostCopper,int64(6293));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWadCampaignPreparationTempleSupplies,
    "AAOriginal.WAD.Campaign.PreparationTempleSupplies",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FWadCampaignPreparationTempleSupplies::RunTest(const FString& Parameters)
{
    using namespace WadCampaignPreparationBasketTests;
    using namespace NativeWadCampaignPreparation;
    using E=NativeWadPreparationPolicy::EDecision;
    auto Items=Catalog();Item(Items,801).Count=5;
    auto B=BuildBasket(4,NativeWadRules::PriestClass,4,true,Items);
    TestTrue(TEXT("Actual Temple tier supports healing and ordinary mana scrolls"),
        B.bValid&&B.bPrerequisitesReady&&B.bStockAvailable);
    TestEqual(TEXT("Earned Town 3 ownership needs fifteen Greater and four mana scrolls"),B.Missing.Num(),2);
    TestTrue(TEXT("Healing purchase reaches twenty without repurchasing five owned potions"),
        B.Missing.ContainsByPredicate([](const FNeed& N){return N.Type==801&&N.Count==15;}));
    TestTrue(TEXT("Mana purchase reaches four source 2000-mana scrolls"),
        B.Missing.ContainsByPredicate([](const FNeed& N){return N.Type==362&&N.Count==4;}));
    TestFalse(TEXT("Tier-six invisibility is not required for Temple"),
        B.Missing.ContainsByPredicate([](const FNeed& N){return N.Type==361;}));
    TestEqual(TEXT("Actual 300/150 prices total 5100 copper"),B.CostCopper,int64(5100));
    TestTrue(TEXT("Earned 5305 copper funds the basket without a replay or withdrawal"),
        Decision(B,5305).Decision==E::Ready);
    TestEqual(TEXT("Normal purchases leave 205 earned copper"),int64(5305)-B.CostCopper,int64(205));
    TestEqual(TEXT("A genuinely smaller purse reports its exact shortage"),
        Decision(B,2000).DeficitCopper,int64(3100));
    Item(Items,801).Count=8;Item(Items,362).Count=2;
    B=BuildBasket(4,NativeWadRules::PriestClass,4,true,Items);
    TestEqual(TEXT("Partial purchases charge only remaining twelve heals and two mana"),B.CostCopper,int64(3900));
    Item(Items,362).StockTier=5;
    B=BuildBasket(4,NativeWadRules::PriestClass,4,true,Items);
    TestTrue(TEXT("Unexpected locked mana stock stops before spending despite enough money"),
        Decision(B,5305).Decision==E::StopStockLocked);
    Item(Items,362).StockTier=0;Item(Items,362).bPermitted=false;
    B=BuildBasket(4,NativeWadRules::PriestClass,4,true,Items);
    TestTrue(TEXT("A class-refused missing mana supply cannot be granted"),
        Decision(B,5305).Decision==E::StopMissingPrerequisite);
    Item(Items,801).Count=20;Item(Items,362).Count=4;
    B=BuildBasket(4,NativeWadRules::PriestClass,4,true,Items);
    TestTrue(TEXT("A fully owned basket performs no purchase or repeat funding"),
        B.Missing.IsEmpty()&&Decision(B,0).Decision==E::Ready);

    Item(Items,362).bPermitted=true;
    Item(Items,246).Count=1; // An actually owned water reserve needs no repurchase.
    B=BuildBasket(4,NativeWadRules::PaladinClass,4,true,Items);
    TestEqual(TEXT("Four owned Paladin mana scrolls leave only four additional purchases"),B.Missing.Num(),1);
    TestTrue(TEXT("Paladin Temple reserve is eight while the Priest remains at four"),
        B.Missing.ContainsByPredicate([](const FNeed& N){return N.Type==362&&N.Count==4&&N.Price==150&&N.StockTier==0;}));
    TestEqual(TEXT("Only the four missing source scrolls cost 600 copper"),B.CostCopper,int64(600));
    Item(Items,801).Count=5;Item(Items,362).Count=0;
    B=BuildBasket(4,NativeWadRules::PaladinClass,4,true,Items);
    TestEqual(TEXT("Fifteen missing Greater and eight mana scrolls cost 5700 copper"),B.CostCopper,int64(5700));
    TestTrue(TEXT("The earned Paladin Town 3 purse can pay the expanded reserve"),
        Decision(B,6896).Decision==E::Ready);
    TestFalse(TEXT("Expanded Paladin reserves do not request locked invisibility"),
        B.Missing.ContainsByPredicate([](const FNeed& N){return N.Type==361;}));
    Item(Items,801).Count=20;Item(Items,362).Count=8;
    Item(Items,362).StockTier=INDEX_NONE;
    B=BuildBasket(4,NativeWadRules::PaladinClass,4,true,Items);
    TestTrue(TEXT("Eight already owned Paladin mana scrolls require no purchase or stock unlock"),
        B.Missing.IsEmpty()&&B.CostCopper==0&&Decision(B,0).Decision==E::Ready);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWadCampaignPreparationSourcePrerequisites,
    "AAOriginal.WAD.Campaign.PreparationSourcePrerequisites",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FWadCampaignPreparationSourcePrerequisites::RunTest(const FString& Parameters)
{
    using namespace WadCampaignPreparationBasketTests;
    using namespace NativeWadCampaignPreparation;
    using E=NativeWadPreparationPolicy::EDecision;
    auto Items=Catalog();auto B=BuildBasket(6,NativeWadRules::PriestClass,4,true,Items);
    TestTrue(TEXT("money cannot unlock source invisibility stock"),Decision(B,100000).Decision==E::StopStockLocked);
    B=BuildBasket(6,NativeWadRules::MageClass,6,true,Items);
    TestTrue(TEXT("unimplemented other-class route stops explicitly"),Decision(B,100000).Decision==E::StopMissingPrerequisite);
    B=BuildBasket(6,NativeWadRules::PriestClass,6,false,Items);
    TestTrue(TEXT("cash does not substitute for Lavawalk runes"),Decision(B,100000).Decision==E::StopMissingPrerequisite);
    Item(Items,361).Count=10;Item(Items,370).Count=6;
    B=BuildBasket(6,NativeWadRules::PriestClass,0,true,Items);
    TestTrue(TEXT("already owned supplies do not require unlocked stock"),B.Missing.IsEmpty()&&Decision(B,0).Decision==E::Ready);
    Item(Items,370).Count=0;Item(Items,370).bPermitted=false;
    B=BuildBasket(6,NativeWadRules::PriestClass,6,true,Items);
    TestTrue(TEXT("class-refused required supply stops before shopping"),Decision(B,100000).Decision==E::StopMissingPrerequisite);
    Items=Catalog();const auto Duplicate=Items[0];Items.Add(Duplicate);
    TestFalse(TEXT("duplicate full-type projections rejected"),BuildBasket(6,NativeWadRules::PriestClass,6,true,Items).bValid);
    Items=Catalog();Items[0].Count=-1;
    TestFalse(TEXT("negative ownership rejected"),BuildBasket(6,NativeWadRules::PriestClass,6,true,Items).bValid);
    Items=Catalog();Items[0].Price=-1;
    TestFalse(TEXT("negative source prices rejected"),BuildBasket(6,NativeWadRules::PriestClass,6,true,Items).bValid);
    Items=Catalog();Items.RemoveAll([](const auto& I){return I.Type==370;});
    TestTrue(TEXT("absent source definitions cannot be granted"),Decision(BuildBasket(6,NativeWadRules::PriestClass,6,true,Items),100000).Decision==E::StopMissingPrerequisite);
    TestFalse(TEXT("unknown quest target rejected"),BuildBasket(7,NativeWadRules::PriestClass,6,true,Items).bValid);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWadCampaignPreparationBankDenominations,
    "AAOriginal.WAD.Campaign.PreparationBankDenominations",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FWadCampaignPreparationBankDenominations::RunTest(const FString& Parameters)
{
    using namespace NativeWadCampaignPreparation;
    constexpr int64 Coins[]={1000,100,10,1};int64 Wallet=66,Bank=1000;int32 Steps=0;
    for(;Steps<100;++Steps)
    {
        const int32 Row=WithdrawalRow(Wallet,Bank,450);if(Row==INDEX_NONE){break;}
        if(!TestTrue(TEXT("row is an original coin arrow"),Row>=0&&Row<4)){return false;}
        Wallet+=Coins[Row];Bank-=Coins[Row];
        TestTrue(TEXT("withdrawal never exceeds required cash"),Wallet<=450);
    }
    TestEqual(TEXT("exact shortage withdrawn from real bank"),Wallet,int64(450));
    TestEqual(TEXT("unneeded bank balance preserved"),Bank,int64(616));
    TestEqual(TEXT("largest useful source denomination minimizes clicks"),Steps,15);
    Wallet=66;Bank=50;
    for(int32 N=0;N<10;++N){const int32 Row=WithdrawalRow(Wallet,Bank,450);if(Row==INDEX_NONE){break;}Wallet+=Coins[Row];Bank-=Coins[Row];}
    TestEqual(TEXT("insufficient bank is withdrawn before a funding replay"),Bank,int64(0));
    TestEqual(TEXT("withdrawal preserves total earned funds"),Wallet,int64(116));
    TestEqual(TEXT("sufficient cash does not withdraw spare coins"),WithdrawalRow(450,1000,450),INDEX_NONE);
    TestEqual(TEXT("empty bank has no actionable arrow"),WithdrawalRow(66,0,450),INDEX_NONE);
    TestEqual(TEXT("invalid negative purse refuses action"),WithdrawalRow(-1,1000,450),INDEX_NONE);
    return true;
}
#endif
