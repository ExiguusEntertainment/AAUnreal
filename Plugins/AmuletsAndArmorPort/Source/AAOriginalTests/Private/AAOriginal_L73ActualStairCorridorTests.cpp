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
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalL73ActualEastWestStairs,
 "AAOriginal.WAD.Campaign.L73ActualEastWestStairs",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalL73ActualEastWestStairs::RunTest(const FString&)
{
 auto* Saved=LoadObject<UWorld>(nullptr,TEXT("/Game/Maps/L73.L73"));
 if(!TestNotNull(TEXT("Actual saved L73"),Saved)||!Saved->PersistentLevel){return false;}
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
 const double OriginalFloor=Level->GetWalkingHeight(25);Level->SetSectorFloorZ(25,OriginalFloor-1);Level->SetSectorFloorZ(25,OriginalFloor);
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
 auto* Player=World->SpawnActor<ANativeWadPlayer>(FVector::ZeroVector,FRotator::ZeroRotator,Spawn);
 Player->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
 const auto SetupAt=[&](FVector2D Local)
 {
  const FVector XY=Level->GetActorTransform().TransformPosition(FVector(Local,0));
  TArray<int32> Sectors;Level->GetOverlappingWadSectors(XY,10,Sectors);double Floor=-DBL_MAX;
  for(int32 S:Sectors){Floor=FMath::Max(Floor,Level->GetActorLocation().Z+Level->GetWalkingHeight(S));}
  Player->SetActorLocation(FVector(XY.X,XY.Y,Floor+29.15));Player->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
 };
 FCollisionQueryParams Query(SCENE_QUERY_STAT(L73OriginalChords),false,Player);FHitResult Hit;
 const auto BlockedChord=[&](FVector2D From,FVector2D To)
 {
  SetupAt(From);const FVector GoalXY=Level->GetActorTransform().TransformPosition(FVector(To,0));
  const bool Blocked=World->SweepSingleByChannel(Hit,Player->GetActorLocation(),FVector(GoalXY.X,GoalXY.Y,Player->GetActorLocation().Z),
   FQuat::Identity,ECC_Pawn,Player->GetCapsuleComponent()->GetCollisionShape(),Query,FCollisionResponseParams(Player->GetCapsuleComponent()->GetCollisionResponseToChannels()));
  AddInfo(FString::Printf(TEXT("Original L73 chord %s -> %s: collision %d actor %s component %s impact %s normal %s"),
   *From.ToString(),*To.ToString(),Blocked,*GetNameSafe(Hit.GetActor()),*GetNameSafe(Hit.GetComponent()),*Hit.ImpactPoint.ToString(),*Hit.ImpactNormal.ToString()));
  return Blocked&&Hit.GetActor()==Level;
 };
 TestTrue(TEXT("Original wall94 grazing chord remains blocked by actual source collision"),BlockedChord({-2617,880},{-1969,920}));
 TestTrue(TEXT("Original north-cap wall82 chord remains blocked by actual source collision"),BlockedChord({-1969,976},{-2025,1086}));
 const FVector2D Route[]={{-2617,880},{-1936,880},{-1936,1008},{-2048,1008},{-2048,1086},{-2048,1136}};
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
  TestTrue(FString::Printf(TEXT("Corrected ordinary stair leg %d retains physical capsule, source support, step and headroom checks"),I),Safe);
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
 TestTrue(TEXT("North-cap source wall remains collidable after positive corridor proofs"),BlockedChord({-1969,976},{-2025,1086}));
 World->DestroyWorld(false);return true;
}
