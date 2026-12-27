#include "Misc/AutomationTest.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Engine/Level.h"
#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "PhysicsEngine/BodySetup.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#if WITH_EDITOR
#include "StaticMeshCompiler.h"
#endif
#include "NativeWadLevel.h"
#include "NativeWadPlayer.h"
#include "NativeWadScenery.h"
#include "NativeWadEncounter.h"
#include "Components/PrimitiveComponent.h"
#include "../../AAOriginal/Private/NativeWadCombatPursuitReview.h"
#include "../../AAOriginal/Private/NativeWadCreatureTerrain.h"
#include "../../AAOriginal/Private/NativeWadDoorTraversalReview.h"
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
 // RC32 finished the eastern fight behind the potion-room furniture.
 // The gate is already behind us, but the authored exit point is still due.
 const FVector2D PotionNear(-3048,-243),PotionExit(-3048,-343);
 SetupAt({-3047.972043,-591.213419});
 const FVector PostCombat=Player->GetActorLocation();
 TestTrue(TEXT("Door 246 is behind the actual post-combat pose"),
  NativeWadDoorTraversalReview::HasClearedExit(PotionNear,PotionExit,FVector2D(PostCombat)));
 FHitResult Chair;
 TestTrue(TEXT("A real capsule heading directly to the door hits the original chair"),
  World->SweepSingleByChannel(Chair,PostCombat,FVector(PotionExit,PostCombat.Z),FQuat::Identity,ECC_Pawn,
   Player->GetCapsuleComponent()->GetCollisionShape(),Query,
   FCollisionResponseParams(Player->GetCapsuleComponent()->GetCollisionResponseToChannels()))
  &&Cast<ANativeWadScenery>(Chair.GetActor())&&CastChecked<ANativeWadScenery>(Chair.GetActor())->GetSourceThingId()==80);
 TestFalse(TEXT("The direct potion-room approach cannot clear the furniture"),
  WadReviewGroundSegmentSafe(*Level,*Player,*Player,PotionExit));
 TArray<FVector2D> PotionRoute;
 TestTrue(TEXT("The original room admits a grounded route around the furniture"),
  BuildWadGroundedWalkPath(*Level,*Player,PotionExit,PotionRoute));
 TestEqual(TEXT("Planning never moves the character"),Player->GetActorLocation(),PostCombat);
 TestTrue(TEXT("The last point remains the same exit past door 246"),
  PotionRoute.Num()>1&&PotionRoute.Last().Equals(PotionExit,0.001));
 for(const FVector2D Point:PotionRoute)
 {
  TestTrue(TEXT("Every rejoin leg retains capsule clearance, floor support and headroom"),
   WadReviewGroundSegmentSafe(*Level,*Player,*Player,Point));
  TestTrue(TEXT("The route remains inside the potion room"),
   NativeWadDoorTraversalReview::HasClearedExit(PotionNear,PotionExit,Point));
  SetupAt(Point);
 }
 // RC22 landed back in source117 after its flying approach. The pending
 // route endpoint is unchanged; its direct chord intersects solid wall535.
 const FVector2D Failed(-3450.315406,1194.438189),Pending(-3260,866);
 TestTrue(TEXT("Actual failed post-flight chord remains blocked by the original solid corner"),BlockedChord(Failed,Pending));
 TestFalse(TEXT("The original high corner is not misclassified as a native low step"),WadReviewCanWalkOverNativeStep(*Level,*Player,Hit,Pending));
 SetupAt(Failed);const FVector LandingBefore=Player->GetActorLocation();
 TestEqual(TEXT("Actual failed landing retains source117's original floor"),Level->FindWadSector(FVector2D(LandingBefore)),117);
 TestTrue(TEXT("Actual failed landing height matches recorded grounded support"),FMath::IsNearlyEqual(LandingBefore.Z-Level->GetActorLocation().Z,-10.85,0.001));
 TArray<FVector2D> LandingRoute;
 TestTrue(TEXT("Bounded ordinary Walk search rejoins the unchanged endpoint around real walls and source stairs"),
  BuildWadGroundedWalkPath(*Level,*Player,Pending,LandingRoute));
 TestEqual(TEXT("Grounded route planning never relocates the actual landing"),Player->GetActorLocation(),LandingBefore);
 TestTrue(TEXT("Walk search ends at the exact pending endpoint rather than a melee reach substitute"),
  !LandingRoute.IsEmpty()&&LandingRoute.Last().Equals(Pending,0.0001));
 bool UsesNorthStairs=false;
 for(const FVector2D Point:LandingRoute)
 {
  const FVector From=Player->GetActorLocation();
  TestTrue(TEXT("Every returned landing-rejoin segment retains original source and full capsule checks"),
   WadReviewGroundSegmentSafe(*Level,*Player,*Player,Point));
  const int32 Samples=FMath::Max(1,FMath::CeilToInt(FVector2D::Distance(FVector2D(From),Point)/4));
  for(int32 I=0;I<=Samples;++I)
  {
   const FVector2D XY=FMath::Lerp(FVector2D(From),Point,double(I)/Samples);
   const int32 Sector=Level->FindWadSector(XY);
   UsesNorthStairs|=Sector==62||Sector==61||Sector==60;
  }
  SetupAt(Point);
 }
 TestTrue(TEXT("Rejoin uses the actual sixteen-unit north stair sectors rather than cutting the wall"),UsesNorthStairs);
 // After ordinary flight cleanup, the real arrival is correctly on source56.
 // Its distant Walk ray hits an eight-unit riser, not the old solid corner.
 SetupAt({-3330.013,1328.055});const FVector IntendedLanding=Player->GetActorLocation();
 TestTrue(TEXT("Correct actual landing is farther than the bounded wall-search domain from the pending endpoint"),
  FMath::Abs(Pending.Y-IntendedLanding.Y)>384);
 FHitResult LowRiser;Query.bFindInitialOverlaps=false;
 TestTrue(TEXT("Correct actual landing's long Walk ray hits real native geometry"),
  World->SweepSingleByChannel(LowRiser,IntendedLanding,FVector(Pending,IntendedLanding.Z),FQuat::Identity,ECC_Pawn,
   Player->GetCapsuleComponent()->GetCollisionShape(),Query,
   FCollisionResponseParams(Player->GetCapsuleComponent()->GetCollisionResponseToChannels()))&&LowRiser.GetActor()==Level);
 const auto* RiserComponent=LowRiser.GetComponent();
 TestTrue(TEXT("The actual low riser component permits native CharacterMovement step-up"),RiserComponent&&RiserComponent->CanCharacterStepUp(Player));
 if(RiserComponent)
 {
  const double Rise=RiserComponent->Bounds.Origin.Z+RiserComponent->Bounds.BoxExtent.Z
   -(IntendedLanding.Z-Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
  TestTrue(TEXT("Actual riser top is within the existing normal step permission"),Rise>0&&Rise<Player->GetCharacterMovement()->MaxStepHeight);
  AddInfo(FString::Printf(TEXT("Correct L73 landing first obstruction %s at %s, bounds %s / %s, rise %.3f, canStepUp %d"),
   *GetNameSafe(RiserComponent),*LowRiser.ImpactPoint.ToString(),*RiserComponent->Bounds.Origin.ToString(),
   *RiserComponent->Bounds.BoxExtent.ToString(),Rise,RiserComponent->CanCharacterStepUp(Player)));
 }
 TestTrue(TEXT("Production admission recognizes the locally source-checked native riser and retains ordinary Walk"),
  WadReviewCanWalkOverNativeStep(*Level,*Player,LowRiser,Pending));
 TestEqual(TEXT("Low-step recognition supplies no displacement"),Player->GetActorLocation(),IntendedLanding);
 // Exercise actual native walking physics across this riser. All displacement
 // comes from normal movement input and the unchanged step-up implementation.
 auto* Controller=World->SpawnActor<APlayerController>();World->AddController(Controller);Controller->Possess(Player);
 World->URL.AddOption(TEXT("WadCreated=1"));Player->DispatchBeginPlay();
 auto* Movement=Player->GetCharacterMovement();Movement->bRunPhysicsWithNoController=true;Movement->Activate(true);
 Movement->SetMovementMode(MOVE_Walking);uint64 PhysicsFrame=GFrameCounter;
 for(int32 Frame=0;Frame<240&&Player->GetActorLocation().Y>1232;++Frame)
 {
  TGuardValue<uint64> Counter(GFrameCounter,++PhysicsFrame);constexpr float Dt=1.f/120;
  World->DeltaTimeSeconds=Dt;World->TimeSeconds+=Dt;
  Player->AddMovementInput(FVector((Pending-FVector2D(Player->GetActorLocation())).GetSafeNormal(),0),1);
  Player->Tick(Dt);Movement->TickComponent(Dt,LEVELTICK_All,nullptr);
 }
 TestTrue(TEXT("Ordinary native walking physically crosses the actual eight-unit riser"),Player->GetActorLocation().Y<1232);
 TestTrue(TEXT("Normal step-up retains grounded native movement"),Movement->IsMovingOnGround());
 TestTrue(TEXT("The actual source floor rose from minus104 to minus96 through native walking"),
  FMath::IsNearlyEqual(Level->GetWalkingHeight(Level->FindWadSector(FVector2D(Player->GetActorLocation()))),-96.0,0.001));
 SetupAt(Failed);
 const int32 AvoidStair=62;TArray<FVector2D> Refused;
 TestFalse(TEXT("A forbidden source footprint cannot be bypassed by exact Walk navigation"),
  BuildWadGroundedWalkPath(*Level,*Player,Pending,Refused,MakeArrayView(&AvoidStair,1)));
 TestFalse(TEXT("The actually closed western return door remains a physical and source-headroom barrier"),
  BuildWadGroundedWalkPath(*Level,*Player,{-3825,1346},Refused));
 SetupAt(Pending);const FVector GoalPose=Player->GetActorLocation();
 auto* Guard=World->SpawnActor<ANativeWadGuardian>(GoalPose,FRotator::ZeroRotator,Spawn);
 TestTrue(TEXT("The endpoint blocker is an actual live native guardian"),Guard&&!Guard->IsDefeated());
 SetupAt(Failed);
 TestFalse(TEXT("Walk navigation cannot ignore a real live guardian occupying the required endpoint"),
  BuildWadGroundedWalkPath(*Level,*Player,Pending,Refused));
 if(Guard){Guard->SetActorEnableCollision(false);}
 Player->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
 TestFalse(TEXT("An airborne pose cannot claim ordinary grounded Walk navigation"),BuildWadGroundedWalkPath(*Level,*Player,Pending,Refused));
 Player->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
 TInlineComponentArray<UPrimitiveComponent*> Physical;Level->GetComponents(Physical);
 for(auto* Component:Physical){Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);}
 TestFalse(TEXT("Unchanged source metadata cannot supply a route after actual floor geometry is removed"),
  BuildWadGroundedWalkPath(*Level,*Player,Pending,Refused));
 World->DestroyWorld(false);return true;
}
