#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "NativeWadPlayer.h"
#include "Json.h"
#include "../../AAOriginal/Private/NativeWadTown.h"
#include "../../AAOriginal/Private/NativeWadHudData.h"
#include "../../AAOriginal/Private/NativeWadCheckpoint.h"
#include "../../AAOriginal/Private/NativeWadTownLedger.h"

#if WITH_DEV_AUTOMATION_TESTS
namespace AATownLedgerTests
{
    struct FFixture
    {
        UGameInstance* Instance=nullptr;UWorld* World=nullptr;ANativeWadPlayer* Player=nullptr;
        UNativeWadTravelState* Travel=nullptr;
        FFixture()
        {
            Instance=NewObject<UGameInstance>(GEngine);Instance->InitializeStandalone();World=Instance->GetWorld();if(!World){return;}
            World->URL=FURL(nullptr,TEXT("/Game/Maps/WadTown?game=/Script/AAOriginal.NativeWadTownGameMode?WadCreated=1?WadClass=4?WadItems=201"),TRAVEL_Absolute);
            if(!World->SetGameMode(World->URL)){return;}
            Player=World->SpawnActor<ANativeWadPlayer>();if(!Player){return;}Player->DispatchBeginPlay();
            Travel=Instance->GetSubsystem<UNativeWadTravelState>();
            auto* Data=static_cast<UNativeWadTownData*>(LoadObject<UObject>(nullptr,TEXT("/Game/Maps/WadTown_Assets/Town/TownData.TownData")));
            UClass* ContentClass=FindObject<UClass>(nullptr,TEXT("/Script/AAOriginal.NativeWadTownContent"));
            if(!Data||!ContentClass||!Travel){return;}
            auto* Content=static_cast<ANativeWadTownContent*>(World->SpawnActor(ContentClass));if(!Content){return;}Content->Data=Data;
            // Explicit controlled ledger fixture, not earned campaign resources.
            Travel->Quest.bShowResult=false;Travel->Quest.ShopTier=7;
            Travel->Quest.SetWalletCopper(1000);Travel->Quest.BankCopper=500;
        }
        bool Valid()const{return Player&&Travel&&World&&World->GetAuthGameMode()
            &&World->GetAuthGameMode()->GetClass()->GetFName()==FName(TEXT("NativeWadTownGameMode"));}
        ~FFixture(){if(Instance){Instance->Shutdown();}if(World){GEngine->DestroyWorldContext(World);World->DestroyWorld(false);}}
    };
    TSharedRef<FJsonObject> Copy(const TSharedRef<FJsonObject>& Original)
    {
        FString Text;FJsonSerializer::Serialize(Original,TJsonWriterFactory<>::Create(&Text));TSharedPtr<FJsonObject> Result;
        FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text),Result);return Result.ToSharedRef();
    }
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAACoopInventoryActions,"AAOriginal.WAD.Coop.InventoryActions",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAACoopInventoryActions::RunTest(const FString&)
{
    // Exercise the exact RPC handler locally. Multi-process transport and
    // private owner snapshots are checked in the separate session review.
    using E = ANativeWadPlayer::EInventoryAction;
    AATownLedgerTests::FFixture F;
    if (!TestTrue(TEXT("Real Town and authoritative character"), F.Valid())) { return false; }
    auto& Player = *F.Player;
    auto& Quest = F.Travel->Quest;
    const auto Send = [&](E Action, int32 Index = INDEX_NONE, FVector2D Point = {0.,0.})
    {
        Player.ServerWadInventory_Implementation(uint8(Action), Index, Point, nullptr, Player.InventoryOwnershipStamp());
    };
    Send(E::Deposit, 0);
    TestTrue(TEXT("Server computes the full platinum deposit"), Quest.GetWalletCopper() == 0 && Quest.BankCopper == 1500);
    Send(E::Withdraw, 0);
    Send(E::Withdraw, 0);
    Send(E::Deposit, MAX_int32);
    TestTrue(TEXT("Insufficient funds and invalid rows cannot issue more money"),
        Quest.GetWalletCopper() == 1000 && Quest.BankCopper == 500);
    Send(E::BankBuy, 801);
    TestEqual(TEXT("A Bank request cannot bypass its catalog"), Player.GetItemCount(801), 0);
    const uint32 Before = Player.InventoryOwnershipStamp();
    Send(E::StoreBuy, 801);
    if (!TestTrue(TEXT("Store purchase uses the server price and puts one potion in hand"),
        Player.GetMouseHandItem() == 801 && Quest.GetWalletCopper() == 700)) { return false; }
    const int32 Purchased = Player.GetMouseHandSlot();
    Player.ServerWadInventory_Implementation(uint8(E::StoreSell), Purchased, FVector2D::ZeroVector, nullptr, Before);
    TestTrue(TEXT("Old slot state cannot sell a newly purchased item"),
        Player.GetMouseHandSlot() == Purchased && Quest.GetWalletCopper() == 700);
    Send(E::BankSell, Purchased);
    Send(E::Place, 1, {212,16});
    TestEqual(TEXT("Rejected sale and invalid bag position retain the exact item"), Player.GetMouseHandSlot(), Purchased);
    Send(E::Place, 1, {224,26});
    TestEqual(TEXT("Valid placement clears only the mouse hand"), Player.GetMouseHandItem(), 0);
    Send(E::Take, 0);
    Send(E::Ready);
    TestEqual(TEXT("The ready location follows the selected object"), Player.GetReadyItem(), 201);
    Send(E::StoreSell, 0);
    TestEqual(TEXT("A fabricated sale cannot sell a readied weapon"), Player.GetReadyItem(), 201);
    Send(E::StoreSell, Purchased);
    const int64 AfterSale = Quest.GetWalletCopper();
    TestTrue(TEXT("A valid sale removes just the owned potion"), Player.GetItemCount(801) == 0 && AfterSale > 700);
    Send(E::StoreSell, Purchased);
    Send(E::RetrieveCoin, 801);
    Send(E::RentRoom, 99);
    Player.ServerWadInventory_Implementation(255, 801, FVector2D::ZeroVector, nullptr, Player.InventoryOwnershipStamp());
    TestTrue(TEXT("Repeated sale, fabricated coins and unknown actions cannot change ownership"),
        Player.GetItemCount(801) == 0 && Quest.GetWalletCopper() == AfterSale && Player.GetMouseHandItem() == 0);
    TestTrue(TEXT("All remaining identity and placement data validate"),
        Player.HasValidCarriedObjectData() && Player.GetBagLayout().Validate(Player.GetBagItems()));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAATownLedger,"AAOriginal.WAD.Campaign.TownTransactionLedger",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAATownLedger::RunTest(const FString& Parameters)
{
    using namespace NativeWadTownLedger;AATownLedgerTests::FFixture F;
    if(!TestTrue(TEXT("controlled real Town/player fixture"),F.Valid())){return false;}
    TestFalse(TEXT("unrelated gameplay does not enable a ledger"),IsEnabled(*F.World));
    TestFalse(TEXT("ordinary refused invalid trade"),F.Player->TradeWadTownItem(INDEX_NONE,false,false));
    TestEqual(TEXT("disabled trades create no rows"),Revision(*F.World),0);
    TestTrue(TEXT("fixture retains a distinct accessory-bearing object"),F.Player->CollectItemWithAccessoryData(200,17));
    F.Player->StoreMouseHandInInventory();Begin(*F.Instance);
    TestTrue(TEXT("explicit opt-in enables only this GameInstance"),IsEnabled(*F.World));
    TestFalse(TEXT("invalid native attempt is recorded as refused"),F.Player->TradeWadTownItem(INDEX_NONE,false,false));
    const auto* Catalog=static_cast<UNativeWadHudData*>(LoadObject<UObject>(nullptr,UNativeWadHudData::ObjectPath));
    const auto* Potion=Catalog?Catalog->ItemDetails.Find(801):nullptr;
    if(!TestNotNull(TEXT("actual potion source rules"),Potion)){return false;}
    TestEqual(TEXT("source greater healing potion costs 300 copper"),Potion->ValueCopper,300);
    TestTrue(TEXT("actual production Store purchase"),F.Player->TradeWadTownItem(801,false,false));
    const int32 Purchased=F.Player->GetMouseHandSlot();
    TestTrue(TEXT("actual production sale removes the bought object"),F.Player->TradeWadTownItem(Purchased,true,false));
    TestEqual(TEXT("accepted native trades plus refusal have sequential rows"),Revision(*F.World),3);
    FString Error;auto Proof=CaptureJson(*F.World);
    const bool ValidNativeTrades=ValidateJson(*Proof,Error);
    if(!ValidNativeTrades)
    {
        AddInfo(FString(TEXT("Native Town ledger validation reason: "))+Error);
        FString Diagnostic;FJsonSerializer::Serialize(Proof,TJsonWriterFactory<>::Create(&Diagnostic));
        AddInfo(FString(TEXT("Controlled Town ledger diagnostic: "))+Diagnostic);
    }
    TestTrue(TEXT("actual purchase/sale/refusal source prices and ownership validate"),ValidNativeTrades);
    const auto LegacyPurchase=Proof->GetArrayField(TEXT("rows"))[1]->AsObject();
    TestFalse(TEXT("fixture exercises actual uninitialized legacy knowledge"),LegacyPurchase->GetObjectField(TEXT("before"))->GetBoolField(TEXT("identification_recorded")));
    TestTrue(TEXT("native purchase initializes legacy knowledge"),LegacyPurchase->GetObjectField(TEXT("after"))->GetBoolField(TEXT("identification_recorded")));
    TestEqual(TEXT("legacy purchase learns six starter Cleric rune types and three carried item types"),LegacyPurchase->GetObjectField(TEXT("after"))->GetArrayField(TEXT("identified")).Num(),9);
    TestEqual(TEXT("source buy 300 and sale 100 net purse effect"),int64(Proof->GetNumberField(TEXT("net_wallet_delta"))),int64(-200));
    TestEqual(TEXT("Store trades preserve bank"),int64(Proof->GetNumberField(TEXT("net_bank_delta"))),int64(0));
    Proof->GetArrayField(TEXT("rows"))[0]->AsObject()->SetNumberField(TEXT("ordinal"),99);
    TestTrue(TEXT("CaptureJson returns detached immutable snapshots"),ValidateJson(*CaptureJson(*F.World),Error));
    Proof=CaptureJson(*F.World);
    auto Changed=AATownLedgerTests::Copy(Proof);auto Row=Changed->GetArrayField(TEXT("rows"))[1]->AsObject();
    Row->SetNumberField(TEXT("source_unit_price"),301);
    TestFalse(TEXT("wrong source price cannot validate"),ValidateJson(*Changed,Error));
    Changed=AATownLedgerTests::Copy(Proof);Row=Changed->GetArrayField(TEXT("rows"))[1]->AsObject();
    Row->GetObjectField(TEXT("before"))->SetBoolField(TEXT("identification_recorded"),true);
    TestFalse(TEXT("initialized knowledge cannot use the legacy all-carried learning exception"),ValidateJson(*Changed,Error));
    Changed=AATownLedgerTests::Copy(Proof);Row=Changed->GetArrayField(TEXT("rows"))[1]->AsObject();
    auto Knowledge=Row->GetObjectField(TEXT("after"))->GetArrayField(TEXT("identified"));Knowledge.RemoveAt(0);
    Row->GetObjectField(TEXT("after"))->SetArrayField(TEXT("identified"),Knowledge);
    TestFalse(TEXT("legacy initialization cannot omit a carried type"),ValidateJson(*Changed,Error));
    Changed=AATownLedgerTests::Copy(Proof);Row=Changed->GetArrayField(TEXT("rows"))[1]->AsObject();
    Knowledge=Row->GetObjectField(TEXT("after"))->GetArrayField(TEXT("identified"));Knowledge.Insert(MakeShared<FJsonValueNumber>(700),2);
    Row->GetObjectField(TEXT("after"))->SetArrayField(TEXT("identified"),Knowledge);
    TestFalse(TEXT("legacy initialization cannot invent knowledge of an uncarried type"),ValidateJson(*Changed,Error));
    Changed=AATownLedgerTests::Copy(Proof);Row=Changed->GetArrayField(TEXT("rows"))[0]->AsObject();
    Row->GetObjectField(TEXT("after"))->SetBoolField(TEXT("identification_recorded"),true);
    TestFalse(TEXT("refused purchase cannot initialize legacy knowledge"),ValidateJson(*Changed,Error));
    Changed=AATownLedgerTests::Copy(Proof);Row=Changed->GetArrayField(TEXT("rows"))[2]->AsObject();
    Row->GetObjectField(TEXT("after"))->SetBoolField(TEXT("identification_recorded"),false);
    TestFalse(TEXT("sale cannot erase the recorded identification state"),ValidateJson(*Changed,Error));
    Changed=AATownLedgerTests::Copy(Proof);Row=Changed->GetArrayField(TEXT("rows"))[0]->AsObject();Row->SetNumberField(TEXT("ordinal"),1);
    TestFalse(TEXT("ordinal gaps/out-of-order attempts rejected"),ValidateJson(*Changed,Error));
    Changed=AATownLedgerTests::Copy(Proof);Changed->SetNumberField(TEXT("net_wallet_delta"),-199);
    TestFalse(TEXT("aggregate wallet cannot conceal one unrecorded copper"),ValidateJson(*Changed,Error));
    Changed=AATownLedgerTests::Copy(Proof);Row=Changed->GetArrayField(TEXT("rows"))[0]->AsObject();
    Row->GetObjectField(TEXT("after"))->GetArrayField(TEXT("objects"))[1]->AsObject()->SetNumberField(TEXT("accessory"),18);
    TestFalse(TEXT("refused attempt cannot mutate retained accessory metadata"),ValidateJson(*Changed,Error));
    Changed=AATownLedgerTests::Copy(Proof);Row=Changed->GetArrayField(TEXT("rows"))[1]->AsObject();
    Row->GetObjectField(TEXT("after"))->SetNumberField(TEXT("wallet"),-1);
    TestFalse(TEXT("negative after-wallet rejected"),ValidateJson(*Changed,Error));
    Changed=AATownLedgerTests::Copy(Proof);Row=Changed->GetArrayField(TEXT("rows"))[1]->AsObject();
    Row->GetObjectField(TEXT("after"))->SetNumberField(TEXT("wallet"),double(MAX_int64));
    TestFalse(TEXT("overflow/out-of-source-range cash rejected"),ValidateJson(*Changed,Error));
    Changed=AATownLedgerTests::Copy(Proof);Row=Changed->GetArrayField(TEXT("rows"))[2]->AsObject();
    Row->GetObjectField(TEXT("after"))->GetArrayField(TEXT("objects"))[1]->AsObject()->SetNumberField(TEXT("accessory"),18);
    TestFalse(TEXT("accepted sale cannot corrupt a different retained object"),ValidateJson(*Changed,Error));
    // Controlled bank-row fixtures exercise the same transaction recorder and
    // original denomination/conservation rules. Actual HUD coin-button input is
    // covered by the separate commerce journey; no claim of earned transfers.
    {
        FTransaction Deposit(*F.Player,TEXT("deposit"),true,1,100);
        const int64 Amount=NativeWadRules::CoinDenominationCount(F.Travel->Quest.GetWalletCopper(),104)*100;
        F.Travel->Quest.BankCopper+=Amount;F.Travel->Quest.SetWalletCopper(F.Travel->Quest.GetWalletCopper()-Amount);Deposit.Accept();
    }
    {
        FTransaction Withdraw(*F.Player,TEXT("withdraw"),true,2,10);
        F.Travel->Quest.BankCopper-=10;F.Travel->Quest.SetWalletCopper(F.Travel->Quest.GetWalletCopper()+10);Withdraw.Accept();
    }
    {FTransaction Refused(*F.Player,TEXT("withdraw"),true,0,1000);}
    Proof=CaptureJson(*F.World);
    TestTrue(TEXT("original denomination bank rows and unchanged refusal validate"),ValidateJson(*Proof,Error));
    Changed=AATownLedgerTests::Copy(Proof);Row=Changed->GetArrayField(TEXT("rows"))[4]->AsObject();
    Row->GetObjectField(TEXT("after"))->SetBoolField(TEXT("identification_recorded"),false);
    TestFalse(TEXT("bank transfer cannot mutate identification initialization"),ValidateJson(*Changed,Error));
    TestEqual(TEXT("bank ledger counts all transfer attempts"),Revision(*F.World),6);
    Changed=AATownLedgerTests::Copy(Proof);Row=Changed->GetArrayField(TEXT("rows"))[4]->AsObject();
    Row->GetObjectField(TEXT("after"))->SetNumberField(TEXT("bank"),Row->GetObjectField(TEXT("after"))->GetNumberField(TEXT("bank"))+1);
    TestFalse(TEXT("bank transfer cannot create one copper"),ValidateJson(*Changed,Error));
    UWorld* OtherWorld=UWorld::CreateWorld(EWorldType::Game,false);
    if(TestNotNull(TEXT("second world surface"),OtherWorld))
    {
        OtherWorld->SetGameInstance(F.Instance);
        TestEqual(TEXT("same GameInstance ledger survives a world change"),Revision(*OtherWorld),6);
        OtherWorld->DestroyWorld(false);
    }
    Begin(*F.World);TestEqual(TEXT("explicit new session resets ledger"),Revision(*F.World),0);
    TestTrue(TEXT("empty enabled session validates final dismissal with no transactions"),ValidateJson(*CaptureJson(*F.World),Error));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalInnLedger,"AAOriginal.WAD.Town.PaidInnLedger",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalInnLedger::RunTest(const FString& Parameters)
{
    using namespace NativeWadTownLedger;
    AATownLedgerTests::FFixture F;if(!F.Valid()){return false;}
    // Declared fixture funds cover each source room once; not earned campaign proof.
    F.Travel->Quest.SetWalletCopper(3200);
    Begin(*F.World);
    const TArray<int32> Items=F.Player->GetCarriedItems();
    for(int32 Room=0;Room<4;++Room)
    {if(!TestTrue(TEXT("Each source room can be paid through production Inn action"),F.Player->RentWadRoom(Room))){return false;}}
    TestEqual(TEXT("Source paid rooms spend 200+1000+2000 copper"),F.Travel->Quest.GetWalletCopper(),int64(0));
    TestFalse(TEXT("Unaffordable suite refuses"),F.Player->RentWadRoom(3));
    TestFalse(TEXT("Invalid room refuses"),F.Player->RentWadRoom(4));
    TestTrue(TEXT("Inn retains all owned items"),Items==F.Player->GetCarriedItems());
    auto Proof=CaptureJson(*F.World);FString Error;
    TestTrue(TEXT("Paid Inn rows and refusals validate"),ValidateJson(*Proof,Error));
    TestEqual(TEXT("Inn recorder captures all six attempts"),Revision(*F.World),6);
    auto Changed=AATownLedgerTests::Copy(Proof);
    Changed->GetArrayField(TEXT("rows"))[1]->AsObject()->SetNumberField(TEXT("source_unit_price"),199);
    TestFalse(TEXT("One-copper Inn price substitution rejected"),ValidateJson(*Changed,Error));
    Changed=AATownLedgerTests::Copy(Proof);
    Changed->GetArrayField(TEXT("rows"))[2]->AsObject()->GetObjectField(TEXT("after"))->SetNumberField(TEXT("bank"),501);
    TestFalse(TEXT("Inn cannot create bank money"),ValidateJson(*Changed,Error));
    Changed=AATownLedgerTests::Copy(Proof);
    Changed->GetArrayField(TEXT("rows"))[4]->AsObject()->SetBoolField(TEXT("accepted"),true);
    TestFalse(TEXT("Unpaid suite cannot be reported accepted"),ValidateJson(*Changed,Error));
    return true;
}
#endif
