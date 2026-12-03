#include "Misc/AutomationTest.h"
#include "Misc/OutputDeviceNull.h"
#include "Components/BoxComponent.h"
#include "Components/InputComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "NativeWadPlayer.h"
#include "NativeWadRules.h"
#include "../../AAOriginal/Private/NativeWadCheckpoint.h"
#include "../../AAOriginal/Private/NativeWadItemSource.h"

namespace AAUtilityItemTests
{
    struct FFixture
    {
        UGameInstance* Instance = nullptr;
        UWorld* World = nullptr;
        ANativeWadPlayer* Player = nullptr;
        UInputComponent* Input = nullptr;
        FFixture()
        {
            Instance = NewObject<UGameInstance>(GEngine);
            Instance->InitializeStandalone();
            World = Instance->GetWorld();
            if (!World) { return; }
            World->URL = FURL(nullptr, TEXT("/Game/Maps/L30?WadCreated=1?WadRuneRules=1?WadClass=2?WadLevel=100")
                TEXT("?WadAttributes=100,100,100,100,100,100?WadMaxHealth=30000?WadHealth=10000")
                TEXT("?WadMaxMana=30000?WadMana=30000?WadFood=0?WadWater=0?WadReady=-1?WadItems=300"), TRAVEL_Absolute);
            Player = World->SpawnActor<ANativeWadPlayer>(FVector(0,0,64), FRotator::ZeroRotator);
            auto* Controller = World->SpawnActor<APlayerController>();
            if (!Player || !Controller) { return; }
            World->AddController(Controller);
            Controller->Possess(Player);
            Player->DispatchBeginPlay();
            Player->InitializeItemIdentification(false);
            Input = NewObject<UInputComponent>(Player);
            Player->SetupPlayerInputComponent(Input);
        }
        ~FFixture()
        {
            if (Instance) { Instance->Shutdown(); }
            if (World) { GEngine->DestroyWorldContext(World); World->DestroyWorld(false); }
        }
        bool Valid() const { return Player && Input; }
        bool Press(FKey Key) const
        {
            for (const auto& Binding : Input->KeyBindings)
            {
                if (Binding.KeyEvent == IE_Pressed && Binding.Chord == FInputChord(Key))
                { Binding.KeyDelegate.Execute(Key); return true; }
            }
            return false;
        }
        bool Ready(int32 Type) const
        {
            if (!Press(EKeys::I)) { return false; }
            Player->StoreMouseHandInInventory();
            const int32 Slot = Player->GetCarriedItems().Find(Type);
            if (Slot == INDEX_NONE) { return false; }
            Player->ClickInventorySlot(Slot);
            Player->ClickInventorySlot(INDEX_NONE);
            return Press(EKeys::I) && Player->GetReadyItem() == Type;
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalUtilityItemSource, "AAOriginal.WAD.Items.UtilitySource",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAAOriginalUtilityItemSource::RunTest(const FString& Parameters)
{
    TMap<int32, FWadAuthoredItem> Items;
    FOutputDeviceNull Output;
    if (!TestTrue(TEXT("Read original utility item descriptors"), ReadWadAuthoredItems({117,143,359,369,384,401,954,956,4092}, Items, Output))) { return false; }
    TestTrue(TEXT("Thieving is usable and retained, with original class restrictions"),
        Items[143].Details.bUsable && Items[143].Details.bThieving && !Items[143].Details.bConsumed
        && Items[143].Details.UsableClasses == (NativeWadRules::ClassFlag(NativeWadRules::RogueClass)
            | NativeWadRules::ClassFlag(NativeWadRules::MagicianClass) | NativeWadRules::ClassFlag(NativeWadRules::MercenaryClass)));
    TestEqual(TEXT("Earthquake uses 300 source ticks"), Items[359].Details.EarthquakeTicks, 300);
    TestEqual(TEXT("Experience scroll awards 1500 XP"), Items[369].Details.Experience, 1500);
    TestEqual(TEXT("Blink scroll uses 600 source units"), Items[384].Details.BlinkDistance, 600);
    TestEqual(TEXT("Water breathing retains its original equipment owner"), Items[401].Details.Status, int32(NativeWadRules::WaterBreathingStatus));
    TestEqual(TEXT("The source chest GET contains one hundred gold"), Items[117].Details.GetCoinCopper, 10000);
    TestEqual(TEXT("The source USA object GET contains one hundred copper"), Items[4092].Details.GetCoinCopper, 100);
    for (int32 Type : {359,369,384})
    { TestTrue(TEXT("Original utility scroll USE is recognized, consumed and identified"), Items[Type].Details.bUsable && Items[Type].Details.bConsumed && Items[Type].Details.bIdentifyOnUse); }
    TestEqual(TEXT("Defense Orb retains its distinct guarded raw READY cost"), Items[954].Details.ReadyHealth, -300);
    TestEqual(TEXT("Destruction Orb raw READY cost"), Items[956].Details.ReadyHealth, -500);
    TestTrue(TEXT("Destruction Orb USE costs health without destroying the quest object"),
        Items[956].Details.bUsable && Items[956].Details.Health == -5000 && !Items[956].Details.bConsumed);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalUtilityScrollUse, "AAOriginal.WAD.Gameplay.UtilityScrollUse",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAAOriginalUtilityScrollUse::RunTest(const FString& Parameters)
{
    using namespace AAUtilityItemTests;
    FFixture Fixture;
    if (!Fixture.Valid()) { return false; }
    auto* Player = Fixture.Player;
    Player->CollectItem(369); Player->CollectItem(369);
    if (!TestTrue(TEXT("Ready experience scroll normally"), Fixture.Ready(369))) { return false; }
    const int32 XP = Player->GetExperience();
    Fixture.Press(EKeys::LeftControl);
    TestEqual(TEXT("USE awards exactly the authored XP"), Player->GetExperience(), XP + 1500);
    TestEqual(TEXT("USE consumes the exact readied scroll once"), Player->GetItemCount(369), 1);
    TestTrue(TEXT("USE identifies the original scroll type"), Player->HasIdentifiedItemType(369));
    Player->CollectItem(359);
    if (!TestTrue(TEXT("Ready earthquake scroll normally"), Fixture.Ready(359))) { return false; }
    Fixture.Press(EKeys::LeftControl);
    TestTrue(TEXT("USE starts the real camera earthquake"), Player->IsWadEarthquakeActive());
    TestEqual(TEXT("Earthquake scroll consumed"), Player->GetItemCount(359), 0);
    Player->Tick(4.0f);
    TestTrue(TEXT("Earthquake lasts beyond four seconds"), Player->IsWadEarthquakeActive());
    Player->Tick(0.3f);
    TestFalse(TEXT("Earthquake ends at 300/70 seconds"), Player->IsWadEarthquakeActive());
    Player->CollectItem(384);
    if (!TestTrue(TEXT("Ready blink scroll normally"), Fixture.Ready(384))) { return false; }
    const FVector Before = Player->GetActorLocation();
    Fixture.Press(EKeys::LeftControl);
    TestTrue(TEXT("Actual blink moves 600 units without adding height"), Player->GetActorLocation().Equals(Before + FVector(600,0,0), 0.1));
    TestEqual(TEXT("Blink scroll consumed"), Player->GetItemCount(384), 0);
    auto* Wall = Fixture.World->SpawnActor<AActor>(Player->GetActorLocation() + FVector(200,0,0), FRotator::ZeroRotator);
    auto* Box = NewObject<UBoxComponent>(Wall);
    Wall->SetRootComponent(Box);
    Box->SetBoxExtent(FVector(5,200,200)); Box->SetCollisionProfileName(TEXT("BlockAll")); Box->RegisterComponent();
    Box->SetWorldLocation(Player->GetActorLocation() + FVector(200,0,0));
    Player->CollectItem(384);
    if (!Fixture.Ready(384)) { return false; }
    const double X = Player->GetActorLocation().X;
    Fixture.Press(EKeys::LeftControl);
    TestTrue(TEXT("Scroll Blink respects an intervening real collision wall"), Player->GetActorLocation().X > X && Player->GetActorLocation().X < X + 200);
    TestEqual(TEXT("A blocked/partial Blink still consumes its source scroll"), Player->GetItemCount(384), 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalDestructionOrbUse, "AAOriginal.WAD.Gameplay.DestructionOrbUse",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAAOriginalDestructionOrbUse::RunTest(const FString& Parameters)
{
    AAUtilityItemTests::FFixture Fixture;
    if (!Fixture.Valid()) { return false; }
    Fixture.Player->CollectItem(956);
    const int32 Health = Fixture.Player->GetHealth();
    if (!TestTrue(TEXT("Ready the earned-type Orb through normal inventory targets"), Fixture.Ready(956))) { return false; }
    TestEqual(TEXT("READY charges the original 500 raw health once"), Fixture.Player->GetHealth(), Health - 500);
    Fixture.Press(EKeys::LeftControl);
    TestEqual(TEXT("USE charges the original 5000 raw health"), Fixture.Player->GetHealth(), Health - 5500);
    TestEqual(TEXT("The quest Orb remains owned after USE"), Fixture.Player->GetItemCount(956), 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalGoldPouchGet, "AAOriginal.WAD.Gameplay.GoldPouchGet",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAAOriginalGoldPouchGet::RunTest(const FString& Parameters)
{
    AAUtilityItemTests::FFixture Fixture;
    if (!Fixture.Valid()) { return false; }
    auto* Travel = Fixture.Instance->GetSubsystem<UNativeWadTravelState>();
    if (!Travel) { return false; }
    const int32 Count = Fixture.Player->GetCarriedItems().Num();
    const int64 Before = Travel->Quest.GetWalletCopper();
    TestTrue(TEXT("Unrecorded gold pouch GET succeeds"), Fixture.Player->CollectItem(60));
    TestEqual(TEXT("Default gold pouch grants ten gold"), Travel->Quest.GetWalletCopper(), Before + 1000);
    TestTrue(TEXT("Recorded zero also means ten gold"), Fixture.Player->CollectItemWithAccessoryData(60,0));
    TestTrue(TEXT("Recorded gold quantity GET succeeds"), Fixture.Player->CollectItemWithAccessoryData(60,37));
    TestEqual(TEXT("AccData supplies gold denomination, not copper"), Travel->Quest.GetWalletCopper(), Before + 5700);
    TestEqual(TEXT("GET consumes pouches without adding carried objects"), Fixture.Player->GetCarriedItems().Num(), Count);
    TestTrue(TEXT("Treasure chest GET succeeds"), Fixture.Player->CollectItem(117));
    TestTrue(TEXT("USA token GET succeeds"), Fixture.Player->CollectItem(4092));
    TestEqual(TEXT("GET descriptors use the exact source coin denominations"), Travel->Quest.GetWalletCopper(), Before + 15800);
    TestEqual(TEXT("GET-only coin objects do not occupy inventory"), Fixture.Player->GetCarriedItems().Num(), Count);
    Travel->Quest.SetWalletCopper(FWadQuestProgress::WalletLimit - 999);
    TestFalse(TEXT("Purse overflow refuses the GET atomically"), Fixture.Player->CollectItem(60));
    TestEqual(TEXT("Refused GET does not alter purse"), Travel->Quest.GetWalletCopper(), FWadQuestProgress::WalletLimit - 999);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalWaterBreathingOwner, "AAOriginal.WAD.Gameplay.WaterBreathingOwner",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAAOriginalWaterBreathingOwner::RunTest(const FString& Parameters)
{
    AAUtilityItemTests::FFixture Fixture;
    if (!Fixture.Valid()) { return false; }
    Fixture.Player->CollectItem(401);
    Fixture.Press(EKeys::I);
    if (!TestTrue(TEXT("Take the ring through normal inventory ownership"), Fixture.Player->TakeInventoryItem(Fixture.Player->GetCarriedItems().Find(401)))) { return false; }
    Fixture.Player->ClickJewelrySlot(NativeWadRules::Ring1Slot);
    Fixture.Press(EKeys::I);
    TestTrue(TEXT("The ring occupies its original equipment target"), Fixture.Player->HasEquippedItem(401));
    TestEqual(TEXT("Wearing the ring installs water-breathing ownership"), Fixture.Player->GetStatusPower(NativeWadRules::WaterBreathingStatus), 1);
    Fixture.Press(EKeys::I);
    Fixture.Player->ClickJewelrySlot(NativeWadRules::Ring1Slot);
    Fixture.Player->StoreMouseHandInInventory();
    Fixture.Press(EKeys::I);
    TestEqual(TEXT("UNREADY removes only this water-breathing owner"), Fixture.Player->GetStatusPower(NativeWadRules::WaterBreathingStatus), 0);
    TestEqual(TEXT("The original persistent ring is retained"), Fixture.Player->GetItemCount(401), 1);
    // The supplied source only reads this effect for add/remove feedback. No
    // oxygen meter or drowning damage is invented to give the ring a new use.
    return true;
}
