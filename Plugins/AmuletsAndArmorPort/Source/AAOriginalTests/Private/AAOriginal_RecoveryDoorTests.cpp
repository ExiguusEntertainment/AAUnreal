#include "Misc/AutomationTest.h"
#include "../../AAOriginal/Private/NativeWadRecoveryDoorReview.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "NativeWadLevel.h"
#include "NativeWadPlayer.h"
#include "UObject/UnrealType.h"

#if WITH_DEV_AUTOMATION_TESTS
namespace AAOriginalRecoveryDoorTests
{
    // Controlled source-geometry fixture, not an earned campaign. Original L22
    // door 134 spans x[-2624,-2528], y[0,32], floor 88; south sector 135 ceiling
    // 216, north sector 82 ceiling 192. 3D_IO creates open Z=192-16=176,
    // travel 105 ticks and hold 140 ticks. Only these three rooms are authored.
    struct FFixture
    {
        UGameInstance* Instance = nullptr; UWorld* World = nullptr;
        ANativeWadLevel* Level = nullptr; ANativeWadPlayer* Player = nullptr;
        APlayerController* PC = nullptr; UInputComponent* Input = nullptr;
        FVector Origin = FVector(500,-300,100);
        explicit FFixture()
        {
            Instance = NewObject<UGameInstance>(GEngine); Instance->InitializeStandalone(); World = Instance->GetWorld();
            if (!World) { return; }
            World->URL = FURL(nullptr,TEXT("/Game/Maps/L22?WadClass=4?WadCreated=1?WadRuneRules=1?WadItems=309?WadReady=-1")
                TEXT("?WadHealth=3000?WadMaxHealth=3000?WadMana=3000?WadMaxMana=3000?WadFood=0?WadWater=0"),TRAVEL_Absolute);
            Level = World->SpawnActor<ANativeWadLevel>(Origin,FRotator::ZeroRotator); if (!Level) { return; }
            const auto Array = [](const TCHAR* Name) { return FindFProperty<FArrayProperty>(ANativeWadLevel::StaticClass(),Name); };
            const auto* SectorProperty = Array(TEXT("Sectors")); const auto* DoorProperty = Array(TEXT("Doors"));
            const auto* VertexProperty = Array(TEXT("Vertices")); const auto* SideProperty = Array(TEXT("Sides"));
            const auto* LineProperty = Array(TEXT("Lines"));
            if (!SectorProperty || !DoorProperty || !VertexProperty || !SideProperty || !LineProperty) { return; }
            auto& Sectors = *SectorProperty->ContainerPtrToValuePtr<TArray<FAAWadNativeSector>>(Level); Sectors.SetNum(136);
            const auto Surface = [&](double Z)
            {
                auto* C = NewObject<UStaticMeshComponent>(Level); C->SetMobility(EComponentMobility::Movable);
                C->SetupAttachment(Level->GetRootComponent()); C->SetRelativeLocation(FVector(0,0,Z)); C->RegisterComponent(); return C;
            };
            const auto Room = [&](int32 Sector,double MinimumY,double MaximumY,double Ceiling)
            {
                auto& Row = Sectors[Sector]; Row.Floor = Surface(88); Row.Ceiling = Surface(Ceiling);
                Row.RepairedBoundaryPoints = {{-2624,MinimumY},{-2528,MinimumY},{-2528,MinimumY},{-2528,MaximumY},
                    {-2528,MaximumY},{-2624,MaximumY},{-2624,MaximumY},{-2624,MinimumY}};
            };
            Room(135,-200,0,216); Room(134,0,32,192); Room(82,32,200,192);
            auto& Doors = *DoorProperty->ContainerPtrToValuePtr<TArray<FAAWadNativeDoor>>(Level);
            auto& Door = Doors.AddDefaulted_GetRef(); Door.Sector = 134; Door.ClosedZ = 88; Door.OpenZ = 176;
            Door.TravelSeconds = 1.5f; Door.HoldSeconds = 2.0f; Door.LockStrength = 0;
            *VertexProperty->ContainerPtrToValuePtr<TArray<FIntPoint>>(Level) = {{-2528,0},{-2624,0},{-2528,32},{-2624,32}};
            auto& Sides = *SideProperty->ContainerPtrToValuePtr<TArray<FAAWadNativeSide>>(Level);
            for (int32 Sector : {134,135,82}) { Sides.AddDefaulted_GetRef().Sector = Sector; }
            auto& Lines = *LineProperty->ContainerPtrToValuePtr<TArray<FAAWadNativeLine>>(Level);
            const auto Line = [&](FIntPoint Ends,FIntPoint Adjacent,uint16 Flags)
            { auto& Row = Lines.AddDefaulted_GetRef(); Row.Endpoints = Ends; Row.Sides = Adjacent; Row.Flags = Flags; };
            Line({0,1},{0,1},4); Line({2,3},{2,0},4); Line({0,2},{0,INDEX_NONE},1); Line({3,1},{0,INDEX_NONE},1);
            // Real collidable support, separate from the saved source metadata.
            auto* Floor = NewObject<UBoxComponent>(Level); Floor->SetupAttachment(Level->GetRootComponent());
            Floor->SetBoxExtent(FVector(48,200,5)); Floor->SetRelativeLocation(FVector(-2576,0,83));
            Floor->SetCollisionProfileName(TEXT("BlockAll")); Floor->RegisterComponent(); Level->AddInstanceComponent(Floor);
            Level->SetSectorCeilingZ(134,176); // Initially open for actual observed original walking.
            FActorSpawnParameters Spawn; Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            Player = World->SpawnActor<ANativeWadPlayer>(Origin+FVector(-2568,-70,117.15),FRotator(0,90,0),Spawn);
            PC = World->SpawnActor<APlayerController>(); if (!Player || !PC) { return; }
            World->AddController(PC); PC->Possess(Player); PC->SetControlRotation(FRotator(0,90,0)); Player->DispatchBeginPlay();
            Input = NewObject<UInputComponent>(Player); Player->SetupPlayerInputComponent(Input);
            Player->GetCharacterMovement()->Activate(true); Player->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
        }
        ~FFixture()
        { if (Instance) { Instance->Shutdown(); } if (World) { GEngine->DestroyWorldContext(World); World->DestroyWorld(false); } }
        bool Valid() const { return Player && Input && Level && World; }
        void Tick(double Forward = 0)
        {
            constexpr float Delta = 1.0f/120.0f; World->DeltaTimeSeconds = Delta; World->TimeSeconds += Delta;
            Player->AddMovementInput(FVector::YAxisVector,Forward);
            Player->GetCharacterMovement()->TickComponent(Delta,LEVELTICK_All,nullptr); Level->Tick(Delta);
        }
        bool Press(FKey Key)
        {
            for (const auto& Binding : Input->KeyBindings)
            { if (Binding.KeyEvent == IE_Pressed && Binding.Chord == FInputChord(Key)) { Binding.KeyDelegate.Execute(Key); return true; } }
            return false;
        }
        void SetControlledRecoveryStart()
        {
            // Fixture placement only. The production helper never moves actors.
            Player->SetActorLocation(Origin+FVector(-2568,-24,117.15));
            Player->GetCharacterMovement()->StopMovementImmediately(); Player->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
            Level->SetSectorCeilingZ(134,88);
        }
        TArray<FVector> Trail() const
        {
            TArray<FVector> Result; for (int32 Y=-23;Y<=64;++Y) { Result.Add(Origin+FVector(-2568,Y,117.15)); } return Result;
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalRecoveryDoorHistory,"AAOriginal.WAD.Campaign.RecoveryDoorHistory",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalRecoveryDoorHistory::RunTest(const FString& Parameters)
{
    using namespace NativeWadRecoveryDoorReview;
    FCrossingHistory History;
    History.SampleSector(135,false); History.SampleSector(134,true); History.SampleSector(135,false);
    TestFalse(TEXT("Entering a door and turning back does not prove crossing"),History.GetKnownCrossed().Contains(134));
    History.SampleSector(134,true); History.SampleSector(82,false);
    TestTrue(TEXT("Actual neighbor to door to different neighbor establishes crossing"),History.GetKnownCrossed().Contains(134));
    History.BreakSegment(); History.SampleSector(103,true); History.SampleSector(35,false);
    TestFalse(TEXT("Starting inside a door cannot invent its entry neighbor"),History.GetKnownCrossed().Contains(103));
    History.SampleSector(101,true); History.BreakSegment(); History.SampleSector(36,false);
    TestFalse(TEXT("An airborne or interrupted segment cannot complete a pending crossing"),History.GetKnownCrossed().Contains(101));
    TestTrue(TEXT("Breaking current segment retains prior proven original crossings"),History.GetKnownCrossed().Contains(134));
    History.Reset(); TestTrue(TEXT("World change clears all prior crossing evidence"),History.GetKnownCrossed().IsEmpty());
    History.SampleSector(1,false); History.SampleSector(2,true); History.SampleSector(3,true); History.SampleSector(4,false);
    TestTrue(TEXT("Adjacent door sectors cannot masquerade as both outside neighbors"),History.GetKnownCrossed().IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalRecoveryDoorGuard,"AAOriginal.WAD.Campaign.RecoveryDoorGuard",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalRecoveryDoorGuard::RunTest(const FString& Parameters)
{
    using namespace NativeWadRecoveryDoorReview;
    FGuard Guard; Guard.Door=Guard.ViewedDoor=134; Guard.bKnownCrossed=Guard.bImported=Guard.bLevelBlock=Guard.bDoorContact=true;
    Guard.Ceiling=88; Guard.RequiredCeiling=146.15; Guard.HitDistance=0.1;
    TestTrue(TEXT("Known crossed source door physically blocks the capsule and matches normal E"),CanReopen(Guard));
    auto Bad=Guard; Bad.bKnownCrossed=false;
    TestFalse(TEXT("An unvisited door cannot be authorized"),CanReopen(Bad));
    Bad=Guard; Bad.bLevelBlock=false;
    TestFalse(TEXT("A creature collision cannot authorize reopening"),CanReopen(Bad));
    TestFalse(TEXT("A scenery collision cannot authorize reopening"),CanReopen(Bad));
    Bad=Guard; Bad.ViewedDoor=103;
    TestFalse(TEXT("Unmatched normal E query cannot authorize a different door"),CanReopen(Bad));
    Bad=Guard; Bad.Ceiling=176;
    TestFalse(TEXT("Adequate headroom does not reset an already open door"),CanReopen(Bad));
    Bad=Guard; Bad.bImported=false;
    TestFalse(TEXT("No saved authored door definition means no retry"),CanReopen(Bad));
    Bad=Guard; Bad.HitDistance=96;
    TestFalse(TEXT("Distant geometry does not authorize remote E"),CanReopen(Bad));
    Bad=Guard; Bad.bDoorContact=false;
    TestFalse(TEXT("An unrelated level wall cannot be mistaken for door contact"),CanReopen(Bad));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalRecoveryDoorRuntime,"AAOriginal.WAD.Campaign.RecoveryDoor134Runtime",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalRecoveryDoorRuntime::RunTest(const FString& Parameters)
{
    using namespace NativeWadRecoveryDoorReview;
    AAOriginalRecoveryDoorTests::FFixture Fixture;
    if (!TestTrue(TEXT("Controlled native source-door fixture has live player/world"),Fixture.Valid())) { return false; }
    FCrossedDoors History;
    for (int32 Frame=0;Frame<150;++Frame) { History.Observe(*Fixture.Level,*Fixture.Player); Fixture.Tick(1); }
    History.Observe(*Fixture.Level,*Fixture.Player);
    if (!TestTrue(TEXT("Original physical walking actually crosses L22 door134"),History.GetKnownCrossed().Contains(134))) { return false; }
    Fixture.SetControlledRecoveryStart(); const auto Trail=Fixture.Trail(); FRetryState State;
    FHitResult ImmediateHit; const auto* Capsule=Fixture.Player->GetCapsuleComponent();
    const bool ImmediateBlocked=Fixture.World->SweepSingleByChannel(ImmediateHit,Fixture.Player->GetActorLocation(),Trail[0],FQuat::Identity,ECC_Pawn,
        FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(),Capsule->GetScaledCapsuleHalfHeight()),
        FCollisionQueryParams(SCENE_QUERY_STAT(RecoveryShortCrumbFixture),false,Fixture.Player));
    TestFalse(TEXT("One-unit immediate breadcrumb before the door has no obstruction yet"),ImmediateBlocked);
    FRetryState UnknownState; const TSet<int32> Empty;
    TestTrue(TEXT("Physical closed door remains unauthorized without original crossing evidence"),
        Probe(*Fixture.Level,*Fixture.Player,Trail[0],Trail,Empty,UnknownState,0).Action==EAction::Continue);
    const auto Decision=Probe(*Fixture.Level,*Fixture.Player,Trail[0],Trail,History.GetKnownCrossed(),State,0);
    if (!TestTrue(TEXT("Bounded recorded lookahead detects blocked door134 beyond the one-unit breadcrumb"),Decision.Action==EAction::PressE&&Decision.Door==134)) { return false; }
    TestTrue(TEXT("Actual native source level owns the blocking collision"),Decision.Hit.GetActor()==Fixture.Level);
    TestTrue(TEXT("Translated level converts world head position to source-local required ceiling"),FMath::IsNearlyEqual(Decision.RequiredCeiling,146.15,0.01));
    TestEqual(TEXT("Actual blocking contact resolves inside the same source door134"),Decision.ContactSector,134);
    for (int32 Frame=0;Frame<36;++Frame) { Fixture.Tick(1); }
    TestTrue(TEXT("Actual capsule movement is blocked south of the still-closed native door"),Fixture.Player->GetActorLocation().Y<Fixture.Origin.Y);
    Fixture.PC->SetControlRotation((Decision.AimTarget-Fixture.Player->GetPawnViewLocation()).Rotation());
    if (!TestTrue(TEXT("Normal E binding requests the production source door cycle"),Fixture.Press(EKeys::E))) { return false; }
    TestTrue(TEXT("Per-door cooldown waits rather than spamming normal E"),Probe(*Fixture.Level,*Fixture.Player,Trail[0],Trail,History.GetKnownCrossed(),State,0.1).Action==EAction::Wait);
    for (int32 Frame=0;Frame<185;++Frame) { Fixture.Tick(); }
    FVector2D Heights;
    TestTrue(TEXT("Production native door has physically opened to176"),Fixture.Level->GetSectorSurfaceHeights(134,Heights)&&FMath::IsNearlyEqual(Heights.Y,176.0,0.01));
    TestTrue(TEXT("Adequate physical headroom ends E retries"),Probe(*Fixture.Level,*Fixture.Player,Trail[0],Trail,History.GetKnownCrossed(),State,1.6).Action==EAction::Continue);
    for (int32 Frame=0;Frame<85;++Frame) { Fixture.Tick(1); }
    TestTrue(TEXT("Production capsule movement actually crosses the opened slab without a teleport"),Fixture.Player->GetActorLocation().Y>Fixture.Origin.Y+42);
    TestEqual(TEXT("Door retry state recorded exactly the caller-honored E request"),State.Attempts.FindRef(134),1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalRecoveryDoorOcclusion,"AAOriginal.WAD.Campaign.RecoveryDoorContactTopology",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalRecoveryDoorOcclusion::RunTest(const FString& Parameters)
{
    using namespace NativeWadRecoveryDoorReview;
    AAOriginalRecoveryDoorTests::FFixture Fixture; if (!Fixture.Valid()) { return false; }
    Fixture.SetControlledRecoveryStart(); const auto Trail=Fixture.Trail(); TSet<int32> Known; Known.Add(134);
    // A controlled unrelated low wall owned by the SAME level blocks the
    // capsule but lies below the eye, leaving the normal E ray to134 valid.
    auto* LowWall=NewObject<UBoxComponent>(Fixture.Level); LowWall->SetupAttachment(Fixture.Level->GetRootComponent());
    LowWall->SetBoxExtent(FVector(48,0.25,6)); LowWall->SetRelativeLocation(FVector(-2568,-8,94));
    LowWall->SetCollisionProfileName(TEXT("BlockAll")); LowWall->RegisterComponent(); Fixture.Level->AddInstanceComponent(LowWall);
    const FVector View=Fixture.Player->GetPawnViewLocation();
    TestEqual(TEXT("Eye can still identify the known door above the unrelated low wall"),
        Fixture.Level->FindDoorFromView(View,FVector::YAxisVector,112,Fixture.Player),134);
    FRetryState State;
    const auto Rejected=Probe(*Fixture.Level,*Fixture.Player,Trail[0],Trail,Known,State,0);
    TestTrue(TEXT("Real level-owned capsule contact in south sector135 cannot authorize opening door134"),
        Rejected.Action==EAction::Continue&&Rejected.ContactSector==135&&State.Attempts.IsEmpty());
    LowWall->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    TestTrue(TEXT("Removing only the controlled unrelated obstruction exposes the real door contact"),
        Probe(*Fixture.Level,*Fixture.Player,Trail[0],Trail,Known,State,0.5).Action==EAction::PressE);
    // Same physical low obstacle on another actor is rejected before topology:
    // represents the collision class used by creature/scenery blockers.
    auto* OtherActor=Fixture.World->SpawnActor<AActor>(); auto* OtherBox=NewObject<UBoxComponent>(OtherActor);
    OtherActor->SetRootComponent(OtherBox); OtherBox->SetBoxExtent(FVector(48,0.25,6));
    OtherBox->SetWorldLocation(Fixture.Origin+FVector(-2568,-8,94)); OtherBox->SetCollisionProfileName(TEXT("BlockAll")); OtherBox->RegisterComponent();
    State.Reset();
    TestTrue(TEXT("Non-level scenery/creature collision cannot spend an E attempt"),
        Probe(*Fixture.Level,*Fixture.Player,Trail[0],Trail,Known,State,1).Action==EAction::Continue&&State.Attempts.IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalRecoveryDoorBounds,"AAOriginal.WAD.Campaign.RecoveryDoorBounds",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalRecoveryDoorBounds::RunTest(const FString& Parameters)
{
    using namespace NativeWadRecoveryDoorReview;
    AAOriginalRecoveryDoorTests::FFixture Fixture; if (!Fixture.Valid()) { return false; }
    Fixture.SetControlledRecoveryStart(); const auto Trail=Fixture.Trail(); TSet<int32> Known; Known.Add(134); FRetryState State;
    for (int32 Attempt=0;Attempt<12;++Attempt)
    {TestTrue(TEXT("Bounded request can be issued only after cooldown"),Probe(*Fixture.Level,*Fixture.Player,Trail[0],Trail,Known,State,Attempt*0.5).Action==EAction::PressE);}
    TestTrue(TEXT("Thirteenth request stops without changing the source door"),Probe(*Fixture.Level,*Fixture.Player,Trail[0],Trail,Known,State,6).Action==EAction::Stop);
    FVector2D Heights; Fixture.Level->GetSectorSurfaceHeights(134,Heights);
    TestEqual(TEXT("Helper never opens geometry when its caller does not send E"),Heights.Y,88.0);
    State.Reset(); TestTrue(TEXT("A new actual revival can reset retries while retaining the original crossed set"),
        Probe(*Fixture.Level,*Fixture.Player,Trail[0],Trail,Known,State,10).Action==EAction::PressE);
    TestTrue(TEXT("Backward wall clock is rejected"),Probe(*Fixture.Level,*Fixture.Player,Trail[0],Trail,Known,State,9).Action==EAction::Stop);
    return true;
}
#endif
