#include "Misc/AutomationTest.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Engine/Level.h"
#include "Components/StaticMeshComponent.h"
#include "NativeWadLevel.h"
#include "UObject/UnrealType.h"
#include "../../AAOriginal/Private/NativeWadCreatureTerrain.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalRawSectorSquare,"AAOriginal.WAD.Geometry.RawTopologySquareFootprint",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalRawSectorSquare::RunTest(const FString&)
{
 auto* World=UWorld::CreateWorld(EWorldType::Game,false);if(!World){return false;}World->SetGameInstance(NewObject<UGameInstance>());
 auto* Level=World->SpawnActor<ANativeWadLevel>();
 auto& Sectors=*FindFProperty<FArrayProperty>(ANativeWadLevel::StaticClass(),TEXT("Sectors"))->ContainerPtrToValuePtr<TArray<FAAWadNativeSector>>(Level);
 auto& Lines=*FindFProperty<FArrayProperty>(ANativeWadLevel::StaticClass(),TEXT("Lines"))->ContainerPtrToValuePtr<TArray<FAAWadNativeLine>>(Level);
 auto& Sides=*FindFProperty<FArrayProperty>(ANativeWadLevel::StaticClass(),TEXT("Sides"))->ContainerPtrToValuePtr<TArray<FAAWadNativeSide>>(Level);
 auto& Vertices=*FindFProperty<FArrayProperty>(ANativeWadLevel::StaticClass(),TEXT("Vertices"))->ContainerPtrToValuePtr<TArray<FIntPoint>>(Level);
 Sectors.SetNum(14);
 for(int32 I:{0,13})
 {
  auto& S=Sectors[I];S.Floor=NewObject<UStaticMeshComponent>(Level);S.Ceiling=NewObject<UStaticMeshComponent>(Level);
  for(auto* C:{S.Floor.Get(),S.Ceiling.Get()}){C->SetupAttachment(Level->GetRootComponent());C->RegisterComponent();}S.Ceiling->SetRelativeLocation({0,0,128});
 }
 const auto Polygon=[&](TArray<FIntPoint> Points,int32 Front,int32 Back)
 {
  const int32 Base=Vertices.Num();Vertices.Append(Points);
  for(int32 I=0;I<Points.Num();++I)
  {
   const int32 Side=Sides.Num();Sides.AddDefaulted_GetRef().Sector=Front;
   int32 Other=INDEX_NONE;if(Back!=INDEX_NONE){Other=Sides.Num();Sides.AddDefaulted_GetRef().Sector=Back;}
   auto& L=Lines.AddDefaulted_GetRef();L.Endpoints={Base+I,Base+(I+1)%Points.Num()};L.Sides={Side,Other};
  }
 };
 Polygon({{-4300,3300},{-3500,3300},{-3500,4000},{-4300,4000}},0,INDEX_NONE);
 // Exact original source13 octagon. Both sectors deliberately have EMPTY
 // repaired arrays, matching ordinary non-normalized imported source sectors.
 Polygon({{-3986,3648},{-3954,3648},{-3922,3616},{-3922,3584},{-3954,3552},{-3986,3552},{-4018,3584},{-4018,3616}},13,0);
 TArray<FVector2D> Edges;TestTrue(TEXT("Read-only raw boundary accessor works before topology cache initialization"),Level->GetWadSectorBoundaryEdges(13,Edges));
 TestEqual(TEXT("Raw octagon preserves all eight exact boundary pairs"),Edges.Num(),16);
 Level->SetSectorFloorZ(0,-504);Level->SetSectorFloorZ(13,-496);
 const FVector FailurePoint(-3956.332,3549.360,-470);
 TestEqual(TEXT("Recorded failing path center remains outside pad sector"),Level->FindWadSector(FVector2D(FailurePoint)),0);
 TArray<int32> Square;NativeWadCreatureTerrain::GetSquareSectors(*Level,FailurePoint,18,Square);
 TestTrue(TEXT("Actual raw topology includes pad touched by recorded outside-center footprint"),Square.Contains(13));
 TArray<int32> Broad;Level->GetOverlappingWadSectors({-3900,3600,-470},18*FMath::Sqrt(2.0),Broad);
 TestTrue(TEXT("Negative control is a genuine broad-circle candidate"),Broad.Contains(13));
 Square.Reset();NativeWadCreatureTerrain::GetSquareSectors(*Level,{-3900,3600,-470},18,Square);
 TestFalse(TEXT("Exact raw square refinement rejects circle-only pad proximity"),Square.Contains(13));
 Level->GetRootComponent()->SetMobility(EComponentMobility::Movable);Level->SetActorLocation({1000,200,50});
 Square.Reset();NativeWadCreatureTerrain::GetSquareSectors(*Level,Level->GetActorTransform().TransformPosition(FailurePoint),18,Square);
 TestTrue(TEXT("Translated raw map retains actual source footprint intersection"),Square.Contains(13));
 TestTrue(TEXT("Query never creates repaired data or rewrites imported topology"),Sectors[13].RepairedBoundaryPoints.IsEmpty()&&Sectors[13].RepairedBoundary.IsEmpty()&&Lines.Num()==12&&Vertices.Num()==12);
 World->DestroyWorld(false);return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalSavedL12PadBoundary,"AAOriginal.WAD.Geometry.SavedL12RawPadBoundary",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalSavedL12PadBoundary::RunTest(const FString&)
{
 const auto* Saved=LoadObject<UWorld>(nullptr,TEXT("/Game/Maps/L12.L12"));
 if(!TestNotNull(TEXT("Actual saved L12 asset"),Saved)||!Saved->PersistentLevel){return false;}
 const ANativeWadLevel* Level=nullptr;for(const auto& Actor:Saved->PersistentLevel->Actors){if(const auto* Found=Cast<ANativeWadLevel>(Actor.Get())){Level=Found;break;}}
 if(!TestNotNull(TEXT("Actual imported native level"),Level)){return false;}
 if(!TestTrue(TEXT("Actual saved map contains source pad sector 13"),Level->GetSectors().IsValidIndex(13))){return false;}
 const auto& Pad=Level->GetSectors()[13];
 TestTrue(TEXT("Actual saved L12 pad exercises raw topology, not repaired fixture geometry"),Pad.RepairedBoundaryPoints.IsEmpty()&&Pad.RepairedBoundary.IsEmpty());
 TArray<FVector2D> Edges;if(!TestTrue(TEXT("Actual saved pad has boundary without runtime repair mutation"),Level->GetWadSectorBoundaryEdges(13,Edges))){return false;}
 FBox2D Bounds(ForceInit);for(const auto& E:Edges){Bounds+=E;}
 TestEqual(TEXT("Actual saved source pad minimum"),Bounds.Min,FVector2D(-4018,3552));TestEqual(TEXT("Actual saved source pad maximum"),Bounds.Max,FVector2D(-3922,3648));
 TestTrue(TEXT("Actual saved raw octagon contains exact source eight-edge footprint"),Edges.Num()==16);
 return true;
}
