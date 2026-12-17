#include "Misc/AutomationTest.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Level.h"
#include "Engine/World.h"
#include "NativeWadLevel.h"
#include "NativeWadScenery.h"
#include "UObject/UnrealType.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalCeilingMountImmediate,
    "AAOriginal.WAD.Gameplay.CeilingMountedSourceObstacleImmediate",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalCeilingMountImmediate::RunTest(const FString&)
{
    auto* Saved = LoadObject<UWorld>(nullptr,TEXT("/Game/Maps/L65.L65"));
    if (!TestNotNull(TEXT("Read-only saved L65 source witness"),Saved)) { return false; }
    FWadSceneryDefinition Definition; int32 Count=0;
    for (const auto& Actor : Saved->PersistentLevel->Actors)
    {
        const auto* Scene=Cast<ANativeWadScenery>(Actor);
        if (Scene && Scene->GetSourceType()==124 && Scene->GetSourceMountSector()==150)
        { Definition=Scene->GetSceneryDefinition(); ++Count; }
    }
    if (!TestEqual(TEXT("Canonical L65 moving sector 150 owns 25 type 124 STAL5 objects"),Count,25)
        || !TestTrue(TEXT("Saved source definition is ceiling-hanging"),Definition.bHanging)) { return false; }
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if (!World) { return false; }
    auto* Level=World->SpawnActor<ANativeWadLevel>();
    auto* Property=FindFProperty<FArrayProperty>(ANativeWadLevel::StaticClass(),TEXT("Sectors"));
    auto& Sectors=*Property->ContainerPtrToValuePtr<TArray<FAAWadNativeSector>>(Level);
    Sectors.SetNum(151);
    for (int32 Id : {149,150})
    {
        auto& Sector=Sectors[Id];
        const double X=Id==150 ? 0 : 400;
        Sector.RepairedBoundaryPoints={{X-100,-100},{X+100,-100},{X+100,-100},{X+100,100},{X+100,100},{X-100,100},{X-100,100},{X-100,-100}};
        Sector.Floor=NewObject<UStaticMeshComponent>(Level);Sector.Ceiling=NewObject<UStaticMeshComponent>(Level);
        for (auto* Component : {Sector.Floor.Get(),Sector.Ceiling.Get()})
        { Component->SetupAttachment(Level->GetRootComponent());Component->RegisterComponent(); }
        Sector.Ceiling->SetRelativeLocation(FVector(0,0,128));
    }
    auto Spawn=[&](int32 Sector,const FWadSceneryDefinition& D)
    {
        auto* Scene=World->SpawnActor<ANativeWadScenery>();
        Scene->Configure(*Level,nullptr,D,Sector,Sector,false,124);return Scene;
    };
    auto* Hanging=Spawn(150,Definition);
    auto* Hidden=Spawn(150,Definition); Hidden->SetActorHiddenInGame(true);
    auto* Other=Spawn(149,Definition);
    auto GroundDefinition=Definition;GroundDefinition.bHanging=false;
    auto* Ground=Spawn(150,GroundDefinition);
    // A user-authored root edit must remain an offset to the moving source mount.
    Hanging->AddActorWorldOffset(FVector(0,0,7));
    auto* Obstacle=Hanging->FindComponentByClass<UBoxComponent>();
    const double Before=Obstacle->GetComponentLocation().Z;
    const double OtherBefore=Other->GetActorLocation().Z, GroundBefore=Ground->GetActorLocation().Z;
    const int32 Frame=Hanging->GetAnimationFrame();
    Level->SetSectorCeilingZ(150,144);
    TestEqual(TEXT("Real hanging obstacle moves 16 units before any scenery tick"),Obstacle->GetComponentLocation().Z,Before+16);
    TestEqual(TEXT("Artist source-mount offset is preserved immediately"),Hanging->GetActorLocation().Z,151.0);
    TestEqual(TEXT("Hidden hanging owner still tracks its source ceiling"),Hidden->GetActorLocation().Z,144.0);
    TestTrue(TEXT("Mount synchronization cannot unhide the source body"),Hidden->IsHidden());
    TestEqual(TEXT("Another sector's hanging owner does not move"),Other->GetActorLocation().Z,OtherBefore);
    TestEqual(TEXT("Floor-mounted owner does not move with the ceiling"),Ground->GetActorLocation().Z,GroundBefore);
    TestEqual(TEXT("Mount synchronization does not advance animation"),Hanging->GetAnimationFrame(),Frame);
    Hanging->Tick(0);
    TestEqual(TEXT("Following normal scenery tick cannot double-lift the obstacle"),Obstacle->GetComponentLocation().Z,Before+16);
    Level->SetSectorCeilingZ(150,112);
    TestEqual(TEXT("Lowering ceiling also moves the physical hanging obstacle synchronously"),Obstacle->GetComponentLocation().Z,Before-16);
    World->DestroyWorld(false);return true;
}
