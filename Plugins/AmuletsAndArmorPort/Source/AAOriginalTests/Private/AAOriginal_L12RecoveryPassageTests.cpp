#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Engine/Level.h"
#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "PhysicsEngine/BodySetup.h"
#if WITH_EDITOR
#include "StaticMeshCompiler.h"
#endif
#include "NativeWadLevel.h"
#include "NativeWadPlayer.h"
#include "NativeWadScript.h"
#include "UObject/UnrealType.h"
#include "../../AAOriginal/Private/NativeWadRecoveryTrailReview.h"

// Diagnostic reproduction of the actual P16 failure region. This deliberately
// makes no claim to restore the unpersisted recovery trail or prior velocity.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalL12RecoveryPassage,
 "AAOriginal.WAD.Campaign.L12ActualRecoveryPassageGeometry",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalL12RecoveryPassage::RunTest(const FString&)
{
 auto* Saved=LoadObject<UWorld>(nullptr,TEXT("/Game/Maps/L12.L12"));
 if(!TestNotNull(TEXT("Actual saved L12 asset"),Saved)||!Saved->PersistentLevel){return false;}
 ANativeWadLevel* Template=nullptr;
 for(const auto& Actor:Saved->PersistentLevel->Actors){if(auto* Found=Cast<ANativeWadLevel>(Actor.Get())){Template=Found;break;}}
 if(!TestNotNull(TEXT("Actual saved native geometry"),Template)){return false;}
 Template->GetRootComponent()->UpdateComponentToWorld();
 TArray<UStaticMesh*> Meshes;TInlineComponentArray<UStaticMeshComponent*> SourceMeshes;Template->GetComponents(SourceMeshes);
 for(auto* C:SourceMeshes){if(UStaticMesh* Mesh=C->GetStaticMesh()){Meshes.AddUnique(Mesh);}}
#if WITH_EDITOR
 FStaticMeshCompilingManager::Get().FinishCompilation(Meshes);
#endif
 for(auto* Mesh:Meshes){if(auto* Body=Mesh->GetBodySetup()){Body->CreatePhysicsMeshes();}}
 auto* Instance=NewObject<UGameInstance>(GEngine);Instance->InitializeStandalone();auto* World=Instance->GetWorld();
 if(!World){Instance->Shutdown();return false;}
 struct FCleanup{UGameInstance* I;UWorld* W;~FCleanup(){I->Shutdown();GEngine->DestroyWorldContext(W);W->DestroyWorld(false);}} Cleanup{Instance,World};
 World->URL=FURL(nullptr,TEXT("/Game/Maps/L12?game=/Script/Engine.GameModeBase?WadClass=4?WadCreated=1?WadRuneRules=1?WadReady=-1")
  TEXT("?WadItems=309?WadHealth=3000?WadMaxHealth=3000?WadMana=3000?WadMaxMana=3000?WadFood=0?WadWater=0"),TRAVEL_Absolute);
 if(!TestTrue(TEXT("Native test world has an ordinary game mode"),World->SetGameMode(World->URL))){return false;}
#if WITH_EDITOR
#if UE_SUPPORT_FOR_ACTOR_TICK_DISABLE
 World->EnableActorTickAndUserCallbacks(true);
#endif
#endif
 FActorSpawnParameters Copy;Copy.Template=Template;Copy.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
 auto* Level=World->SpawnActor<ANativeWadLevel>(ANativeWadLevel::StaticClass(),Template->GetActorTransform(),Copy);
 if(!TestNotNull(TEXT("Independent actual level copy"),Level)){return false;}
 if(!TestTrue(TEXT("Actual copied sector metadata includes passage and topology bootstrap floor"),
  Level->GetSectors().Num()>59&&Level->GetSectors()[22].Floor!=nullptr)){return false;}
 // Use the normal geometry update path to build the copied level's topology
 // before asking point-in-sector questions. Restore the authored height.
 const double Original22=Level->GetSectors()[22].Floor->GetRelativeLocation().Z;
 Level->SetSectorFloorZ(22,Original22-1);Level->SetSectorFloorZ(22,Original22);
 World->InitializeActorsForPlay(World->URL);World->BeginPlay();
 if(!TestTrue(TEXT("Actual native game world has begun play before movement physics"),World->HasBegunPlay())){return false;}
 const auto* ActivityProperty=FindFProperty<FArrayProperty>(ANativeWadLevel::StaticClass(),TEXT("ImportedActivities"));
 if(!TestNotNull(TEXT("Actual persisted script metadata"),ActivityProperty)){return false;}
 const auto& Activities=*ActivityProperty->ContainerPtrToValuePtr<TArray<FWadScriptActivity>>(Level);
 TArray<double> States{-64,30};
 for(const int32 ActivityId:{1,5})
 {
  // FindWadActivity is private; read its exact persisted backing array without
  // exposing a gameplay API or replacing any command in the independent copy.
  const auto* Activity=Activities.FindByPredicate([ActivityId](const auto& Row){return Row.Id==ActivityId;});
  if(!TestNotNull(TEXT("Persisted passage script activity"),Activity)){return false;}
  int32 Commands=0;
  for(const auto& Command:Activity->Commands)
  {
   if(Command.Operation!=EWadScriptOperation::SlideFloor){continue;}
   AddInfo(FString::Printf(TEXT("L12 persisted activity %d floor%d target %d ticks %d sourceOffset %d"),ActivityId,Command.Target,Command.Value,Command.Ticks,Command.SourceOffset));
   if(Command.Target!=56){continue;}
   ++Commands;States.AddUnique(double(Command.Value));
   TestEqual(TEXT("Actual passage animation retains its70 source ticks"),Command.Ticks,70);
  }
  TestEqual(TEXT("Observed activity1 owns two passage56 slides; activity5 owns none"),Commands,ActivityId==1?2:0);
 }
 const auto Position=[&](FVector Local){return Level->GetActorTransform().TransformPosition(Local);};
 const FVector Captured=Position({980.415814,3621.838658,131});
 TestEqual(TEXT("Captured failure XY is actual source56"),Level->FindWadSector(FVector2D(Captured)),56);
 TestEqual(TEXT("Eastern approach is source58"),Level->FindWadSector(FVector2D(Position({1008,3621.838658,59.15}))),58);
 for(const int32 Sector:{53,56,58,59})
 {
  FVector2D Height;const bool Valid=Level->GetSectorSurfaceHeights(Sector,Height);
  TestTrue(TEXT("Actual nearby source sector exists"),Valid);
  AddInfo(FString::Printf(TEXT("L12 original sector %d source %.6f/%.6f walking %.6f levelTransform %s"),Sector,Height.X,Height.Y,Level->GetWalkingHeight(Sector),*Level->GetActorTransform().ToString()));
  const auto& Row=Level->GetSectors()[Sector];
  AddInfo(FString::Printf(TEXT("L12 original sector %d floorDepth %.6f floor relative %s world %s walkingFloor relative %s world %s"),Sector,double(Row.FloorDepth),
   Row.Floor?*Row.Floor->GetRelativeLocation().ToString():TEXT("none"),Row.Floor?*Row.Floor->GetComponentLocation().ToString():TEXT("none"),
   Row.WalkingFloor?*Row.WalkingFloor->GetRelativeLocation().ToString():TEXT("none"),Row.WalkingFloor?*Row.WalkingFloor->GetComponentLocation().ToString():TEXT("none")));
 }
 const auto Describe=[&](ANativeWadPlayer& Player,const FString& Label)
 {
  auto* Move=Player.GetCharacterMovement();auto* Capsule=Player.GetCapsuleComponent();const FVector P=Player.GetActorLocation();
  FFindFloorResult Floor;Move->FindFloor(P,Floor,false);
  FCollisionQueryParams Query(SCENE_QUERY_STAT(L12PassageDiagnostic),false,&Player);FHitResult Hit;
  const bool Blocked=World->SweepSingleByChannel(Hit,P,P-FVector(0,0,Move->MaxStepHeight+4),FQuat::Identity,ECC_Pawn,
   FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(),Capsule->GetScaledCapsuleHalfHeight()),Query,FCollisionResponseParams(Capsule->GetCollisionResponseToChannels()));
  const int32 Sector=Level->FindWadSector(FVector2D(P));FVector2D Height;Level->GetSectorSurfaceHeights(Sector,Height);
  AddInfo(FString::Printf(TEXT("L12 passage %s pos %s velocity %s mode %d sector %d source %.6f/%.6f walking %.6f capsule %.3f/%.3f maxStep %.3f FindFloor %d distance %.6f hit %s component %s; down blocked %d penetrating %d distance %.6f hit %s normal %s component %s"),
   *Label,*P.ToString(),*Move->Velocity.ToString(),int32(Move->MovementMode),Sector,Height.X,Height.Y,Level->GetWalkingHeight(Sector),Capsule->GetScaledCapsuleRadius(),Capsule->GetScaledCapsuleHalfHeight(),Move->MaxStepHeight,
   Floor.IsWalkableFloor(),Floor.FloorDist,*Floor.HitResult.ImpactPoint.ToString(),*GetNameSafe(Floor.HitResult.GetComponent()),Blocked,Hit.bStartPenetrating,Hit.Distance,*Hit.ImpactPoint.ToString(),*Hit.ImpactNormal.ToString(),*GetNameSafe(Hit.GetComponent())));
 };
 for(const double State:States)
 {
  // Fixture-only alternate real scripted geometry; production is never edited.
  Level->SetSectorFloorZ(56,State==30?29:30);Level->SetSectorFloorZ(56,State);
  TInlineComponentArray<UStaticMeshComponent*> Physics;Level->GetComponents(Physics);for(auto* C:Physics){C->RecreatePhysicsState();}
  FActorSpawnParameters Spawn;Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
  auto* Probe=World->SpawnActor<ANativeWadPlayer>(Captured,FRotator::ZeroRotator,Spawn);
  if(!TestNotNull(TEXT("Observed-pose native capsule"),Probe)){return false;}
  Describe(*Probe,FString::Printf(TEXT("captured floor56=%.0f"),State));Probe->Destroy();
  auto* Player=World->SpawnActor<ANativeWadPlayer>(Position({1008,3621.838658,59.15}),FRotator::ZeroRotator,Spawn);
  auto* PC=World->SpawnActor<APlayerController>();if(!Player||!PC){AddError(TEXT("Native traversal bootstrap failed"));return false;}
  World->AddController(PC);PC->Possess(Player);auto* Move=Player->GetCharacterMovement();Move->Activate(true);Move->SetMovementMode(MOVE_Walking);
  if(!TestTrue(TEXT("Real world lifecycle begins each traversing native actor"),Player->HasActorBegunPlay())){return false;}
  Describe(*Player,FString::Printf(TEXT("approach floor56=%.0f"),State));
  int32 FallingFrames=0;double MinimumZ=Player->GetActorLocation().Z,MaximumZ=MinimumZ;
  bool FirstAir=true;uint64 NativeFrame=GFrameCounter;
  for(int32 Frame=0;Frame<120;++Frame)
  {
   constexpr float Dt=1.f/60;TGuardValue<uint64> Counter(GFrameCounter,++NativeFrame);
   Player->AddMovementInput(Level->GetActorTransform().TransformVectorNoScale(FVector(-1,0,0)),1);World->Tick(LEVELTICK_All,Dt);
   const double Z=Player->GetActorLocation().Z;MinimumZ=FMath::Min(MinimumZ,Z);MaximumZ=FMath::Max(MaximumZ,Z);
   if(!Move->IsMovingOnGround())
   {++FallingFrames;if(FirstAir){Describe(*Player,FString::Printf(TEXT("firstAir floor56=%.0f frame%d"),State,Frame));FirstAir=false;}}
  }
  Describe(*Player,FString::Printf(TEXT("after120inputs floor56=%.0f fallingFrames%d rangeZ%.6f..%.6f"),State,FallingFrames,MinimumZ,MaximumZ));
  TestTrue(TEXT("Ordinary native input traverses part of the actual eastern approach"),Player->GetActorLocation().X<Position({1008,3621.838658,59.15}).X-10);
  Player->Destroy();PC->Destroy();
 }
 // Independently reproduce the later irreversible change, witnessed in both
 // actual failure saves. The old trace walked the original20-unit stairs;
 // recovery encounters the same source sectors after their normal script.
 const TArray<int32> StairSectors{126,132,133,134,135,136};
 const auto* Collapse=Activities.FindByPredicate([](const auto& Row){return Row.Id==5;});
 if(!TestNotNull(TEXT("Persisted lowering activity5"),Collapse)){return false;}
 for(const int32 Sector:StairSectors)
 {
  const auto* Command=Collapse->Commands.FindByPredicate([Sector](const auto& C)
   {return C.Operation==EWadScriptOperation::SlideFloor&&C.Target==Sector;});
  if(!TestNotNull(TEXT("Each collapsed source stair has a real persisted floor command"),Command)){return false;}
  TestEqual(TEXT("Persisted lowering destination is the observed-120"),Command->Value,-120);
  TestEqual(TEXT("Persisted lowering duration is210 source ticks"),Command->Ticks,210);
  Level->SetSectorFloorZ(Sector,-120);
 }
 TInlineComponentArray<UStaticMeshComponent*> CollapsedPhysics;Level->GetComponents(CollapsedPhysics);for(auto* C:CollapsedPhysics){C->RecreatePhysicsState();}
 FActorSpawnParameters Spawn;Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
 auto* Walker=World->SpawnActor<ANativeWadPlayer>(Position({-40,3616.000348,49.15}),FRotator::ZeroRotator,Spawn);
 auto* PC=World->SpawnActor<APlayerController>();if(!Walker||!PC){AddError(TEXT("Collapsed stair bootstrap failed"));return false;}
 World->AddController(PC);PC->Possess(Walker);auto* Movement=Walker->GetCharacterMovement();Movement->Activate(true);Movement->SetMovementMode(MOVE_Walking);
 const int32 InitialHealth=Walker->GetHealth();bool SawFalling=false,Landed=false;int32 FirstFallFrame=INDEX_NONE,LandingFrame=INDEX_NONE;
 FVector Takeoff=FVector::ZeroVector,Landing=FVector::ZeroVector;uint64 FrameCounter=GFrameCounter;
 for(int32 Frame=0;Frame<180;++Frame)
 {
  // Walk until the physical edge, then release input and observe only normal
  // native gravity/inertia. No braking, velocity setter or position correction.
  if(!SawFalling){Walker->AddMovementInput(Level->GetActorTransform().TransformVectorNoScale(FVector(-1,0,0)),1);}
  TGuardValue<uint64> Counter(GFrameCounter,++FrameCounter);World->Tick(LEVELTICK_All,1.f/60);
  if(!Movement->IsMovingOnGround()&&!SawFalling)
  {SawFalling=true;FirstFallFrame=Frame;Takeoff=Walker->GetActorLocation();Describe(*Walker,TEXT("collapsed first native fall"));}
  else if(SawFalling&&Movement->IsMovingOnGround())
  {Landed=true;LandingFrame=Frame;Landing=Walker->GetActorLocation();Describe(*Walker,TEXT("collapsed native gravity landing"));break;}
 }
 TestTrue(TEXT("Changed staircase really transitions native walking to falling in a begun world"),SawFalling);
 TestTrue(TEXT("Released-input ordinary native gravity reaches a real floor within three seconds"),Landed);
 if(Landed)
 {
  TestTrue(TEXT("Actual changed stair descent exceeds44 and must never be labeled a short step"),Takeoff.Z-Landing.Z>Movement->MaxStepHeight);
  FFindFloorResult Support;Movement->FindFloor(Landing,Support,false);
  TestTrue(TEXT("The actual lower landing has fresh nonpenetrating native walkable level support"),Support.IsWalkableFloor()&&!Support.HitResult.bStartPenetrating&&Support.HitResult.GetActor()==Level);
  const TArray<FVector> OldPending{Position({-74.030984055,3616.000557778,41.231428492})};
  TestEqual(TEXT("A real lower landing cannot falsely consume the old elevated3D breadcrumb"),NativeWadRecoveryTrailReview::AdvanceReached(OldPending,0,Landing,Landing,false),0);
 }
 AddInfo(FString::Printf(TEXT("L12 collapsed native descent firstFrame %d landedFrame %d takeoff %s landing %s horizontal %.6f health %d->%d mode %d"),
  FirstFallFrame,LandingFrame,*Takeoff.ToString(),*Landing.ToString(),FVector::Dist2D(Takeoff,Landing),InitialHealth,Walker->GetHealth(),int32(Movement->MovementMode)));
 Walker->Destroy();PC->Destroy();
 return true;
}
