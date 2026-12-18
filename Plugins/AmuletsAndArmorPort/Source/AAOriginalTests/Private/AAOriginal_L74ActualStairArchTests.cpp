#include "Misc/AutomationTest.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Engine/Level.h"
#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "PhysicsEngine/BodySetup.h"
#include "GameFramework/CharacterMovementComponent.h"
#if WITH_EDITOR
#include "StaticMeshCompiler.h"
#endif
#include "NativeWadLevel.h"
#include "NativeWadPlayer.h"
#include "NativeWadScenery.h"
#include "../../AAOriginal/Private/NativeWadCombatPursuitReview.h"
#include "../../AAOriginal/Private/NativeWadCreatureTerrain.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalL74ActualStairArch,
 "AAOriginal.WAD.Campaign.L74ActualNorthStairArch",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalL74ActualStairArch::RunTest(const FString&)
{
 auto* Saved=LoadObject<UWorld>(nullptr,TEXT("/Game/Maps/L74.L74"));
 if(!TestNotNull(TEXT("Actual saved L74"),Saved)||!Saved->PersistentLevel){return false;}
 ANativeWadLevel* Template=nullptr;TArray<ANativeWadScenery*> Scenes;
 for(const auto& A:Saved->PersistentLevel->Actors)
 {if(auto* L=Cast<ANativeWadLevel>(A.Get())){Template=L;}if(auto* S=Cast<ANativeWadScenery>(A.Get())){Scenes.Add(S);}}
 if(!TestNotNull(TEXT("Actual source geometry"),Template)){return false;}
 // Saved worlds are not registered: resolve authored root transform caches
 // before reading them, as in the actual L44 scenery fixture.
 Template->GetRootComponent()->UpdateComponentToWorld();
 for(auto* Source:Scenes){Source->GetRootComponent()->UpdateComponentToWorld();}
 TArray<UStaticMesh*> Meshes;TInlineComponentArray<UStaticMeshComponent*> SourceMeshes;Template->GetComponents(SourceMeshes);
 for(auto* C:SourceMeshes){if(UStaticMesh* Mesh=C->GetStaticMesh()){Meshes.AddUnique(Mesh);}}
#if WITH_EDITOR
 FStaticMeshCompilingManager::Get().FinishCompilation(Meshes);
#endif
 for(auto* Mesh:Meshes){if(UBodySetup* Body=Mesh->GetBodySetup()){Body->CreatePhysicsMeshes();}}
 auto* World=UWorld::CreateWorld(EWorldType::Game,false);if(!World){AddError(TEXT("No controlled world"));return false;}
 World->SetGameInstance(NewObject<UGameInstance>());
 FActorSpawnParameters Geometry;Geometry.Template=Template;Geometry.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
 auto* Level=World->SpawnActor<ANativeWadLevel>(ANativeWadLevel::StaticClass(),Template->GetActorTransform(),Geometry);
 const double OriginalFloor=Level->GetWalkingHeight(55);Level->SetSectorFloorZ(55,OriginalFloor-1);Level->SetSectorFloorZ(55,OriginalFloor);
 TInlineComponentArray<UStaticMeshComponent*> RuntimeMeshes;Level->GetComponents(RuntimeMeshes);for(auto* C:RuntimeMeshes){C->RecreatePhysicsState();}
 for(auto* Source:Scenes)
 {
  FActorSpawnParameters Spawn;Spawn.Template=Source;Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
  auto* Scene=World->SpawnActor<ANativeWadScenery>(Source->GetClass(),Source->GetActorTransform(),Spawn);
  if(!TestNotNull(TEXT("Actual source scenery class is retained"),Scene)){World->DestroyWorld(false);return false;}
  Scene->SetActorTransform(Source->GetActorTransform());
  UStaticMesh* Plane=nullptr;TInlineComponentArray<UStaticMeshComponent*> Components;Source->GetComponents(Components);
  for(auto* C:Components){if(C->GetName()==TEXT("Sprite")){Plane=C->GetStaticMesh();break;}}
  Scene->Configure(*Level,Plane,Source->GetSceneryDefinition(),Source->GetSourceMountSector(),Source->GetSourceThingId(),true,Source->GetSourceType());
 }
 FActorSpawnParameters Spawn;Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
 auto* Player=World->SpawnActor<ANativeWadPlayer>(Level->GetActorTransform().TransformPosition(FVector(-683.827,968.089,124.859)),FRotator::ZeroRotator,Spawn);
 Player->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
 FCollisionQueryParams Query(SCENE_QUERY_STAT(L74OriginalChord),false,Player);FHitResult Hit;
 const FVector OldGoal=Level->GetActorTransform().TransformPosition(FVector(-441,1001,124.859));
 TestTrue(TEXT("Original held-pose chord remains physically blocked by native geometry"),World->SweepSingleByChannel(Hit,
  Player->GetActorLocation(),OldGoal,FQuat::Identity,ECC_Pawn,Player->GetCapsuleComponent()->GetCollisionShape(),Query,
  FCollisionResponseParams(Player->GetCapsuleComponent()->GetCollisionResponseToChannels()))&&Hit.GetActor()==Level);
 AddInfo(FString::Printf(TEXT("Original L74 chord hits %s at %s normal %s"),*GetNameSafe(Hit.GetComponent()),*Hit.ImpactPoint.ToString(),*Hit.ImpactNormal.ToString()));
 const FVector2D Route[]={{-889,953},{-768,1024},{-704,1056},{-640,1088},{-512,1024},{-441,1001}};
 for(int32 I=0;I<UE_ARRAY_COUNT(Route)-1;++I)
 {
  const FVector WorldXY=Level->GetActorTransform().TransformPosition(FVector(Route[I],0));
  TArray<int32> Support;Level->GetOverlappingWadSectors(WorldXY,10,Support);
  double Floor=-DBL_MAX;for(int32 S:Support){Floor=FMath::Max(Floor,Level->GetActorLocation().Z+Level->GetWalkingHeight(S));}
  Player->SetActorLocation(FVector(WorldXY.X,WorldXY.Y,Floor+Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+2.15));
  Player->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
  const FVector Before=Player->GetActorLocation();FFindFloorResult Actual;Player->GetCharacterMovement()->FindFloor(Before,Actual,false);
  TestTrue(TEXT("Each controlled route start has real walkable source geometry support"),Actual.IsWalkableFloor()&&Actual.HitResult.GetActor()==Level);
  const FVector2D Next(Level->GetActorTransform().TransformPosition(FVector(Route[I+1],0)));
  const bool Safe=WadReviewGroundSegmentSafe(*Level,*Player,*Player,Next);
  TestTrue(FString::Printf(TEXT("Corrected ordinary arch leg %d retains physical capsule, source support, step and headroom checks"),I),Safe);
  // Conservatively include the 12-unit review arrival envelope around the
  // radius-10 capsule, rather than prove only an exact-center polyline.
  constexpr double Envelope=22;
  FVector2D PreviousXY(Before);double PreviousEnvelopeFloor=0;
  const int32 Samples=FMath::Max(1,FMath::CeilToInt(FVector2D::Distance(FVector2D(Before),Next)/4));
  for(int32 Sample=0;Sample<=Samples;++Sample)
  {
   const FVector2D XY=FMath::Lerp(FVector2D(Before),Next,double(Sample)/Samples);
   TArray<int32> Sectors;NativeWadCreatureTerrain::GetSquareSectors(*Level,FVector(XY,Before.Z),Envelope,Sectors);
   TestFalse(TEXT("The conservative arrival footprint stays on authored sectors"),Sectors.IsEmpty());
   double Highest=-DBL_MAX,LowestCeiling=DBL_MAX;
   for(int32 Sector:Sectors)
   {Highest=FMath::Max(Highest,Level->GetActorLocation().Z+Level->GetWalkingHeight(Sector));LowestCeiling=FMath::Min(LowestCeiling,Level->GetActorLocation().Z+Level->GetSourceMovementCeiling(Sector));}
   TestTrue(TEXT("Full arrival envelope retains local source body headroom"),LowestCeiling-Highest>=60);
   TestFalse(TEXT("Actual source collision clears the local capsule plus arrival envelope"),World->OverlapBlockingTestByChannel(
    FVector(XY,Highest+28),FQuat::Identity,ECC_Pawn,FCollisionShape::MakeCapsule(Envelope,27),Query,
    FCollisionResponseParams(Player->GetCapsuleComponent()->GetCollisionResponseToChannels())));
   if(Sample>0)
   {
    const double SweepFloor=FMath::Max(Highest,PreviousEnvelopeFloor);
    TestFalse(TEXT("Real capsule corridor retains the arrival envelope between dense source samples"),World->SweepSingleByChannel(Hit,
     FVector(PreviousXY,SweepFloor+28),FVector(XY,SweepFloor+28),FQuat::Identity,ECC_Pawn,FCollisionShape::MakeCapsule(Envelope,27),Query,
     FCollisionResponseParams(Player->GetCapsuleComponent()->GetCollisionResponseToChannels())));
   }
   PreviousXY=XY;PreviousEnvelopeFloor=Highest;
  }
  TestEqual(TEXT("Segment verification supplies no actor displacement"),Player->GetActorLocation(),Before);
 }
 // The physical wall is a retained source boundary, not a blocker disabled
 // for the positive route. Repeat the negative after all corrected legs.
 Player->SetActorLocation(Level->GetActorTransform().TransformPosition(FVector(-683.827,968.089,124.859)));
 TestTrue(TEXT("Original collision still blocks the bad chord after route verification"),World->SweepSingleByChannel(Hit,
  Player->GetActorLocation(),OldGoal,FQuat::Identity,ECC_Pawn,Player->GetCapsuleComponent()->GetCollisionShape(),Query,
  FCollisionResponseParams(Player->GetCapsuleComponent()->GetCollisionResponseToChannels()))&&Hit.GetActor()==Level);
 World->DestroyWorld(false);return true;
}
