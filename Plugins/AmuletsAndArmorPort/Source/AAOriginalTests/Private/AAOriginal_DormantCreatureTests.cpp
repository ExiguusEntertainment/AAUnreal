#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/WorldSettings.h"
#include "NativeWadEncounter.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalDormantCreatureBeginPlay,
    "AAOriginal.WAD.Gameplay.DormantCreatureBeginPlay",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAAOriginalDormantCreatureBeginPlay::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Create a real game world for character physics"), World)) { return false; }
    if (!TestNotNull(TEXT("Engine context is available for real world ticking"), GEngine))
    { World->DestroyWorld(false); return false; }
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT { GEngine->DestroyWorldContext(World); World->DestroyWorld(false); };
    World->GetWorldSettings()->KillZ = -100.0f;
    World->GetWorldSettings()->bEnableWorldBoundsChecks = true;
    FActorSpawnParameters Spawn;
    Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    const FVector PoolPosition(0, 0, 100);
    auto* Dormant = World->SpawnActor<ANativeWadGuardian>(PoolPosition, FRotator::ZeroRotator, Spawn);
    auto* FallingControl = World->SpawnActor<ANativeWadGuardian>(FVector(200, 0, 100), FRotator::ZeroRotator, Spawn);
    if (!TestNotNull(TEXT("Spawn a dormant generator owner"), Dormant)
        || !TestNotNull(TEXT("Spawn an ordinary falling physics control"), FallingControl)) { return false; }
    FWadEncounterProfile Skeleton;
    Skeleton.SourceType = 1025;
    for (auto* Creature : {Dormant, FallingControl})
    {
        Creature->Configure(nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, Skeleton);
        Creature->GetCharacterMovement()->bRunPhysicsWithNoController = true;
        Creature->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
    }

    // Reproduce level-first BeginPlay ordering: the level disables its pool,
    // then the creature's Super::BeginPlay registers default-enabled ticks.
    Dormant->SetSpawned(false);
    TestFalse(TEXT("The level initially disables dormant actor ticks"), Dormant->IsActorTickEnabled());
    TestFalse(TEXT("The level initially disables dormant movement ticks"), Dormant->GetCharacterMovement()->IsComponentTickEnabled());
    Dormant->DispatchBeginPlay();
    FallingControl->DispatchBeginPlay();

    // Check before any Tick guard could conceal a BeginPlay lifecycle failure.
    TestTrue(TEXT("The serialized dormant flag remains hidden after BeginPlay"), Dormant->IsHidden());
    TestFalse(TEXT("Creature BeginPlay does not reactivate dormant collision"), Dormant->GetActorEnableCollision());
    TestFalse(TEXT("Creature BeginPlay reasserts disabled actor ticks"), Dormant->IsActorTickEnabled());
    TestFalse(TEXT("Creature BeginPlay reasserts disabled movement ticks before physics runs"),
        Dormant->GetCharacterMovement()->IsComponentTickEnabled());
    TestTrue(TEXT("The ordinary control retains its active movement tick"),
        FallingControl->GetCharacterMovement()->IsComponentTickEnabled());

    uint64 TestFrame = GFrameCounter;
    const auto AdvanceWorldFrames = [&](int32 Count)
    {
        for (int32 Index = 0; Index < Count; ++Index)
        {
            // TickTaskManager queues each function once per GFrameCounter.
            // Synchronous local-world simulation needs distinct scoped frame
            // IDs, just as the existing timer-based regression fixtures do.
            TGuardValue<uint64> FrameCounter(GFrameCounter, ++TestFrame);
            World->Tick(LEVELTICK_All, 1.0f / 60.0f);
        }
    };

    // No floor is present. Real character physics takes the active control
    // below KillZ; a correctly dormant pool member cannot drift or be destroyed.
    AdvanceWorldFrames(240);
    TestTrue(FString::Printf(TEXT("Active character physics exercises KillZ destruction (remaining control Z %.3f)"),
        IsValid(FallingControl) ? FallingControl->GetActorLocation().Z : -100.0),
        !IsValid(FallingControl) || FallingControl->IsActorBeingDestroyed());
    if (!TestTrue(TEXT("Dormant summon owner survives the same four seconds and KillZ"),
        IsValid(Dormant) && !Dormant->IsActorBeingDestroyed())) { return false; }
    TestTrue(TEXT("Dormant pool placement is unchanged by world physics"), Dormant->GetActorLocation().Equals(PoolPosition, 0.01));

    Dormant->SetSpawned(true);
    TestFalse(TEXT("A later real release reveals the retained owner"), Dormant->IsHidden());
    TestTrue(TEXT("A later release restores actor collision"), Dormant->GetActorEnableCollision());
    TestTrue(TEXT("A later release restores actor ticks"), Dormant->IsActorTickEnabled());
    TestTrue(TEXT("A later release restores movement ticks"), Dormant->GetCharacterMovement()->IsComponentTickEnabled());
    AdvanceWorldFrames(6);
    TestTrue(TEXT("The released owner participates in ordinary falling physics again"),
        Dormant->GetActorLocation().Z < PoolPosition.Z - 0.1);
    return true;
}
#endif
