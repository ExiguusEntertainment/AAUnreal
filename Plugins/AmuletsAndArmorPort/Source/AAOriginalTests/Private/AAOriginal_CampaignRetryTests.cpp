#include "Misc/AutomationTest.h"
#include "../../AAOriginal/Private/NativeWadCampaignRetry.h"
#include "../../AAOriginal/Private/NativeWadCheckpoint.h"
#include "Components/InputComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Json.h"
#include "NativeWadEncounter.h"
#include "NativeWadBagLayout.h"
#include "NativeWadLevel.h"
#include "NativeWadPlayer.h"
#include "UObject/UnrealType.h"

#if WITH_DEV_AUTOMATION_TESTS
namespace AAOriginalCampaignRetryTests
{
    NativeWadCampaignRetry::FObservation Observation()
    {
        NativeWadCampaignRetry::FObservation Result;
        Result.Identity.World = 1; Result.Identity.Pawn = 2; Result.Identity.Quest = 2;
        Result.Identity.Run = 3; Result.Identity.Map = 153; Result.Identity.ResumeMap = 153;
        Result.RoutePoint = 10; Result.bReadyForSpace = true; Result.bRecoverySupported = true;
        Result.Ownership.Items = {309, 37569}; Result.Ownership.Objects = {{309, 0, false}, {37569, 407, true}};
        Result.Ownership.Ammo.Init(0, 7); Result.Ownership.Wallet = 1000; Result.Ownership.Bank = 50;
        Result.Ownership.Experience = 99; return Result;
    }
    void LoseOwners(NativeWadCampaignRetry::FObservation& Value)
    { Value.Ownership.Items.SetNum(1); Value.Ownership.Objects.SetNum(1); Value.Ownership.Wallet = 0; }
    bool Cycle(NativeWadCampaignRetry::FPolicy& Policy, NativeWadCampaignRetry::FObservation& Value, double Start, FString& Error)
    {
        using namespace NativeWadCampaignRetry;
        Value.bDefeated = false; Value.Now = Start;
        if (Policy.Tick(Value).Action != EAction::Continue) { return false; }
        Value.bDefeated = true; Value.Now += 0.1;
        if (Policy.Tick(Value).Action != EAction::Wait) { return false; }
        Value.Now += 0.3;
        if (Policy.Tick(Value).Action != EAction::PressSpace) { return false; }
        Value.Now += 0.1; Value.bDefeated = false;
        if (Policy.Tick(Value).Action != EAction::RestartSameMap) { return false; }
        return Policy.MarkRecoveryComplete(Value, Error);
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalCampaignRetryOwnership, "AAOriginal.WAD.Campaign.RetryOwnership",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAAOriginalCampaignRetryOwnership::RunTest(const FString& Parameters)
{
    using namespace NativeWadCampaignRetry;
    auto Before = AAOriginalCampaignRetryTests::Observation(); auto After = Before;
    AAOriginalCampaignRetryTests::LoseOwners(After); FString Error;
    TestTrue(TEXT("Actual source loss can remove full packed owners and wallet while retaining rune and bank"),
        ValidateDefeatOwnership(Before.Ownership, After.Ownership, Error));
    auto Bad = Before.Ownership; Bad.Objects[1].AccessoryData = 408;
    TestFalse(TEXT("A retained full type cannot silently change accessory identity"), ValidateDefeatOwnership(Before.Ownership, Bad, Error));
    Bad = Before.Ownership; Bad.Items[1] &= 0xfff; Bad.Objects[1].Type = uint16(Bad.Items[1]);
    TestFalse(TEXT("Packed item owners cannot be flattened to base art identity"), ValidateDefeatOwnership(Before.Ownership, Bad, Error));
    Bad = After.Ownership; Bad.Items.Reset(); Bad.Objects.Reset();
    TestFalse(TEXT("Rune ownership must survive actual defeat"), ValidateDefeatOwnership(Before.Ownership, Bad, Error));
    Bad = After.Ownership; ++Bad.Bank;
    TestFalse(TEXT("Defeat cannot change bank"), ValidateDefeatOwnership(Before.Ownership, Bad, Error));
    Bad = After.Ownership; Bad.Ammo[6] = 1;
    TestFalse(TEXT("Defeat cannot create ammunition"), ValidateDefeatOwnership(Before.Ownership, Bad, Error));
    Bad = After.Ownership; Bad.Wallet = Before.Ownership.Wallet + 1;
    TestFalse(TEXT("Defeat cannot create money"), ValidateDefeatOwnership(Before.Ownership, Bad, Error));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalCampaignRetryRowCap, "AAOriginal.WAD.Campaign.RetryRowCap",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAAOriginalCampaignRetryRowCap::RunTest(const FString&)
{
    using namespace NativeWadCampaignRetry;
    NativeWadCampaignRetry::FEvent Event;
    // L12 had six type 362 owners but only five actual drops. Give the
    // overflow copy distinct metadata so a wrong copy cannot pass by count.
    Event.Before.Items = {309, 362, 362, 362, 362, 362, 362, 201, 955};
    Event.Before.Objects = {{309}, {362}, {362, 7, true}, {362}, {362, 9, true},
                            {362}, {362}, {201}, {955}};
    Event.Before.Ammo.Init(0, 7);
    Event.AfterDefeat.Items = {309, 955};
    Event.AfterDefeat.Objects = {{309}, {955}};
    Event.AfterDefeat.Ammo.Init(0, 7);
    TArray<FWadBagPlacement> Bag;
    Bag.SetNum(Event.Before.Items.Num());
    for (int32 Slot = 1; Slot <= 4; ++Slot) { Bag[Slot].Leader = 1; }
    Bag[5].Leader = 5; // Separate stack. Slot 6 is off the page.
    TArray<FWadCarriedObjectData> Drops{{201}, {362}, {362}, {362}, {362, 7, true}, {362}, {101}};
    TArray<FWadCarriedObjectData> Actual = Event.Before.Objects;
    Actual.RemoveAt(4);
    Actual.Swap(1, 7);
    FString Error;
    const auto Accept = [&]() { return ValidateRecoveryObjects(Event, Bag, Drops, Actual, Error); };
    TestTrue(TEXT("All retained and recoverable owners match across multiple rows"), Accept());
    Actual.Add({362, 9, true});
    TestFalse(TEXT("Destroyed overflow cannot be granted back"), Accept());
    Actual.Pop();
    Actual.RemoveAt(2);
    TestFalse(TEXT("Losing a recoverable copy still fails"), Accept());
    Actual.Add({362, 9, true});
    TestFalse(TEXT("Substituting overflow accessory data fails"), Accept());
    Actual.Last() = {362, 7, true};
    Drops[4] = {362, 9, true};
    TestFalse(TEXT("The selected accessory must have physically dropped"), Accept());
    Drops[4] = {362, 7, true};
    Drops.Add({362});
    TestFalse(TEXT("An extra physical copy is rejected"), Accept());
    Drops.Pop();
    Drops.RemoveAt(1);
    TestFalse(TEXT("A missing physical copy cannot be counted as overflow"), Accept());
    Drops.Add({362});
    Bag[4].Leader = 4;
    TestFalse(TEXT("Three copies plus separate stacks cannot explain any lost copy"), Accept());
    Bag[4].Leader = 1;
    TestTrue(TEXT("The unmodified witness still passes"), Accept());
    Actual.RemoveSingle({201});
    TestFalse(TEXT("An uncapped weapon remains mandatory"), Accept());
    Actual.Add({201});
    Event.AfterDefeat = Event.Before;
    Drops.Reset();
    TestFalse(TEXT("Failed placement cannot excuse lost retained copies"), Accept());
    Actual.Add({362, 9, true});
    TestTrue(TEXT("Fully retained rows require the original owners"), Accept());
    Bag.Pop();
    TestFalse(TEXT("Missing placement data never qualifies"), Accept());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalCampaignRetryLifecycle, "AAOriginal.WAD.Campaign.RetryLifecycle",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAAOriginalCampaignRetryLifecycle::RunTest(const FString& Parameters)
{
    using namespace NativeWadCampaignRetry;
    FPolicy Policy; auto Value = AAOriginalCampaignRetryTests::Observation();
    TestTrue(TEXT("Living zero HP Death Ward state is not inferred to be a death"), Policy.Tick(Value).Action == EAction::Continue);
    Value.bDefeated = true; Value.Now = 1; AAOriginalCampaignRetryTests::LoseOwners(Value);
    TestTrue(TEXT("Real defeat pauses normal navigation"), Policy.Tick(Value).Action == EAction::Wait);
    Value.Now = 1.3; Value.bReadyForSpace = false;
    TestTrue(TEXT("Space waits for native controller readiness"), Policy.Tick(Value).Action == EAction::Wait);
    Value.bReadyForSpace = true;
    TestTrue(TEXT("Supported actual ownership loss permits one ordinary Space request"), Policy.Tick(Value).Action == EAction::PressSpace);
    Value.Now = 1.4;
    TestTrue(TEXT("Held defeat cannot spam Space every frame"), Policy.Tick(Value).Action == EAction::Wait);
    Value.bDefeated = false;
    TestTrue(TEXT("Observed same-world revival requests one route restart"), Policy.Tick(Value).Action == EAction::RestartSameMap);
    TestEqual(TEXT("Only one real defeat event is declared"), Policy.GetEvents().Num(), 1);
    FString Error;
    TestFalse(TEXT("Final report rejects a revived but unrecovered attempt"), ValidateJson(*Policy.Describe(true), Error, true));
    Value.Ownership.Items.Add(37569); Value.Ownership.Objects.Add({37569, 407, true});
    TestTrue(TEXT("Exact original owner can be recovered normally without restoring lost money"), Policy.MarkRecoveryComplete(Value, Error));
    TestTrue(TEXT("Complete bounded ledger validates"), ValidateJson(*Policy.Describe(false), Error, true));
    TestTrue(TEXT("Recovery itself does not append a second map visit or another restart"), Policy.Tick(Value).Action == EAction::Continue);
    FPolicy Unsupported; Value = AAOriginalCampaignRetryTests::Observation(); Unsupported.Tick(Value);
    Value.bDefeated = true; Value.bRecoverySupported = false; Value.Now = 1;
    TestTrue(TEXT("Unsupported changed puzzle/recovery route stops rather than reloads"), Unsupported.Tick(Value).Action == EAction::Stop);
    TestEqual(TEXT("Unsupported defeat still leaves an audit event"), Unsupported.GetEvents().Num(), 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalCampaignRetryLimits, "AAOriginal.WAD.Campaign.RetryLimitsAndContinuity",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAAOriginalCampaignRetryLimits::RunTest(const FString& Parameters)
{
    using namespace NativeWadCampaignRetry;
    TestTrue(TEXT("First defeat is not progress"), ClassifyProgress(INDEX_NONE, 10) == EProgress::FirstDefeat);
    TestTrue(TEXT("Same or earlier pending point is no progress"), ClassifyProgress(10, 9) == EProgress::NoProgress);
    TestTrue(TEXT("Only a later authored pending point advances"), ClassifyProgress(10, 11) == EProgress::Advanced);
    FString Error; FLimits Limits; Limits.ConsecutiveNoProgress = 1;
    FPolicy Policy(Limits); auto Value = AAOriginalCampaignRetryTests::Observation();
    TestTrue(TEXT("First supported revival and completed recovery"), AAOriginalCampaignRetryTests::Cycle(Policy, Value, 0, Error));
    TestTrue(TEXT("One no-progress retry is permitted within bounds"), AAOriginalCampaignRetryTests::Cycle(Policy, Value, 1, Error));
    Value.Now = 2; Policy.Tick(Value); Value.bDefeated = true; Value.Now = 2.1;
    TestTrue(TEXT("Repeated same-point deaths stop at the declared no-progress limit"), Policy.Tick(Value).Action == EAction::Stop);
    FPolicy Total; Value = AAOriginalCampaignRetryTests::Observation();
    for (int32 Index = 0; Index < 3; ++Index)
    { Value.RoutePoint = 10 + Index; TestTrue(TEXT("Three progressing defeats are permitted"), AAOriginalCampaignRetryTests::Cycle(Total, Value, Index, Error)); }
    Value.Now = 4; Total.Tick(Value); Value.bDefeated = true; Value.Now = 4.1; Value.RoutePoint = 20;
    TestTrue(TEXT("Fourth real defeat cannot become a retry"), Total.Tick(Value).Action == EAction::Stop);
    FPolicy Changed; Value = AAOriginalCampaignRetryTests::Observation(); Changed.Tick(Value);
    Value.bDefeated = true; Value.Now = 1; Changed.Tick(Value); Value.Now = 1.4; ++Value.Identity.World;
    TestTrue(TEXT("Checkpoint/world replacement cannot count as same-world revival"), Changed.Tick(Value).Action == EAction::Stop);
    FPolicy Timeout; Value = AAOriginalCampaignRetryTests::Observation(); Timeout.Tick(Value);
    Value.bDefeated = true; Value.Now = 1; Timeout.Tick(Value); Value.Now = 6;
    TestTrue(TEXT("Blocked entrance cannot wait indefinitely"), Timeout.Tick(Value).Action == EAction::Stop);
    FPolicy NoWitness; Value = AAOriginalCampaignRetryTests::Observation(); Value.bDefeated = true;
    TestTrue(TEXT("Attaching after death cannot invent the pre-death ownership witness"), NoWitness.Tick(Value).Action == EAction::Stop);
    FLimits QuestLimit; QuestLimit.DefeatsPerQuest = 1; FPolicy QuestBound(QuestLimit);
    Value = AAOriginalCampaignRetryTests::Observation();
    TestTrue(TEXT("First quest defeat can recover"), AAOriginalCampaignRetryTests::Cycle(QuestBound,Value,0,Error));
    ++Value.Identity.Run; Value.Now = 1; QuestBound.Tick(Value); Value.bDefeated = true; Value.Now = 1.1;
    TestTrue(TEXT("New run ordinal cannot erase the per-quest death budget"), QuestBound.Tick(Value).Action == EAction::Stop);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalCampaignRetryJson, "AAOriginal.WAD.Campaign.RetryAuditJson",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAAOriginalCampaignRetryJson::RunTest(const FString& Parameters)
{
    using namespace NativeWadCampaignRetry;
    FPolicy Policy; auto Value = AAOriginalCampaignRetryTests::Observation(); FString Error;
    if (!TestTrue(TEXT("Supported synthetic policy trace completes"), AAOriginalCampaignRetryTests::Cycle(Policy, Value, 0, Error))) { return false; }
    TestTrue(TEXT("Complete report validates"), ValidateJson(*Policy.Describe(false), Error, true));
    auto Bad = Policy.Describe(false); Bad->GetArrayField(TEXT("events"))[0]->AsObject()->SetNumberField(TEXT("progress"), int32(EProgress::Advanced));
    TestFalse(TEXT("Forged first-death route advancement is rejected"), ValidateJson(*Bad, Error, true));
    Bad = Policy.Describe(false); Bad->GetArrayField(TEXT("events"))[0]->AsObject()->SetNumberField(TEXT("resume_map"), 152);
    TestFalse(TEXT("Wrong resume map is rejected"), ValidateJson(*Bad, Error, true));
    Bad = Policy.Describe(false); Bad->GetArrayField(TEXT("events"))[0]->AsObject()->GetObjectField(TEXT("after_recovery"))->SetNumberField(TEXT("wallet"), 1001);
    TestFalse(TEXT("Recovery cannot inject extra currency"), ValidateJson(*Bad, Error, true));
    Bad = Policy.Describe(false); Bad->SetNumberField(TEXT("total_limit"), 4);
    TestFalse(TEXT("Report cannot enlarge the three-defeat limit"), ValidateJson(*Bad, Error, true));
    Bad = Policy.Describe(false); Bad->GetArrayField(TEXT("events"))[0]->AsObject()->SetStringField(TEXT("world"), TEXT("not a world"));
    TestFalse(TEXT("Malformed world identity is rejected"), ValidateJson(*Bad,Error,true));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalCampaignRetryRuntime, "AAOriginal.WAD.Campaign.RetryNormalSpaceRuntime",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAAOriginalCampaignRetryRuntime::RunTest(const FString& Parameters)
{
    using namespace NativeWadCampaignRetry;
    UGameInstance* Instance = NewObject<UGameInstance>(GEngine); Instance->InitializeStandalone(); UWorld* World = Instance->GetWorld();
    if (!World) { Instance->Shutdown(); return false; }
    struct FCleanupRetryWorld
    { UGameInstance* Instance; UWorld* World; ~FCleanupRetryWorld() { Instance->Shutdown(); GEngine->DestroyWorldContext(World); World->DestroyWorld(false); } } Cleanup{Instance, World};
    World->URL = FURL(nullptr, TEXT("/Game/Maps/L30?WadClass=4?WadCreated=1?WadRuneRules=1?WadReady=-1?WadItems=309")
        TEXT("?WadHealth=1000?WadMaxHealth=3000?WadMana=1000?WadMaxMana=3000?WadDefeated=0?WadFood=0?WadWater=0"), TRAVEL_Absolute);
    const FVector Origin(1000, 2000, 300); auto* Level = World->SpawnActor<ANativeWadLevel>(Origin, FRotator::ZeroRotator);
    const auto* Property = FindFProperty<FArrayProperty>(ANativeWadLevel::StaticClass(), TEXT("Sectors"));
    if (!Level || !Property) { return false; }
    auto& Sectors = *Property->ContainerPtrToValuePtr<TArray<FAAWadNativeSector>>(Level); auto& Sector = Sectors.AddDefaulted_GetRef();
    Sector.RepairedBoundaryPoints = {{-500,-500},{500,-500},{500,-500},{500,500},{500,500},{-500,500},{-500,500},{-500,-500}};
    Sector.Floor = NewObject<UStaticMeshComponent>(Level); Sector.Ceiling = NewObject<UStaticMeshComponent>(Level);
    Sector.Floor->SetupAttachment(Level->GetRootComponent()); Sector.Ceiling->SetupAttachment(Level->GetRootComponent());
    Sector.Ceiling->SetRelativeLocation(FVector(0,0,256)); Sector.Floor->RegisterComponent(); Sector.Ceiling->RegisterComponent(); Level->SetSectorFloorZ(0,0);
    auto* Player = World->SpawnActor<ANativeWadPlayer>(Origin + FVector(100,0,32), FRotator::ZeroRotator);
    auto* PC = World->SpawnActor<APlayerController>(); if (!Player || !PC) { return false; }
    World->AddController(PC); PC->Possess(Player); Player->DispatchBeginPlay();
    auto* Input = NewObject<UInputComponent>(Player); Player->SetupPlayerInputComponent(Input);
    const auto Press = [&](FKey Key)
    { for (const auto& Binding : Input->KeyBindings) { if (Binding.KeyEvent == IE_Pressed && Binding.Chord == FInputChord(Key)) { Binding.KeyDelegate.Execute(Key); return true; } } return false; };
    auto* TravelClass = FindObject<UClass>(nullptr, TEXT("/Script/AAOriginal.NativeWadTravelState"));
    auto* Travel = TravelClass ? static_cast<UNativeWadTravelState*>(Instance->GetSubsystemBase(TravelClass)) : nullptr;
    if (!Travel || !Player->CreateWadItemInMouseHandWithAccessoryData(362,407)) { AddError(TEXT("Retry fixture needs actual source item catalog")); return false; }
    Player->StoreMouseHandInInventory(); Travel->Quest.Active = 0; Travel->Quest.ResumeMaps.Add(0,30); Travel->Quest.BankCopper = 100;
    const FVector Entrance = Player->GetActorLocation(); FPolicy Policy;
    TestTrue(TEXT("Runtime adapter records live production ownership"), Policy.Tick(*World,*Player,30,0,12,true,0).Action == EAction::Continue);
    Player->SetActorLocation(Origin + FVector(150,0,32)); Player->ReceiveEncounterHit(MAX_int32);
    TestTrue(TEXT("Production defeat actually drops non-rune item"), Player->IsDefeated() && Player->GetItemCount(362) == 0);
    TestTrue(TEXT("Runtime policy declares real death before Space"), Policy.Tick(*World,*Player,30,0,12,true,1).Action == EAction::Wait);
    TestTrue(TEXT("Runtime policy requests ordinary Space"), Policy.Tick(*World,*Player,30,0,12,true,1.3).Action == EAction::PressSpace);
    if (!TestTrue(TEXT("Actual Space pressed binding executes"), Press(EKeys::SpaceBar))) { return false; }
    TestTrue(TEXT("Space press alone does not revive"),Player->IsDefeated());
    bool Released=false;
    for(const auto& Binding:Input->KeyBindings)
    {if(Binding.KeyEvent==IE_Released&&Binding.Chord==FInputChord(EKeys::SpaceBar)){Binding.KeyDelegate.Execute(EKeys::SpaceBar);Released=true;break;}}
    if(!TestTrue(TEXT("Actual Space release binding executes"),Released)){return false;}
    TestTrue(TEXT("Production revival keeps same map and returns to entrance"), !Player->IsDefeated() && FVector2D(Player->GetActorLocation()).Equals(FVector2D(Entrance),0.01));
    TestEqual(TEXT("Ordinary revival restores production maximum health"),Player->GetHealth(),Player->GetMaxHealth());
    TestEqual(TEXT("Ordinary revival restores production half maximum mana"),Player->GetMana(),Player->GetMaxMana()/2);
    TestTrue(TEXT("Policy independently observes actual revival"), Policy.Tick(*World,*Player,30,0,12,true,1.4).Action == EAction::RestartSameMap);
    ANativeWadPickup* Dropped = nullptr;
    for (TActorIterator<ANativeWadPickup> It(World); It; ++It) { if (It->IsDropped() && It->GetItemType() == 362) { Dropped = *It; break; } }
    if (!TestNotNull(TEXT("Original defeat emitted real collectible actor"), Dropped)) { return false; }
    PC->SetControlRotation((Dropped->GetActorLocation() - Player->GetPawnViewLocation()).Rotation());
    if (!TestTrue(TEXT("Normal E binding recovers nearby actual source item"), Press(EKeys::E))) { return false; }
    TestTrue(TEXT("Recovered actor is consumed and inventory owns one potion"), Dropped->IsActorBeingDestroyed() && Player->GetItemCount(362) == 1);
    FString Error;
    TestTrue(TEXT("Actual normal revival/recovery validates unchanged pending route point"), Policy.MarkRecoveryComplete(*World,*Player,30,0,12,1.5,Error));
    Publish(*World,Policy,false); auto Json = CaptureJson(*World);
    TestTrue(TEXT("Registry exposes completed source ownership/revival witness"), Json.IsValid() && ValidateJson(*Json,Error,true));
    UWorld* Arrival=UWorld::CreateWorld(EWorldType::Game,false);
    if(TestNotNull(TEXT("new Town world surface"),Arrival))
    {
        Arrival->SetGameInstance(Instance);const auto Carried=CaptureJson(*Arrival);
        TestTrue(TEXT("first Town arrival sees same GameInstance retry audit before controller publishes again"),Carried.IsValid()&&ValidateJson(*Carried,Error,true)
            &&Carried->GetArrayField(TEXT("events")).Num()==1);
        Arrival->DestroyWorld(false);
    }
    const auto* Metadata = Player->GetCarriedObjectData(Player->GetCarriedItems().Find(362));
    TestTrue(TEXT("Real death and E recovery preserve per-object accessory407"), Metadata && Metadata->bAccessoryDataRecorded && Metadata->AccessoryData == 407);
    return true;
}
#endif
