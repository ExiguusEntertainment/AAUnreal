#include "Misc/AutomationTest.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Engine/Level.h"
#include "Components/PrimitiveComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#if WITH_EDITOR
#include "StaticMeshCompiler.h"
#endif
#include "PhysicsEngine/BodySetup.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NativeWadLevel.h"
#include "NativeWadPlayer.h"
#include "NativeWadEncounter.h"
#include "../../AAOriginal/Private/NativeWadCombatPursuitReview.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalActualL12ThinRiserPursuit,
 "AAOriginal.WAD.Campaign.PursuitActualL12ThinRiserSupport",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalActualL12ThinRiserPursuit::RunTest(const FString&)
{
 const auto* Saved=LoadObject<UWorld>(nullptr,TEXT("/Game/Maps/L12.L12"));
 if(!TestNotNull(TEXT("Actual imported L12 asset"),Saved)||!Saved->PersistentLevel){return false;}
 ANativeWadLevel* Template=nullptr;
 for(const auto& Actor:Saved->PersistentLevel->Actors){if(auto* Found=Cast<ANativeWadLevel>(Actor.Get())){Template=Found;break;}}
 if(!TestNotNull(TEXT("Actual imported native geometry template"),Template)){return false;}
 auto* World=UWorld::CreateWorld(EWorldType::Game,false);if(!World){AddError(TEXT("No controlled world"));return false;}
 World->SetGameInstance(NewObject<UGameInstance>());
 // The saved asset may have asynchronous editor mesh compilation pending.
 // Finish the actual referenced meshes before creating the independent world
 // bodies, so diagnostic GetBodySetup calls cannot change fixture readiness.
 TArray<UStaticMesh*> ActualMeshes;
 TInlineComponentArray<UStaticMeshComponent*> TemplateMeshes;Template->GetComponents(TemplateMeshes);
 for(auto* Component:TemplateMeshes){if(UStaticMesh* Mesh=Component->GetStaticMesh()){ActualMeshes.AddUnique(Mesh);}}
#if WITH_EDITOR
 FStaticMeshCompilingManager::Get().FinishCompilation(ActualMeshes);
#endif
 for(auto* Mesh:ActualMeshes){if(UBodySetup* Body=Mesh->GetBodySetup()){Body->CreatePhysicsMeshes();}}
 FActorSpawnParameters Geometry;Geometry.Template=Template;Geometry.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
 auto* Level=World->SpawnActor<ANativeWadLevel>(ANativeWadLevel::StaticClass(),Template->GetActorTransform(),Geometry);
 if(!TestNotNull(TEXT("Independent runtime copy of actual saved geometry"),Level)){World->DestroyWorld(false);return false;}
 Level->SetSectorFloorZ(17,-569);
 // Native collision boxes are regenerated through the real level path, never
 // supplied by a mock support plane. Source line113 is the 32-unit diagonal.
 Level->SetSectorFloorZ(17,-568);
 // Rebuild only the transient copy's native physics state after all real
 // mesh bodies are ready. This adds no mock collision or metadata support.
 TInlineComponentArray<UStaticMeshComponent*> RuntimeMeshes;Level->GetComponents(RuntimeMeshes);
 for(auto* Component:RuntimeMeshes){Component->RecreatePhysicsState();}
 FActorSpawnParameters Spawn;Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
 const FVector Local(-3540.749,3503.063,-546.777);
 auto* Player=World->SpawnActor<ANativeWadPlayer>(Level->GetActorTransform().TransformPosition(Local),FRotator::ZeroRotator,Spawn);
 Player->GetCapsuleComponent()->SetCapsuleSize(10,27);Player->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
 const FVector Before=Player->GetActorLocation();
 auto* Enemy=World->SpawnActor<ANativeWadGuardian>(Level->GetActorTransform().TransformPosition(FVector(-3550,3640,-541)),FRotator::ZeroRotator,Spawn);
 TArray<int32> Footprint;Level->GetOverlappingWadSectors(Before,10,Footprint);
 TestTrue(TEXT("Actual recorded pose has lower source 22 circle footprint without supporting source17"),Footprint.Contains(22)&&!Footprint.Contains(17));
 TestEqual(TEXT("Actual imported lower floor is source -600"),Level->GetWalkingHeight(22),-600.0);
 TestEqual(TEXT("Actual imported diagonal riser top is source -568"),Level->GetWalkingHeight(17),-568.0);
 FFindFloorResult Actual;Player->GetCharacterMovement()->FindFloor(Before,Actual,false);
 TestTrue(TEXT("Fresh actual native rounded-capsule support is walkable on this level"),Actual.IsWalkableFloor()&&Actual.HitResult.GetActor()==Level&&Actual.HitResult.GetComponent()&&Actual.HitResult.GetComponent()->CanCharacterStepUp(Player));
 TestTrue(TEXT("Recorded thin riser top supplies real support at -568"),FMath::Abs(Actual.HitResult.ImpactPoint.Z-(Level->GetActorLocation().Z-568))<.1);
 TestTrue(TEXT("Fresh native support uses the normal grounded floor gap"),Actual.GetDistanceToFloor()>=0&&Actual.GetDistanceToFloor()<=UCharacterMovementComponent::MAX_FLOOR_DIST+.1);
 AddInfo(FString::Printf(TEXT("Actual L12 support hit %s point %s floorDist %.4f normal %.4f actor %s feet %.4f sourceCircle17 %d"),
  *GetNameSafe(Actual.HitResult.GetComponent()),*Actual.HitResult.ImpactPoint.ToString(),Actual.FloorDist,Actual.HitResult.ImpactNormal.Z,*GetNameSafe(Actual.HitResult.GetActor()),Before.Z-27,Footprint.Contains(17)));
 // Diagnose the geometry copy independently before accepting planner results.
 for(int32 SectorIndex:{17,22})
 {
  const auto& Sector=Level->GetSectors()[SectorIndex];
  for(auto* Component:{Sector.Floor.Get(),Sector.WalkingFloor.Get()})
  {
   if(!Component){AddInfo(FString::Printf(TEXT("L12 fixture sector %d component null (walking floor may be absent)"),SectorIndex));continue;}
   const UStaticMesh* Mesh=Component->GetStaticMesh();const UBodySetup* Body=Mesh?Mesh->GetBodySetup():nullptr;
   AddInfo(FString::Printf(TEXT("L12 fixture sector %d component %s owner %s outer %s world %s registered %d physics %d collision %d pawnResponse %d mesh %s body %s traceMode %d convexCount %d location %s scale %s"),
    SectorIndex,*Component->GetPathName(),*GetNameSafe(Component->GetOwner()),*GetNameSafe(Component->GetOuter()),*GetNameSafe(Component->GetWorld()),
    Component->IsRegistered(),Component->IsPhysicsStateCreated(),int32(Component->GetCollisionEnabled()),int32(Component->GetCollisionResponseToChannel(ECC_Pawn)),
    *GetNameSafe(Mesh),*GetNameSafe(Body),Body?int32(Body->CollisionTraceFlag):-1,Body?Body->AggGeom.ConvexElems.Num():-1,
    *Component->GetComponentLocation().ToString(),*Component->GetComponentScale().ToString()));
   TestTrue(TEXT("Copied actual geometry component is owned by the controlled level"),Component->GetOwner()==Level);
   TestTrue(TEXT("Copied actual geometry component belongs to the controlled world"),Component->GetWorld()==World);
   TestTrue(TEXT("Copied actual geometry component is registered"),Component->IsRegistered());
   if(Component==Sector.Floor.Get())
   {TestNotNull(TEXT("Actual source floor has a native mesh"),Mesh);TestNotNull(TEXT("Actual source floor has a physics body setup"),Body);}
  }
 }
 for(int32 Y=-1;Y<=1;++Y){for(int32 X=-1;X<=1;++X)
 {
  const FVector2D XY=FVector2D(Before)+FVector2D(X*8,Y*8);const int32 Center=Level->FindWadSector(XY);
  TArray<int32> Around;Level->GetOverlappingWadSectors(FVector(XY,Before.Z),10,Around);
  double Support=Level->GetActorLocation().Z+Level->GetWalkingHeight(Center);
  FString NeighborFootprint;
  for(int32 S:Around){Support=FMath::Max(Support,Level->GetActorLocation().Z+Level->GetWalkingHeight(S));NeighborFootprint+=FString::Printf(TEXT(" %d:%.3f"),S,Level->GetWalkingHeight(S));}
  for(bool Complex:{false,true})
  {
   FHitResult Probe;FCollisionQueryParams Query(SCENE_QUERY_STAT(L12FixtureFloor),Complex,Player);Query.AddIgnoredActor(Enemy);
   const bool Hit=World->LineTraceSingleByChannel(Probe,FVector(XY,Support+3),FVector(XY,Support-3),ECC_Pawn,Query);
   AddInfo(FString::Printf(TEXT("L12 fixture neighbor %d,%d centerSector %d expectedFloor %.3f footprint[%s] complex %d centerProbeHit %d actor %s component %s point %s normal %s"),
    X,Y,Center,Support,*NeighborFootprint,Complex,Hit,*GetNameSafe(Probe.GetActor()),*GetNameSafe(Probe.GetComponent()),*Probe.ImpactPoint.ToString(),*Probe.ImpactNormal.ToString()));
  }
 }}
 // This exact first 8-unit diagonal was independently observed on real
 // Sector_017_Floor in both simple and complex diagnostic traces. A longer
 // arbitrary straight exit is not required when actual geometry needs turns.
 const FVector2D Exit=FVector2D(Before)+FVector2D(-8,8);
 TestTrue(TEXT("Real current thin-riser contact can leave onto actual upper source support without a pose grant"),WadReviewGroundSegmentSafe(*Level,*Player,*Enemy,Exit));
 TArray<FVector2D> Path;
 TestTrue(TEXT("Actual imported geometry permits a bounded physical pursuit from the recorded contact"),BuildWadCombatPursuitPath(*Level,*Player,*Enemy,Path));
 TestEqual(TEXT("Current support validation never raises or relocates the player"),Player->GetActorLocation(),Before);
 // Source90 earned replay reached a different rounded edge of the same real
 // diagonal box. Here native FindFloor shrinks past the perch and sees source 22
 // well below the normal floor gap. A full capsule independently sees contact.
 const FVector Perch=Level->GetActorTransform().TransformPosition(FVector(-3544.297,3499.261,-549.106));
 Player->SetActorLocation(Perch);
 FFindFloorResult PerchFloor;Player->GetCharacterMovement()->FindFloor(Perch,PerchFloor,false);
 TestTrue(TEXT("Recorded failed pose reproduces fresh source-floor query beyond normal floor gap"),
  PerchFloor.IsWalkableFloor()&&PerchFloor.HitResult.GetActor()==Level
  &&PerchFloor.GetDistanceToFloor()>UCharacterMovementComponent::MAX_FLOOR_DIST);
 FHitResult FullContact;FCollisionQueryParams PerchQuery(SCENE_QUERY_STAT(ActualL12PerchRegression),false,Player);PerchQuery.AddIgnoredActor(Enemy);
 const bool FullHit=World->SweepSingleByChannel(FullContact,Perch,
  Perch-FVector(0,0,UCharacterMovementComponent::MAX_FLOOR_DIST),FQuat::Identity,ECC_Pawn,
  Player->GetCapsuleComponent()->GetCollisionShape(),PerchQuery,
  FCollisionResponseParams(Player->GetCapsuleComponent()->GetCollisionResponseToChannels()));
 TestTrue(TEXT("Recorded actual perch has independent nonpenetrating near full-capsule contact on native level"),
  FullHit&&!FullContact.bStartPenetrating&&FullContact.GetActor()==Level&&FullContact.GetComponent()
  &&FullContact.Distance<=UCharacterMovementComponent::MAX_FLOOR_DIST
  &&FullContact.ImpactNormal.Z>=Player->GetCharacterMovement()->GetWalkableFloorZ()
  &&FullContact.GetComponent()->CanCharacterStepUp(Player));
 AddInfo(FString::Printf(TEXT("Actual failed L12 perch: fresh floor %.4f hit %s z %.4f; full capsule hit %d penetration %d distance %.4f component %s normal %.4f"),
  PerchFloor.GetDistanceToFloor(),*GetNameSafe(PerchFloor.HitResult.GetComponent()),PerchFloor.HitResult.ImpactPoint.Z,
  FullHit,FullContact.bStartPenetrating,FullContact.Distance,*GetNameSafe(FullContact.GetComponent()),FullContact.ImpactNormal.Z));
 FVector2D PerchExit=FVector2D::ZeroVector;bool FoundPerchExit=false;
 for(const FVector2D Offset:{FVector2D(8,-8),FVector2D(0,-8),FVector2D(8,0),FVector2D(-8,-8),FVector2D(8,8)})
 {
  const FVector2D Candidate=FVector2D(Perch)+Offset;
  if(Level->FindWadSector(Candidate)==22&&WadReviewGroundSegmentSafe(*Level,*Player,*Enemy,Candidate))
  {PerchExit=Candidate;FoundPerchExit=true;break;}
 }
 TestTrue(TEXT("Actual failed perch can step down through a fully checked capsule segment to original source 22"),FoundPerchExit);
 TestEqual(TEXT("Perch bridge plans ordinary movement without relocating player"),Player->GetActorLocation(),Perch);
 if(FoundPerchExit)
 {
  const double MaxStep=Player->GetCharacterMovement()->MaxStepHeight;
  Player->GetCharacterMovement()->MaxStepHeight=20;
  TestFalse(TEXT("Actual perch cannot bridge a source-floor drop above actual step permission"),WadReviewGroundSegmentSafe(*Level,*Player,*Enemy,PerchExit));
  Player->GetCharacterMovement()->MaxStepHeight=MaxStep;
  const int32 Avoid=22;
  TestFalse(TEXT("Actual perch cannot bypass an avoided source footprint"),WadReviewGroundSegmentSafe(*Level,*Player,*Enemy,PerchExit,MakeArrayView(&Avoid,1)));
  auto* Ceiling=Level->GetSectors()[22].Ceiling.Get();const FVector CeilingBefore=Ceiling->GetRelativeLocation();
  Ceiling->SetRelativeLocation(FVector(CeilingBefore.X,CeilingBefore.Y,-550));
  TestFalse(TEXT("Actual perch cannot bypass original source headroom"),WadReviewGroundSegmentSafe(*Level,*Player,*Enemy,PerchExit));
  Ceiling->SetRelativeLocation(CeilingBefore);
  auto* Blocker=World->SpawnActor<ANativeWadGuardian>(FVector(PerchExit,Perch.Z),FRotator::ZeroRotator,Spawn);
  TestFalse(TEXT("Actual live guardian remains a collider on the perch escape and landing"),WadReviewGroundSegmentSafe(*Level,*Player,*Enemy,PerchExit));
  Blocker->SetActorEnableCollision(false);
  TestTrue(TEXT("Removing only the test guardian restores the original checked perch segment"),WadReviewGroundSegmentSafe(*Level,*Player,*Enemy,PerchExit));
 }
 Player->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
 TestFalse(TEXT("An airborne actor cannot borrow the current grounded native-contact exception"),WadReviewGroundSegmentSafe(*Level,*Player,*Enemy,FoundPerchExit?PerchExit:Exit));
 Player->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
 TInlineComponentArray<UPrimitiveComponent*> Components;Level->GetComponents(Components);
 for(auto* Component:Components){Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);}
 TestFalse(TEXT("Removing actual geometry rejects support despite unchanged source metadata"),WadReviewGroundSegmentSafe(*Level,*Player,*Enemy,FoundPerchExit?PerchExit:Exit));
 World->DestroyWorld(false);return true;
}
