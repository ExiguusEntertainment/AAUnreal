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

// Diagnostic invariant: the actual native moving floor and UE based movement
// must not independently apply the same lift. This is not a recovery replay.
// Production geometry, script commands, movement/base policy and tick order
// remain intact; only initial fixture placement is supplied by this test.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalL12MovingFloorPlayer,
 "AAOriginal.WAD.Campaign.L12MovingFloorPlayerBasedMovement",
 EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalL12MovingFloorPlayer::RunTest(const FString&)
{
 auto* Saved=LoadObject<UWorld>(nullptr,TEXT("/Game/Maps/L12.L12"));
 if(!TestNotNull(TEXT("Actual saved L12 asset"),Saved)||!Saved->PersistentLevel){return false;}
 ANativeWadLevel* Template=nullptr;
 for(const auto& Actor:Saved->PersistentLevel->Actors)
 {if(auto* Found=Cast<ANativeWadLevel>(Actor.Get())){Template=Found;break;}}
 if(!TestNotNull(TEXT("Actual native L12 geometry template"),Template)){return false;}
 Template->GetRootComponent()->UpdateComponentToWorld();
 TArray<UStaticMesh*> Meshes;
 TInlineComponentArray<UStaticMeshComponent*> SourceMeshes;Template->GetComponents(SourceMeshes);
 for(auto* C:SourceMeshes){if(UStaticMesh* Mesh=C->GetStaticMesh()){Meshes.AddUnique(Mesh);}}
#if WITH_EDITOR
 FStaticMeshCompilingManager::Get().FinishCompilation(Meshes);
#endif
 for(auto* Mesh:Meshes){if(auto* Body=Mesh->GetBodySetup()){Body->CreatePhysicsMeshes();}}
 auto* Instance=NewObject<UGameInstance>(GEngine);Instance->InitializeStandalone();
 auto* World=Instance->GetWorld();
 if(!World){Instance->Shutdown();AddError(TEXT("Independent ordinary game world unavailable"));return false;}
 struct FCleanup
 {
  UGameInstance* Instance;UWorld* World;
  ~FCleanup(){Instance->Shutdown();GEngine->DestroyWorldContext(World);World->DestroyWorld(false);}
 } Cleanup{Instance,World};
 World->URL=FURL(nullptr,TEXT("/Game/Maps/L12?game=/Script/Engine.GameModeBase?WadClass=4?WadCreated=1?WadRuneRules=1?WadReady=-1")
  TEXT("?WadItems=309?WadHealth=3900?WadMaxHealth=3900?WadMana=4214?WadMaxMana=4214?WadFood=0?WadWater=0"),TRAVEL_Absolute);
 if(!TestTrue(TEXT("Ordinary engine GameModeBase available"),World->SetGameMode(World->URL))){return false;}
#if UE_SUPPORT_FOR_ACTOR_TICK_DISABLE
 World->EnableActorTickAndUserCallbacks(true);
#endif
 FActorSpawnParameters Copy;Copy.Template=Template;
 Copy.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
 auto* Level=World->SpawnActor<ANativeWadLevel>(ANativeWadLevel::StaticClass(),Template->GetActorTransform(),Copy);
 if(!TestNotNull(TEXT("Independent actual native L12 geometry"),Level)
  ||!TestTrue(TEXT("Actual passage56 floor exists"),Level->GetSectors().Num()>56&&Level->GetSectors()[56].Floor!=nullptr)){return false;}
 // Bootstrap copied topology/physics through normal geometry updates, before
 // the player exists. No replacement support planes or mock floor colliders.
 const double Original22=Level->GetSectors()[22].Floor->GetRelativeLocation().Z;
 Level->SetSectorFloorZ(22,Original22-1);Level->SetSectorFloorZ(22,Original22);
 Level->SetSectorFloorZ(56,-65);Level->SetSectorFloorZ(56,-64);
 TInlineComponentArray<UStaticMeshComponent*> Physics;Level->GetComponents(Physics);
 for(auto* C:Physics){C->RecreatePhysicsState();}
 const auto* Property=FindFProperty<FArrayProperty>(ANativeWadLevel::StaticClass(),TEXT("ImportedActivities"));
 if(!TestNotNull(TEXT("Persisted original script metadata"),Property)){return false;}
 const auto& Activities=*Property->ContainerPtrToValuePtr<TArray<FWadScriptActivity>>(Level);
 const auto* Activity=Activities.FindByPredicate([](const FWadScriptActivity& Row){return Row.Id==1;});
 if(!TestNotNull(TEXT("Actual activity1 controlling passage56"),Activity)){return false;}
 int32 PassageSlides=0,WaitTicks=0;bool HasRise=false,HasReturn=false;
 for(const auto& Command:Activity->Commands)
 {
  AddInfo(FString::Printf(TEXT("L12 floor activity1 op%d target%d value%d ticks%d sourceOffset%d completion%d"),
   int32(Command.Operation),Command.Target,Command.Value,Command.Ticks,Command.SourceOffset,Command.CompletionActivity));
  if(Command.Operation==EWadScriptOperation::Wait){WaitTicks+=FMath::Max(0,Command.Ticks);}
  if(Command.Operation==EWadScriptOperation::SlideFloor&&Command.Target==56)
  {
   ++PassageSlides;HasRise|=Command.Value==30;HasReturn|=Command.Value==-64;
   TestEqual(TEXT("Both actual passage56 slides take70 source ticks"),Command.Ticks,70);
  }
 }
 if(!TestTrue(TEXT("Actual activity owns the original -64 to30 and back pair"),PassageSlides==2&&HasRise&&HasReturn)){return false;}
 const FTransform Map=Level->GetActorTransform();
 const FVector LocalXY(980.415814,3621.838658,0);
 TestEqual(TEXT("Actual recorded recovery XY belongs to source56"),Level->FindWadSector(FVector2D(Map.TransformPosition(LocalXY))),56);
 FActorSpawnParameters Spawn;Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
 // One declared bootstrap pose, at the source floor plus ordinary native
 // capsule half-height and UE's normal standing gap. No later pose writes.
 auto* Player=World->SpawnActor<ANativeWadPlayer>(Map.TransformPosition(FVector(LocalXY.X,LocalXY.Y,-64+27+2.15)),FRotator::ZeroRotator,Spawn);
 auto* PC=World->SpawnActor<APlayerController>();
 if(!TestNotNull(TEXT("Actual native player"),Player)||!TestNotNull(TEXT("Ordinary player controller"),PC)){return false;}
 World->AddController(PC);PC->Possess(Player);
 World->InitializeActorsForPlay(World->URL);World->BeginPlay();
 if(!TestTrue(TEXT("World has really begun play before any physics sampling"),World->HasBegunPlay())){return false;}
 auto* Move=Player->GetCharacterMovement();auto* Capsule=Player->GetCapsuleComponent();
 if(!TestTrue(TEXT("Normal native movement and actor ticks are registered"),Move->PrimaryComponentTick.IsTickFunctionRegistered()
  &&Player->PrimaryActorTick.IsTickFunctionRegistered()&&Level->PrimaryActorTick.IsTickFunctionRegistered())){return false;}
 constexpr float Dt=1.f/60;
 uint64 NativeFrame=GFrameCounter;
 const auto TickWorld=[&]()
 {TGuardValue<uint64> FrameGuard(GFrameCounter,++NativeFrame);World->Tick(LEVELTICK_All,Dt);};
 for(int32 Frame=0;Frame<60;++Frame){TickWorld();}
 FFindFloorResult InitialFloor;Move->FindFloor(Player->GetActorLocation(),InitialFloor,false);
 AddInfo(FString::Printf(TEXT("L12 moving-floor initial pos%s velocity%s mode%d base%s relative%d normalFloorDist%.6f floorHit%s floorComponent%s floorMobility%d walkingMobility%d HasBegunPlay%d"),
  *Player->GetActorLocation().ToString(),*Move->Velocity.ToString(),int32(Move->MovementMode),*GetNameSafe(Player->GetMovementBase()),
  MovementBaseUtility::UseRelativeLocation(Player->GetMovementBase()),InitialFloor.FloorDist,*InitialFloor.HitResult.ImpactPoint.ToString(),
  *GetNameSafe(InitialFloor.HitResult.GetComponent()),int32(Level->GetSectors()[56].Floor->Mobility),
  Level->GetSectors()[56].WalkingFloor?int32(Level->GetSectors()[56].WalkingFloor->Mobility):-1,World->HasBegunPlay()));
 if(!TestTrue(TEXT("Actual player settles grounded on real passage support"),Move->IsMovingOnGround()&&InitialFloor.IsWalkableFloor()
  &&InitialFloor.HitResult.GetActor()==Level&&Player->GetMovementBase()!=nullptr&&Player->GetMovementBase()->GetOwner()==Level)){return false;}
 if(!TestTrue(TEXT("Actual native passage base participates in UE relative based movement"),MovementBaseUtility::UseRelativeLocation(Player->GetMovementBase()))){return false;}
 const FVector InitialPosition=Player->GetActorLocation();
 const double InitialGap=Map.InverseTransformPosition(InitialPosition-FVector(0,0,Capsule->GetScaledCapsuleHalfHeight())).Z-Level->GetWalkingHeight(56);
 TestTrue(TEXT("Ordinary initial grounded floor distance is within engine bounds"),InitialFloor.GetDistanceToFloor()>=0&&InitialFloor.GetDistanceToFloor()<=UCharacterMovementComponent::MAX_FLOOR_DIST);
 // Execute the original full persisted activity, including its real waits and
 // both original70-tick slides. World ticking orders level/base/movement using
 // their actual tick prerequisites. No test callback manually moves the player.
 if(!TestTrue(TEXT("Original activity1 starts through public native script path"),Level->RunWadActivity(1,Player))){return false;}
 bool SawRise=false,SawHigh=false,SawReturn=false;int32 FallingFrames=0,FirstBadFrame=INDEX_NONE,Frames=0;
 double MaxGap=InitialGap,MinGap=InitialGap,PreviousFloor=-64;
 const int32 MaxFrames=FMath::Clamp(FMath::CeilToInt((double(WaitTicks)/70+6)*60),360,3600);
 for(int32 Frame=0;Frame<MaxFrames;++Frame)
 {
  TickWorld();++Frames;
  FVector2D Heights;Level->GetSectorSurfaceHeights(56,Heights);
  const FVector Position=Player->GetActorLocation();
  const double Feet=Map.InverseTransformPosition(Position-FVector(0,0,Capsule->GetScaledCapsuleHalfHeight())).Z;
  const double Gap=Feet-Level->GetWalkingHeight(56);
  MaxGap=FMath::Max(MaxGap,Gap);MinGap=FMath::Min(MinGap,Gap);
  SawRise|=Heights.X>-64+1.e-4;SawHigh|=FMath::Abs(Heights.X-30)<1.e-4;
  SawReturn|=SawHigh&&FMath::Abs(Heights.X+64)<1.e-4;
  if(!Move->IsMovingOnGround()){++FallingFrames;}
  FFindFloorResult Floor;Move->FindFloor(Position,Floor,false);
  // Query the current independent physical support; the source metadata is
  // logged separately, so it cannot masquerade as a walkable collision floor.
  const bool Supported=Floor.IsWalkableFloor()&&Floor.HitResult.GetActor()==Level
   &&Floor.GetDistanceToFloor()>=0&&Floor.GetDistanceToFloor()<=UCharacterMovementComponent::MAX_FLOOR_DIST;
  if(FirstBadFrame==INDEX_NONE&&(!Supported||!Move->IsMovingOnGround())){FirstBadFrame=Frame;}
  AddInfo(FString::Printf(TEXT("L12 moving-floor frame%d time%.6f floor%.6f floorDelta%.6f walking%.6f feet%.6f sourceGap%.6f relativeToInitialGap%.6f pos%s velocity%s mode%d base%s relative%d physWalkable%d physGap%.6f hitZ%.6f component%s"),
   Frame,double(World->GetTimeSeconds()),Heights.X,Heights.X-PreviousFloor,Level->GetWalkingHeight(56),Feet,Gap,Gap-InitialGap,
   *Position.ToString(),*Move->Velocity.ToString(),int32(Move->MovementMode),*GetNameSafe(Player->GetMovementBase()),
   MovementBaseUtility::UseRelativeLocation(Player->GetMovementBase()),Floor.IsWalkableFloor(),Floor.GetDistanceToFloor(),Floor.HitResult.ImpactPoint.Z,*GetNameSafe(Floor.HitResult.GetComponent())));
  PreviousFloor=Heights.X;
  if(SawReturn){break;}
 }
 AddInfo(FString::Printf(TEXT("L12 moving-floor summary frames%d rise%d high30%d returnedMinus64%d fallingFrames%d firstUnsupported%d initialGap%.6f minGap%.6f maxGap%.6f initial%s final%s"),
  Frames,SawRise,SawHigh,SawReturn,FallingFrames,FirstBadFrame,InitialGap,MinGap,MaxGap,*InitialPosition.ToString(),*Player->GetActorLocation().ToString()));
 TestTrue(TEXT("Ordinary world ticks exercised actual full passage rise"),SawRise&&SawHigh);
 TestTrue(TEXT("Ordinary world ticks exercised actual full passage return"),SawReturn);
 TestTrue(TEXT("Real moving floor retains native grounded physical support each frame (no double-carry launch)"),FirstBadFrame==INDEX_NONE);
 TestEqual(TEXT("Stationary player receives no horizontal transform grant"),FVector2D(Player->GetActorLocation()),FVector2D(InitialPosition));
 return true;
}
