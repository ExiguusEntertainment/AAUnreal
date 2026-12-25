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
bool FAAOriginalL12CollapseRejoin::RunTest(const FString&)
{
 auto* Saved=LoadObject<UWorld>(nullptr,TEXT("/Game/Maps/L12.L12"));
 if(!TestNotNull(TEXT("Actual saved L12"),Saved)||!Saved->PersistentLevel){return false;}
 ANativeWadLevel* Template=nullptr;
 for(const auto& Actor:Saved->PersistentLevel->Actors){if(auto* Found=Cast<ANativeWadLevel>(Actor.Get())){Template=Found;break;}}
 if(!TestNotNull(TEXT("Actual geometry"),Template)){return false;}
 Template->GetRootComponent()->UpdateComponentToWorld();TArray<UStaticMesh*> Meshes;TInlineComponentArray<UStaticMeshComponent*> Components;Template->GetComponents(Components);
 for(auto* C:Components){if(UStaticMesh* Mesh=C->GetStaticMesh()){Meshes.AddUnique(Mesh);}}
#if WITH_EDITOR
 FStaticMeshCompilingManager::Get().FinishCompilation(Meshes);
#endif
 for(auto* Mesh:Meshes){if(auto* Body=Mesh->GetBodySetup()){Body->CreatePhysicsMeshes();}}
 auto* Instance=NewObject<UGameInstance>(GEngine);Instance->InitializeStandalone();auto* World=Instance->GetWorld();if(!World){Instance->Shutdown();return false;}
 struct FCleanup{UGameInstance* I;UWorld* W;~FCleanup(){I->Shutdown();GEngine->DestroyWorldContext(W);W->DestroyWorld(false);}} Cleanup{Instance,World};
 World->URL=FURL(nullptr,TEXT("/Game/Maps/L12?game=/Script/Engine.GameModeBase?WadClass=4?WadCreated=1?WadReady=-1?WadRuneRules=1?WadItems=309?WadHealth=3000?WadMaxHealth=3000?WadMana=3000?WadMaxMana=3000?WadFood=0?WadWater=0"),TRAVEL_Absolute);
 if(!TestTrue(TEXT("Native game mode"),World->SetGameMode(World->URL))){return false;}
#if WITH_EDITOR && UE_SUPPORT_FOR_ACTOR_TICK_DISABLE
 World->EnableActorTickAndUserCallbacks(true);
#endif
 FActorSpawnParameters Copy;Copy.Template=Template;Copy.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
 auto* Level=World->SpawnActor<ANativeWadLevel>(ANativeWadLevel::StaticClass(),Template->GetActorTransform(),Copy);
 if(!TestNotNull(TEXT("Independent actual geometry"),Level)){return false;}
 const double Floor22=Level->GetSectors()[22].Floor->GetRelativeLocation().Z;Level->SetSectorFloorZ(22,Floor22-1);Level->SetSectorFloorZ(22,Floor22);
 World->InitializeActorsForPlay(World->URL);World->BeginPlay();
 if(!TestTrue(TEXT("Full native world lifecycle has begun"),World->HasBegunPlay())){return false;}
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
 auto* Original=NewWalker({-40,3616,49.15});if(!TestNotNull(TEXT("Original native walker"),Original)){return false;}
 TArray<FVector> Trail;Trail.Add(Original->GetActorLocation());
 for(int32 Frame=0;Frame<240&&Original->GetActorLocation().X>P({-292,3616,0}).X;++Frame)
 {
  Original->AddMovementInput(FVector(-1,0,0),1);Tick();
  if(Original->GetCharacterMovement()->IsMovingOnGround()){Trail.Add(Original->GetActorLocation());}
 }
 if(!TestTrue(TEXT("Original breadcrumbs were collected by real grounded native walking down actual20-unit stairs"),Trail.Num()>40&&Original->GetActorLocation().X<P({-280,3616,0}).X)){return false;}
 AddInfo(FString::Printf(TEXT("Collected%d actual original grounded stair samples, final%s"),Trail.Num(),*Trail.Last().ToString()));Remove(Original);
 for(int32 Sector:Stairs){Level->SetSectorFloorZ(Sector,-120);}Physics();
 auto* GuardWalker=NewWalker({-48,3616,49.15});if(!TestNotNull(TEXT("Guard probe walker"),GuardWalker)){return false;}
 const auto Refuses=[&](const TCHAR* Label)
 {NativeWadRecoveryCollapseReview::FState State;const auto D=NativeWadRecoveryCollapseReview::Plan(*Level,*GuardWalker,Trail,0,State);TestFalse(Label,State.Active()||(D.Handled&&!D.Wait));};
 const FURL ActualURL=World->URL;World->URL.Map=TEXT("/Game/Maps/L22");Refuses(TEXT("Other maps cannot admit scripted L12 retirement"));World->URL=ActualURL;
 Level->SetSectorFloorZ(132,-119);Refuses(TEXT("Any raised or unfinished stair floor refuses this exact collapse policy"));Level->SetSectorFloorZ(132,-120);Physics();
 auto* Activity=const_cast<FWadScriptActivity*>(Level->GetWadActivity(5));
 if(!TestNotNull(TEXT("Independent copied real script activity"),Activity)){return false;}
 auto* Command=Activity->Commands.FindByPredicate([](const auto& C){return C.Operation==EWadScriptOperation::SlideFloor&&C.Target==126;});
 if(!TestNotNull(TEXT("Independent copied real lowering command"),Command)){return false;}
 const int32 OldTarget=Command->Value;Command->Value=-119;Refuses(TEXT("A different source script schema cannot authorize retirement"));Command->Value=OldTarget;
 GuardWalker->SetActorLocation(P({-48,3591,49.15}));Refuses(TEXT("An off-corridor capsule cannot enter the proved descent"));GuardWalker->SetActorLocation(P({-48,3616,49.15}));
 GuardWalker->GetCharacterMovement()->SetMovementMode(MOVE_Flying);Refuses(TEXT("Flight cannot enter native gravity rejoin"));GuardWalker->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
 const auto OldCollision=Level->GetSectors()[126].Floor->GetCollisionEnabled();Level->GetSectors()[126].Floor->SetCollisionEnabled(ECollisionEnabled::NoCollision);
 Refuses(TEXT("Missing actual lower landing collider refuses admission"));Level->GetSectors()[126].Floor->SetCollisionEnabled(OldCollision);
 Level->SetSectorCeilingZ(126,-80);Refuses(TEXT("Insufficient actual landing headroom refuses admission"));Level->SetSectorCeilingZ(126,200);Physics();
 auto* Blocker=World->SpawnActor<ANativeWadGuardian>(P({-110,3616,-100}),FRotator::ZeroRotator,Spawn);
 if(!TestNotNull(TEXT("Actual native guardian landing blocker"),Blocker)){return false;}
 FWadEncounterProfile Profile;Profile.SourceType=1025;Profile.MaxHealth=3000;Profile.CollisionRadius=10;Profile.CollisionHalfHeight=20;Profile.SpriteSize={20,40};
 Blocker->Configure(nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,Profile);
 Refuses(TEXT("Actual guardian inside the descent corridor prevents admission"));Blocker->Destroy();
 NativeWadRecoveryCollapseReview::FState Teleport;
 const auto Admitted=NativeWadRecoveryCollapseReview::Plan(*Level,*GuardWalker,Trail,0,Teleport);
 if(!TestTrue(TEXT("The clear exact native collapse is eligible before negative teleport probe"),Admitted.Handled&&!Admitted.Rejected)){return false;}
 GuardWalker->SetActorLocation(P({-120,3616,49.15}));
 TestTrue(TEXT("A teleport-sized movement cannot earn current-geometry recovery credit"),NativeWadRecoveryCollapseReview::Plan(*Level,*GuardWalker,Trail,0,Teleport).Rejected);Remove(GuardWalker);
 auto* Recovery=NewWalker({-40,3616,49.15});if(!TestNotNull(TEXT("Native recovery walker"),Recovery)){return false;}
 NativeWadRecoveryTrailReview::FState State;bool Rejected=false,Finished=false,AirCredit=false,ChangedOldAnchor=false;int32 InitialCursor=INDEX_NONE;
 const int32 HealthBefore=Recovery->GetHealth();
 for(int32 Frame=0;Frame<1200;++Frame)
 {
  const auto Decision=NativeWadRecoveryTrailReview::Plan(*Level,*Recovery,Trail,State);
  if(State.Collapse.Active()&&InitialCursor==INDEX_NONE){InitialCursor=State.NextIndex;}
  if(State.Collapse.Active()&&!Recovery->GetCharacterMovement()->IsMovingOnGround()){AirCredit|=State.NextIndex!=InitialCursor;}
  if(State.Collapse.AnchorIndex!=INDEX_NONE){ChangedOldAnchor|=!Trail[State.Collapse.AnchorIndex].Equals(State.Collapse.Anchor,0.001);}
  if(Decision.bRejected){AddError(Decision.Reason);Rejected=true;break;}
  if(State.Collapse.Phase==NativeWadRecoveryCollapseReview::EPhase::Complete){Finished=true;break;}
  if(Decision.bReleaseInputOnly){/* ordinary input released; native velocity/gravity are untouched */}
  else if(Decision.bWait||Decision.bComplete){Recovery->GetCharacterMovement()->StopMovementImmediately();}
  else
  {if(Decision.bBrake){Recovery->GetCharacterMovement()->StopMovementImmediately();}Recovery->AddMovementInput((Decision.SteeringTarget-Recovery->GetActorLocation()).GetSafeNormal2D(),1);}
  Tick();
 }
 TestFalse(TEXT("Real source collapse rejoin completes without general trail rejection"),Rejected);
 TestTrue(TEXT("Production Plan physically descends and reaches its unchanged original anchor"),Finished);
 TestFalse(TEXT("Airborne motion grants no original breadcrumb credit"),AirCredit);
 TestFalse(TEXT("The selected original anchor is never rewritten"),ChangedOldAnchor);
 TestTrue(TEXT("Real native gravity and fall cost remain observable"),State.Collapse.SawFalling&&State.Collapse.HealthLanded<HealthBefore&&State.Collapse.GroundedAtLanding);
 TestTrue(TEXT("Cursor resumes only after actual grounded unchanged3D anchor reach"),State.Collapse.GroundedAtReach&&FVector::Dist(Recovery->GetActorLocation(),State.Collapse.Anchor)<=2&&State.NextIndex>=State.Collapse.AnchorIndex+1);
 TestTrue(TEXT("Old elevated stair samples are retired explicitly rather than claimed physically visited"),State.Collapse.RetiredPoints.Num()>10&&State.Collapse.RetiredPoints.Num()==State.Collapse.AnchorIndex-State.Collapse.RetiredStart);
 AddInfo(FString::Printf(TEXT("Actual scripted rejoin phase%d retired%d..%d fall%s landed%s anchor%s reached%s health%d->%d total%.4f"),
  int32(State.Collapse.Phase),State.Collapse.RetiredStart,State.Collapse.AnchorIndex,*State.Collapse.Takeoff.ToString(),*State.Collapse.Landing.ToString(),*State.Collapse.Anchor.ToString(),*State.Collapse.Reached.ToString(),State.Collapse.HealthBefore,State.Collapse.HealthLanded,State.Collapse.ReachedAt-State.Collapse.StartedAt));
 Remove(Recovery);return true;
}
