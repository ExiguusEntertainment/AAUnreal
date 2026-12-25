#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Engine/Level.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Components/InputComponent.h"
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
#include "../../AAOriginal/Private/NativeWadCampaignRetry.h"
#include "../../AAOriginal/Private/NativeWadCheckpoint.h"
#include "../../AAOriginal/Private/NativeWadRecoveryBodyReview.h"
#include "../../AAOriginal/Private/NativeWadCombatPursuitReview.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalL12RecoveryBody,
 "AAOriginal.WAD.Campaign.L12NormalRevivalOwnedPushRecovery",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalL12RecoveryBody::RunTest(const FString&)
{
 using namespace NativeWadCampaignRetry;using namespace NativeWadRecoveryBodyReview;
 auto* Saved=LoadObject<UWorld>(nullptr,TEXT("/Game/Maps/L12.L12"));
 if(!TestNotNull(TEXT("Actual L12 geometry asset"),Saved)||!Saved->PersistentLevel){return false;}
 ANativeWadLevel* Template=nullptr;ANativeWadGuardian* KnightTemplate=nullptr;
 for(const auto& Actor:Saved->PersistentLevel->Actors)
 {
  if(auto* L=Cast<ANativeWadLevel>(Actor.Get())){Template=L;}
  if(auto* G=Cast<ANativeWadGuardian>(Actor.Get());G&&G->ActorHasTag(TEXT("WAD Creature Thing 499"))){KnightTemplate=G;}
 }
 if(!TestNotNull(TEXT("Actual native level"),Template)||!TestNotNull(TEXT("Actual source Skeleton Knight 499"),KnightTemplate)){return false;}
 Template->GetRootComponent()->UpdateComponentToWorld();
 TArray<UStaticMesh*> Meshes;TInlineComponentArray<UStaticMeshComponent*> SourceMeshes;Template->GetComponents(SourceMeshes);
 for(auto* C:SourceMeshes){if(UStaticMesh* Mesh=C->GetStaticMesh()){Meshes.AddUnique(Mesh);}}
#if WITH_EDITOR
 FStaticMeshCompilingManager::Get().FinishCompilation(Meshes);
#endif
 for(auto* Mesh:Meshes){if(UBodySetup* Body=Mesh->GetBodySetup()){Body->CreatePhysicsMeshes();}}
 auto* Instance=NewObject<UGameInstance>(GEngine);Instance->InitializeStandalone();auto* World=Instance->GetWorld();
 if(!World){Instance->Shutdown();return false;}
 struct FCleanup{UGameInstance* I;UWorld* W;~FCleanup(){I->Shutdown();GEngine->DestroyWorldContext(W);W->DestroyWorld(false);}} Cleanup{Instance,World};
 World->URL=FURL(nullptr,TEXT("/Game/Maps/L12?WadClass=4?WadCreated=1?WadRuneRules=1?WadReady=-1")
  TEXT("?WadItems=309,310,311,312,313,314,315,316,317,201,955?WadHealth=1000?WadMaxHealth=4380")
  TEXT("?WadMana=6220?WadMaxMana=6220?WadLevel=6?WadAttributes=29,30,47,30,30,36?WadFood=0?WadWater=0"),TRAVEL_Absolute);
 FActorSpawnParameters Copy;Copy.Template=Template;Copy.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
 auto* Level=World->SpawnActor<ANativeWadLevel>(ANativeWadLevel::StaticClass(),Template->GetActorTransform(),Copy);
 const double Floor=Level->GetWalkingHeight(22);Level->SetSectorFloorZ(22,Floor-1);Level->SetSectorFloorZ(22,Floor);
 TInlineComponentArray<UStaticMeshComponent*> Physics;Level->GetComponents(Physics);for(auto* C:Physics){C->RecreatePhysicsState();}
 FActorSpawnParameters Spawn;Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
 const FVector Start=Level->GetActorTransform().TransformPosition({3403.028327,2540.642281,29.15});
 auto* Player=World->SpawnActor<ANativeWadPlayer>(Start,FRotator::ZeroRotator,Spawn);
 auto* PC=World->SpawnActor<APlayerController>();World->AddController(PC);PC->Possess(Player);Player->DispatchBeginPlay();
 auto* Input=NewObject<UInputComponent>(Player);Player->SetupPlayerInputComponent(Input);
 const auto Key=[&](FKey K,EInputEvent Event=IE_Pressed)
 {for(const auto& B:Input->KeyBindings){if(B.KeyEvent==Event&&B.Chord==FInputChord(K)){B.KeyDelegate.Execute(K);return true;}}return false;};
 auto* Travel=Instance->GetSubsystem<UNativeWadTravelState>();
 if(!TestNotNull(TEXT("Native travel ownership witness"),Travel)){return false;}
 Travel->Quest.Active=3;Travel->Quest.ResumeMaps.Add(3,12);
 // This local test entrance is the recorded body-contact pose. Production
 // Space/death/drop semantics are exercised; no full breadcrumb route is claimed.
 FPolicy Policy;if(!TestTrue(TEXT("Policy witnesses actual initial rune, gear and Orb owners"),Policy.Tick(*World,*Player,12,5,103,true,0).Action==EAction::Continue)){return false;}
 Player->ReceiveEncounterHit(MAX_int32);
 if(!TestTrue(TEXT("Actual production defeat drops the owned weapon while retaining the Orb and runes"),Player->IsDefeated()&&Player->GetItemCount(201)==0&&Player->GetItemCount(955)==1)){return false;}
 if(!TestTrue(TEXT("Actual defeat is declared before ordinary revival input"),Policy.Tick(*World,*Player,12,5,103,true,1).Action==EAction::Wait)){return false;}
 if(!TestTrue(TEXT("Policy requests normal Space"),Policy.Tick(*World,*Player,12,5,103,true,1.3).Action==EAction::PressSpace)){return false;}
 if(!TestTrue(TEXT("Ordinary Space press"),Key(EKeys::SpaceBar))||!TestTrue(TEXT("Ordinary Space release"),Key(EKeys::SpaceBar,IE_Released))){return false;}
 const int32 EntranceSector=Level->FindWadSector(FVector2D(Start));
 const double ReviveZ=Level->GetActorLocation().Z+Level->GetWalkingHeight(EntranceSector)+Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+2.0;
 AddInfo(FString::Printf(TEXT("Native recovery rebirth: before %s actual %s expected XY %s resolved Z %.6f, defeated %d ready %d item201 %d feedback %s"),
  *Start.ToString(),*Player->GetActorLocation().ToString(),*FVector2D(Start).ToString(),ReviveZ,Player->IsDefeated(),Player->GetReadyItem(),Player->GetItemCount(201),*Player->GetInteractionMessage()));
 if(!TestTrue(TEXT("Native same-world rebirth resolves the unchanged entrance XY and exact native floor gap without restoring gear"),
  !Player->IsDefeated()&&FVector2D(Player->GetActorLocation()).Equals(FVector2D(Start),0.01)
  &&FMath::IsNearlyEqual(Player->GetActorLocation().Z,ReviveZ,0.001)&&Player->GetItemCount(201)==0)){return false;}
 if(!TestTrue(TEXT("Policy observes actual production rebirth"),Policy.Tick(*World,*Player,12,5,103,true,1.4).Action==EAction::RestartSameMap)){return false;}
 auto* PlayerMovement=Player->GetCharacterMovement();PlayerMovement->bRunPhysicsWithNoController=true;PlayerMovement->Activate(true);
 uint64 LandingFrame=GFrameCounter;
 for(int32 Step=0;Step<120&&!PlayerMovement->IsMovingOnGround();++Step)
 {
  TGuardValue<uint64> Counter(GFrameCounter,++LandingFrame);constexpr float Dt=1.f/120;World->DeltaTimeSeconds=Dt;World->TimeSeconds+=Dt;
  Player->Tick(Dt);PlayerMovement->TickComponent(Dt,LEVELTICK_All,nullptr);
 }
 AddInfo(FString::Printf(TEXT("Native rebirth landing: position %s mode %d grounded %d capsule %.3f/%.3f"),
  *Player->GetActorLocation().ToString(),int32(PlayerMovement->MovementMode),PlayerMovement->IsMovingOnGround(),
  Player->GetCapsuleComponent()->GetScaledCapsuleRadius(),Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()));
 if(!TestTrue(TEXT("Ordinary post-revival native physics reaches actual grounded support"),PlayerMovement->IsMovingOnGround())){return false;}
 Copy.Template=KnightTemplate;
 const FTransform CapturedBody(FRotator::ZeroRotator,Level->GetActorTransform().TransformPosition({3425.558327,2552.045457,40}));
 auto* Knight=World->SpawnActor<ANativeWadGuardian>(ANativeWadGuardian::StaticClass(),
  CapturedBody,Copy);
 if(!TestNotNull(TEXT("Actual source499 fixture actor"),Knight)){return false;}
 AddInfo(FString::Printf(TEXT("Cloned source499 before fixture transform: %s, expected %s"),*Knight->GetActorLocation().ToString(),*CapturedBody.GetLocation().ToString()));
 // Authored templates retain root-relative location. Apply the observed pose
 // explicitly only during fixture bootstrap, before any input or force proof.
 Knight->SetActorTransform(CapturedBody);Knight->ConfigureFrom(*KnightTemplate);Knight->DispatchBeginPlay();
 Knight->GetCharacterMovement()->bRunPhysicsWithNoController=true;
 Knight->GetCharacterMovement()->Activate(true);Knight->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
 Player->GetCharacterMovement()->bRunPhysicsWithNoController=true;Player->GetCharacterMovement()->Activate(true);Player->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
 const FVector Goal=Start+FVector(.89224670600237355,.45154824285774159,0)*32;
 const FVector BodyBefore=Knight->GetActorLocation();const int32 HealthBefore=Knight->GetEncounterHealth();
 auto* SweptBody=FindBlocker(*Player,Goal,12);
 AddInfo(FString::Printf(TEXT("Actual recovery body bootstrap: actor %s position %s type %d health %d hidden %d defeated %d capsule %.3f/%.3f; player %s goal %s swept %s"),
  *GetNameSafe(Knight),*Knight->GetActorLocation().ToString(),Knight->GetSourceType(),Knight->GetEncounterHealth(),Knight->IsHidden(),Knight->IsDefeated(),
  Knight->GetCapsuleComponent()->GetScaledCapsuleRadius(),Knight->GetCapsuleComponent()->GetScaledCapsuleHalfHeight(),
  *Player->GetActorLocation().ToString(),*Goal.ToString(),*GetNameSafe(SweptBody)));
 if(!TestTrue(TEXT("Actual captured source1025 pose physically blocks the local recovery capsule"),SweptBody==Knight)){return false;}
 FPush Push;int32 RunePayments=0;bool Clear=false;uint64 Frame=GFrameCounter;
 for(int32 Step=0;Step<2400&&!Clear;++Step)
 {
  TGuardValue<uint64> Counter(GFrameCounter,++Frame);constexpr float Dt=1.f/120;World->DeltaTimeSeconds=Dt;World->TimeSeconds+=Dt;
  Push.ObserveCast(*Player);
  if(auto* Body=FindBlocker(*Player,Goal,12))
  {
   const auto Request=Push.Next(*Player,*Body,World->GetTimeSeconds());
   if(Request.Input==EInput::Stop){AddError(Request.Error);break;}
   const int32 Mana=Player->GetMana();
   switch(Request.Input)
   {
   case EInput::CloseBag:Key(EKeys::I);break;
   case EInput::ClearRunes:Key(EKeys::BackSpace);break;
   case EInput::RuneFour:Key(EKeys::NumPadFour);RunePayments+=Mana-Player->GetMana();break;
   case EInput::RuneThree:Key(EKeys::NumPadThree);RunePayments+=Mana-Player->GetMana();break;
   case EInput::Cast:
    PC->SetControlRotation((Request.Aim-Player->GetPawnViewLocation()).Rotation());Key(EKeys::RightMouseButton);Push.ObserveImmediateInput(*Player);break;
   default:break;
   }
  }
  for(TActorIterator<ANativeWadBolt> Bolt(World);Bolt;++Bolt){if(!Bolt->IsActorBeingDestroyed()){Bolt->Tick(Dt);}}
  Knight->GetCharacterMovement()->TickComponent(Dt,LEVELTICK_All,nullptr);
  Player->Tick(Dt);Player->GetCharacterMovement()->TickComponent(Dt,LEVELTICK_All,nullptr);
  Clear=WadReviewGroundSegmentSafe(*Level,*Player,*Player,FVector2D(Goal));
 }
 Push.ObserveCast(*Player);
 TestTrue(TEXT("Real native Push input eventually clears the full local geometry/capsule corridor"),Clear);
 TestTrue(TEXT("Actual source spell success is independently observed"),Push.Audit.ContainsByPredicate([](const auto& E){return E.Confirmed;}));
 TestTrue(TEXT("Native ordinary rune entry paid its source costs"),RunePayments>=50);
 for(const auto& E:Push.Audit)
 {if(E.Confirmed){TestEqual(TEXT("Actual synchronous successful Push pays the unchanged native mana cost"),E.ManaBefore-E.ManaImmediate,300);}}
 TestTrue(TEXT("Actual blocker physically moved instead of being ignored or killed"),FVector::DistSquared(Knight->GetActorLocation(),BodyBefore)>=1);
 TestEqual(TEXT("Push does not damage or kill the original Skeleton Knight"),Knight->GetEncounterHealth(),HealthBefore);
 for(int32 Step=0;Step<240&&FVector::Dist2D(Player->GetActorLocation(),Goal)>2;++Step)
 {
  TGuardValue<uint64> Counter(GFrameCounter,++Frame);constexpr float Dt=1.f/120;World->DeltaTimeSeconds=Dt;World->TimeSeconds+=Dt;
  Player->AddMovementInput((Goal-Player->GetActorLocation()).GetSafeNormal2D(),1);Player->Tick(Dt);Player->GetCharacterMovement()->TickComponent(Dt,LEVELTICK_All,nullptr);
 }
 TestTrue(TEXT("Native input physically traverses the cleared local corridor"),FVector::Dist2D(Player->GetActorLocation(),Goal)<3);
 ANativeWadPickup* Drop=nullptr;for(TActorIterator<ANativeWadPickup> Item(World);Item;++Item){if(Item->IsDropped()&&Item->IsAvailable()&&Item->GetItemType()==201){Drop=*Item;break;}}
 if(!TestNotNull(TEXT("The original actual weapon drop remains in the unchanged world"),Drop)){return false;}
 PC->SetControlRotation((Drop->GetActorLocation()-Player->GetPawnViewLocation()).Rotation());Key(EKeys::E);
 TestEqual(TEXT("Normal E recovers the original dropped weapon owner"),Player->GetItemCount(201),1);
 FString Error;TestTrue(TEXT("Actual death/Space/owned-Push/normal-E cycle completes the original ownership policy"),
  Policy.MarkRecoveryComplete(*World,*Player,12,5,103,2+World->GetTimeSeconds(),Error));
 return true;
}
