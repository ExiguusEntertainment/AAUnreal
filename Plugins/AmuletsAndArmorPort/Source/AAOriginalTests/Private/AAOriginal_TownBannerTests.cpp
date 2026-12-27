#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "NativeWadPlayer.h"
#include "../../AAOriginal/Private/NativeWadCheckpoint.h"
#include "../../AAOriginal/Private/NativeWadTown.h"

namespace WadTownBannerTests
{
    struct FFixture
    {
        UGameInstance* Instance = nullptr;
        UWorld* World = nullptr;
        UNativeWadTravelState* Travel = nullptr;
        ANativeWadPlayer* Player = nullptr;
        ANativeWadTownHUD* HUD = nullptr;

        FFixture()
        {
            Instance = NewObject<UGameInstance>(GEngine);
            Instance->InitializeStandalone();
            World = Instance->GetWorld();
            if (!World) { return; }
            World->URL = FURL(nullptr, TEXT("/Game/Maps/WadTown?game=/Script/AAOriginal.NativeWadTownGameMode?WadCreated=0?WadXP=0?WadReady=-1?WadItems=?WadReview"), TRAVEL_Absolute);
            if (!World->SetGameMode(World->URL)) { return; }
            Travel = Instance->GetSubsystem<UNativeWadTravelState>();
            auto* Data = static_cast<UNativeWadTownData*>(LoadObject<UObject>(nullptr, TEXT("/Game/Maps/WadTown_Assets/Town/TownData.TownData")));
            auto* ContentClass = FindObject<UClass>(nullptr, TEXT("/Script/AAOriginal.NativeWadTownContent"));
            auto* HUDClass = FindObject<UClass>(nullptr, TEXT("/Script/AAOriginal.NativeWadTownHUD"));
            if (!Data || !Travel || !ContentClass || !HUDClass) { return; }
            auto* Content = static_cast<ANativeWadTownContent*>(World->SpawnActor(ContentClass));
            if (!Content) { return; }
            Content->Data = Data;
            auto* PC = World->SpawnActor<APlayerController>();
            Player = World->SpawnActor<ANativeWadPlayer>();
            if (!PC || !Player) { return; }
            World->AddController(PC);
            PC->Possess(Player);
            Player->DispatchBeginPlay();
            FActorSpawnParameters Params;
            Params.Owner = PC;
            HUD = static_cast<ANativeWadTownHUD*>(World->SpawnActor<AHUD>(HUDClass, FTransform::Identity, Params));
            if (HUD) { HUD->PostInitializeComponents(); }
        }
        ~FFixture()
        {
            Instance->Shutdown();
            if (World) { GEngine->DestroyWorldContext(World); World->DestroyWorld(false); }
        }
        bool Start(int32 Class) const { return HUD && Player->ChooseWadClass(Class); }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalTownHelp, "AAOriginal.WAD.Interface.TownNewCharacterHelp",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAAOriginalTownHelp::RunTest(const FString&)
{
    for (const int32 Class : {NativeWadRules::PriestClass, NativeWadRules::MageClass, NativeWadRules::CitizenClass})
    {
        WadTownBannerTests::FFixture F;
        if (!TestTrue(TEXT("Create a new character in the native town"), F.Start(Class))) { return false; }
        const auto School = NativeWadRules::SchoolForClass(Class);
        const int32 Spell = School == NativeWadRules::ESpellSchool::Cleric ? 300 : School == NativeWadRules::ESpellSchool::Mage ? 100 : 202;
        for (int32 Page = 0; Page < 23; ++Page)
        {
            TestTrue(TEXT("Intro page has the original bitmap"), F.Travel->JournalPages.FindRef(Page).IsValid());
        }
        TestTrue(TEXT("Spell index and first school spell are readable"),
            F.Travel->JournalPages.FindRef(99).IsValid() && F.Travel->JournalPages.FindRef(Spell).IsValid());
        F.HUD->OpenNewCharacterHelp();
        TestEqual(TEXT("Welcome opens journal"), F.HUD->GetOpenBanner(), FName(TEXT("Journal")));
        TestEqual(TEXT("First page is page zero"), F.HUD->GetJournalPageId(), 0);
        F.HUD->ClickTownPoint({300,132}, false);
        F.HUD->OpenNewCharacterHelp();
        TestEqual(TEXT("Next page does not reset every frame"), F.HUD->GetJournalPageId(), 1);
        F.HUD->ClickTownPoint({309,8}, false);
        F.HUD->OpenNewCharacterHelp();
        TestTrue(TEXT("Dismissed help stays closed"), F.HUD->GetOpenBanner().IsNone());
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalTownPanels, "AAOriginal.WAD.Interface.TownPanelsAndRunes",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAAOriginalTownPanels::RunTest(const FString&)
{
    WadTownBannerTests::FFixture F;
    if (!TestTrue(TEXT("New priest"), F.Start(NativeWadRules::PriestClass))) { return false; }
    auto Click = [&](double X, double Y) { F.HUD->ClickTownPoint({X,Y}, false); };
    F.HUD->OpenNewCharacterHelp();
    Click(73,22);
    TestTrue(TEXT("Inn greeting"), F.Player->GetInteractionMessage().Contains(TEXT("inn")));
    const int64 Money = F.Travel->Quest.GetWalletCopper();
    const int32 Quest = F.Travel->Quest.Selected;
    const struct { double X, Y; const TCHAR* Name; } Pages[] = {
        {12,161,TEXT("Inventory")}, {29,161,TEXT("Equipment")}, {46,161,TEXT("Statistics")},
        {12,175,TEXT("Options")}, {46,175,TEXT("Finances")}, {12,189,TEXT("Ammo")},
        {29,189,TEXT("Notes")}, {46,189,TEXT("Journal")}
    };
    for (const auto& Page : Pages)
    {
        Click(Page.X, Page.Y);
        TestEqual(TEXT("Lower banner selects the matching page"), F.HUD->GetOpenBanner(), FName(Page.Name));
    }
    Click(249,188);
    TestTrue(TEXT("Empty spell gives feedback"), F.Player->GetInteractionMessage().Contains(TEXT("runes")));
    const int32 Mana = F.Player->GetMana();
    Click(272,175);
    Click(289,175);
    TestEqual(TEXT("Enter Rejuvenate while the journal is open"), F.Player->GetRunes(), FString(TEXT("45")));
    TestEqual(TEXT("Charge for each rune once"), F.Player->GetMana(), Mana-50);
    Click(249,188);
    const int32 Cost = F.Player->GetSuccessfulCasts() ? NativeWadRules::RejuvenateCost : NativeWadRules::RejuvenateCost/2;
    TestEqual(TEXT("One actual spell resolution charges the rolled cost"), F.Player->GetMana(), Mana-50-Cost);
    TestEqual(TEXT("Casting leaves the quest selection alone"), F.Travel->Quest.Selected, Quest);
    TestEqual(TEXT("Casting cannot buy a room"), F.Travel->Quest.GetWalletCopper(), Money);
    TestEqual(TEXT("Journal stays open"), F.HUD->GetOpenBanner(), FName(TEXT("Journal")));
    Click(201,10);
    Click(174,22);
    TestTrue(TEXT("Bank still opens after returning from the Inn"), F.Player->GetInteractionMessage().Contains(TEXT("bank")));
    TestEqual(TEXT("Bank opens the bag"), F.HUD->GetOpenBanner(), FName(TEXT("Inventory")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalTownShiftSale, "AAOriginal.WAD.Inventory.TownShiftSale",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAAOriginalTownShiftSale::RunTest(const FString&)
{
    WadTownBannerTests::FFixture F;
    if (!TestTrue(TEXT("Start a priest"), F.Start(NativeWadRules::PriestClass))) { return false; }
    F.Player->CollectItem(801);
    F.Player->StoreMouseHandInInventory();
    auto Slot = F.Player->GetCarriedItems().Find(801);
    if (Slot == INDEX_NONE) { return false; }
    const int32 Count = F.Player->GetItemCount(801);
    const int64 Wallet = F.Travel->Quest.GetWalletCopper();
    F.HUD->ClickTownPoint({174,22}, false);
    auto Position = F.HUD->ServiceBagItemCenter(Slot);
    if (!TestTrue(TEXT("Actual potion footprint is visible"), Position.X > 209)) { return false; }
    F.HUD->ClickTownPoint(Position, true);
    TestEqual(TEXT("Bank refuses a potion"), F.Player->GetItemCount(801), Count);
    TestEqual(TEXT("Bank pays nothing"), F.Travel->Quest.GetWalletCopper(), Wallet);
    TestEqual(TEXT("No accidental pickup"), F.Player->GetMouseHandItem(), 0);
    const auto Stock = F.HUD->ServiceStockItemCenter(400);
    TestEqual(TEXT("Bank eye targets a stock ring"), F.HUD->InspectStock(Stock), 400);
    TestEqual(TEXT("Eye outside stock has no target"), F.HUD->InspectStock({9,81}), INDEX_NONE);
    F.HUD->ClickTownPoint({201,10}, false);
    F.HUD->ClickTownPoint({126,22}, false);
    F.HUD->ClickTownPoint(Position, true);
    TestEqual(TEXT("Store purchases one potion"), F.Player->GetItemCount(801), Count-1);
    TestEqual(TEXT("Exactly one resale payment"), F.Travel->Quest.GetWalletCopper(), Wallet+100);
    TestEqual(TEXT("Sale keeps hand empty"), F.Player->GetMouseHandItem(), 0);
    F.HUD->ClickTownPoint({201,10}, false);
    F.HUD->ClickTownPoint({174,22}, false);
    const int32 Rings = F.Player->GetItemCount(400);
    if (!TestTrue(TEXT("Collect a Water Walk ring"), F.Player->CollectItem(400))) { return false; }
    F.Player->StoreMouseHandInInventory();
    Position = F.HUD->ServiceBagItemCenter(F.Player->GetCarriedItems().FindLast(400));
    if (!TestTrue(TEXT("Ring is in the open bag"), Position.X > 209)) { return false; }
    F.HUD->ClickTownPoint(Position, true);
    const int64 FinalWallet = F.Travel->Quest.GetWalletCopper();
    TestEqual(TEXT("Bank buys the ring"), F.Player->GetItemCount(400), Rings);
    TestTrue(TEXT("Proceeds go to the purse"), FinalWallet > Wallet+100 && F.Travel->Quest.BankCopper == 0);

    const FString SaveSlot = TEXT("TownTrades-") + FGuid::NewGuid().ToString();
    ON_SCOPE_EXIT { UGameplayStatics::DeleteGameInSlot(SaveSlot,0); };
    if (!TestTrue(TEXT("Save after the two sales"), F.Player->SaveWadCheckpoint(SaveSlot))) { return false; }
    auto* PC = F.Player->GetController<APlayerController>();
    F.Player->Destroy();
    F.World->URL.AddOption(*FString::Printf(TEXT("WadLoad=%s"), *SaveSlot));
    F.Player = F.World->SpawnActor<ANativeWadPlayer>();
    if (!PC || !F.Player) { return false; }
    PC->Possess(F.Player);
    F.Player->DispatchBeginPlay();
    F.Player->Tick(0.f);
    TestTrue(TEXT("Disk checkpoint restores"), F.Player->HasRestoredWadCheckpoint());
    TestEqual(TEXT("Sale proceeds survive exactly once"), F.Travel->Quest.GetWalletCopper(), FinalWallet);
    TestEqual(TEXT("Sold potion remains gone"), F.Player->GetItemCount(801), Count-1);
    TestEqual(TEXT("Sold ring remains gone"), F.Player->GetItemCount(400), Rings);
    TestTrue(TEXT("New-character journal survives save"), F.Travel->JournalPages.Contains(0) && F.Travel->JournalPages.Contains(300));
    return true;
}
