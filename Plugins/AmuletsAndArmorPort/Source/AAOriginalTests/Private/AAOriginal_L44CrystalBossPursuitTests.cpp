#include "Misc/AutomationTest.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Engine/Level.h"
#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/BoxComponent.h"
#include "PhysicsEngine/BodySetup.h"
#include "GameFramework/CharacterMovementComponent.h"
#if WITH_EDITOR
#include "StaticMeshCompiler.h"
#endif
#include "NativeWadLevel.h"
#include "NativeWadPlayer.h"
#include "NativeWadEncounter.h"
#include "NativeWadScenery.h"
#include "../../AAOriginal/Private/NativeWadCombatPursuitReview.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalL44CrystalBossPursuit,
 "AAOriginal.WAD.Campaign.L44ActualCrystalBossApproach",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalL44CrystalBossPursuit::RunTest(const FString&)
{
 auto* Saved=LoadObject<UWorld>(nullptr,TEXT("/Game/Maps/L44.L44"));
 if(!TestNotNull(TEXT("Actual saved L44 world"),Saved)||!Saved->PersistentLevel){return false;}
 ANativeWadLevel* Template=nullptr;ANativeWadGuardian* BossTemplate=nullptr;ANativeWadScenery* CrystalTemplate=nullptr;
 TArray<ANativeWadScenery*> Scenes;
 for(const auto& Actor:Saved->PersistentLevel->Actors)
 {
  if(auto* A=Cast<ANativeWadLevel>(Actor.Get())){Template=A;}
  if(auto* A=Cast<ANativeWadGuardian>(Actor.Get());A&&A->GetEncounterName()==TEXT("Elymas")){BossTemplate=A;}
  if(auto* A=Cast<ANativeWadScenery>(Actor.Get())){Scenes.Add(A);if(A->GetSourceThingId()==91){CrystalTemplate=A;}}
 }
 if(!TestNotNull(TEXT("Actual geometry"),Template)||!TestNotNull(TEXT("Actual Elymas profile"),BossTemplate)||!TestNotNull(TEXT("Actual source Thing91"),CrystalTemplate)){return false;}
 // A directly loaded saved world has not registered its actor roots. Refresh
 // transient transform caches before sampling the authored world transforms.
 AddInfo(FString::Printf(TEXT("Saved crystal cached %s relative %s"),*CrystalTemplate->GetActorLocation().ToString(),*CrystalTemplate->GetRootComponent()->GetRelativeLocation().ToString()));
 Template->GetRootComponent()->UpdateComponentToWorld();BossTemplate->GetRootComponent()->UpdateComponentToWorld();
 for(auto* Source:Scenes){Source->GetRootComponent()->UpdateComponentToWorld();}
 const auto& Definition=CrystalTemplate->GetSceneryDefinition();
 TestEqual(TEXT("Independent original CB04 radius"),Definition.Radius,15);
 TestEqual(TEXT("Independent original CB04 attributes"),int32(Definition.SourceAttributes),0);
 TestFalse(TEXT("Original crystal remains solid"),Definition.bPassable);
 if(!TestTrue(TEXT("Actual source crystal has one 64-pixel-high frame"),Definition.Frames.Num()==1&&!Definition.Frames[0].Views.IsEmpty()&&Definition.Frames[0].Views[0].Size.Y==64)){return false;}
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
 // Initialize authored collision using a public moving-floor operation, then
 // restore the exact source value before spawning any gameplay actor.
 Level->SetSectorFloorZ(1,511);Level->SetSectorFloorZ(1,512);
 TInlineComponentArray<UStaticMeshComponent*> RuntimeMeshes;Level->GetComponents(RuntimeMeshes);
 for(auto* C:RuntimeMeshes){C->RecreatePhysicsState();}
 ANativeWadScenery* Crystal=nullptr;
 for(auto* Source:Scenes)
 {
  FActorSpawnParameters Spawn;Spawn.Template=Source;Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
  auto* Scene=World->SpawnActor<ANativeWadScenery>(Source->GetClass(),Source->GetActorTransform(),Spawn);
  if(!TestNotNull(TEXT("Cloned source scenery retains its actual class"),Scene)){World->DestroyWorld(false);return false;}
  if(Source==CrystalTemplate){AddInfo(FString::Printf(TEXT("Template crystal spawned %s authored %s"),*Scene->GetActorLocation().ToString(),*Source->GetActorLocation().ToString()));}
  // Actor templates carry a root-relative transform; an explicit spawn
  // transform can compose it twice. Restore the exact authored setup pose.
  Scene->SetActorTransform(Source->GetActorTransform());

  UStaticMesh* Plane=nullptr;TInlineComponentArray<UStaticMeshComponent*> Components;Source->GetComponents(Components);
  for(auto* C:Components){if(C->GetName()==TEXT("Sprite")){Plane=C->GetStaticMesh();break;}}
  Scene->Configure(*Level,Plane,Source->GetSceneryDefinition(),Source->GetSourceMountSector(),Source->GetSourceThingId(),true,Source->GetSourceType());
  if(Source==CrystalTemplate){Crystal=Scene;}
 }
 FActorSpawnParameters Spawn;Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
 auto* Player=World->SpawnActor<ANativeWadPlayer>(Level->GetActorTransform().TransformPosition(FVector(-305.35,808.963,541.15)),FRotator::ZeroRotator,Spawn);
 Player->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
 FActorSpawnParameters BossSpawn=Spawn;BossSpawn.Template=BossTemplate;
 auto* Boss=World->SpawnActor<ANativeWadGuardian>(BossTemplate->GetClass(),BossTemplate->GetActorTransform(),BossSpawn);
 if(!TestNotNull(TEXT("Cloned actual Elymas"),Boss)||!TestNotNull(TEXT("Cloned original crystal"),Crystal)){World->DestroyWorld(false);return false;}
 const FVector Target=Level->GetActorTransform().TransformPosition(FVector(-304,989.38,592.08));
 Boss->SetActorLocation(Target-FVector(0,0,Boss->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()*.35));
 const FVector Before=Player->GetActorLocation(),CrystalBefore=Crystal->GetActorLocation();
 const FVector CrystalLocal=Level->GetActorTransform().InverseTransformPosition(CrystalBefore);
 TestTrue(TEXT("Cloned original crystal retains authored XY position"),FVector2D(CrystalLocal).Equals(FVector2D(-304,834),.01));
 TestTrue(TEXT("Cloned original crystal remains mounted on source floor512"),FMath::IsNearlyEqual(CrystalLocal.Z,512.0,.01));

 TestEqual(TEXT("Original surrounding high platform"),Level->GetWalkingHeight(1),512.0);
 TestEqual(TEXT("Original raised plate is a 30-unit step"),Level->GetWalkingHeight(102)-Level->GetWalkingHeight(1),30.0);
 TestTrue(TEXT("Existing native walking step height permits original 30-unit plate"),Player->GetCharacterMovement()->MaxStepHeight>=30);
 FHitResult Hit;FCollisionQueryParams Query(SCENE_QUERY_STAT(L44ActualCrystal),false,Player);
 TestTrue(TEXT("Original crystal physically blocks the actual 100-unit boss aim ray"),World->LineTraceSingleByChannel(Hit,
  Player->GetPawnViewLocation(),Player->GetPawnViewLocation()+(Target-Player->GetPawnViewLocation()).GetSafeNormal()*100,ECC_Visibility,Query)&&Hit.GetActor()==Crystal);
 TestFalse(TEXT("The original straight boss approach cannot bypass crystal collision"),WadReviewGroundSegmentSafe(*Level,*Player,*Boss,FVector2D(Target)));
 TArray<FVector2D> Path;const bool Found=BuildWadCombatPursuitPath(*Level,*Player,*Boss,Path,{},480);
 TestTrue(TEXT("Checked ordinary walking finds an actual approach around all copied source scenery"),Found);
 FVector2D Last(Before);
 const auto PhysicalFloor=[&](FVector2D XY)
 {TArray<int32> Sectors;Level->GetOverlappingWadSectors(FVector(XY,0),10,Sectors);double H=-DBL_MAX;
  for(int32 S:Sectors){H=FMath::Max(H,Level->GetActorLocation().Z+Level->GetWalkingHeight(S));}return H;};
 for(const FVector2D Point:Path)
 {
  const int32 Samples=FMath::Max(1,FMath::CeilToInt(FVector2D::Distance(Last,Point)/4));
  for(int32 I=0;I<=Samples;++I)
  {
   const FVector2D P=FMath::Lerp(Last,Point,double(I)/Samples);
   for(FVector2D Offset:{FVector2D::ZeroVector,FVector2D(10,0),FVector2D(-10,0),FVector2D(0,10),FVector2D(0,-10)})
   {const int32 Sector=Level->FindWadSector(P+Offset);FVector2D Bounds;
    TestTrue(TEXT("Every real pursuit segment retains supported high-arena floor and headroom"),Level->GetSectorSurfaceHeights(Sector,Bounds)&&Level->GetWalkingHeight(Sector)>=480&&Bounds.Y-Level->GetWalkingHeight(Sector)>=56);}
  }
  const double Raised=FMath::Max(PhysicalFloor(Last),PhysicalFloor(Point))+Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+1;
  FCollisionQueryParams Segment(Query);Segment.AddIgnoredActor(Boss);
  TestFalse(TEXT("Returned physical capsule corridor does not ignore crystal or any other source scenery"),World->SweepSingleByChannel(Hit,
   FVector(Last,Raised),FVector(Point,Raised),FQuat::Identity,ECC_Pawn,Player->GetCapsuleComponent()->GetCollisionShape(),Segment,
   FCollisionResponseParams(Player->GetCapsuleComponent()->GetCollisionResponseToChannels())));
  Last=Point;
 }
 if(!Path.IsEmpty())
 {
  TArray<int32> EndSectors;Level->GetOverlappingWadSectors(FVector(Path.Last(),0),10,EndSectors);
  double Floor=-DBL_MAX;for(int32 S:EndSectors){Floor=FMath::Max(Floor,Level->GetActorLocation().Z+Level->GetWalkingHeight(S));}
  const double Eye=Player->GetPawnViewLocation().Z-(Level->GetActorLocation().Z+Level->GetWalkingHeight(1));
  const FVector EndEye(Path.Last(),Floor+Eye);FCollisionQueryParams Strike(Query);Strike.AddIgnoredActor(Boss);
  TestTrue(TEXT("Final approach is in actual 3D source melee reach"),FVector::Distance(EndEye,Target)<=78);
  TestFalse(TEXT("Actual final strike does not ignore the crystal or other source scenery"),World->LineTraceSingleByChannel(Hit,EndEye,Target,ECC_Visibility,Strike));
 }
 TestEqual(TEXT("Planning grants no player relocation"),Player->GetActorLocation(),Before);
 TestEqual(TEXT("Source crystal is neither hidden nor moved"),Crystal->GetActorLocation(),CrystalBefore);
 TestFalse(TEXT("Source crystal is visible"),Crystal->IsHidden());
 auto* Obstacle=Crystal->FindComponentByClass<UBoxComponent>();TestTrue(TEXT("Source crystal still physically blocks the player"),Obstacle&&Obstacle->GetCollisionResponseToChannel(ECC_Pawn)==ECR_Block&&Obstacle->GetCollisionEnabled()!=ECollisionEnabled::NoCollision);
 TArray<FVector2D> Denied;
 TestFalse(TEXT("Configured source-floor policy rejects an origin below its minimum rather than borrowing a remote platform"),BuildWadCombatPursuitPath(*Level,*Player,*Boss,Denied,{},543));
 TestFalse(TEXT("The same source-floor policy is enforced by direct physical steering"),WadReviewGroundSegmentSafe(*Level,*Player,*Boss,FVector2D(Before)+FVector2D(-8,0),{},543));
 World->DestroyWorld(false);return true;
}
