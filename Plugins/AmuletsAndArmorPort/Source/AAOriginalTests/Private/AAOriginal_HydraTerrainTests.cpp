#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Components/StaticMeshComponent.h"
#include "NativeWadLevel.h"
#include "UObject/UnrealType.h"
#include "../../AAOriginal/Private/NativeWadCreatureTerrain.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalHydraTerrain,"AAOriginal.WAD.Combat.HydraSourceSquareTerrain",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalHydraTerrain::RunTest(const FString&)
{
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!World){return false;}
    auto* Level=World->SpawnActor<ANativeWadLevel>(FVector(1000,2000,300),FRotator::ZeroRotator);
    auto* Property=FindFProperty<FArrayProperty>(ANativeWadLevel::StaticClass(),TEXT("Sectors"));
    auto& Sectors=*Property->ContainerPtrToValuePtr<TArray<FAAWadNativeSector>>(Level);
    const auto Add=[&](double X1,double Y1,double X2,double Y2,double Floor,bool Water,bool Lava)
    {
        auto& Sector=Sectors.AddDefaulted_GetRef();Sector.bWater=Water;Sector.bLava=Lava;
        Sector.RepairedBoundaryPoints={{X1,Y1},{X2,Y1},{X2,Y1},{X2,Y2},{X2,Y2},{X1,Y2},{X1,Y2},{X1,Y1}};
        Sector.Floor=NewObject<UStaticMeshComponent>(Level);Sector.Ceiling=NewObject<UStaticMeshComponent>(Level);
        for(auto* Mesh:{Sector.Floor.Get(),Sector.Ceiling.Get()}){Mesh->SetupAttachment(Level->GetRootComponent());Mesh->RegisterComponent();}
        Sector.Floor->SetRelativeLocation(FVector(0,0,Floor));Sector.Ceiling->SetRelativeLocation(FVector(0,0,500));
    };
    // A tiny dry peninsula at the NE corner is missed by the old center and
    // four-cardinal probes, but intersects the complete original radius10 box.
    Add(-100,-100,100,100,0,true,false);Add(8,8,12,12,0,false,false);
    Level->SetSectorFloorZ(0,0);
    const FVector Feet=Level->GetActorLocation();
    TArray<int32> Touched;NativeWadCreatureTerrain::GetSquareSectors(*Level,Feet,10,Touched);
    TestTrue(TEXT("Actual native square includes a dry corner missed by five point samples"),Touched.Contains(1));
    TestFalse(TEXT("Hydra cannot step across a dry corner inside its full source square"),NativeWadCreatureTerrain::CanTakeLiquidStep(*Level,Feet-FVector(30,0,0),Feet,10,60));
    Sectors[1].bWater=true;
    TestTrue(TEXT("Same actual square permits water terrain"),NativeWadCreatureTerrain::CanTakeLiquidStep(*Level,Feet-FVector(30,0,0),Feet,10,60));
    Sectors[1].bWater=false;Sectors[1].bLava=true;
    TestTrue(TEXT("Both source Hydra families permit lava as well as water"),NativeWadCreatureTerrain::CanTakeLiquidStep(*Level,Feet-FVector(30,0,0),Feet,10,60));
    Sectors[1].Floor->SetRelativeLocation(FVector(0,0,-60));
    TestFalse(TEXT("Exact source-height drop threshold is refused from a supported starting square"),NativeWadCreatureTerrain::CanTakeLiquidStep(*Level,Feet-FVector(30,0,0),Feet,10,60));
    Sectors[1].Floor->SetRelativeLocation(FVector(0,0,-59));
    TestTrue(TEXT("One unit above the source excessive-drop threshold remains allowed"),NativeWadCreatureTerrain::CanTakeLiquidStep(*Level,Feet-FVector(30,0,0),Feet,10,60));
    Sectors[1].Floor->SetRelativeLocation(FVector(0,0,-100));
    TestTrue(TEXT("An already spanning source edge may escape across deep liquid"),NativeWadCreatureTerrain::CanTakeLiquidStep(*Level,Feet,Feet+FVector(1,0,0),10,60));
    Sectors[1].bLava=false;
    TestFalse(TEXT("Edge escape never bypasses the source liquid-only terrain mask"),NativeWadCreatureTerrain::CanTakeLiquidStep(*Level,Feet,Feet+FVector(1,0,0),10,60));
    TestFalse(TEXT("An unknown destination never creates a liquid sector"),NativeWadCreatureTerrain::CanTakeLiquidStep(*Level,Feet,Feet+FVector(1000,0,0),10,60));
    TestTrue(TEXT("Partial-outside fixture destination center still lies in authored water"),Level->FindWadSector(FVector2D(Feet+FVector(95,0,0)))!=INDEX_NONE);
    TestFalse(TEXT("A water center cannot grant liquid terrain to square corners beyond the outer map boundary"),NativeWadCreatureTerrain::CanTakeLiquidStep(*Level,Feet-FVector(30,0,0),Feet+FVector(95,0,0),10,60));
    TestFalse(TEXT("Invalid source height is refused"),NativeWadCreatureTerrain::CanTakeLiquidStep(*Level,Feet,Feet,10,0));
    World->DestroyWorld(false);return true;
}
