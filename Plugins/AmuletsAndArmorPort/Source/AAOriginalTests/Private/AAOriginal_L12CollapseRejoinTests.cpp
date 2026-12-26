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
#include "NativeWadEncounter.h"
#include "NativeWadScript.h"
#include "../../AAOriginal/Private/NativeWadRecoveryCollapseReview.h"
#include "../../AAOriginal/Private/NativeWadRecoveryTrailReview.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalL12CollapseRejoin,
 "AAOriginal.WAD.Campaign.L12ActualScriptedCollapseRejoin",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
namespace
{
bool RunL12CollapseRejoinFixture(FAutomationTestBase& Test,bool AuthoredTurn)
{
 auto* Saved=LoadObject<UWorld>(nullptr,TEXT("/Game/Maps/L12.L12"));
 if(!Test.TestNotNull(TEXT("Actual saved L12"),Saved)||!Saved->PersistentLevel){return false;}
 ANativeWadLevel* Template=nullptr;
 for(const auto& Actor:Saved->PersistentLevel->Actors){if(auto* Found=Cast<ANativeWadLevel>(Actor.Get())){Template=Found;break;}}
 if(!Test.TestNotNull(TEXT("Actual geometry"),Template)){return false;}
 Template->GetRootComponent()->UpdateComponentToWorld();TArray<UStaticMesh*> Meshes;TInlineComponentArray<UStaticMeshComponent*> Components;Template->GetComponents(Components);
 for(auto* C:Components){if(UStaticMesh* Mesh=C->GetStaticMesh()){Meshes.AddUnique(Mesh);}}
#if WITH_EDITOR
 FStaticMeshCompilingManager::Get().FinishCompilation(Meshes);
#endif
 for(auto* Mesh:Meshes){if(auto* Body=Mesh->GetBodySetup()){Body->CreatePhysicsMeshes();}}
 auto* Instance=NewObject<UGameInstance>(GEngine);Instance->InitializeStandalone();auto* World=Instance->GetWorld();if(!World){Instance->Shutdown();return false;}
 struct FCleanup{UGameInstance* I;UWorld* W;~FCleanup(){I->Shutdown();GEngine->DestroyWorldContext(W);W->DestroyWorld(false);}} Cleanup{Instance,World};
 World->URL=FURL(nullptr,TEXT("/Game/Maps/L12?game=/Script/Engine.GameModeBase?WadClass=4?WadCreated=1?WadReady=-1?WadRuneRules=1?WadItems=309?WadHealth=3000?WadMaxHealth=3000?WadMana=3000?WadMaxMana=3000?WadFood=0?WadWater=0"),TRAVEL_Absolute);
 if(!Test.TestTrue(TEXT("Native game mode"),World->SetGameMode(World->URL))){return false;}
#if WITH_EDITOR && UE_SUPPORT_FOR_ACTOR_TICK_DISABLE
 World->EnableActorTickAndUserCallbacks(true);
#endif
 FActorSpawnParameters Copy;Copy.Template=Template;Copy.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
 auto* Level=World->SpawnActor<ANativeWadLevel>(ANativeWadLevel::StaticClass(),Template->GetActorTransform(),Copy);
 if(!Test.TestNotNull(TEXT("Independent actual geometry"),Level)){return false;}
 const double Floor22=Level->GetSectors()[22].Floor->GetRelativeLocation().Z;Level->SetSectorFloorZ(22,Floor22-1);Level->SetSectorFloorZ(22,Floor22);
 World->InitializeActorsForPlay(World->URL);World->BeginPlay();
 if(!Test.TestTrue(TEXT("Full native world lifecycle has begun"),World->HasBegunPlay())){return false;}
 const auto Physics=[&](){TInlineComponentArray<UStaticMeshComponent*> All;Level->GetComponents(All);for(auto* C:All){C->RecreatePhysicsState();}};
 const auto P=[&](FVector Local){return Level->GetActorTransform().TransformPosition(Local);};
 FActorSpawnParameters Spawn;Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
 const auto NewWalker=[&](FVector Local)
 {
  auto* Player=World->SpawnActor<ANativeWadPlayer>(P(Local),FRotator::ZeroRotator,Spawn);auto* PC=World->SpawnActor<APlayerController>();
  if(Player&&PC){World->AddController(PC);PC->Possess(Player);Player->GetCharacterMovement()->Activate(true);Player->GetCharacterMovement()->SetMovementMode(MOVE_Walking);}return Player;
 };
 uint64 NativeFrame=GFrameCounter;const auto Tick=[&](){TGuardValue<uint64> Counter(GFrameCounter,++NativeFrame);World->Tick(LEVELTICK_All,1.f/60);};
 const auto Remove=[&](ANativeWadPlayer* Player){if(Player){if(auto* PC=Player->GetController()){PC->Destroy();}Player->Destroy();}};
 const int32 Stairs[]{126,132,133,134,135,136};
 for(int32 I=0;I<6;++I){Level->SetSectorFloorZ(Stairs[I],-20.0*I);}Physics();
 auto* Original=NewWalker({-40,3616,49.15});if(!Test.TestNotNull(TEXT("Original native walker"),Original)){return false;}
 TArray<FVector> Trail;Trail.Add(Original->GetActorLocation());
 int32 OriginalWaypoint=0;FVector OriginalInput(-1,0,0);
 const TArray<FVector> AuthoredGoals{P({-248,3616,0}),P({-290,3552,0})};
 for(int32 Frame=0;Frame<360;++Frame)
 {
  if(AuthoredTurn)
  {
   if(Frame%2==0)
   {
    if(FVector::Dist2D(Original->GetActorLocation(),AuthoredGoals[OriginalWaypoint])<12)
    {
     // The actual quest3 Walk handler uses12-unit acceptance and its ordinary
     // Stop before the next authored Walk takes ownership on a later tick.
     Original->GetCharacterMovement()->StopMovementImmediately();OriginalInput=FVector::ZeroVector;
     ++OriginalWaypoint;if(OriginalWaypoint==AuthoredGoals.Num()){break;}
    }
    else{OriginalInput=(AuthoredGoals[OriginalWaypoint]-Original->GetActorLocation()).GetSafeNormal2D();}
   }
  }
  else if(Original->GetActorLocation().X<=P({-292,3616,0}).X){break;}
  Original->AddMovementInput(OriginalInput,1);Tick();
  if(Original->GetCharacterMovement()->IsMovingOnGround()){Trail.Add(Original->GetActorLocation());}
 }
 if(!Test.TestTrue(TEXT("Original breadcrumbs were collected by real grounded native walking down actual20-unit stairs"),Trail.Num()>40
  &&(AuthoredTurn?OriginalWaypoint==AuthoredGoals.Num():Original->GetActorLocation().X<P({-280,3616,0}).X))){return false;}
 Test.AddInfo(FString::Printf(TEXT("Collected%d actual original grounded stair samples, final%s"),Trail.Num(),*Trail.Last().ToString()));Remove(Original);
 for(int32 Sector:Stairs){Level->SetSectorFloorZ(Sector,-120);}Physics();
 if(!AuthoredTurn)
 {
 auto* GuardWalker=NewWalker({-48,3616,49.15});if(!Test.TestNotNull(TEXT("Guard probe walker"),GuardWalker)){return false;}
 const auto Refuses=[&](const TCHAR* Label)
 {NativeWadRecoveryCollapseReview::FState State;const auto D=NativeWadRecoveryCollapseReview::Plan(*Level,*GuardWalker,Trail,0,State);Test.TestFalse(Label,State.Active()||(D.Handled&&!D.Wait));};
 const FURL ActualURL=World->URL;World->URL.Map=TEXT("/Game/Maps/L22");Refuses(TEXT("Other maps cannot admit scripted L12 retirement"));World->URL=ActualURL;
 Level->SetSectorFloorZ(132,-119);Refuses(TEXT("Any raised or unfinished stair floor refuses this exact collapse policy"));Level->SetSectorFloorZ(132,-120);Physics();
 auto* Activity=const_cast<FWadScriptActivity*>(Level->GetWadActivity(5));
 if(!Test.TestNotNull(TEXT("Independent copied real script activity"),Activity)){return false;}
 auto* Command=Activity->Commands.FindByPredicate([](const auto& C){return C.Operation==EWadScriptOperation::SlideFloor&&C.Target==126;});
 if(!Test.TestNotNull(TEXT("Independent copied real lowering command"),Command)){return false;}
 const int32 OldTarget=Command->Value;Command->Value=-119;Refuses(TEXT("A different source script schema cannot authorize retirement"));Command->Value=OldTarget;
 GuardWalker->SetActorLocation(P({-48,3591,49.15}));Refuses(TEXT("An off-corridor capsule cannot enter the proved descent"));GuardWalker->SetActorLocation(P({-48,3616,49.15}));
 GuardWalker->GetCharacterMovement()->SetMovementMode(MOVE_Flying);Refuses(TEXT("Flight cannot enter native gravity rejoin"));GuardWalker->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
 const auto OldCollision=Level->GetSectors()[126].Floor->GetCollisionEnabled();Level->GetSectors()[126].Floor->SetCollisionEnabled(ECollisionEnabled::NoCollision);
 Refuses(TEXT("Missing actual lower landing collider refuses admission"));Level->GetSectors()[126].Floor->SetCollisionEnabled(OldCollision);
 Level->SetSectorCeilingZ(126,-80);Refuses(TEXT("Insufficient actual landing headroom refuses admission"));Level->SetSectorCeilingZ(126,200);Physics();
 auto* Blocker=World->SpawnActor<ANativeWadGuardian>(P({-110,3616,-100}),FRotator::ZeroRotator,Spawn);
 if(!Test.TestNotNull(TEXT("Actual native guardian landing blocker"),Blocker)){return false;}
 FWadEncounterProfile Profile;Profile.SourceType=1025;Profile.MaxHealth=3000;Profile.CollisionRadius=10;Profile.CollisionHalfHeight=20;Profile.SpriteSize={20,40};
 Blocker->Configure(nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,Profile);
 Refuses(TEXT("Actual guardian inside the descent corridor prevents admission"));Blocker->Destroy();
 NativeWadRecoveryCollapseReview::FState Teleport;
 const auto Admitted=NativeWadRecoveryCollapseReview::Plan(*Level,*GuardWalker,Trail,0,Teleport);
 if(!Test.TestTrue(TEXT("The clear exact native collapse is eligible before negative teleport probe"),Admitted.Handled&&!Admitted.Rejected)){return false;}
 GuardWalker->SetActorLocation(P({-120,3616,49.15}));
 Test.TestTrue(TEXT("A teleport-sized movement cannot earn current-geometry recovery credit"),NativeWadRecoveryCollapseReview::Plan(*Level,*GuardWalker,Trail,0,Teleport).Rejected);Remove(GuardWalker);
 }
 auto* Recovery=NewWalker({-40,3616,49.15});if(!Test.TestNotNull(TEXT("Native recovery walker"),Recovery)){return false;}
 if(AuthoredTurn)
 {
  for(int32 Index=0;Index<Trail.Num();++Index)
  {
   const FVector Point=Trail[Index];const int32 Sector=Level->FindWadSector(FVector2D(Point));
   if(Sector!=137&&Sector!=138){continue;}
   FFindFloorResult Actual;Recovery->GetCharacterMovement()->FindFloor(Point,Actual,false);
   Test.AddInfo(FString::Printf(TEXT("Authored candidate%d sector%d original%s freshWalkable%d distance%.6f floorHit%s component%s"),Index,Sector,*Point.ToString(),Actual.IsWalkableFloor(),Actual.GetDistanceToFloor(),*Actual.HitResult.ImpactPoint.ToString(),*GetNameSafe(Actual.HitResult.GetComponent())));
  }
 }
 NativeWadRecoveryTrailReview::FState State;bool Rejected=false,Finished=false,AirCredit=false,ChangedOldAnchor=false;int32 InitialCursor=INDEX_NONE;
 const int32 HealthBefore=Recovery->GetHealth();
 NativeWadRecoveryTrailReview::FPlan Decision;FVector HeldInput=FVector::ZeroVector;
 for(int32 Frame=0;Frame<1200;++Frame)
 {
  const bool ControlFrame=!AuthoredTurn||Frame%2==0;
  if(ControlFrame){Decision=NativeWadRecoveryTrailReview::Plan(*Level,*Recovery,Trail,State);}
  if(State.Collapse.Active()&&InitialCursor==INDEX_NONE){InitialCursor=State.NextIndex;}
  if(State.Collapse.Active()&&!Recovery->GetCharacterMovement()->IsMovingOnGround()){AirCredit|=State.NextIndex!=InitialCursor;}
  if(State.Collapse.AnchorIndex!=INDEX_NONE){ChangedOldAnchor|=!Trail[State.Collapse.AnchorIndex].Equals(State.Collapse.Anchor,0.001);}
  if(Decision.bRejected)
  {
   Test.AddError(Decision.Reason);Test.AddInfo(FString::Printf(TEXT("Admission reason %s latest %s scanned%d candidates%d arc%.6f probe%s"),*State.Collapse.AdmissionReason,*State.Collapse.LatestRefusal,State.Collapse.AdmissionScanned,State.Collapse.AnchorProbes.Num(),State.Collapse.AdmissionArc,*State.Collapse.AdmissionPosition.ToString()));
   for(const auto& Probe:State.Collapse.AnchorProbes){Test.AddInfo(FString::Printf(TEXT("Refused candidate%d sector%d point%s sourceFloor%.6f expectedZ%.6f height%d footprint%d"),Probe.Index,Probe.Sector,*Probe.Position.ToString(),Probe.Floor,Probe.ExpectedZ,Probe.HeightMatches,Probe.Footprint));}
   Rejected=true;break;
  }
  if(State.Collapse.Phase==NativeWadRecoveryCollapseReview::EPhase::Complete){Finished=true;break;}
  if(ControlFrame)
  {
   HeldInput=FVector::ZeroVector;
   if(Decision.bReleaseInputOnly){/* ordinary input released; native velocity/gravity are untouched */}
   else if(Decision.bWait||Decision.bComplete){Recovery->GetCharacterMovement()->StopMovementImmediately();}
   else{if(Decision.bBrake){Recovery->GetCharacterMovement()->StopMovementImmediately();}HeldInput=(Decision.SteeringTarget-Recovery->GetActorLocation()).GetSafeNormal2D();}
  }
  if(!HeldInput.IsNearlyZero()){Recovery->AddMovementInput(HeldInput,1);}
  Tick();
 }
 Test.TestFalse(TEXT("Real source collapse rejoin completes without general trail rejection"),Rejected);
 Test.TestTrue(TEXT("Production Plan physically descends and reaches its unchanged original anchor"),Finished);
 Test.TestFalse(TEXT("Airborne motion grants no original breadcrumb credit"),AirCredit);
 Test.TestFalse(TEXT("The selected original anchor is never rewritten"),ChangedOldAnchor);
 Test.TestTrue(TEXT("Real native gravity and fall cost remain observable"),State.Collapse.SawFalling&&State.Collapse.HealthLanded<HealthBefore&&State.Collapse.GroundedAtLanding);
 Test.TestTrue(TEXT("Cursor resumes only after actual grounded unchanged3D anchor reach"),State.Collapse.GroundedAtReach&&FVector::Dist(Recovery->GetActorLocation(),State.Collapse.Anchor)<=2&&State.NextIndex>=State.Collapse.AnchorIndex+1);
 Test.TestTrue(TEXT("Old elevated stair samples are retired explicitly rather than claimed physically visited"),State.Collapse.RetiredPoints.Num()>10&&State.Collapse.RetiredPoints.Num()==State.Collapse.AnchorIndex-State.Collapse.RetiredStart);
 Test.AddInfo(FString::Printf(TEXT("Actual scripted rejoin phase%d retired%d..%d fall%s landed%s anchor%s reached%s health%d->%d total%.4f"),
  int32(State.Collapse.Phase),State.Collapse.RetiredStart,State.Collapse.AnchorIndex,*State.Collapse.Takeoff.ToString(),*State.Collapse.Landing.ToString(),*State.Collapse.Anchor.ToString(),*State.Collapse.Reached.ToString(),State.Collapse.HealthBefore,State.Collapse.HealthLanded,State.Collapse.ReachedAt-State.Collapse.StartedAt));
 Remove(Recovery);return true;
}
}

bool FAAOriginalL12CollapseRejoin::RunTest(const FString&)
{return RunL12CollapseRejoinFixture(*this,false);}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalL12CollapseRejoinAuthoredTurn,
 "AAOriginal.WAD.Campaign.L12ActualCollapseRejoinAuthoredTurn30Hz",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalL12CollapseRejoinAuthoredTurn::RunTest(const FString&)
{return RunL12CollapseRejoinFixture(*this,true);}
