#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "NativeWadEncounter.h"
#include "NativeWadLevel.h"
#include "NativeWadMapHazard.h"
#include "NativeWadPlayer.h"
#include "UObject/Script.h"
#include "UObject/UnrealType.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalSharedWorldProxy,
    "AAOriginal.WAD.Network.SharedWorld.ProxyState",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAAOriginalSharedWorldProxy::RunTest(const FString&)
{
    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!World) { return false; }
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    World->SetGameInstance(NewObject<UGameInstance>());
    auto* Level = World->SpawnActor<ANativeWadLevel>();
    auto* Pickup = World->SpawnActor<ANativeWadPickup>();
    auto* Guardian = World->SpawnActor<ANativeWadGuardian>(FVector(300, 0, 60), FRotator::ZeroRotator);
    auto* Bolt = World->SpawnActor<ANativeWadBolt>(FVector(-300, 0, 60), FRotator::ZeroRotator);
    if (!Level || !Guardian || !Pickup || !Bolt) { return false; }
    TestTrue(TEXT("Map actor carries shared geometry"), Level->GetIsReplicated());
    TestTrue(TEXT("Creature position replicates"), Guardian->GetIsReplicated() && Guardian->IsReplicatingMovement());
    TestTrue(TEXT("Dropped item position replicates"), Pickup->GetIsReplicated() && Pickup->IsReplicatingMovement());
    TestTrue(TEXT("Missile position replicates"), Bolt->GetIsReplicated() && Bolt->IsReplicatingMovement());
    TestTrue(TEXT("Scenery and hazards send state changes"), GetDefault<ANativeWadScenery>()->GetIsReplicated()
        && GetDefault<ANativeWadMapHazard>()->GetIsReplicated());

    const auto* Sectors = FindFProperty<FArrayProperty>(Level->GetClass(), TEXT("Sectors"));
    const auto* Planes = FindFProperty<FArrayProperty>(Level->GetClass(), TEXT("SharedPlanes"));
    const auto* Presence = FindFProperty<FByteProperty>(Pickup->GetClass(), TEXT("SharedPresence"));
    if (!Sectors || !Planes || !Presence) { return false; }
    TestTrue(TEXT("Retained state is sent to joining clients"), Planes->HasAnyPropertyFlags(CPF_Net)
        && Presence->HasAnyPropertyFlags(CPF_Net));
    auto& S = Sectors->ContainerPtrToValuePtr<TArray<FAAWadNativeSector>>(Level)->AddDefaulted_GetRef();
    S.Floor = NewObject<UStaticMeshComponent>(Level);
    S.Ceiling = NewObject<UStaticMeshComponent>(Level);
    for (auto* Mesh : { S.Floor.Get(), S.Ceiling.Get() })
    {
        Mesh->SetupAttachment(Level->GetRootComponent());
        Mesh->RegisterComponent();
    }
    S.Ceiling->SetRelativeLocation(FVector(0, 0, 100));
    Level->SetRole(ROLE_SimulatedProxy);
    // A late join can receive a whole moving room above its authored ceiling,
    // with the first replication update arriving before BeginPlay.
    auto& Plane = Planes->ContainerPtrToValuePtr<TArray<FWadSharedPlane>>(Level)->AddDefaulted_GetRef();
    Plane.Sector = 0;
    Plane.Floor = 120;
    Plane.Ceiling = 210;
    Level->DispatchBeginPlay();
    FVector2D Heights;
    TestTrue(TEXT("Both surfaces can move above the authored gap on join"),
        Level->GetSectorSurfaceHeights(0, Heights) && Heights == FVector2D(120, 210));
    Level->SetSectorFloorZ(0, 125);
    TestTrue(TEXT("A guest cannot move the floor independently"),
        Level->GetSectorSurfaceHeights(0, Heights) && Heights == FVector2D(120, 210));
    Plane.Floor = -100;
    Plane.Ceiling = -10;
    // The isolated world never starts a game mode. Let ProcessEvent dispatch
    // the actual native RepNotify handlers for the simulated network updates.
    FEditorScriptExecutionGuard AllowNotifications;
    Level->ProcessEvent(Level->FindFunctionChecked(TEXT("OnRep_WadPlanes")), nullptr);
    TestTrue(TEXT("Both surfaces can move below the previous floor in one update"),
        Level->GetSectorSurfaceHeights(0, Heights) && Heights == FVector2D(-100, -10));

    Pickup->SetRole(ROLE_SimulatedProxy);
    auto* Notify = Pickup->FindFunctionChecked(TEXT("OnRep_Pickup"));
    Presence->SetPropertyValue_InContainer(Pickup, 2);
    Pickup->ProcessEvent(Notify, nullptr);
    TestTrue(TEXT("A parked pickup loses visibility and interaction"),
        !Pickup->IsAvailable() && !Pickup->GetActorEnableCollision());
    Presence->SetPropertyValue_InContainer(Pickup, 1);
    Pickup->ProcessEvent(Notify, nullptr);
    TestTrue(TEXT("A spawned pickup regains visibility and interaction"),
        Pickup->IsAvailable() && Pickup->GetActorEnableCollision());
    const auto* Item = FindFProperty<FIntProperty>(Pickup->GetClass(), TEXT("ItemType"));
    const auto* Dropped = FindFProperty<FBoolProperty>(Pickup->GetClass(), TEXT("bDropped"));
    if (!Item || !Dropped) { return false; }
    Item->SetPropertyValue_InContainer(Pickup, 373);
    Dropped->SetPropertyValue_InContainer(Pickup, true);
    Pickup->SetAccessoryData(407);
    Pickup->ProcessEvent(Notify, nullptr);
    const auto* Sprite = Pickup->FindComponentByClass<UStaticMeshComponent>();
    const auto* Hit = Pickup->FindComponentByClass<USphereComponent>();
    TestTrue(TEXT("A dropped journal page restores its appearance and interaction trace"),
        Sprite && Sprite->GetStaticMesh() && Sprite->GetMaterial(0) && Hit
        && Hit->GetCollisionResponseToChannel(ANativeWadPickup::InteractionChannel) == ECR_Block);
    TestTrue(TEXT("Rebuilding artwork preserves the exact page number"),
        Pickup->HasAccessoryData() && Pickup->GetAccessoryData() == 407);

    Guardian->SetRole(ROLE_SimulatedProxy);
    const int32 Health = Guardian->GetEncounterHealth();
    Guardian->TakeHit(50);
    TestEqual(TEXT("A proxy never simulates local damage"), Guardian->GetEncounterHealth(), Health);
    Bolt->Launch(nullptr, nullptr, FVector(100, 0, 0), 10);
    Bolt->SetRole(ROLE_SimulatedProxy);
    const FVector Start = Bolt->GetActorLocation();
    Bolt->Tick(.1f);
    TestEqual(TEXT("A proxy missile only follows the server transform"), Bolt->GetActorLocation(), Start);
    Level->SetRole(ROLE_Authority);
    Guardian->SetRole(ROLE_Authority);
    Pickup->SetRole(ROLE_Authority);
    Bolt->SetRole(ROLE_Authority);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalSharedWorldTargets,
    "AAOriginal.WAD.Network.SharedWorld.GuardianTargets",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAAOriginalSharedWorldTargets::RunTest(const FString&)
{
    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!World) { return false; }
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    World->SetGameInstance(NewObject<UGameInstance>());
    auto* Guardian = World->SpawnActor<ANativeWadGuardian>(FVector(0, 0, 60), FRotator::ZeroRotator);
    const auto Participant = [World](FVector Location)
    {
        auto* Player = World->SpawnActor<ANativeWadPlayer>(Location, FRotator::ZeroRotator);
        auto* Controller = World->SpawnActor<APlayerController>();
        if (Player && Controller)
        {
            World->AddController(Controller);
            Controller->Possess(Player);
        }
        return Player;
    };
    auto* Host = Participant(FVector(300, -100, 60));
    auto* Guest = Participant(FVector(120, 100, 60));
    if (!Guardian || !Host || !Guest) { return false; }
    TestEqual(TEXT("Two controllers are present"), World->GetNumPlayerControllers(), 2);
    TestTrue(TEXT("A closer guest can attract a creature"), Guardian->FindTargetPlayer() == Guest);
    Guest->SetActorHiddenInGame(true);
    TestTrue(TEXT("A hidden guest cannot shield the host"), Guardian->FindTargetPlayer() == Host);
    Guest->SetActorHiddenInGame(false);
    Guest->SetActorLocation(FVector(-120, 0, 60));
    TestTrue(TEXT("A closer player beyond the vision cone is ignored"), Guardian->FindTargetPlayer() == Host);
    Host->SetActorHiddenInGame(true);
    TestNull(TEXT("No target when neither player is visible"), Guardian->FindTargetPlayer());
    Guardian->SetRole(ROLE_SimulatedProxy);
    Host->SetActorHiddenInGame(false);
    TestNull(TEXT("A client never acquires targets for combat"), Guardian->FindTargetPlayer());
    Guardian->SetRole(ROLE_Authority);
    return true;
}
