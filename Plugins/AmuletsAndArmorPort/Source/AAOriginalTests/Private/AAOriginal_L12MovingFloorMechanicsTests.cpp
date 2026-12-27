#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Engine/Level.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "PhysicsEngine/BodySetup.h"
#if WITH_EDITOR
#include "StaticMeshCompiler.h"
#endif
#include "NativeWadLevel.h"
#include "NativeWadPlayer.h"
#include "NativeWadEncounter.h"
#include "../../AAOriginal/Private/NativeWadRecoveryTrailReview.h"

namespace AAOriginalL12FloorMechanicsTests
{
    struct FObservation
    {
        double Floor = 0, Feet = 0;
        FVector Position = FVector::ZeroVector;
        bool Grounded = false, Supported = false;
    };
    struct FFixture
    {
        FAutomationTestBase& Test;
        UGameInstance* Instance = nullptr;
        UWorld* World = nullptr;
        ANativeWadLevel* Level = nullptr;
        ANativeWadPlayer* Player = nullptr;
        uint64 NativeFrame = GFrameCounter;
        explicit FFixture(FAutomationTestBase& InTest, FVector Start = FVector(980.415814, 3621.838658, -34.85))
            : Test(InTest)
        {
            auto* Saved = LoadObject<UWorld>(nullptr, TEXT("/Game/Maps/L12.L12"));
            if (!Test.TestNotNull(TEXT("Actual native L12 asset"), Saved) || !Saved->PersistentLevel)
            {
                return;
            }
            ANativeWadLevel* Template = nullptr;
            for (const auto& Actor : Saved->PersistentLevel->Actors)
            {
                if (auto* Found = Cast<ANativeWadLevel>(Actor.Get()))
                {
                    Template = Found;
                    break;
                }
            }
            if (!Test.TestNotNull(TEXT("Actual source geometry template"), Template))
            {
                return;
            }
            Template->GetRootComponent()->UpdateComponentToWorld();
            TArray<UStaticMesh*> Meshes;
            TInlineComponentArray<UStaticMeshComponent*> Source;
            Template->GetComponents(Source);
            for (auto* C : Source)
            {
                if (UStaticMesh* Mesh = C->GetStaticMesh())
                {
                    Meshes.AddUnique(Mesh);
                }
            }
#if WITH_EDITOR
            FStaticMeshCompilingManager::Get().FinishCompilation(Meshes);
#endif
            for (auto* Mesh : Meshes)
            {
                if (auto* Body = Mesh->GetBodySetup())
                {
                    Body->CreatePhysicsMeshes();
                }
            }
            Instance = NewObject<UGameInstance>(GEngine);
            Instance->InitializeStandalone();
            World = Instance->GetWorld();
            if (!World)
            {
                return;
            }
            World->URL = FURL(
                nullptr,
                TEXT("/Game/Maps/L12?game=/Script/Engine.GameModeBase?WadClass=4?WadCreated=1?WadReady=-1")
                TEXT("?WadRuneRules=1?WadItems=309?WadHealth=3000?WadMaxHealth=3000")
                TEXT("?WadMana=3000?WadMaxMana=3000?WadFood=0?WadWater=0"),
                TRAVEL_Absolute);
            if (!Test.TestTrue(TEXT("Ordinary native game mode"), World->SetGameMode(World->URL)))
            {
                return;
            }
#if WITH_EDITOR && UE_SUPPORT_FOR_ACTOR_TICK_DISABLE
            World->EnableActorTickAndUserCallbacks(true);
#endif
            FActorSpawnParameters Copy;
            Copy.Template = Template;
            Copy.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            Level =
                World->SpawnActor<ANativeWadLevel>(ANativeWadLevel::StaticClass(), Template->GetActorTransform(), Copy);
            if (!Level || !Level->GetSectors().IsValidIndex(58) || !Level->GetSectors()[22].Floor ||
                !Level->GetSectors()[56].Floor)
            {
                return;
            }
            // Initialize the copied level's topology and collision through the sector API
            // before spawning the player. The original level asset stays untouched.
            const double Floor22 = Level->GetSectors()[22].Floor->GetRelativeLocation().Z;
            Level->SetSectorFloorZ(22, Floor22 - 1);
            Level->SetSectorFloorZ(22, Floor22);
            Level->SetSectorFloorZ(56, -65);
            Level->SetSectorFloorZ(56, -64);
            TInlineComponentArray<UStaticMeshComponent*> Physics;
            Level->GetComponents(Physics);
            for (auto* C : Physics)
            {
                C->RecreatePhysicsState();
            }
            FActorSpawnParameters Spawn;
            Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            Player = World->SpawnActor<ANativeWadPlayer>(Level->GetActorTransform().TransformPosition(Start),
                                                         FRotator::ZeroRotator, Spawn);
            auto* PC = World->SpawnActor<APlayerController>();
            if (!Player || !PC)
            {
                Player = nullptr;
                return;
            }
            World->AddController(PC);
            PC->Possess(Player);
            World->InitializeActorsForPlay(World->URL);
            World->BeginPlay();
            if (!Test.TestTrue(TEXT("Real game world has begun play"), World->HasBegunPlay()))
            {
                Player = nullptr;
                return;
            }
            for (int32 Frame = 0; Frame < 30; ++Frame)
            {
                Tick(1.f / 60);
            }
        }
        ~FFixture()
        {
            if (Instance)
            {
                Instance->Shutdown();
            }
            if (World)
            {
                GEngine->DestroyWorldContext(World);
                World->DestroyWorld(false);
            }
        }
        void Tick(float Dt)
        {
            TGuardValue<uint64> Counter(GFrameCounter, ++NativeFrame);
            World->Tick(LEVELTICK_All, Dt);
        }
        bool Valid() { return World && Level && Player && Player->GetCharacterMovement()->IsMovingOnGround(); }
        FObservation Snapshot(const FString& Stage, int32 Frame)
        {
            FObservation R;
            auto* Move = Player->GetCharacterMovement();
            auto* Capsule = Player->GetCapsuleComponent();
            auto* Base = Player->GetMovementBase();
            FVector2D Heights;
            Level->GetSectorSurfaceHeights(56, Heights);
            R.Floor = Heights.X;
            R.Position = Player->GetActorLocation();
            R.Feet = Level->GetActorTransform()
                         .InverseTransformPosition(R.Position - FVector(0, 0, Capsule->GetScaledCapsuleHalfHeight()))
                         .Z;
            R.Grounded = Move->IsMovingOnGround();
            FFindFloorResult Floor;
            Move->FindFloor(R.Position, Floor, false);
            R.Supported = Floor.IsWalkableFloor() && !Floor.HitResult.bStartPenetrating &&
                          Floor.HitResult.GetActor() == Level && Floor.GetDistanceToFloor() >= 0 &&
                          Floor.GetDistanceToFloor() <= UCharacterMovementComponent::MAX_FLOOR_DIST;
            // Sample every frame. Limit the log to diagnostics around the handoff,
            // the initial lift and any loss of physical support.
            if (Frame == 0 || !R.Grounded || !R.Supported || Base != Level->GetSectors()[56].Floor.Get())
            {
                Test.AddInfo(
                    FString::Printf(TEXT("L12 %s frame %d floor %.6f feet %.6f position %s velocity %s mode %d ")
                                        TEXT("base %s saved base %s imparted %s physical gap %.6f hit %s"),
                                    *Stage, Frame, R.Floor, R.Feet, *R.Position.ToString(), *Move->Velocity.ToString(),
                                    int32(Move->MovementMode), *GetNameSafe(Base), *Move->OldBaseLocation.ToString(),
                                    *Move->GetImpartedMovementBaseVelocity().ToString(), Floor.GetDistanceToFloor(),
                                    *GetNameSafe(Floor.HitResult.GetComponent())));
            }
            return R;
        }
    };
} // namespace AAOriginalL12FloorMechanicsTests

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalL12RecoveryStair,
                                 "AAOriginal.WAD.Campaign.L12RecoveryStair",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAAOriginalL12RecoveryStair::RunTest(const FString&)
{
    using namespace AAOriginalL12FloorMechanicsTests;
    using namespace NativeWadRecoveryTrailReview;
    // Priest 19 samples 3256 through 3273. Priest 20 oscillated near the
    // same riser, but its timeout did not preserve its own trail cursor.
    const TArray<FVector> Trail{
        {-3513.878102263, 3600.118230407, -554.849999441},
        {-3514.940823608, 3600.352543084, -554.849999441},
        {-3516.341001740, 3600.700834990, -554.849999441},
        {-3518.072517116, 3601.161039192, -554.849999441},
        {-3519.123412863, 3601.509331090, -554.849999441},
        {-3520.474587762, 3601.958170223, -554.849999441},
        {-3521.500597272, 3602.300250729, -554.849999441},
        {-3522.864421256, 3602.755281641, -554.849999441},
        {-3524.559933685, 3603.321214680, -554.849999441},
        {-3526.581119617, 3603.996038715, -554.849999441},
        {-3528.922070783, 3604.777786514, -544.152376328},
        {-3531.576988392, 3605.664519065, -540.982733186},
        {-3534.540178881, 3606.654332543, -539.379144962},
        {-3537.806051935, 3607.745357647, -538.849999602},
        {-3541.369118614, 3608.935758974, -538.849999602},
        {-3545.223986969, 3610.223742034, -538.849999602},
        {-3549.365365378, 3611.607537251, -538.849999602},
        {-3553.788058180, 3613.085407136, -538.849999602},
    };
    struct FTiming
    {
        int32 PhysicsHz;
        int32 TicksPerDecision;
    };
    for (const FTiming Timing : {FTiming{30, 1}, FTiming{60, 1}, FTiming{60, 2}})
    {
        const int32 DecisionHz = Timing.PhysicsHz / Timing.TicksPerDecision;
        FFixture F(*this, Trail[0]);
        if (!TestTrue(TEXT("Grounded at the foot of the L12 step"), F.Valid()))
        {
            return false;
        }
        auto* Move = F.Player->GetCharacterMovement();
        FState State;
        FVector Previous = F.Player->GetActorLocation();
        double MaxDistance = 0;
        bool Complete = false;
        for (int32 Frame = 0; Frame < DecisionHz * 3; ++Frame)
        {
            const FVector Position = F.Player->GetActorLocation();
            if (!TestTrue(TEXT("Every stair approach stays grounded"), ObserveMotion(*F.Level, *F.Player, State)))
            {
                return false;
            }
            const int32 Pending = State.NextIndex;
            const auto Action = Plan(*F.Level, *F.Player, Trail, State);
            // A single movement can cross several samples, including the last.
            // Check each against that movement, independent of the reported cursor.
            for (int32 Index = Pending; Index < State.NextIndex; ++Index)
            {
                MaxDistance = FMath::Max(MaxDistance, FMath::PointDistToSegment(Trail[Index], Previous, Position));
            }
            Previous = Position;
            if (Action.bComplete)
            {
                Complete = true;
                break;
            }
            if (Action.bRejected || Action.bWait)
            {
                AddError(Action.Reason);
                break;
            }
            if (Action.bBrake)
            {
                Move->StopMovementImmediately();
            }
            const FVector Direction = (Action.SteeringTarget - Position).GetSafeNormal2D();
            for (int32 Tick = 0; Tick < Timing.TicksPerDecision; ++Tick)
            {
                F.Player->AddMovementInput(Direction, 1);
                F.Tick(1.f / Timing.PhysicsHz);
            }
        }
        AddInfo(FString::Printf(TEXT("L12 step at %d Hz decisions and %d Hz physics reached %d of %d samples ")
                                TEXT("with maximum distance %.6f at %s"),
                                DecisionHz, Timing.PhysicsHz, State.NextIndex, Trail.Num(), MaxDistance,
                                *F.Player->GetActorLocation().ToString()));
        TestTrue(TEXT("All samples were crossed on the recorded step within two units"),
                 Complete && State.NextIndex == Trail.Num() && MaxDistance <= 2.0);
        TestTrue(TEXT("The character stands on the upper tread"),
                 Move->IsMovingOnGround() && FMath::Abs(F.Player->GetActorLocation().Z - Trail.Last().Z) < 0.5);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalL12CoarseMovingFloor,
                                 "AAOriginal.WAD.Campaign.L12MovingFloorMechanics.CoarseCarry",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAAOriginalL12CoarseMovingFloor::RunTest(const FString&)
{
    using namespace AAOriginalL12FloorMechanicsTests;
    for (const double Rise : {32.0, 94.0})
    {
        FFixture F(*this);
        if (!TestTrue(TEXT("Actual player establishes native based support"), F.Valid()))
        {
            return false;
        }
        int32 VisibleBodies = 0;
        for (TActorIterator<ANativeWadGuardian> G(F.World); G; ++G)
        {
            if (!G->IsHidden() && G->GetActorEnableCollision())
            {
                ++VisibleBodies;
            }
        }
        TestEqual(TEXT("Coarse-carry baseline has no live collision guardian"), VisibleBodies, 0);
        const auto Before = F.Snapshot(FString::Printf(TEXT("%.0f-unit rise before source call"), Rise), 0);
        if (!TestTrue(TEXT("Actual movable floor is the player's based support"),
                      F.Player->GetMovementBase() == F.Level->GetSectors()[56].Floor.Get()))
        {
            return false;
        }
        // Deliberate fixture-only floor increment through the actual production
        // floor/stack path. Observe immediately, before any UE movement/base tick.
        F.Level->SetSectorFloorZ(56, Before.Floor + Rise);
        const auto Immediate =
            F.Snapshot(FString::Printf(TEXT("%.0f-unit rise immediately after source push"), Rise), 0);
        TestTrue(TEXT("The source floor update raises its sole based player"),
                 Immediate.Position.Z > Before.Position.Z);
        bool Supported = true;
        for (int32 Frame = 1; Frame <= 4; ++Frame)
        {
            F.Tick(1.f / 30);
            const auto After = F.Snapshot(FString::Printf(TEXT("%.0f-unit rise after world tick"), Rise), Frame);
            Supported &= After.Grounded && After.Supported;
        }
        TestTrue(TEXT("A single source lift is not applied twice by UE based movement"), Supported);
    }
    FFixture F(*this);
    if (!TestTrue(TEXT("Actual 30 Hz activity fixture is grounded"), F.Valid()))
    {
        return false;
    }
    if (!TestTrue(TEXT("Run the actual persisted passage activity 1"), F.Level->RunWadActivity(1, F.Player)))
    {
        return false;
    }
    bool High = false, Supported = true;
    double MaxDelta = 0;
    for (int32 Frame = 0; Frame < 40; ++Frame)
    {
        const auto Before = F.Snapshot(TEXT("activity 1 at 30 Hz before tick"), Frame);
        F.Tick(1.f / 30);
        const auto After = F.Snapshot(TEXT("activity 1 at 30 Hz after tick"), Frame);
        MaxDelta = FMath::Max(MaxDelta, After.Floor - Before.Floor);
        High |= FMath::Abs(After.Floor - 30) < 0.001;
        Supported &= After.Grounded && After.Supported;
    }
    TestTrue(TEXT("Actual 30 Hz script steps exceed the normal standing gap"), MaxDelta > 2.15);
    TestTrue(TEXT("Actual persisted script reaches 30"), High);
    TestTrue(TEXT("Actual 30 Hz source lift retains independent native grounded support"), Supported);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalL12MovingFloorEntry,
                                 "AAOriginal.WAD.Campaign.L12MovingFloorMechanics.Entry",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAAOriginalL12MovingFloorEntry::RunTest(const FString&)
{
    using namespace AAOriginalL12FloorMechanicsTests;
    for (const int32 Rate : {30, 60})
    {
        for (const int32 Approach : {58, 57})
        {
            // Both doorways have a 164-unit ceiling. Start inside the doorway and
            // walk into 56 while the last steps of the authored lift are running.
            const double Sign = Approach == 58 ? -1.0 : 1.0;
            const double Edge = Approach == 58 ? 992.0 : 800.0;
            // Account for acceleration from rest at each tick rate. The penultimate
            // step should put the center about 5.15 units past the floor seam.
            const double RunUp = Rate == 30 ? 19.547429 : 21.305189;
            const FVector Start(Edge - Sign * RunUp, 3621.992159, 59.15);
            FFixture F(*this, Start);
            if (!TestTrue(TEXT("Grounded in the authored doorway"), F.Valid()))
            {
                return false;
            }
            const auto Sector = [&]() { return F.Level->FindWadSector(FVector2D(F.Player->GetActorLocation())); };
            TestEqual(TEXT("Entered from the intended source sector"), Sector(), Approach);
            if (!TestTrue(TEXT("Start the original rising passage"), F.Level->RunWadActivity(1, F.Player)))
            {
                return false;
            }
            const float Dt = 1.f / Rate;
            const FString Label = FString::Printf(TEXT("entry from %d at %d Hz"), Approach, Rate);
            bool CrossedDuringRise = false, High = false, Stable = true;
            UPrimitiveComponent* Lip = nullptr;
            FVector LipBefore = FVector::ZeroVector;
            double PeakZ = F.Player->GetActorLocation().Z;
            for (int32 Frame = 0; Frame < Rate + Rate / 5; ++Frame)
            {
                const bool Walking = Frame >= Rate - Rate / 5;
                if (Walking)
                {
                    F.Player->AddMovementInput(FVector(Sign, 0, 0), 1);
                }
                F.Tick(Dt);
                if (!Walking)
                {
                    continue;
                }
                const auto After = F.Snapshot(Label, Frame);
                PeakZ = FMath::Max(PeakZ, After.Position.Z);
                if (Frame == Rate - 2)
                {
                    Lip = F.Player->GetMovementBase();
                    if (Lip)
                    {
                        LipBefore = Lip->GetComponentLocation();
                    }
                    TestTrue(Label + TEXT(" does not inherit velocity from a changing wall span"),
                             F.Player->GetCharacterMovement()->GetImpartedMovementBaseVelocity().IsNearlyZero());
                    TestTrue(Label + TEXT(" samples the recorded seam before the last lift tick"),
                             FMath::IsNearlyEqual((After.Position.X - Edge) * Sign, 5.147246, 0.1));
                }
                if (Frame == Rate - 1 && IsValid(Lip))
                {
                    AddInfo(FString::Printf(TEXT("%s prior base %s moved from %s to %s"), *Label, *GetNameSafe(Lip),
                                            *LipBefore.ToString(), *Lip->GetComponentLocation().ToString()));
                }
                CrossedDuringRise |= Sector() == 56 && After.Floor < 29.999;
                High |= After.Floor >= 29.999;
                Stable &= After.Grounded && After.Position.Z <= Start.Z + UCharacterMovementComponent::MAX_FLOOR_DIST;
            }
            AddInfo(FString::Printf(TEXT("%s peak Z %.6f"), *Label, PeakZ));
            TestTrue(Label + TEXT(" crosses the edge before the lift stops"), CrossedDuringRise);
            TestTrue(Label + TEXT(" remains grounded without an upward launch"), Stable);
            const auto End = F.Snapshot(Label, Rate + Rate / 5);
            TestTrue(Label + TEXT(" finishes on physical passage support"),
                     High && Sector() == 56 && End.Supported &&
                         F.Player->GetMovementBase() == F.Level->GetSectors()[56].Floor.Get());
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalL12MovingFloorGuardian,
                                 "AAOriginal.WAD.Campaign.L12MovingFloorMechanics.GuardianStack",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAAOriginalL12MovingFloorGuardian::RunTest(const FString&)
{
    using namespace AAOriginalL12FloorMechanicsTests;
    const auto* Saved = LoadObject<UWorld>(nullptr, TEXT("/Game/Maps/L12.L12"));
    if (!Saved || !Saved->PersistentLevel)
    {
        AddError(TEXT("Missing L12 encounter assets"));
        return false;
    }
    for (const int32 Thing : {495, 496})
    {
        const FName Tag(*FString::Printf(TEXT("WAD Creature Thing %d"), Thing));
        ANativeWadGuardian* Template = nullptr;
        for (const auto& Actor : Saved->PersistentLevel->Actors)
        {
            auto* Guardian = Cast<ANativeWadGuardian>(Actor.Get());
            if (Guardian && Guardian->ActorHasTag(Tag))
            {
                Template = Guardian;
                break;
            }
        }
        if (!TestNotNull(TEXT("Actual L12 Skeleton Knight template"), Template))
        {
            return false;
        }
        for (const int32 Offset : {20, 26})
        {
            FFixture F(*this);
            if (!TestTrue(TEXT("Standing player before the fixture lift"), F.Valid()))
            {
                return false;
            }
            const auto Before = F.Snapshot(TEXT("guardian initial"), 0);
            // These are deliberate test placements, not a reconstruction of the
            // positions of 495 or 496 in the campaign. Diagonal separation keeps
            // the circular capsules apart while testing the original square bounds.
            const FVector Start(Before.Position.X - Offset, Before.Position.Y - 20, Before.Floor + 38);
            FActorSpawnParameters Spawn;
            Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            auto* Knight = F.World->SpawnActor<ANativeWadGuardian>(Start, FRotator::ZeroRotator, Spawn);
            if (!TestNotNull(TEXT("Native guardian"), Knight))
            {
                return false;
            }
            Knight->ConfigureFrom(*Template);
            auto* Capsule = Knight->GetCapsuleComponent();
            const double Height = Knight->GetEncounterProfile().SpriteSize.Y;
            AddInfo(FString::Printf(TEXT("L12 guardian %d type %d height %.3f capsule %.3f/%.3f offset %d"), Thing,
                                    Knight->GetSourceType(), Height, Capsule->GetScaledCapsuleRadius(),
                                    Capsule->GetScaledCapsuleHalfHeight(), Offset));
            if (!TestTrue(TEXT("Baked Skeleton Knight has its original body and live collision"),
                          Knight->GetSourceType() == 1025 && Height == 76 && Capsule->GetScaledCapsuleRadius() == 15 &&
                              Capsule->GetScaledCapsuleHalfHeight() == 38 && Knight->GetActorEnableCollision() &&
                              !Knight->IsHidden() && !Knight->IsDefeated()))
            {
                return false;
            }
            // The player's initial integer feet are -62. Only the knight at -64
            // is directly lifted. Test the stack before any UE or AI update.
            TestEqual(TEXT("Player starts clear of direct lift"), FMath::FloorToDouble(Before.Feet), -62.0);
            F.Level->SetSectorFloorZ(56, -62);
            const auto After = F.Snapshot(TEXT("guardian source lift"), 0);
            TestEqual(TEXT("The floor lifts the knight exactly once"), Knight->GetActorLocation().Z, Start.Z + 2.0);
            if (Offset == 20)
            {
                TestEqual(TEXT("Original square overlap lifts the player onto the knight"), After.Feet, -62.0 + Height);
            }
            else
            {
                TestEqual(TEXT("Outside the radius sum the knight cannot lift the player"), After.Position,
                          Before.Position);
            }
        }
    }
    return true;
}
