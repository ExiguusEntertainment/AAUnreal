#include "Misc/AutomationTest.h"
#include "NativeWadGameplayRngFixture.h"
#include "Misc/ScopeExit.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/Level.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "NativeWadEncounter.h"
#include "NativeWadLevel.h"
#include "NativeWadPlayer.h"
#include "NativeWadRules.h"
#include "UObject/UnrealType.h"
#include "../../AAOriginal/Private/NativeWadCheckpoint.h"
#include "../../AAOriginal/Private/NativeWadHudData.h"

namespace
{
    struct FThievingFixture
    {
        UGameInstance* Instance = nullptr;
        UWorld* World = nullptr;
        ANativeWadLevel* Level = nullptr;
        ANativeWadPlayer* Player = nullptr;
        UInputComponent* Input = nullptr;
        explicit FThievingFixture(int32 Class = NativeWadRules::RogueClass, bool bDoor = false, int32 Lock = 20)
        {
            Instance = NewObject<UGameInstance>(GEngine);
            Instance->InitializeStandalone();
            World = Instance->GetWorld();
            if (!World) { return; }
            World->URL = FURL(nullptr, *FString::Printf(TEXT("/Game/Maps/L30?WadClass=%d?WadCreated=1?WadRuneRules=1")
                TEXT("?WadLevel=100?WadAttributes=100,100,100,100,100,100?WadMaxHealth=30000?WadHealth=30000")
                TEXT("?WadMaxMana=30000?WadMana=30000?WadFood=2000?WadWater=2000?WadItems=143?WadReady=0"), Class), TRAVEL_Absolute);
            Level = World->SpawnActor<ANativeWadLevel>();
            if (!Level) { return; }
            const auto* SectorProperty = FindFProperty<FArrayProperty>(ANativeWadLevel::StaticClass(), TEXT("Sectors"));
            if (!SectorProperty) { return; }
            auto& Sectors = *SectorProperty->ContainerPtrToValuePtr<TArray<FAAWadNativeSector>>(Level);
            for (int32 Index = 0; Index < 2; ++Index)
            {
                auto& Sector = Sectors.AddDefaulted_GetRef();
                const auto Surface = [&](double Height)
                {
                    auto* Component = NewObject<UStaticMeshComponent>(Level);
                    Component->SetMobility(EComponentMobility::Movable);
                    Component->SetupAttachment(Level->GetRootComponent());
                    Component->RegisterComponent();
                    Component->SetRelativeLocation(FVector(0, 0, Height));
                    return Component;
                };
                Sector.Floor = Surface(0);
                Sector.Ceiling = Surface(128);
                Sector.RepairedBoundaryPoints = {{-200,-200},{200,-200},{200,-200},{200,200},
                    {200,200},{-200,200},{-200,200},{-200,-200}};
            }
            if (bDoor)
            {
                const auto Array = [this](const TCHAR* Name) { return FindFProperty<FArrayProperty>(ANativeWadLevel::StaticClass(), Name); };
                const auto* Doors = Array(TEXT("Doors"));
                const auto* Vertices = Array(TEXT("Vertices"));
                const auto* Lines = Array(TEXT("Lines"));
                const auto* Sides = Array(TEXT("Sides"));
                if (!Doors || !Vertices || !Lines || !Sides) { return; }
                auto& Door = Doors->ContainerPtrToValuePtr<TArray<FAAWadNativeDoor>>(Level)->AddDefaulted_GetRef();
                Door.Sector = 0; Door.ClosedZ = 0; Door.OpenZ = 128; Door.LockStrength = Lock;
                *Vertices->ContainerPtrToValuePtr<TArray<FIntPoint>>(Level) = {{40,-50},{40,50}};
                auto& NativeSides = *Sides->ContainerPtrToValuePtr<TArray<FAAWadNativeSide>>(Level);
                NativeSides.AddDefaulted_GetRef().Sector = 0;
                NativeSides.AddDefaulted_GetRef().Sector = 1;
                auto& Line = Lines->ContainerPtrToValuePtr<TArray<FAAWadNativeLine>>(Level)->AddDefaulted_GetRef();
                Line.Endpoints = {0,1}; Line.Sides = {0,1}; Line.Flags = 4;
            }
            FActorSpawnParameters Spawn;
            Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            Player = World->SpawnActor<ANativeWadPlayer>(FVector(0,0,ANativeWadPlayer::CapsuleHalfHeight), FRotator::ZeroRotator, Spawn);
            auto* Controller = World->SpawnActor<APlayerController>();
            if (!Player || !Controller) { return; }
            World->AddController(Controller);
            Controller->Possess(Player);
            Controller->SetControlRotation(FRotator::ZeroRotator);
            Player->DispatchBeginPlay();
            Input = NewObject<UInputComponent>(Player);
            Player->SetupPlayerInputComponent(Input);
            World->TimeSeconds = 3.0;
        }
        ~FThievingFixture()
        {
            if (Instance) { Instance->Shutdown(); }
            if (World) { GEngine->DestroyWorldContext(World); World->DestroyWorld(false); }
        }
        bool Valid() const { return World && Level && Player && Input; }
        bool Use() const
        {
            for (const auto& Binding : Input->KeyBindings)
            {
                if (Binding.KeyEvent == IE_Pressed && Binding.Chord == FInputChord(EKeys::LeftControl))
                { Binding.KeyDelegate.Execute(EKeys::LeftControl); return true; }
            }
            return false;
        }
        ANativeWadGuardian* Enemy(int32 Source = 1018, FVector Position = FVector(50,0,32)) const
        {
            FActorSpawnParameters Spawn;
            Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            auto* Result = World->SpawnActor<ANativeWadGuardian>(Position, FRotator::ZeroRotator, Spawn);
            if (!Result) { return nullptr; }
            FWadEncounterProfile Profile;
            Profile.SourceType = Source;
            Profile.MaxHealth = 700;
            Result->Configure(nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, Profile);
            Result->Tags.Add(TEXT("ThievingCreatureFixture"));
            return Result;
        }
    };

