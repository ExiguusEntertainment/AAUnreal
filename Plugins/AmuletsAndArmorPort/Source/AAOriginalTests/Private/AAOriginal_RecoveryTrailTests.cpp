#include "Misc/AutomationTest.h"
#include "../../AAOriginal/Private/NativeWadRecoveryTrailReview.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Engine/Level.h"
#include "Engine/StaticMesh.h"
#include "Components/InputComponent.h"
#include "PhysicsEngine/BodySetup.h"
#if WITH_EDITOR
#include "StaticMeshCompiler.h"
#endif
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "NativeWadLevel.h"
#include "NativeWadPlayer.h"
#include "UObject/UnrealType.h"

#if WITH_DEV_AUTOMATION_TESTS
namespace AAOriginalRecoveryTrailTests
{
    enum class EFloor { Normal, Drop, LowCeiling };
    struct FFixture
    {
        UGameInstance* Instance=nullptr; UWorld* World=nullptr;
        ANativeWadLevel* Level=nullptr; ANativeWadPlayer* Player=nullptr;
        explicit FFixture(FVector2D Start=FVector2D::ZeroVector, EFloor Kind=EFloor::Normal)
        {
            Instance=NewObject<UGameInstance>(GEngine); Instance->InitializeStandalone(); World=Instance->GetWorld(); if(!World){return;}
            World->URL=FURL(nullptr,TEXT("/Game/Maps/L22?WadClass=4?WadCreated=1?WadRuneRules=1?WadItems=309?WadReady=-1")
                TEXT("?WadHealth=3000?WadMaxHealth=3000?WadMana=3000?WadMaxMana=3000?WadFood=0?WadWater=0"),TRAVEL_Absolute);
            Level=World->SpawnActor<ANativeWadLevel>(); if(!Level){return;}
            const auto* Property=FindFProperty<FArrayProperty>(ANativeWadLevel::StaticClass(),TEXT("Sectors")); if(!Property){return;}
            auto& Sectors=*Property->ContainerPtrToValuePtr<TArray<FAAWadNativeSector>>(Level);
            const auto Surface=[&](double Z)
            {
                auto* C=NewObject<UStaticMeshComponent>(Level); C->SetMobility(EComponentMobility::Movable);
                C->SetupAttachment(Level->GetRootComponent()); C->SetRelativeLocation(FVector(0,0,Z)); C->RegisterComponent(); return C;
            };
            const auto Room=[&](double MinimumX,double MaximumX,double Floor,double Ceiling)
            {
                auto& Row=Sectors.AddDefaulted_GetRef(); Row.Floor=Surface(Floor); Row.Ceiling=Surface(Ceiling);
                Row.RepairedBoundaryPoints={{MinimumX,-1000},{MaximumX,-1000},{MaximumX,-1000},{MaximumX,1000},
                    {MaximumX,1000},{MinimumX,1000},{MinimumX,1000},{MinimumX,-1000}};
                Box(FVector((MinimumX+MaximumX)*0.5,0,Floor-5),FVector((MaximumX-MinimumX)*0.5,1000,5));
            };
            if(Kind==EFloor::Normal){Room(-1000,1000,0,256);}
            else
            {
                Room(-1000,16,0,256); Room(16,1000,Kind==EFloor::Drop?-96:0,Kind==EFloor::LowCeiling?40:256);
                if(Kind==EFloor::LowCeiling){Box(FVector(508,0,70),FVector(492,1000,30));}
            }
            Level->SetSectorFloorZ(0,0);
            FActorSpawnParameters Spawn; Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            Player=World->SpawnActor<ANativeWadPlayer>(FVector(Start,29.15),FRotator::ZeroRotator,Spawn);
            auto* PC=World->SpawnActor<APlayerController>(); if(!Player||!PC){return;}
            World->AddController(PC); PC->Possess(Player); Player->DispatchBeginPlay();
            Player->GetCharacterMovement()->Activate(true); Player->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
        }
        ~FFixture()
        {if(Instance){Instance->Shutdown();}if(World){GEngine->DestroyWorldContext(World);World->DestroyWorld(false);}}
        bool Valid()const{return Player&&Level&&Player->GetCharacterMovement()->IsMovingOnGround();}
        UBoxComponent* Box(FVector Center,FVector Extent)
        {
            auto* C=NewObject<UBoxComponent>(Level); C->SetupAttachment(Level->GetRootComponent());
            C->SetBoxExtent(Extent); C->SetRelativeLocation(Center); C->SetCollisionProfileName(TEXT("BlockAll"));
            C->RegisterComponent(); Level->AddInstanceComponent(C); return C;
        }
        void Tick(FVector Direction,bool Brake=false)
        {
            constexpr float Delta=1.0f/60.0f; World->DeltaTimeSeconds=Delta; World->TimeSeconds+=Delta;
            if(Brake){Player->GetCharacterMovement()->StopMovementImmediately();}
            Player->AddMovementInput(Direction,1); Player->GetCharacterMovement()->TickComponent(Delta,LEVELTICK_All,nullptr);
        }
        NativeWadRecoveryTrailReview::FPlan Follow(TConstArrayView<FVector> Trail,NativeWadRecoveryTrailReview::FState& State)
        {
            const auto Result=NativeWadRecoveryTrailReview::Plan(*Level,*Player,Trail,State);
            if(Result.bComplete||Result.bRejected||Result.bWait){Player->GetCharacterMovement()->StopMovementImmediately();return Result;}
            Tick((Result.SteeringTarget-Player->GetActorLocation()).GetSafeNormal2D(),Result.bBrake); return Result;
        }
    };
    TArray<FVector> Straight(int32 Length=450)
    {TArray<FVector> Trail;for(int32 X=0;X<=Length;++X){Trail.Add(FVector(X,0,29.15));}return Trail;}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalRecoveryTrailProgress,"AAOriginal.WAD.Campaign.RecoveryTrailReachedProgress",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalRecoveryTrailProgress::RunTest(const FString& Parameters)
{
    using namespace NativeWadRecoveryTrailReview;
    const TArray<FVector> Points{{1,0,0},{3,0,0},{6,0,0},{9,0,0}};
    TestEqual(TEXT("One actual short movement consumes every reached ordered crumb, without one-frame pauses"),
        AdvanceReached(Points,0,FVector::ZeroVector,FVector(6,0,0),true),3);
    TestEqual(TEXT("Teleport-sized displacement cannot consume the recorded route"),
        AdvanceReached(Points,0,FVector::ZeroVector,FVector(80,0,0),true),0);
    const TArray<FVector> Turn{{5,0,0},{5,5,0}};
    TestEqual(TEXT("Passing a corner's first point does not advance its unwalked outgoing segment"),
        AdvanceReached(Turn,0,FVector::ZeroVector,FVector(6,0,0),true),1);
    const TArray<FVector> Reverse{{5,0,0},{1,0,0}};
    TestEqual(TEXT("Reverse path order cannot reuse a point passed before the pending turnaround"),
        AdvanceReached(Reverse,0,FVector::ZeroVector,FVector(6,0,0),true),1);
    const TArray<FVector> Step{{2,0,32}};
    TestEqual(TEXT("A real short grounded32-unit step is not mistaken for flight"),
        AdvanceReached(Step,0,FVector::ZeroVector,FVector(2,0,32),true),1);
    const TArray<FVector> Stair{{0,0,0},{4,0,2},{8,0,6},{12,0,10},{16,0,16}};
    const FVector Under(17,0,11);
    TestEqual(TEXT("A stair retry steers toward an already reached point"),StairApproach(Stair,4,Under,0),2);
    TestEqual(TEXT("Being under the step never consumes the pending point"),AdvanceReached(Stair,4,Under,Under,false),4);
    TestEqual(TEXT("A real subsequent step onto the tread advances"),AdvanceReached(Stair,4,Under,Stair[4],true),5);
    TestEqual(TEXT("A deep drop cannot request a stair retry"),StairApproach(Stair,4,FVector(16,0,-32),0),INDEX_NONE);
    TestEqual(TEXT("Four retries exhaust the approach choices"),StairApproach(Stair,4,Under,4),INDEX_NONE);
    const TArray<FVector> Corner{{0,0,0},{0,6,2},{4,6,4},{6,6,8}};
    TestEqual(TEXT("The stair retry cannot cut a corner"),StairApproach(Corner,3,FVector(6,6,4),0),INDEX_NONE);
    const TArray<FVector> VerticalGap{{2,0,96}};
    TestEqual(TEXT("Large vertical discontinuity cannot consume source stairs"),
        AdvanceReached(VerticalGap,0,FVector::ZeroVector,FVector(2,0,96),true),0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalRecoveryTrailGuards,"AAOriginal.WAD.Campaign.RecoveryTrailGeometryGuards",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalRecoveryTrailGuards::RunTest(const FString& Parameters)
{
    using namespace NativeWadRecoveryTrailReview;
    const TArray<FVector> Corner{{10,0,0},{20,0,0},{20,10,0}};
    TestTrue(TEXT("Recorded straight samples permit a bounded chord"),ChordFollowsTrail(Corner,0,1,FVector::ZeroVector));
    TestFalse(TEXT("Lookahead cannot cut through an unwalked right-angle corner"),ChordFollowsTrail(Corner,0,2,FVector::ZeroVector));
    auto Long=AAOriginalRecoveryTrailTests::Straight();
    TestFalse(TEXT("Lookahead is limited to32 recorded arc units"),ChordFollowsTrail(Long,0,33,FVector(0,0,29.15)));
    TestTrue(TEXT("Unchanged native32-unit step is supported when headroom fits"),SupportAllows(32,128,0,27,44));
    TestFalse(TEXT("A96-unit downward ledge is rejected"),SupportAllows(-96,128,0,27,44));
    TestFalse(TEXT("A45-unit rise exceeds actual existing MaxStep44"),SupportAllows(45,128,0,27,44));
    TestFalse(TEXT("Missing capsule headroom is rejected"),SupportAllows(0,54,0,27,44));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalRecoveryTrailPace,"AAOriginal.WAD.Campaign.RecoveryTrailNativePace",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalRecoveryTrailPace::RunTest(const FString& Parameters)
{
    using namespace NativeWadRecoveryTrailReview;
    AAOriginalRecoveryTrailTests::FFixture Fast,ResetEveryFrame;
    if(!TestTrue(TEXT("Controlled native walking fixtures are grounded"),Fast.Valid()&&ResetEveryFrame.Valid())){return false;}
    const auto Trail=AAOriginalRecoveryTrailTests::Straight(); FState State;
    const float Cap=Fast.Player->GetCharacterMovement()->MaxWalkSpeed,Acceleration=Fast.Player->GetCharacterMovement()->MaxAcceleration;
    bool Invalid=false;
    for(int32 Frame=0;Frame<120;++Frame)
    {
        const auto P=Fast.Follow(Trail,State); Invalid|=P.bRejected||P.bWait;
        ResetEveryFrame.Tick(FVector::ForwardVector,true); // Explicit old controller defect, no velocity injection.
    }
    TestFalse(TEXT("Dense one-unit crumbs do not interrupt valid grounded walking"),Invalid);
    TestTrue(TEXT("Two simulation seconds travel over300 units through real native movement"),Fast.Player->GetActorLocation().X>300);
    TestTrue(TEXT("Continuous input outruns the old per-frame stop defect by over3x"),
        Fast.Player->GetActorLocation().X>ResetEveryFrame.Player->GetActorLocation().X*3);
    TestEqual(TEXT("Planner does not alter the production190 speed cap"),Fast.Player->GetCharacterMovement()->MaxWalkSpeed,Cap);
    TestEqual(TEXT("Planner does not alter production acceleration"),Fast.Player->GetCharacterMovement()->MaxAcceleration,Acceleration);
    TestTrue(TEXT("Actual attained native speed remains below the unchanged cap"),Fast.Player->GetVelocity().Size2D()<=Cap+0.1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalRecoveryTrailCorner,"AAOriginal.WAD.Campaign.RecoveryTrailPhysicalCorner",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalRecoveryTrailCorner::RunTest(const FString& Parameters)
{
    using namespace NativeWadRecoveryTrailReview;
    AAOriginalRecoveryTrailTests::FFixture Fixture(FVector2D(0,-8)); if(!Fixture.Valid()){return false;}
    auto* Wall=Fixture.Box(FVector(150,50,50),FVector(40,40,50));
    TArray<FVector> Trail;
    for(int32 X=0;X<=216;++X){Trail.Add(FVector(X,-8,29.15));}
    for(int32 Y=-7;Y<=180;++Y){Trail.Add(FVector(216,Y,29.15));}
    FState State; bool Completed=false,Invalid=false,InsideWall=false,InvalidChord=false;
    int32 Brakes=0;
    for(int32 Frame=0;Frame<1800;++Frame)
    {
        const auto Before=Fixture.Player->GetActorLocation(); const auto P=Fixture.Follow(Trail,State);
        Invalid|=P.bRejected||P.bWait;
        if(P.bComplete){Completed=true;break;}
        if(P.bBrake){++Brakes;}
        if(P.TargetIndex>P.NextIndex&&!ChordFollowsTrail(Trail,P.NextIndex,P.TargetIndex,Before)){InvalidChord=true;}
        const FVector Position=Fixture.Player->GetActorLocation();
        InsideWall|=Position.X>110&&Position.X<190&&Position.Y>10&&Position.Y<90;
        if(P.bRejected){break;}
    }
    TestTrue(TEXT("Continuous real capsule motion completes the recorded L-shaped route"),Completed);
    TestFalse(TEXT("Follower never leaves supported walking or invents a skipped chord"),Invalid||InvalidChord);
    TestFalse(TEXT("Actual capsule never cuts through the inner corner obstacle"),InsideWall);
    TestTrue(TEXT("A genuine change of direction may brake without resetting every straight frame"),Brakes>0&&Brakes<120);
    TestTrue(TEXT("Physical endpoint is actually reached within source review tolerance"),
        FVector::Dist(Fixture.Player->GetActorLocation(),Trail.Last())<=2.01);
    TestTrue(TEXT("Fixture wall remains collidable throughout movement"),Wall->GetCollisionEnabled()!=ECollisionEnabled::NoCollision);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalRecoveryTrailRuntimeGuards,"AAOriginal.WAD.Campaign.RecoveryTrailRuntimeNegatives",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalRecoveryTrailRuntimeGuards::RunTest(const FString& Parameters)
{
    using namespace NativeWadRecoveryTrailReview;
    const auto Trail=AAOriginalRecoveryTrailTests::Straight(80);
    AAOriginalRecoveryTrailTests::FFixture Drop(FVector2D::ZeroVector,AAOriginalRecoveryTrailTests::EFloor::Drop);
    if(!Drop.Valid()){return false;} FState State; bool Waited=false;
    for(int32 Frame=0;Frame<120;++Frame){const auto P=Drop.Follow(Trail,State);if(P.bWait){Waited=true;break;}if(P.bRejected){break;}}
    TestTrue(TEXT("Dense source-floor checks stop before an actual unsupported96-unit drop"),Waited&&Drop.Player->GetActorLocation().X<16);
    AAOriginalRecoveryTrailTests::FFixture Low(FVector2D::ZeroVector,AAOriginalRecoveryTrailTests::EFloor::LowCeiling);
    if(!Low.Valid()){return false;} State.Reset();
    for(int32 Frame=0;Frame<120;++Frame){const auto P=Low.Follow(Trail,State);if(P.bRejected){break;}}
    TestTrue(TEXT("Actual low-ceiling obstacle cannot be bypassed by a lookahead target"),Low.Player->GetActorLocation().X<16);
    AAOriginalRecoveryTrailTests::FFixture Wall; if(!Wall.Valid()){return false;}
    Wall.Box(FVector(16,0,60),FVector(0.25,100,60)); State.Reset();
    const auto Blocked=Plan(*Wall.Level,*Wall.Player,Trail,State);
    TestTrue(TEXT("Full capsule sweep does not select a farther point through a wall"),Blocked.TargetIndex<6);
    auto Mutated=Trail; Mutated.Add(FVector(81,0,29.15));
    TestTrue(TEXT("Recovery trail mutation is rejected"),Plan(*Wall.Level,*Wall.Player,Mutated,State).bRejected);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalRecoveryTrailDeferredMotion,
 "AAOriginal.WAD.Campaign.L12RecoveryDeferredNativeMotion",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalRecoveryTrailDeferredMotion::RunTest(const FString&)
{
 using namespace NativeWadRecoveryTrailReview;
 auto* Saved=LoadObject<UWorld>(nullptr,TEXT("/Game/Maps/L12.L12"));
 if(!TestNotNull(TEXT("Actual saved L12"),Saved)||!Saved->PersistentLevel){return false;}
 ANativeWadLevel* Template=nullptr;
 for(const auto& Actor:Saved->PersistentLevel->Actors){if(auto* Found=Cast<ANativeWadLevel>(Actor.Get())){Template=Found;break;}}
 if(!TestNotNull(TEXT("Actual L12 step geometry"),Template)){return false;}
 Template->GetRootComponent()->UpdateComponentToWorld();TArray<UStaticMesh*> Meshes;TInlineComponentArray<UStaticMeshComponent*> Components;Template->GetComponents(Components);
 for(auto* C:Components){if(UStaticMesh* Mesh=C->GetStaticMesh()){Meshes.AddUnique(Mesh);}}
#if WITH_EDITOR
 FStaticMeshCompilingManager::Get().FinishCompilation(Meshes);
#endif
 for(auto* Mesh:Meshes){if(auto* Body=Mesh->GetBodySetup()){Body->CreatePhysicsMeshes();}}
 auto* Instance=NewObject<UGameInstance>(GEngine);Instance->InitializeStandalone();auto* World=Instance->GetWorld();if(!World){Instance->Shutdown();return false;}
 struct FCleanup{UGameInstance* I;UWorld* W;~FCleanup(){I->Shutdown();GEngine->DestroyWorldContext(W);W->DestroyWorld(false);}} Cleanup{Instance,World};
 World->URL=FURL(nullptr,TEXT("/Game/Maps/L12?game=/Script/Engine.GameModeBase?WadClass=4?WadCreated=1?WadReady=-1?WadRuneRules=1?WadItems=309,310,311,312,313,314,315,316,317?WadHealth=3280?WadMaxHealth=4380?WadMana=6220?WadMaxMana=6220?WadLevel=6?WadFood=0?WadWater=0"),TRAVEL_Absolute);
 if(!TestTrue(TEXT("Native game mode"),World->SetGameMode(World->URL))){return false;}
#if WITH_EDITOR && UE_SUPPORT_FOR_ACTOR_TICK_DISABLE
 World->EnableActorTickAndUserCallbacks(true);
#endif
 FActorSpawnParameters Copy;Copy.Template=Template;Copy.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
 auto* Level=World->SpawnActor<ANativeWadLevel>(ANativeWadLevel::StaticClass(),Template->GetActorTransform(),Copy);
 if(!TestNotNull(TEXT("Independent actual L12"),Level)){return false;}
 const double Floor22=Level->GetSectors()[22].Floor->GetRelativeLocation().Z;Level->SetSectorFloorZ(22,Floor22-1);Level->SetSectorFloorZ(22,Floor22);
 TInlineComponentArray<UStaticMeshComponent*> Physics;Level->GetComponents(Physics);for(auto* C:Physics){C->RecreatePhysicsState();}
 World->InitializeActorsForPlay(World->URL);World->BeginPlay();if(!TestTrue(TEXT("Native world has begun play"),World->HasBegunPlay())){return false;}
 FActorSpawnParameters Spawn;Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
 // Exact P18 stored previous position and original samples1829..1840.
 // Initial190-unit velocity is explicit fixture bootstrap using the observed
 // normal native heading, not a claim that its missing callback was identified.
 const FVector Start(1602.613627014772,3314.569040483511,48.866651989508);
 const FVector InitialVelocity(-187.703597324530,29.450968599207,0);
 const auto NewWalker=[&]()
 {
  auto* Player=World->SpawnActor<ANativeWadPlayer>(Start,FRotator::ZeroRotator,Spawn);auto* PC=World->SpawnActor<APlayerController>();
  if(Player&&PC){World->AddController(PC);PC->Possess(Player);Player->GetCharacterMovement()->Activate(true);Player->GetCharacterMovement()->SetMovementMode(MOVE_Walking);}return Player;
 };
 const auto Remove=[&](ANativeWadPlayer* Player){if(auto* PC=Player->GetController()){PC->Destroy();}Player->Destroy();};
 uint64 NativeFrame=GFrameCounter;const auto Tick=[&](){TGuardValue<uint64> Counter(GFrameCounter,++NativeFrame);World->Tick(LEVELTICK_All,1.f/60);};
 const TArray<FVector> Trail{
  {1619.917973191654,3311.854283716448,29.150001055993},
  {1613.661181136881,3312.835949891050,29.150001055993},
  {1607.404389082108,3313.817616065651,46.136751087128},
  {1601.147597213802,3314.799282210996,49.109634769743},
  {1594.890805159030,3315.780948385598,49.109634769743},
  {1588.634013104257,3316.762614560200,49.109634769743},
  {1582.377221049484,3317.744280734802,49.109634769743},
  {1576.120428994711,3318.725946909403,49.109634769743},
  {1573.993716747857,3319.059619733683,49.109634769743},
  {1572.092382788173,3319.357931587187,49.109634769743},
  {1570.392542656251,3319.624629848074,49.109634769743},
  {1568.872843047787,3319.863064766180,49.109634769743}};
 const FVector Heading=InitialVelocity.GetSafeNormal2D();
 auto* Player=NewWalker();if(!TestNotNull(TEXT("Actual recovery walker"),Player)){return false;}
 auto* Input=NewObject<UInputComponent>(Player);Player->SetupPlayerInputComponent(Input);
 const auto Key=[&](FKey K){for(const auto& B:Input->KeyBindings){if(B.KeyEvent==IE_Pressed&&B.Chord==FInputChord(K)){B.KeyDelegate.Execute(K);return true;}}return false;};
 Player->GetCharacterMovement()->Velocity=InitialVelocity; // fixture setup only
 FState State;State.NextIndex=4;State.PreviousPosition=Start;State.bHavePrevious=true;
 if(!TestTrue(TEXT("Actual captured previous pose starts a bounded physical observation"),ObserveMotion(*Level,*Player,State))){return false;}
 const auto InitialPlan=Plan(*Level,*Player,Trail,State);
 if(!TestFalse(TEXT("The actual stored previous pose is accepted before controller preemption"),InitialPlan.bRejected)){return false;}
 const FVector BeforePause=State.PreviousPosition;const int32 CursorBefore=State.NextIndex,ManaBefore=Player->GetMana();
 // One known ordinary held-input controller interval precedes the release.
 // Its two real physics frames must also remain visible to deferred planning.
 for(int32 Frame=0;Frame<2;++Frame){Player->AddMovementInput(Heading,1);Tick();}
 // Model the caller's bounded early-return interval. Ordinary input is
 // released while real rune/cast input and native ground friction continue.
 // The planner is gated; physical observation must continue every30Hz tick.
 for(int32 Frame=0;Frame<30;++Frame)
 {
  if(Frame%2==0)
  {
   TestTrue(TEXT("Each preempted controller tick still observes bounded real motion"),ObserveMotion(*Level,*Player,State));
   if(Frame==0){Key(EKeys::NumPadFour);}else if(Frame==2){Key(EKeys::NumPadFive);}else if(Frame==4){Key(EKeys::RightMouseButton);}
  }
  Tick();
 }
 TestEqual(TEXT("Deferred observation grants no cursor credit while Plan is gated"),State.NextIndex,CursorBefore);
 TestTrue(TEXT("Owned ordinary utility input retains its actual mana cost"),Player->GetMana()<ManaBefore);
 const FVector AfterPause=Player->GetActorLocation();ObserveMotion(*Level,*Player,State);
 const int32 Queued=State.Motion.Deferred.Num();
 TestTrue(TEXT("Actual ground friction crosses more than24 aggregate units during the pause"),FVector::Dist2D(BeforePause,AfterPause)>24);
 const auto Resumed=Plan(*Level,*Player,Trail,State);
 TestFalse(TEXT("Resumed planning must not call queued ordinary short movements an instantaneous teleport"),Resumed.bRejected);
 if(!Resumed.bRejected){TestTrue(TEXT("Only physically crossed original samples advance on resume"),State.NextIndex>CursorBefore);}
 AddInfo(FString::Printf(TEXT("L12 deferred native motion before%s after%s aggregate%.9f queued%d samples%d cursor%d->%d grounded%d reason%s"),*BeforePause.ToString(),*AfterPause.ToString(),FVector::Dist2D(BeforePause,AfterPause),Queued,State.Motion.Samples,CursorBefore,State.NextIndex,Player->GetCharacterMovement()->IsMovingOnGround(),*Resumed.Reason));Remove(Player);
 // Controlled observed poses isolate negative observer semantics; these are
 // not claimed as gameplay walking, casting or complete campaign recovery.
 AAOriginalRecoveryTrailTests::FFixture Flat;if(!Flat.Valid()){return false;}
 FState Jump;ObserveMotion(*Flat.Level,*Flat.Player,Jump);Flat.Player->SetActorLocation(FVector(25,0,29.15));
 TestFalse(TEXT("A single25-unit jump remains refused by the unchanged24-unit guard"),ObserveMotion(*Flat.Level,*Flat.Player,Jump));TestEqual(TEXT("Refused jump consumes no original samples"),Jump.NextIndex,0);
 Flat.Player->SetActorLocation(FVector(0,0,29.15));FState Around;const TArray<FVector> Unvisited{{10,0,29.15},{20,0,29.15}};
 ObserveMotion(*Flat.Level,*Flat.Player,Around);Plan(*Flat.Level,*Flat.Player,Unvisited,Around);
 for(FVector Point:{FVector(0,10,29.15),FVector(20,10,29.15),FVector(20,0,29.15)}){Flat.Player->SetActorLocation(Point);ObserveMotion(*Flat.Level,*Flat.Player,Around);}
 Plan(*Flat.Level,*Flat.Player,Unvisited,Around);
 TestEqual(TEXT("A queued detour cannot credit the unvisited straight chord to its endpoint"),Around.NextIndex,0);
 Flat.Player->SetActorLocation(FVector(0,0,29.15));FState Overflow;ObserveMotion(*Flat.Level,*Flat.Player,Overflow);bool Accepted=true;
 for(int32 Index=1;Index<=257;++Index){Flat.Player->SetActorLocation(FVector(Index,0,29.15));Accepted=ObserveMotion(*Flat.Level,*Flat.Player,Overflow);if(!Accepted){break;}}
 TestFalse(TEXT("An unplanned queue is bounded instead of discarding path evidence"),Accepted);TestEqual(TEXT("Queue retains its exact256-segment cap"),Overflow.Motion.Deferred.Num(),256);
 return true;
}
#endif
