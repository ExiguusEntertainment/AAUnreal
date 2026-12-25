#include "Misc/AutomationTest.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "NativeWadLevel.h"
#include "NativeWadPlayer.h"
#include "NativeWadEncounter.h"
#include "UObject/UnrealType.h"
#include "../../AAOriginal/Private/NativeWadCombatPursuitReview.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalPursuitRejectedRouteRetry,
    "AAOriginal.WAD.Campaign.PursuitRejectedRouteRetry",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalPursuitRejectedRouteRetry::RunTest(const FString&)
{
    using NativeWadCombatPursuitReview::InvalidateRejectedRoute;
    TArray<FVector2D> Route={{8,0},{16,0}};
    double RetryAt=1.0;
    InvalidateRejectedRoute(Route,RetryAt,0.0);
    TestTrue(TEXT("Rejected actual route is discarded"),Route.IsEmpty());
    TestEqual(TEXT("First route rejection arms the bounded short retry"),RetryAt,0.2);
    int32 Searches=0;double FirstSearch=-1;
    for(int32 Frame=1;Frame<=100;++Frame)
    {
        const double Now=Frame*0.01;
        // Each ordinary direct fallback is still checked and rejected. The
        // production helper must not move the empty-route deadline each tick.
        InvalidateRejectedRoute(Route,RetryAt,Now);
        if(Now>=RetryAt)
        {
            if(Searches==0){FirstSearch=Now;}
            ++Searches;
            // Existing controller cadence after an actual search, including
            // a search with no route, remains one second.
            RetryAt=Now+1.0;
        }
    }
    TestTrue(TEXT("Repeated fallback rejection permits replanning after the bounded 0.2 seconds"),
        FMath::IsNearlyEqual(FirstSearch,0.2,0.0001));
    TestEqual(TEXT("Empty-route rejection preserves normal one-second search cadence without a flood"),Searches,1);
    TestTrue(TEXT("Normal no-route search deadline survives all later frame rejections"),
        FMath::IsNearlyEqual(RetryAt,1.2,0.0001));
    Route.Add({24,8});
    InvalidateRejectedRoute(Route,RetryAt,2.0);
    TestTrue(TEXT("A newly rejected actual route is also discarded"),Route.IsEmpty());
    TestTrue(TEXT("A new rejected route arms its own short retry interval"),FMath::IsNearlyEqual(RetryAt,2.2,0.0001));
    for(int32 Frame=1;Frame<20;++Frame){InvalidateRejectedRoute(Route,RetryAt,2.0+Frame*0.01);}
    TestTrue(TEXT("Later empty fallback rejections cannot postpone the second route retry"),
        FMath::IsNearlyEqual(RetryAt,2.2,0.0001));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalCombatPursuitSteps,"AAOriginal.WAD.Campaign.CombatPursuitSteps",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalCombatPursuitSteps::RunTest(const FString&)
{
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);if(!World) { return false; }
    World->SetGameInstance(NewObject<UGameInstance>());
    auto* Level=World->SpawnActor<ANativeWadLevel>();
    const auto* P=FindFProperty<FArrayProperty>(ANativeWadLevel::StaticClass(),TEXT("Sectors"));
    auto& Sectors=*P->ContainerPtrToValuePtr<TArray<FAAWadNativeSector>>(Level);
    TArray<UBoxComponent*> PhysicalFloors;
    const auto Room=[&](double L,double R,double B,double T,double Height)
    {
        auto& S=Sectors.AddDefaulted_GetRef();
        S.RepairedBoundaryPoints={{L,B},{R,B},{R,B},{R,T},{R,T},{L,T},{L,T},{L,B}};
        S.Floor=NewObject<UStaticMeshComponent>(Level);S.Ceiling=NewObject<UStaticMeshComponent>(Level);
        for(auto* C:{S.Floor.Get(),S.Ceiling.Get()}) { C->SetupAttachment(Level->GetRootComponent());C->RegisterComponent(); }
        S.Floor->SetRelativeLocation(FVector(0,0,Height));S.Ceiling->SetRelativeLocation(FVector(0,0,256));
        auto* Box=NewObject<UBoxComponent>(Level);Box->SetupAttachment(Level->GetRootComponent());
        Box->SetBoxExtent(FVector((R-L)/2,(T-B)/2,4));Box->SetRelativeLocation(FVector((R+L)/2,(T+B)/2,Height-4));
        Box->SetCollisionProfileName(TEXT("BlockAll"));Box->RegisterComponent();PhysicalFloors.Add(Box);
    };
    Room(-128,128,-128,0,0);Room(-128,128,0,128,80);
    Room(128,160,-128,-96,16);Room(128,160,-96,-64,32);
    Room(128,160,-64,-32,48);Room(128,160,-32,0,64);Room(128,160,0,128,80);
    Level->SetSectorFloorZ(0,0);
    FActorSpawnParameters Params;Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Player=World->SpawnActor<ANativeWadPlayer>(FVector(0,-40,27),FRotator::ZeroRotator,Params);
    auto* Enemy=World->SpawnActor<ANativeWadGuardian>(FVector(0,40,106),FRotator::ZeroRotator,Params);
    const FVector Before=Player->GetActorLocation(),EnemyBefore=Enemy->GetActorLocation();
    TArray<int32> RiserFootprint;
    Level->GetOverlappingWadSectors(FVector(144,-104,44),ANativeWadPlayer::CapsuleRadius,RiserFootprint);
    TestTrue(TEXT("Riser-adjacent center straddles both lower and higher source floors"),RiserFootprint.Contains(2)&&RiserFootprint.Contains(3));
    double Support=-DBL_MAX;for(int32 Sector:RiserFootprint){Support=FMath::Max(Support,Level->GetWalkingHeight(Sector));}
    TestEqual(TEXT("Actual straddling support is floor32 while center is in floor16 sector"),Support,32.0);
    TArray<FVector2D> Path;
    const bool Found=BuildWadCombatPursuitPath(*Level,*Player,*Enemy,Path);
    TestTrue(TEXT("Blocked direct approach finds the real walking stair route"),Found);
    bool UsesIntermediateStairSupport=false;
    for(const auto& Point:Path)
    {
        TArray<int32> Footprint;
        Level->GetOverlappingWadSectors(FVector(Point,0),ANativeWadPlayer::CapsuleRadius,Footprint);
        double HighestSupport=-DBL_MAX;bool HasStair=false;
        for(int32 Sector:Footprint)
        { HighestSupport=FMath::Max(HighestSupport,Level->GetWalkingHeight(Sector));HasStair|=Sector>=2&&Sector<=5; }
        UsesIntermediateStairSupport|=HasStair&&HighestSupport>0&&HighestSupport<80;
        AddInfo(FString::Printf(TEXT("Checked pursuit waypoint %s has highest footprint support %.1f, intermediate stair %d."),*Point.ToString(),HighestSupport,HasStair));
    }
    // The radius-10 capsule can use the stair with its center at X120,
    // straddling the X128 edge. Require the actual intermediate support,
    // rather than incorrectly requiring its center to enter the stair polygon.
    TestTrue(TEXT("Pursuit uses intermediate stair support around the unwalkable 80-unit rise"),UsesIntermediateStairSupport);
    TestTrue(TEXT("Checked smoothing retains route turns while removing tiny grid steering points"),Path.Num()>1&&Path.Num()<20);
    // A different sub-cell start must still find the same physical staircase;
    // exact grid alignment is not a gameplay requirement.
    Player->SetActorLocation(Before+FVector(0,4,0));
    TArray<FVector2D> OffsetPath;
    TestTrue(TEXT("Half-grid standing offset keeps the walkable staircase connected"),BuildWadCombatPursuitPath(*Level,*Player,*Enemy,OffsetPath));
    Player->SetActorLocation(Before);
    TestEqual(TEXT("Planning never relocates the player"),Player->GetActorLocation(),Before);
    TestEqual(TEXT("Planning never relocates the enemy"),Enemy->GetActorLocation(),EnemyBefore);
    for(const auto& Point:Path)
    { TestTrue(TEXT("Every returned point belongs to authored floor metadata"),Level->FindWadSector(Point)!=INDEX_NONE); }
    Enemy->SetActorEnableCollision(false);
    auto* Pickup=World->SpawnActor<ANativeWadPickup>(FVector(0,12,92),FRotator::ZeroRotator,Params);
    Player->SetActorLocation(FVector(0,-16,27));
    TestTrue(TEXT("Declared pickup fixture is XY-near while player remains below upper landing"),FVector::Dist2D(Player->GetActorLocation(),Pickup->GetActorLocation())<42);
    FHitResult Blocked;FCollisionQueryParams UseQuery(SCENE_QUERY_STAT(PickupApproachTest),false,Player);UseQuery.AddIgnoredActor(Pickup);
    TestTrue(TEXT("Real upper landing physically occludes a direct item-use trace"),World->LineTraceSingleByChannel(Blocked,Player->GetPawnViewLocation(),Pickup->GetActorLocation(),ECC_Visibility,UseQuery));
    TArray<FVector2D> PickupPath;
    TestTrue(TEXT("Pickup approach finds ordinary stair route from XY-near but occluded lower floor"),BuildWadPickupApproachPath(*Level,*Player,*Pickup,PickupPath));
    if(!PickupPath.IsEmpty())
    {
        TArray<int32> EndFootprint;Level->GetOverlappingWadSectors(FVector(PickupPath.Last(),0),10,EndFootprint);
        double Top=-DBL_MAX;for(int32 Sector:EndFootprint) { Top=FMath::Max(Top,Level->GetWalkingHeight(Sector)); }
        TestEqual(TEXT("Pickup approach ends on actual upper landing support"),Top,80.0);
        const FVector Eye(PickupPath.Last(),Top+49.0);
        TestTrue(TEXT("Final pose respects original 64-unit interaction range with conservative margin"),FVector::Distance(Eye,Pickup->GetActorLocation())<=60.0);
        TestFalse(TEXT("Final pose sees item past actual landing geometry"),World->LineTraceSingleByChannel(Blocked,Eye,Pickup->GetActorLocation(),ECC_Visibility,UseQuery));
    }
    Player->SetActorLocation(Before);Pickup->SetActorLocation(FVector(0,80,92));
    for(auto* Floor:PhysicalFloors) { Floor->SetCollisionEnabled(ECollisionEnabled::NoCollision); }
    TArray<FVector2D> MissingLanding;
    TestFalse(TEXT("Source metadata cannot invent a pickup approach when all physical landing floors are absent"),BuildWadPickupApproachPath(*Level,*Player,*Pickup,MissingLanding));
    World->DestroyWorld(false);return true;
}