    int32 SeedForPick(bool bAbsoluteSuccess)
    {
        // V1 seed19 draws 7 then0; seed1 draws25 then31. Skill100
        // passes the first roll; only the second controls the absolute lock.
        return bAbsoluteSuccess?19:1;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalThievingCreature, "AAOriginal.WAD.Gameplay.ThievingCreature",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAAOriginalThievingCreature::RunTest(const FString& Parameters)
{
    FThievingFixture Fixture;
    if (!Fixture.Valid()) { return false; }
    auto* Enemy = Fixture.Enemy();
    if (!TestNotNull(TEXT("A real source Elf Archer is in front of the thief"), Enemy)) { return false; }
    TestEqual(TEXT("The original reusable tools are readied"), Fixture.Player->GetReadyItem(), 143);
    auto* Travel = Fixture.Instance->GetSubsystem<UNativeWadTravelState>();
    if (!Travel) { return false; }
    const int64 Wallet = Travel->Quest.GetWalletCopper();
    if (!Fixture.Use()) { return false; }
    TestTrue(TEXT("Successful ordinary USE marks this creature life stolen"), Enemy->HasBeenStolenFrom());
    TestEqual(TEXT("Elf Archer theft executes the coin GET rather than retaining a death quiver"), Travel->Quest.GetWalletCopper(), Wallet + 1);
    TestEqual(TEXT("The stolen coin does not remain as a second owned inventory object"), Fixture.Player->GetItemCount(100), 0);
    TestEqual(TEXT("The tools are never consumed"), Fixture.Player->GetItemCount(143), 1);
    Fixture.Player->StoreMouseHandInInventory();
    Fixture.Use();
    TestEqual(TEXT("Two-second source cooldown refuses another attempt"), Fixture.Player->GetInteractionMessage(),
        FString(TEXT("Cannot steal right now.  Wait a moment.")));
    Fixture.World->TimeSeconds += 2.1;
    Fixture.Use();
    TestEqual(TEXT("This creature can only yield one stolen coin"), Travel->Quest.GetWalletCopper(), Wallet + 1);
    TestEqual(TEXT("Repeated successful search reports the empty source life"), Fixture.Player->GetInteractionMessage(), FString(TEXT("Nothing to steal!")));

    FWadLevelCheckpoint State;
    if (!TestTrue(TEXT("The living stolen creature can checkpoint"), Fixture.Level->WriteCheckpoint(State, true))) { return false; }
    const auto* SavedCreature = State.Encounters.Find(TEXT("ThievingCreatureFixture"));
    if (!TestNotNull(TEXT("The creature life was recorded"), SavedCreature)) { return false; }
    TestTrue(TEXT("The theft owner flag is explicit in the checkpoint"), SavedCreature->bWasStolenFrom);
    const FString Slot = TEXT("NativeThieving-") + FGuid::NewGuid().ToString(EGuidFormats::Digits);
    ON_SCOPE_EXIT { UGameplayStatics::DeleteGameInSlot(Slot, 0); };
    auto* Save = NewObject<UNativeWadCheckpoint>();
    Save->Level = State;
    if (!TestTrue(TEXT("The theft flag is written to disk"), UGameplayStatics::SaveGameToSlot(Save, Slot, 0))) { return false; }
    auto* Read = Cast<UNativeWadCheckpoint>(UGameplayStatics::LoadGameFromSlot(Slot, 0));
    if (!TestNotNull(TEXT("The theft snapshot reopens"), Read)) { return false; }
    FThievingFixture Restored;
    auto* NewEnemy = Restored.Valid() ? Restored.Enemy() : nullptr;
    if (!TestNotNull(TEXT("A new creature life actor is available"), NewEnemy)
        || !TestTrue(TEXT("Native level restore accepts the saved theft state"), Restored.Level->RestoreCheckpoint(Read->Level))) { return false; }
    TestTrue(TEXT("Reload cannot resurrect already stolen treasure"), NewEnemy->HasBeenStolenFrom());
    NewEnemy->TakeHit(30000);
    TestTrue(TEXT("Defeating the stolen actor handles its death once"), NewEnemy->HasHandledDefeatTreasure());
    int32 Drops = 0;
    for (TActorIterator<ANativeWadPickup> It(Restored.World); It; ++It) { Drops += It->IsDropped(); }
    TestEqual(TEXT("The stolen Elf Archer cannot also reroll its ordinary death treasure"), Drops, 0);
    NewEnemy->ResetForGenerator();
    TestFalse(TEXT("Generator reuse creates a fresh stealable life"), NewEnemy->HasBeenStolenFrom());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalThievingDoors, "AAOriginal.WAD.Gameplay.ThievingDoors",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAAOriginalThievingDoors::RunTest(const FString& Parameters)
{
    using namespace NativeWadRules;
    FThievingFixture Fixture(RogueClass, true);
    if (!Fixture.Valid()) { return false; }
    TestEqual(TEXT("Source forward-wall detection finds the door"),
        Fixture.Level->FindDoorFromView(FVector(0,0,30), FVector::ForwardVector, 50, Fixture.Player), 0);
    Fixture.Use();
    TestEqual(TEXT("An ordinary successful tool use removes exactly ten lock strength"), Fixture.Level->GetDoorLockStrength(0), 10);
    Fixture.Use();
    TestEqual(TEXT("A same-tick attempt cannot pick twice"), Fixture.Level->GetDoorLockStrength(0), 10);
    Fixture.World->TimeSeconds += 2.1;
    Fixture.Use();
    TestEqual(TEXT("The next permitted use finishes an ordinary strength20 lock"), Fixture.Level->GetDoorLockStrength(0), 0);
    FWadLevelCheckpoint State;
    if (!Fixture.Level->WriteCheckpoint(State, true)) { return false; }
    FThievingFixture Restored(RogueClass, true);
    if (!Restored.Valid() || !TestTrue(TEXT("Picked numeric lock state restores to a fresh level"), Restored.Level->RestoreCheckpoint(State))) { return false; }
    TestEqual(TEXT("Numeric unlock persists without inventing an item-key owner"), Restored.Level->GetDoorLockStrength(0), 0);
    FThievingFixture Absolute(RogueClass, true, AbsoluteDoorLock);
    if (!Absolute.Valid()) { return false; }
    if(!TestTrue(TEXT("Select actual Combat stream for deterministic branch fixture"),NativeWadGameplayRngFixture::Seed(*Absolute.Player,EWadGameplayRng::Combat,SeedForPick(false)))){return false;}
    Absolute.Use();
    TestEqual(TEXT("The normal rare-roll failure preserves an absolute key lock"), Absolute.Level->GetDoorLockStrength(0), AbsoluteDoorLock);
    TestEqual(TEXT("Absolute lock refuses with its source feedback"), Absolute.Player->GetInteractionMessage(), FString(TEXT("Door appears to have a superior lock")));
    Absolute.World->TimeSeconds += 2.1;
    if(!TestTrue(TEXT("Select actual Combat stream for deterministic branch fixture"),NativeWadGameplayRngFixture::Seed(*Absolute.Player,EWadGameplayRng::Combat,SeedForPick(true)))){return false;}
    Absolute.Use();
    TestEqual(TEXT("The original one-percent breakthrough unlocks without a granted key"), Absolute.Level->GetDoorLockStrength(0), 0);
    TestEqual(TEXT("The rare opening reports original source text"), Absolute.Player->GetInteractionMessage(), FString(TEXT("Door jimmied open without key!")));
    auto* Wall = NewObject<UBoxComponent>(Fixture.Level);
    Wall->SetupAttachment(Fixture.Level->GetRootComponent());
    Wall->SetBoxExtent(FVector(2,30,60));
    Wall->SetCollisionProfileName(TEXT("BlockAll"));
    Wall->RegisterComponent();
    Wall->SetWorldLocation(FVector(20,0,30));
    TestEqual(TEXT("Door query retains actual intervening-wall occlusion"),
        Fixture.Level->FindDoorFromView(FVector(0,0,30), FVector::ForwardVector, 50, Fixture.Player), INDEX_NONE);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalThievingSourceRules, "AAOriginal.WAD.Gameplay.ThievingSourceRules",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAAOriginalThievingSourceRules::RunTest(const FString& Parameters)
{
    using namespace NativeWadRules;
    TestEqual(TEXT("Bad Knight theft yields its fixed strength potion"), ResolveWadStolenTreasure(1035, 9), 818);
    TestEqual(TEXT("Orange Wizard theft never yields its random death journal"), ResolveWadStolenTreasure(1006, 1), 104);
    TestEqual(TEXT("Mithril Bad Knight retains its full stolen equipment identity"), ResolveWadStolenTreasure(33803, 0), 32968);
    TestEqual(TEXT("KOA theft has no item"), ResolveWadStolenTreasure(1008, 0), 0);
    TestEqual(TEXT("KOA death retains its arrows after an empty theft"), ResolveWadTreasureAfterTheft(1008)[0].AmmoQuantity, 6);
    TestEqual(TEXT("Jugurtha retains only the authored mace after losing its ring"), ResolveWadTreasureAfterTheft(46075)[0].ItemType, 234);
    TestEqual(TEXT("Mighty Hunter retains its two original note pages"), ResolveWadTreasureAfterTheft(1015).Num(), 3);

    constexpr int32 HalfFailureSeed=7; // V1 first mapped percentile is53, above half Stealth100.
    FThievingFixture Magician(MagicianClass);
    auto* Target = Magician.Valid() ? Magician.Enemy() : nullptr;
    if (!Target) { return false; }
    if(!TestTrue(TEXT("Select actual Combat stream for deterministic branch fixture"),NativeWadGameplayRngFixture::Seed(*Magician.Player,EWadGameplayRng::Combat,HalfFailureSeed))){return false;}
    Magician.Use();
    TestFalse(TEXT("Magician uses half of the source Stealth100 rather than the Rogue's guaranteed roll"), Target->HasBeenStolenFrom());
    TestEqual(TEXT("Failure cannot create stolen inventory"), Magician.Player->GetItemCount(100), 0);
    FThievingFixture Priest(PriestClass);
    if (!Priest.Valid()) { return false; }
    TestFalse(TEXT("A Priest cannot ready the original class-restricted tools"), Priest.Player->CanUseWadItem(143));

    auto* Instance = Magician.World->GetGameInstance();
    auto* Travel = Instance ? Instance->GetSubsystem<UNativeWadTravelState>() : nullptr;
    FActorSpawnParameters NoteSpawn;
    NoteSpawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Note = Magician.World->SpawnActor<ANativeWadPickup>(FVector(30,0,30), FRotator::ZeroRotator, NoteSpawn);
    if (!Travel || !Note) { return false; }
    Note->Configure(nullptr, nullptr, 378);
    Note->SetAccessoryData(407);
    TestTrue(TEXT("The second authored GET-destroyed journal object reads its accessory page"), Note->Collect(*Magician.Player));
    TestTrue(TEXT("Object378 transfers page407 to the actual journal"), Travel->JournalPages.Contains(407));
    TestEqual(TEXT("GET-destroyed378 never occupies inventory"), Magician.Player->GetItemCount(378), 0);
    TestFalse(TEXT("A source378 GET cannot run twice"), Note->Collect(*Magician.Player));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalJournal378Bindings, "AAOriginal.WAD.Import.Journal378Bindings",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAAOriginalJournal378Bindings::RunTest(const FString& Parameters)
{
    const UNativeWadHudData* Catalog = LoadObject<UNativeWadHudData>(nullptr, UNativeWadHudData::ObjectPath);
    if (!TestNotNull(TEXT("The saved journal catalog is available"), Catalog)) { return false; }
    struct FBinding { const TCHAR* Map; int32 Thing; int32 Page; };
    const FBinding Bindings[] = {
        {TEXT("L30"),431,411}, {TEXT("L30"),432,414},
        {TEXT("L25"),162,448}, {TEXT("L25"),165,450},
    };
    for (const auto& Binding : Bindings)
    {
        const FString Path = FString::Printf(TEXT("/Game/Maps/%s.%s"), Binding.Map, Binding.Map);
        UWorld* World = LoadObject<UWorld>(nullptr, *Path);
        if (!TestNotNull(*Path, World) || !TestNotNull(TEXT("The saved map has its actor level"), World->PersistentLevel.Get())) { return false; }
        const FName Tag(*FString::Printf(TEXT("WAD Item Thing %d"), Binding.Thing));
        ANativeWadPickup* Found = nullptr;
        int32 Matches = 0;
        for (const auto& Actor : World->PersistentLevel->Actors)
        {
            auto* Pickup = Cast<ANativeWadPickup>(Actor.Get());
            if (Pickup && Pickup->ActorHasTag(Tag)) { Found = Pickup; ++Matches; }
        }
        const FString Identity = FString::Printf(TEXT("%s Thing%d"), Binding.Map, Binding.Thing);
        TestEqual(*(Identity + TEXT(" has one exact saved pickup binding")), Matches, 1);
        if (!TestNotNull(*Identity, Found)) { return false; }
        TestEqual(*(Identity + TEXT(" retains source journal object378")), Found->GetItemType(), 378);
        TestTrue(*(Identity + TEXT(" has explicitly recorded accessory data")), Found->HasAccessoryData());
        TestEqual(*(Identity + TEXT(" retains its authored page")), int32(Found->GetAccessoryData()), Binding.Page);
        TestNotNull(*(Identity + TEXT(" resolves the original saved page image")), Catalog->JournalPageCatalog.FindRef(Binding.Page).Get());
    }
    return true;
}
