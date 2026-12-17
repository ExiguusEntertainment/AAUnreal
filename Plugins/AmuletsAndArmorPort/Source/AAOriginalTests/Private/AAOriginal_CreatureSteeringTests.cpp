#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "Internationalization/Regex.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "NativeWadEncounter.h"
#include "NativeWadPlayer.h"
#include "NativeWadLevel.h"
#include "NativeWadGameplayRng.h"
#include "UObject/UnrealType.h"
#include "../../AAOriginal/Private/NativeWadCreatureFlight.h"
#include "../../AAOriginal/Private/NativeWadCheckpoint.h"
namespace
{
struct FSteeringWorld
{
    UGameInstance* Instance=NewObject<UGameInstance>(GEngine);UWorld* World=nullptr;ANativeWadLevel* Level=nullptr;
    ANativeWadGuardian* Creature=nullptr;ANativeWadPlayer* Player=nullptr;
    FSteeringWorld(bool Pillar,FAutomationTestBase* Diagnostics=nullptr)
    {
        Instance->InitializeStandalone();World=Instance->GetWorld();if(!World){return;}
#if UE_SUPPORT_FOR_ACTOR_TICK_DISABLE
        World->EnableActorTickAndUserCallbacks(true);
#endif
        Level=World->SpawnActor<ANativeWadLevel>();auto* Property=FindFProperty<FArrayProperty>(ANativeWadLevel::StaticClass(),TEXT("Sectors"));
        auto& S=Property->ContainerPtrToValuePtr<TArray<FAAWadNativeSector>>(Level)->AddDefaulted_GetRef();
        S.RepairedBoundaryPoints={{-1000,-1000},{1000,-1000},{1000,-1000},{1000,1000},{1000,1000},{-1000,1000},{-1000,1000},{-1000,-1000}};
        S.Floor=NewObject<UStaticMeshComponent>(Level);S.Ceiling=NewObject<UStaticMeshComponent>(Level);
        for(auto* C:{S.Floor.Get(),S.Ceiling.Get()}){C->SetupAttachment(Level->GetRootComponent());C->RegisterComponent();}
        S.Ceiling->SetRelativeLocation(FVector(0,0,500));Level->SetSectorFloorZ(0,0);
        Box(FVector(0,0,-5),FVector(1000,1000,5));
        if(Pillar){Box(FVector(80,0,30),FVector(5,20,30));}
        World->InitializeActorsForPlay(World->URL);
        Player=World->SpawnActor<ANativeWadPlayer>(FVector(300,0,Pillar?300:100),FRotator::ZeroRotator);auto* Controller=World->SpawnActor<APlayerController>();World->AddController(Controller);Controller->Possess(Player);
        Creature=World->SpawnActor<ANativeWadGuardian>(FVector(0,0,52.15),FRotator::ZeroRotator);Creature->Tags.Add(TEXT("Roadmap steering owner"));
        FWadEncounterProfile P;P.SourceType=1001;P.MaxHealth=5000;P.RetreatHealth=0;P.UpdateTicks=7;P.RegenPerUpdate=0;P.CollisionRadius=10;P.CollisionHalfHeight=50;P.SpriteSize={20,100};P.WalkSpeed=100;P.MeleeDamage=0;P.MeleeRange=0;P.BoltDamage=0;
        Creature->Configure(nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,P);Creature->DispatchBeginPlay();Creature->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
        Describe(Diagnostics,TEXT("before physical settle"));
        // Establish ordinary floor contact before direct steering-only tests;
        // no AI update, facing counter, random draw or horizontal input runs.
        {TGuardValue<uint64> Frame(GFrameCounter,GFrameCounter+1);World->DeltaTimeSeconds=1.f/60;World->TimeSeconds+=1.f/60;Creature->GetCharacterMovement()->TickComponent(1.f/60,LEVELTICK_All,nullptr);}
        Describe(Diagnostics,TEXT("after physical settle"));
    }
    void Describe(FAutomationTestBase* Test,const TCHAR* Stage)
    {
        if(!Test){return;}auto* C=Creature->GetCapsuleComponent();auto* M=Creature->GetCharacterMovement();FHitResult H;
        FCollisionQueryParams Q(SCENE_QUERY_STAT(SteeringFixtureDiagnostic),false,Creature);Q.AddIgnoredActor(Player);const FCollisionResponseParams R(C->GetCollisionResponseToChannels());
        const bool Hit=World->SweepSingleByChannel(H,Creature->GetActorLocation(),Creature->GetActorLocation()+FVector(10,0,0),C->GetComponentQuat(),C->GetCollisionObjectType(),C->GetCollisionShape(),Q,R);
        Test->AddInfo(FString::Printf(TEXT("Steering %s: position %s radius %.4f half %.4f floor %d dist %.4f hit %d actor %s component %s normal %s point %s penetration %d time %.5f groundAllowed %d"),Stage,*Creature->GetActorLocation().ToString(),C->GetScaledCapsuleRadius(),C->GetScaledCapsuleHalfHeight(),M->CurrentFloor.IsWalkableFloor(),M->CurrentFloor.FloorDist,Hit,*GetNameSafe(H.GetActor()),*GetNameSafe(H.GetComponent()),*H.ImpactNormal.ToString(),*H.ImpactPoint.ToString(),H.bStartPenetrating,H.Time,Creature->CanTakeSourceGroundStep(Creature->GetActorLocation(),Creature->GetActorLocation()+FVector(10,0,0))));
    }
    void Box(FVector Location,FVector Extent)
    {
        auto* A=World->SpawnActor<AActor>();auto* C=NewObject<UBoxComponent>(A);A->SetRootComponent(C);C->SetBoxExtent(Extent);C->SetCollisionProfileName(TEXT("BlockAll"));A->SetActorLocation(Location);C->RegisterComponent();
    }
    ~FSteeringWorld(){Instance->Shutdown();if(World){GEngine->DestroyWorldContext(World);World->DestroyWorld(false);}}
};
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalSteeringSource,"AAOriginal.WAD.Combat.SteeringSourceFacingAndCadence",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalSteeringSource::RunTest(const FString&)
{
    FString Source;if(!FFileHelper::LoadFileToString(Source,*(FPaths::ProjectDir()/TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Include/CREDATA.H")))){return false;}
    FString Clean;int32 End=0;FRegexMatcher Comments(FRegexPattern(TEXT("/\\*[\\s\\S]*?\\*/|//[^\\r\\n]*")),Source);
    while(Comments.FindNext()){Clean+=Source.Mid(End,Comments.GetMatchBeginning()-End);End=Comments.GetMatchEnding();}Clean+=Source.Mid(End);
    FRegexMatcher Records(FRegexPattern(TEXT("\\{\\s*([0-9]+\\s*,[^{}]+)\\}")),Clean);int32 Count=0;
    while(Records.FindNext())
    {
        TArray<FString> F;Records.GetCaptureGroup(1).ParseIntoArray(F,TEXT(","),true);for(auto& V:F){V.TrimStartAndEndInline();}while(!F.IsEmpty()&&F.Last().IsEmpty()){F.Pop();}
        if(F.Num()!=43){return false;}const int32 Type=FCString::Atoi(*F[0]);if(Type<1000||(Type>=4000&&Type<=4020)){continue;}++Count;
        TestEqual(TEXT("Every actual original creature retains its source facing delay"),NativeWadCreatureFlight::FacingDelay(Type),FCString::Atoi(*F[32]));
    }
    TestEqual(TEXT("Independent source facing profile census"),Count,45);
    FSteeringWorld F(false,this);if(!F.Creature){return false;}
    F.Creature->SourceMoveDirection(*F.Player,FVector::ForwardVector,1,.1f);
    TestEqual(TEXT("First source approach faces its actual target"),F.Creature->GetActorRotation().Yaw,0.0);
    for(int32 I=0;I<5;++I){F.Creature->SourceMoveDirection(*F.Player,FVector::RightVector,1,.1f);}
    TestEqual(TEXT("Changing target cannot turn the actor before six source updates elapse"),F.Creature->GetActorRotation().Yaw,0.0);
    F.Creature->SourceMoveDirection(*F.Player,FVector::RightVector,0,.1f);
    TestEqual(TEXT("Render frames between AI updates cannot consume facing delay"),F.Creature->GetActorRotation().Yaw,0.0);
    F.Creature->SourceMoveDirection(*F.Player,FVector::RightVector,1,.1f);
    TestEqual(TEXT("Next source facing update takes the new target heading"),F.Creature->GetActorRotation().Yaw,90.0);
    F.Creature->ResetForGenerator();TestFalse(TEXT("Generator reuse resets remembered source heading"),F.Creature->HasSourceSteeringHeading());
    TestFalse(TEXT("Malformed steering counters cannot be installed"),F.Creature->RestoreSourceSteering(FIntVector(6,0,0),true));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalSteeringObstacle,"AAOriginal.WAD.Combat.SteeringActualPillarPursuit",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalSteeringObstacle::RunTest(const FString&)
{
    FSteeringWorld F(true);if(!F.World||!F.Creature||!F.Player){return false;}
    double Side=0;uint64 Counter=GFrameCounter;const int32 Health=F.Player->GetHealth();bool Remembered=false;
    // At X=65 the unchanged 60-unit wall is physically blocking, while the
    // target ray remains above it. This isolates steering from blind pursuit.
    FHitResult SightHit;FCollisionQueryParams Sight(SCENE_QUERY_STAT(SteeringPillarSight),true,F.Creature);
    TestFalse(TEXT("Declared target stays visible through the real pillar contact position"),F.World->LineTraceSingleByChannel(SightHit,FVector(65,0,52.15),F.Player->GetActorLocation(),ECC_Visibility,Sight)&&SightHit.GetActor()!=F.Player);
    for(int32 I=0;I<360;++I)
    {
        TGuardValue<uint64> Frame(GFrameCounter,++Counter);F.World->DeltaTimeSeconds=1.f/60;F.World->TimeSeconds+=1.f/60;
        F.Creature->Tick(1.f/60);F.Creature->GetCharacterMovement()->TickComponent(1.f/60,LEVELTICK_All,nullptr);
        Side=FMath::Max(Side,FMath::Abs(F.Creature->GetActorLocation().Y));Remembered|=F.Creature->GetSourceSteeringCounters().Y>0;
    }
    AddInfo(FString::Printf(TEXT("Pillar pursuit reached %s; maximum lateral motion %.3f"),*F.Creature->GetActorLocation().ToString(),Side));
    TestTrue(TEXT("Native target acquisition remains active"),F.Creature->HasAcquiredTarget());
    TestTrue(TEXT("Real blocked collision engages remembered source turn state"),Remembered);
    TestTrue(TEXT("Real walking goes around the physical pillar rather than pushing forever"),F.Creature->GetActorLocation().X>120&&Side>20);
    TestEqual(TEXT("Controlled movement proof supplies no combat damage"),F.Player->GetHealth(),Health);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalSteeringPersistence,"AAOriginal.WAD.Combat.SteeringIndependentWorldDiskRestore",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalSteeringPersistence::RunTest(const FString&)
{
    FSteeringWorld Original(true);if(!Original.World||!Original.Creature){return false;}
    Original.Creature->SetActorLocation(FVector(56,0,52.15));Original.Creature->SourceMoveDirection(*Original.Player,FVector::ForwardVector,1,.1f);
    TestTrue(TEXT("Physical collision establishes a real remembered turn before saving"),Original.Creature->GetSourceSteeringCounters().Y==1);
    FWadLevelCheckpoint State;if(!Original.Level->WriteCheckpoint(State,true)){return false;}
    const FIntVector Counters=Original.Creature->GetSourceSteeringCounters();const double Yaw=Original.Creature->GetActorRotation().Yaw;
    const FString Slot=TEXT("NativeWadSteeringRegression-")+FGuid::NewGuid().ToString(EGuidFormats::Digits);
    ON_SCOPE_EXIT{UGameplayStatics::DeleteGameInSlot(Slot,0);};
    auto* Save=NewObject<UNativeWadCheckpoint>();Save->Version=UNativeWadCheckpoint::CurrentVersion;Save->Level=State;
    if(!TestTrue(TEXT("Production disk serializer saves actual steering and world RNG"),UGameplayStatics::SaveGameToSlot(Save,Slot,0))){return false;}
    auto* Disk=Cast<UNativeWadCheckpoint>(UGameplayStatics::LoadGameFromSlot(Slot,0));if(!Disk){return false;}
    Original.Creature->SourceMoveDirection(*Original.Player,FVector::RightVector,1,.1f);const double NextYaw=Original.Creature->GetActorRotation().Yaw;
    FSteeringWorld Reload(true);if(!Reload.Level||!Reload.Creature){return false;}
    Reload.Creature->SetActorRotation(FRotator(0,180,0));
    if(!TestTrue(TEXT("Independent world restores real disk checkpoint"),Reload.Level->RestoreCheckpoint(Disk->Level))){return false;}
    TestEqual(TEXT("Full actor heading survives ordinary checkpoint transformation restoration"),Reload.Creature->GetActorRotation().Yaw,Yaw);
    TestEqual(TEXT("Versioned counters survive independent world disk restoration"),Reload.Creature->GetSourceSteeringCounters(),Counters);
    TestTrue(TEXT("Restored heading remains initialized"),Reload.Creature->HasSourceSteeringHeading());
    const auto Rng=NativeWadGameplayRng::Capture(Reload.Level);
    TestTrue(TEXT("Steering restoration itself consumes no gameplay random draws"),Rng.CurrentSeeds.OrderIndependentCompareEqual(State.GameplayRng.CurrentSeeds));
    Reload.Creature->SourceMoveDirection(*Reload.Player,FVector::RightVector,1,.1f);
    TestEqual(TEXT("The next real blocked update continues the same saved side and heading"),Reload.Creature->GetActorRotation().Yaw,NextYaw);
    auto Bad=Disk->Level;Bad.Encounters.FindChecked(TEXT("Roadmap steering owner")).SourceSteeringCounters=FIntVector(20,1,1);
    const FVector Before=Reload.Creature->GetActorLocation();
    TestFalse(TEXT("Malformed owner-specific facing phase is rejected before world mutation"),Reload.Level->RestoreCheckpoint(Bad));
    TestEqual(TEXT("Rejected steering checkpoint leaves actual actor position unchanged"),Reload.Creature->GetActorLocation(),Before);
    auto Legacy=Disk->Level;auto& Old=Legacy.Encounters.FindChecked(TEXT("Roadmap steering owner"));Old.SourceSteeringVersion=0;Old.SourceSteeringCounters=FIntVector::ZeroValue;Old.bSourceSteeringInitialized=false;
    TestTrue(TEXT("Original checkpoint without steering metadata remains loadable"),Reload.Level->RestoreCheckpoint(Legacy));
    TestFalse(TEXT("Legacy restoration safely resets unsaved steering phase"),Reload.Creature->HasSourceSteeringHeading());
    TestEqual(TEXT("Legacy restoration resets all new counters"),Reload.Creature->GetSourceSteeringCounters(),FIntVector::ZeroValue);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalSteeringStep,"AAOriginal.WAD.Combat.SteeringPreservesRealStairClimb",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalSteeringStep::RunTest(const FString&)
{
    FSteeringWorld F(false);if(!F.World||!F.Creature){return false;}
    // Declared 16-unit physical stair, well within the unchanged engine step
    // limit. The real capsule must climb it, not be turned away as a wall.
    F.Box(FVector(150,0,8),FVector(70,200,8));double Side=0;uint64 Counter=GFrameCounter;
    for(int32 I=0;I<120;++I)
    {
        TGuardValue<uint64> Frame(GFrameCounter,++Counter);F.World->DeltaTimeSeconds=1.f/60;F.World->TimeSeconds+=1.f/60;
        F.Creature->Tick(1.f/60);F.Creature->GetCharacterMovement()->TickComponent(1.f/60,LEVELTICK_All,nullptr);
        Side=FMath::Max(Side,FMath::Abs(F.Creature->GetActorLocation().Y));
    }
    AddInfo(FString::Printf(TEXT("Steering stair reached %s; lateral deviation %.3f"),*F.Creature->GetActorLocation().ToString(),Side));
    TestTrue(TEXT("Actual normal movement crosses the climbable riser"),F.Creature->GetActorLocation().X>120);
    TestTrue(TEXT("The body really climbed onto its 16-unit support"),F.Creature->GetActorLocation().Z>66);
    TestTrue(TEXT("Climbable stairs do not engage an unnecessary obstacle detour"),Side<1);
    return true;
}
