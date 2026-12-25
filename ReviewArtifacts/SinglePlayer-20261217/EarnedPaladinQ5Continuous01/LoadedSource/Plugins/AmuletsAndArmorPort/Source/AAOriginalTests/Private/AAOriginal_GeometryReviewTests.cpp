#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Components/BoxComponent.h"
#include "NativeWadLevel.h"
#include "CollisionShape.h"
#include "CollisionQueryParams.h"
#include "../../AAOriginal/Private/NativeWadGeometryReview.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalTimedDoorGeometry,"AAOriginal.WAD.Review.TimedDoorActualGeometryIsolation",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalTimedDoorGeometry::RunTest(const FString&)
{
 auto* Instance=NewObject<UGameInstance>(GEngine);Instance->InitializeStandalone();auto* World=Instance->GetWorld();
 if(!TestNotNull(TEXT("Actual collision world"),World)){Instance->Shutdown();return false;}
 auto* Level=World->SpawnActor<ANativeWadLevel>();
 auto Box=[&](AActor& Owner,FVector Position,FVector Extent,ECollisionChannel Type)
 {
  auto* C=NewObject<UBoxComponent>(&Owner);C->SetMobility(EComponentMobility::Movable);C->SetBoxExtent(Extent);
  C->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);C->SetCollisionObjectType(Type);C->SetCollisionResponseToAllChannels(ECR_Block);
  C->RegisterComponent();C->SetWorldLocation(Position);return C;
 };
 auto* MovingCeiling=Box(*Level,{0,0,20},{20,5,20},ECC_WorldStatic);
 auto* Other=World->SpawnActor<AActor>();auto* PawnBody=Box(*Other,{0,-20,20},{12,6,20},ECC_Pawn);
 const FVector Start(0,-50,20),End(0,50,20);const auto Capsule=FCollisionShape::MakeCapsule(8,16);
 FHitResult Broad;FCollisionQueryParams Query(SCENE_QUERY_STAT(TimedDoorBroadControl),true);
 TestTrue(TEXT("Broad gameplay capsule sweep is genuinely blocked by unrelated Pawn"),World->SweepSingleByChannel(Broad,Start,End,FQuat::Identity,ECC_Pawn,Capsule,Query)&&Broad.GetComponent()==PawnBody);
 FHitResult Geometry;
 TestTrue(TEXT("Closed moving native ceiling actually blocks geometry probe despite nearer Pawn"),NativeWadGeometryReview::Blocks(*Level,Start,End,Capsule,&Geometry)&&Geometry.GetComponent()==MovingCeiling);
 MovingCeiling->SetWorldLocation({0,0,120});
 TestFalse(TEXT("Raised source door clears geometry probe while unrelated Pawn remains collidable"),NativeWadGeometryReview::Blocks(*Level,Start,End,Capsule));
 TestTrue(TEXT("Door-only assertion never changes real Pawn collision"),World->SweepSingleByChannel(Broad,Start,End,FQuat::Identity,ECC_Pawn,Capsule,Query)&&Broad.GetComponent()==PawnBody);
 auto* Wall=Box(*Level,{0,25,20},{20,5,20},ECC_WorldStatic);
 TestTrue(TEXT("Open door still rejects a colliding imported native wall behind Pawn"),NativeWadGeometryReview::Blocks(*Level,Start,End,Capsule,&Geometry)&&Geometry.GetComponent()==Wall);
 Wall->SetCollisionEnabled(ECollisionEnabled::NoCollision);MovingCeiling->SetWorldLocation({0,0,20});
 TestTrue(TEXT("Closing original moving ceiling restores actual geometry obstruction"),NativeWadGeometryReview::Blocks(*Level,Start,End,Capsule,&Geometry)&&Geometry.GetComponent()==MovingCeiling);
 Instance->Shutdown();GEngine->DestroyWorldContext(World);World->DestroyWorld(false);return true;
}
