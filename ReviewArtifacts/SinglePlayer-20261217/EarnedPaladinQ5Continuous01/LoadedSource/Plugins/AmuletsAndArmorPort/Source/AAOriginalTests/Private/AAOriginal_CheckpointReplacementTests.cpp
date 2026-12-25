#include "Misc/AutomationTest.h"
#include "Misc/Guid.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InputComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "NativeWadEncounter.h"
#include "NativeWadLevel.h"
#include "NativeWadPlayer.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "UObject/Package.h"
#include "UObject/UnrealType.h"
#include "../../AAOriginal/Private/NativeWadCheckpoint.h"

namespace
{
    // Explicit controlled fixture: tests persistence, never claims earned campaign progress.
    struct FCheckpointFixture
    {
        UWorld* World = nullptr;
        ANativeWadLevel* Level = nullptr;
        ANativeWadPickup* Authored = nullptr;
        ANativeWadPickup* Generated = nullptr;
        bool bOwnWorld = true;
        explicit FCheckpointFixture(UWorld* ExistingWorld = nullptr)
            : World(ExistingWorld ? ExistingWorld : UWorld::CreateWorld(EWorldType::Game, false)), bOwnWorld(!ExistingWorld)
        {
            if (!World) { return; }
            Level = World->SpawnActor<ANativeWadLevel>();
            if (!Level) { return; }
            const auto* SectorsProperty = FindFProperty<FArrayProperty>(ANativeWadLevel::StaticClass(), TEXT("Sectors"));
            auto& Sectors = *SectorsProperty->ContainerPtrToValuePtr<TArray<FAAWadNativeSector>>(Level);
            auto& Sector = Sectors.AddDefaulted_GetRef();
            Sector.RepairedBoundaryPoints = {{-256,-256},{256,-256},{256,-256},{256,256},
                {256,256},{-256,256},{-256,256},{-256,-256}};
            const auto Surface = [&](double Z)
            {
                auto* Component = NewObject<UStaticMeshComponent>(Level);
                Component->SetMobility(EComponentMobility::Movable);
                Component->SetupAttachment(Level->GetRootComponent());
                Component->SetRelativeLocation(FVector(0,0,Z));
                Component->RegisterComponent();
                return Component;
            };
            Sector.Floor = Surface(0); Sector.Ceiling = Surface(256);
            Level->SetSectorFloorZ(0,0);
            Authored = World->SpawnActor<ANativeWadPickup>();
            Generated = World->SpawnActor<ANativeWadPickup>();
            if (!Authored || !Generated) { return; }
            Authored->Configure(nullptr,nullptr,435); Authored->Tags.Add(TEXT("Fixture authored pickup"));
            Generated->Configure(nullptr,nullptr,435); Generated->Tags.Add(TEXT("Fixture generated pickup"));
            Generated->SetAvailable(false);
            const auto* GeneratorsProperty = FindFProperty<FMapProperty>(ANativeWadLevel::StaticClass(), TEXT("PickupGenerators"));
            FWadPickupGenerator Generator; Generator.Pickup = Generated; Generator.Delay = 2.0f;
            GeneratorsProperty->ContainerPtrToValuePtr<TMap<int32,FWadPickupGenerator>>(Level)->Add(17,Generator);
            FWadScriptActivity Activity; Activity.Id = 500;
            FWadScriptCommand Set; Set.Operation = EWadScriptOperation::SetVariable; Set.Target = 42; Set.Value = 73;
            FWadScriptCommand Spawn; Spawn.Operation = EWadScriptOperation::ActivateGenerator; Spawn.Target = 17;
            FWadScriptCommand Gate; Gate.Operation = EWadScriptOperation::SlideFloor;
            Gate.Target = 0; Gate.Value = 24; Gate.Ticks = 70;
            Activity.Commands = {Set,Spawn,Gate};
            const auto* ActivitiesProperty = FindFProperty<FArrayProperty>(ANativeWadLevel::StaticClass(), TEXT("ImportedActivities"));
            ActivitiesProperty->ContainerPtrToValuePtr<TArray<FWadScriptActivity>>(Level)->Add(Activity);
        }
        ~FCheckpointFixture() { if (World && bOwnWorld) { World->DestroyWorld(false); } }
        bool Valid() const { return Level && Authored && Generated; }
        int32 DropCount() const
        {
            int32 Count = 0;
            for (TActorIterator<ANativeWadPickup> It(World); It; ++It) { Count += It->IsDropped(); }
            return Count;
        }
    };
    UNativeWadCheckpoint* NewCheckpoint()
    {
        UClass* Class = FindObject<UClass>(nullptr,TEXT("/Script/AAOriginal.NativeWadCheckpoint"));
        return Class ? static_cast<UNativeWadCheckpoint*>(NewObject<USaveGame>(GetTransientPackage(),Class)) : nullptr;
    }
    TArray<uint8> EncodeSnapshot(const FWadLevelCheckpoint& Snapshot)
    {
        TArray<uint8> Bytes;
        if (auto* Save = NewCheckpoint())
        {
            Save->Level = Snapshot;
            UGameplayStatics::SaveGameToMemory(Save,Bytes);
        }
        return Bytes;
    }
    struct FScopedDiskSlot
    {
        FString Name = TEXT("NativeWadCheckpointReplacement_") + FGuid::NewGuid().ToString(EGuidFormats::Digits);
        ~FScopedDiskSlot() { UGameplayStatics::DeleteGameInSlot(Name,0); }
    };
    struct FCombinedCheckpointFixture
    {
        UGameInstance* Instance = NewObject<UGameInstance>(GEngine);
        UWorld* World = nullptr;
        TUniquePtr<FCheckpointFixture> Geometry;
        ANativeWadPlayer* Player = nullptr;
        UInputComponent* Input = nullptr;
        explicit FCombinedCheckpointFixture(const FString& LoadSlot = FString())
        {
            Instance->InitializeStandalone(); World = Instance->GetWorld();
            if (!World) { return; }
            // Both fresh dummy worlds resolve to the same shipped destination,
            // without renaming or mutating the actual map asset/package.
            UPackage* Package = World->GetOutermost();
            const FString Name = FString::Printf(TEXT("/Game/Maps/UEDPIE_%u_L30"),FGuid::NewGuid().A & 0x7fffffffu);
            if (!Package || Package == GetTransientPackage()
                || !Package->Rename(*Name,nullptr,REN_DontCreateRedirectors | REN_NonTransactional)) { return; }
            const FString Options = LoadSlot.IsEmpty()
                ? TEXT("/Game/Maps/L30?WadCreated=1?WadClass=4?WadRuneRules=1?WadItems=309,310,311,312,313,314,315,316,317?WadReady=-1?WadHealth=30000?WadMaxHealth=30000?WadMana=30000?WadMaxMana=30000?WadAttributes=100,100,100,100,100,100?WadPhysicalCoins=1")
                : TEXT("/Game/Maps/L30?WadCreated=0?WadItems=?WadReady=-1?WadLoad=") + LoadSlot;
            World->URL = FURL(nullptr,*Options,TRAVEL_Absolute);
            Geometry = MakeUnique<FCheckpointFixture>(World);
            if (!Geometry->Valid()) { return; }
            Player = World->SpawnActor<ANativeWadPlayer>(FVector(0,0,29),FRotator::ZeroRotator);
            auto* Controller = World->SpawnActor<APlayerController>();
            if (!Player || !Controller) { return; }
            World->AddController(Controller); Controller->Possess(Player); Player->DispatchBeginPlay();
            Input = NewObject<UInputComponent>(Player); Player->SetupPlayerInputComponent(Input);
            Player->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
            Player->Tick(0.0f); // Real production checkpoint/visited-state restoration path.
        }
        ~FCombinedCheckpointFixture()
        {
            Geometry.Reset(); Instance->Shutdown();
            if (World) { GEngine->DestroyWorldContext(World); World->DestroyWorld(false); }
        }
        bool Valid() const { return Geometry && Geometry->Valid() && Player && Input; }
        bool Press(FKey Key) const
        {
            for (const auto& Binding : Input->KeyBindings)
            {
                if (Binding.KeyEvent == IE_Pressed && Binding.Chord == FInputChord(Key))
                { Binding.KeyDelegate.Execute(Key); return true; }
            }
            return false;
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalCheckpointReplacement,"AAOriginal.WAD.Checkpoint.ReplacementCapture",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAAOriginalCheckpointReplacement::RunTest(const FString& Parameters)
{
    FCheckpointFixture Fixture;
    if (!TestTrue(TEXT("Controlled level fixture"),Fixture.Valid())) { return false; }
    auto* Drop = ANativeWadPickup::SpawnDropped(*Fixture.Level,435,{32,32,18});
    if (!TestNotNull(TEXT("Real dropped-object spawn uses catalog material and floor attachment"),Drop)) { return false; }
    FWadLevelCheckpoint Snapshot;
    if (!Fixture.Level->WriteCheckpoint(Snapshot)) { return false; }
    TestEqual(TEXT("First capture has one dropped object"),Snapshot.DroppedItems.Num(),1);
    TestTrue(TEXT("First capture contains authored identity"),Snapshot.RemainingPickups.Contains(TEXT("Fixture authored pickup")));
    // Reuse the output, as a caller may do while replacing its most recent checkpoint.
    Fixture.Authored->Destroy(); Drop->Destroy();
    if (!Fixture.Level->WriteCheckpoint(Snapshot)) { return false; }
    TestEqual(TEXT("Replacing capture never appends script variables"),Snapshot.Variables.Num(),256);
    TestEqual(TEXT("Replacing capture never appends script flags"),Snapshot.Flags.Num(),8);
    TestEqual(TEXT("Removed dropped objects are absent from replacement"),Snapshot.DroppedItems.Num(),0);
    TestFalse(TEXT("Collected/destroyed authored identity cannot leak from previous capture"),Snapshot.RemainingPickups.Contains(TEXT("Fixture authored pickup")));
    const TArray<uint8> Before = EncodeSnapshot(Snapshot);
    if (!TestTrue(TEXT("Actual SaveGame encodes the prior snapshot"),!Before.IsEmpty())) { return false; }
    auto* Bolt = Fixture.World->SpawnActor<ANativeWadBolt>();
    if (!TestNotNull(TEXT("An actual in-flight actor blocks ordinary save"),Bolt)) { return false; }
    TestFalse(TEXT("In-flight projectile refuses replacement"),Fixture.Level->WriteCheckpoint(Snapshot));
    TestTrue(TEXT("Refusal leaves every serialized field unchanged"),Before == EncodeSnapshot(Snapshot));
    Bolt->Destroy();
    TestTrue(TEXT("Replacement remains restorable after repeated capture"),Fixture.Level->RestoreCheckpoint(Snapshot));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalCheckpointDiskRevisit,"AAOriginal.WAD.Checkpoint.DiskRevisitPendingState",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAAOriginalCheckpointDiskRevisit::RunTest(const FString& Parameters)
{
    FScopedDiskSlot Slot;
    {
        FCheckpointFixture Fixture;
        if (!Fixture.Valid()) { return false; }
        TestTrue(TEXT("Normal interpreter changes variable, starts gate and pickup generator"),Fixture.Level->RunWadActivity(500,nullptr));
        Fixture.Level->Tick(0.25f);
        Fixture.Authored->Destroy();
        auto* Drop = ANativeWadPickup::SpawnDropped(*Fixture.Level,435,{32,32,18});
        if (!TestNotNull(TEXT("Fixture drop created by ordinary runtime spawner"),Drop)) { return false; }
        Drop->RestoreAccessoryData(27,true);
        auto* Save = NewCheckpoint();
        if (!Save || !Fixture.Level->WriteCheckpoint(Save->Level)) { return false; }
        TestEqual(TEXT("Generator retains elapsed time rather than restarting delay"),Save->Level.PendingPickupGenerators.FindRef(17),1.75f);
        TestEqual(TEXT("Source script variable is changed before save"),Save->Level.Variables[42],73);
        TestEqual(TEXT("Moving gate is saved in progress"),Save->Level.Slides.Num(),1);
        Save->VisitedLevels.Add(TEXT("Fixture departure"),Save->Level);
        TestTrue(TEXT("Write actual GUID-scoped disk SaveGame"),UGameplayStatics::SaveGameToSlot(Save,Slot.Name,0));
    }
    auto* Save = static_cast<UNativeWadCheckpoint*>(UGameplayStatics::LoadGameFromSlot(Slot.Name,0));
    if (!TestNotNull(TEXT("Reopen actual disk file after old world destruction"),Save)) { return false; }
    FCheckpointFixture Revisit;
    if (!Revisit.Valid()) { return false; }
    if (!TestTrue(TEXT("Restore departed level in fresh runtime actors"),Revisit.Level->RestoreCheckpoint(Save->VisitedLevels.FindChecked(TEXT("Fixture departure"))))) { return false; }
    TestTrue(TEXT("Consumed authored pickup remains consumed on revisit"),Revisit.Authored->IsActorBeingDestroyed());
    TestFalse(TEXT("Pending generator is still hidden"),Revisit.Generated->IsAvailable());
    TestEqual(TEXT("Drop restored exactly once"),Revisit.DropCount(),1);
    for (TActorIterator<ANativeWadPickup> It(Revisit.World); It; ++It)
    {
        if (It->IsDropped())
        {
            TestTrue(TEXT("Drop retains recorded payload ownership"),It->HasAccessoryData());
            TestEqual(TEXT("Drop retains exact source payload"),It->GetAccessoryData(),uint16(27));
        }
    }
    Revisit.Level->Tick(1.74f);
    TestFalse(TEXT("Generator does not release early after revisit"),Revisit.Generated->IsAvailable());
    Revisit.Level->Tick(0.02f);
    TestTrue(TEXT("Remaining delay releases original generated pickup"),Revisit.Generated->IsAvailable());
    FWadLevelCheckpoint After;
    if (!Revisit.Level->WriteCheckpoint(After)) { return false; }
    TestEqual(TEXT("Gate resumes to its original final height"),After.SectorHeights.FindChecked(0).X,24.0);
    TestEqual(TEXT("Source variable survives disk and new world"),After.Variables[42],73);
    TestTrue(TEXT("One-shot release is marked fired"),After.FiredPickupGenerators.Contains(17));
    TestFalse(TEXT("Completed generator clock is removed"),After.PendingPickupGenerators.Contains(17));
    // A collected generated item must stay absent even though its release is marked fired.
    Revisit.Generated->Destroy();
    if (!Revisit.Level->WriteCheckpoint(After)) { return false; }
    FCheckpointFixture Again;
    if (!Again.Valid() || !Again.Level->RestoreCheckpoint(After)) { return false; }
    TestTrue(TEXT("Released then consumed generated pickup does not respawn"),Again.Generated->IsActorBeingDestroyed());
    TestEqual(TEXT("Second revisit still restores exactly one owned drop"),Again.DropCount(),1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalCombinedCheckpointDisk,"AAOriginal.WAD.Checkpoint.PlayerAndWorldDiskRestore",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAAOriginalCombinedCheckpointDisk::RunTest(const FString& Parameters)
{
    FScopedDiskSlot Slot;
    double SavedEffectTime = 0;
    TArray<int32> OwnedItems;
    {
        // Declared source-shaped fixture supplies runes/stats, not earned progress.
        FCombinedCheckpointFixture Fixture;
        if (!TestTrue(TEXT("Combined isolated world/player fixture"),Fixture.Valid())) { return false; }
        auto& Player = *Fixture.Player;
        if (!Player.CollectItem(701)) { return false; }
        const int32 Chest = Player.GetCarriedItems().Find(701);
        if (!Player.TakeInventoryItem(Chest)) { return false; }
        Player.ClickArmorSlot(NativeWadRules::ChestSlot);
        TestEqual(TEXT("Normal equipment action wears chest before save"),Player.GetWornSlot(NativeWadRules::ChestSlot),Chest);
        if (!Player.CreateWadItemInMouseHandWithAccessoryData(373,407)) { return false; }
        Player.StoreMouseHandInInventory();
        if (!Player.CollectItemWithAccessoryData(201,17)
            || !Player.TakeInventoryItem(Player.GetCarriedItems().Find(201)) || !Player.SwapMouseAndReady()) { return false; }
        TestTrue(TEXT("Normal rune input casts Blood Shield"),Fixture.Press(EKeys::NumPadFive)
            && Fixture.Press(EKeys::NumPadTwo) && Fixture.Press(EKeys::Enter));
        if (!TestEqual(TEXT("Actual source spell successfully cast once"),Player.GetSuccessfulCasts(),1)) { return false; }
        Player.Tick(0.25f);
        SavedEffectTime = Player.GetOwnedEffectRemaining(TEXT("spell:81"));
        TestTrue(TEXT("Owned spell clock has genuinely elapsed before capture"),SavedEffectTime > 0 && SavedEffectTime < 60);
        auto& Level = *Fixture.Geometry->Level;
        if (!Level.RunWadActivity(500,&Player)) { return false; }
        Level.Tick(0.25f); Fixture.Geometry->Authored->Destroy();
        OwnedItems = Player.GetCarriedItems();
        if (!TestTrue(TEXT("ONE production SaveWadCheckpoint writes player and world together"),Player.SaveWadCheckpoint(Slot.Name))) { return false; }
        auto* Saved = static_cast<UNativeWadCheckpoint*>(UGameplayStatics::LoadGameFromSlot(Slot.Name,0));
        if (!TestNotNull(TEXT("Read the actual combined disk checkpoint"),Saved)) { return false; }
        TestEqual(TEXT("Private fixture resolves to the intended canonical map"),Saved->LevelPackage,FString(TEXT("/Game/Maps/L30")));
    }
    FCombinedCheckpointFixture Reload(Slot.Name);
    if (!Reload.Valid() || !TestTrue(TEXT("Fresh world's normal first Tick restores disk checkpoint"),Reload.Player->HasRestoredWadCheckpoint())) { return false; }
    auto& Player = *Reload.Player;
    TestTrue(TEXT("Fresh player preserves every carried identity without granting another kit"),Player.GetCarriedItems() == OwnedItems);
    const int32 Chest = Player.GetWornSlot(NativeWadRules::ChestSlot);
    TestTrue(TEXT("Fresh player keeps exact worn chest ownership"),Player.GetCarriedItems().IsValidIndex(Chest) && Player.GetCarriedItems()[Chest] == 701);
    TestEqual(TEXT("Fresh player keeps ready weapon"),Player.GetReadyItem(),201);
    const auto* ReadyData = Player.GetCarriedObjectData(Player.GetReadySlot());
    TestTrue(TEXT("Readied object's distinct accessory payload survives"),ReadyData && ReadyData->bAccessoryDataRecorded && ReadyData->AccessoryData == 17);
    const auto* PageData = Player.GetCarriedObjectData(Player.GetCarriedItems().Find(373));
    TestTrue(TEXT("Physical journal object's page payload survives without GET destruction"),PageData && PageData->bAccessoryDataRecorded && PageData->AccessoryData == 407);
    TestEqual(TEXT("Same owned spell retains exact remaining duration from same disk record"),Player.GetOwnedEffectRemaining(TEXT("spell:81")),SavedEffectTime);
    auto& Level = *Reload.Geometry->Level;
    FWadLevelCheckpoint State;
    if (!Level.WriteCheckpoint(State)) { return false; }
    TestEqual(TEXT("Same disk record restores changed script variable"),State.Variables[42],73);
    TestEqual(TEXT("Same disk record restores pending generator time"),State.PendingPickupGenerators.FindRef(17),1.75f);
    TestEqual(TEXT("Same disk record restores moving gate continuation"),State.Slides.Num(),1);
    TestTrue(TEXT("Same disk record keeps consumed authored pickup absent"),Reload.Geometry->Authored->IsActorBeingDestroyed());
    Level.Tick(1.76f); Player.Tick(1.0f);
    TestTrue(TEXT("Restored pending generator releases after only remaining time"),Reload.Geometry->Generated->IsAvailable());
    TestEqual(TEXT("Restored spell continues ticking rather than resetting or freezing"),Player.GetOwnedEffectRemaining(TEXT("spell:81")),SavedEffectTime - 1.0);
    if (!Level.WriteCheckpoint(State)) { return false; }
    TestEqual(TEXT("Restored gate reaches exact source target"),State.SectorHeights.FindChecked(0).X,24.0);
    return true;
}
