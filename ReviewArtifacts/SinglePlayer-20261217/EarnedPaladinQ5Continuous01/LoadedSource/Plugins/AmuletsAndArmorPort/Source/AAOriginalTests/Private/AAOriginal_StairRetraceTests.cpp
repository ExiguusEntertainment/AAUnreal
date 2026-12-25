#include "Misc/AutomationTest.h"
#include "Misc/Guid.h"
#include "Misc/PackageName.h"
#include "UObject/Package.h"
#include "../../AAOriginal/Private/NativeWadCharacters.h"
#include "Misc/ScopeExit.h"
#include "Kismet/GameplayStatics.h"
#include "../../AAOriginal/Private/NativeWadCheckpoint.h"
#include "NativeWadLevel.h"
#include "NativeWadPlayer.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "UObject/UnrealType.h"

#if WITH_DEV_AUTOMATION_TESTS
namespace
{
struct FStairRetraceFixture
{
 UGameInstance* Instance=nullptr;UWorld* World=nullptr;ANativeWadLevel* Level=nullptr;
 ANativeWadPlayer* Player=nullptr;APlayerController* PC=nullptr;
 const FVector Start=FVector(-3655.694,3635.965,-522.85);
 const FVector Goal=FVector(-3665.13,3636,-506.85);
 FStairRetraceFixture(double Rise=16,double Ceiling=-400,bool WalkableUpper=true,bool UpperExists=true,const TCHAR* Options=nullptr)
 {
  Instance=NewObject<UGameInstance>(GEngine);Instance->InitializeStandalone();World=Instance->GetWorld();if(!World){return;}
  World->URL=FURL(nullptr,Options?Options:TEXT("/Game/Maps/L12?WadCreated=1?WadClass=4?WadItems=?WadWorn=-1,-1,-1,-1,-1,-1?WadHealth=10000?WadMaxHealth=10000?WadFood=0?WadWater=0"),TRAVEL_Absolute);
  Level=World->SpawnActor<ANativeWadLevel>();
  const auto* Property=FindFProperty<FArrayProperty>(ANativeWadLevel::StaticClass(),TEXT("Sectors"));
  auto& Sectors=*Property->ContainerPtrToValuePtr<TArray<FAAWadNativeSector>>(Level);Sectors.SetNum(20);
  const auto Room=[&](int32 Index,double L,double R,double Floor)
  {
   auto& Sector=Sectors[Index];Sector.SourceFriction=2;
   Sector.RepairedBoundaryPoints={{L,3488},{R,3488},{R,3488},{R,3712},{R,3712},{L,3712},{L,3712},{L,3488}};
   Sector.Floor=NewObject<UStaticMeshComponent>(Level);Sector.Ceiling=NewObject<UStaticMeshComponent>(Level);
   for(auto* Surface:{Sector.Floor.Get(),Sector.Ceiling.Get()}){Surface->SetupAttachment(Level->GetRootComponent());Surface->RegisterComponent();}
   Sector.Floor->SetRelativeLocation(FVector(0,0,Floor));Sector.Ceiling->SetRelativeLocation(FVector(0,0,Ceiling));
  };
  Room(18,-3666, -3400,-552);Room(19,-3900,-3666,-552+Rise);
  const auto Box=[&](FVector Position,FVector Extent,const TCHAR* Name)
  {
   auto* Body=NewObject<UBoxComponent>(Level,Name);Body->SetupAttachment(Level->GetRootComponent());
   Body->SetBoxExtent(Extent);Body->SetRelativeLocation(Position);Body->SetCollisionProfileName(TEXT("BlockAll"));
   Body->CanCharacterStepUpOn=ECB_Yes;Body->RegisterComponent();Level->AddInstanceComponent(Body);return Body;
  };
  Box({-3533,3600,-560},{133,112,8},TEXT("ControlledLowerFloor"));
  if(UpperExists)
  {auto* Upper=Box({-3783,3600,-552+Rise-8},{117,112,8},TEXT("ControlledUpperFloor"));Upper->CanCharacterStepUpOn=WalkableUpper?ECB_Yes:ECB_No;}
  auto* Riser=Box({-3666,3600,-552+Rise*0.5},{0.25,112,Rise*0.5},TEXT("ControlledOriginalThinRiser"));
  Riser->CanCharacterStepUpOn=WalkableUpper?ECB_Yes:ECB_No;
  Level->SetSectorFloorZ(18,-552);
  FActorSpawnParameters Spawn;Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
  Player=World->SpawnActor<ANativeWadPlayer>(Start,FRotator(0,180,0),Spawn);
  PC=World->SpawnActor<APlayerController>();if(!Player||!PC){return;}
  PC->Possess(Player);PC->SetControlRotation(FRotator(0,180,0));Player->DispatchBeginPlay();
  auto* Movement=Player->GetCharacterMovement();Movement->Activate(true);Movement->SetMovementMode(MOVE_Walking);
  Movement->MaxWalkSpeed=190;Movement->StopMovementImmediately();
 }
 ~FStairRetraceFixture(){if(World){if(GEngine){GEngine->DestroyWorldContext(World);}World->DestroyWorld(false);}}
 bool Valid()const{return Player&&PC&&Level&&World;}
 bool Run(bool CloseController,double Delta,double& Peak,FVector& Final,int32& Frames)
 {
  auto* Movement=Player->GetCharacterMovement();Peak=Start.Z;
  for(Frames=0;Frames<int32(8.0/Delta);++Frames)
  {
   FVector Input(-1,0,0);
   if(CloseController)
   {
    const FVector Offset(Goal.X-Player->GetActorLocation().X,Goal.Y-Player->GetActorLocation().Y,0);
    const FVector Desired=(Offset*6.0).GetClampedToMaxSize(Movement->MaxWalkSpeed);
    Input=(Desired-FVector(Movement->Velocity.X,Movement->Velocity.Y,0))/(Movement->GetMaxAcceleration()*Delta);
    Input=Input.GetClampedToMaxSize(1.0);
   }
   Player->AddMovementInput(Input.GetSafeNormal(),Input.Size());
   World->DeltaTimeSeconds=Delta;World->TimeSeconds+=Delta;
   Movement->TickComponent(float(Delta),LEVELTICK_All,nullptr);
   Peak=FMath::Max(Peak,Player->GetActorLocation().Z);
   if(CloseController?FVector::DistSquared(Player->GetActorLocation(),Goal)<25.0:
      (Player->GetActorLocation().X<=Goal.X&&Player->GetActorLocation().Z>=Goal.Z-3.0))
   {Final=Player->GetActorLocation();return true;}
  }
  Final=Player->GetActorLocation();return false;
 }
};
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalStairPartialCheckpoint,"AAOriginal.WAD.Campaign.StairPartialCheckpoint",
 EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalStairPartialCheckpoint::RunTest(const FString&)
{
 const FString Slot=TEXT("PartialStair-")+FGuid::NewGuid().ToString(EGuidFormats::Digits);
 ON_SCOPE_EXIT { UGameplayStatics::DeleteGameInSlot(Slot,0); };
 FVector SavedPosition;FString Options,SavedPackage;
 {
  FStairRetraceFixture F;if(!F.Valid()) { return false; }
  auto* Movement=F.Player->GetCharacterMovement();bool Stepped=false;
  for(int32 Frame=0;Frame<180;++Frame)
  {
   F.Player->AddMovementInput(FVector(-1,0,0),1);
   F.World->DeltaTimeSeconds=1.0f/60;F.World->TimeSeconds+=1.0f/60;
   Movement->TickComponent(1.0f/60,LEVELTICK_All,nullptr);
   if(F.Player->GetActorLocation().Z>F.Start.Z+12) { Stepped=true;break; }
  }
  if(!TestTrue(TEXT("Actual movement completes the first original sixteen-unit StepUp"),Stepped)) { return false; }
  SavedPosition=F.Player->GetActorLocation();
  TestTrue(TEXT("Checkpoint is taken while capsule center still over lower side of riser"),SavedPosition.X>-3666);
  if(!TestTrue(TEXT("Production checkpoint writes the partial-footprint walking pose"),F.Player->SaveWadCheckpoint(Slot))) { return false; }
  auto* Save=static_cast<UNativeWadCheckpoint*>(UGameplayStatics::LoadGameFromSlot(Slot,0));if(!Save) { return false; }
  SavedPackage=Save->LevelPackage;Options=SavedPackage+TEXT("?WadLoad=")+Slot;
  // GetMapName reads the OUTERMOST package, not the UWorld object name.
  // Retire only this transient fixture package so a fresh package can reopen
  // the saved identity without colliding with the destroyed world's objects.
  F.World->GetOutermost()->Rename(*(TEXT("/Temp/RetiredPartialStair_")+FGuid::NewGuid().ToString(EGuidFormats::Digits)),nullptr,REN_DontCreateRedirectors|REN_NonTransactional);
 }
 FStairRetraceFixture Fresh(16,-400,true,true,*Options);if(!Fresh.Valid()) { return false; }
 // Each standalone fixture has a unique /Temp world name. Recreate the same
 // saved map identity, just as opening that level does; keep production guards.
 Fresh.World->GetOutermost()->Rename(*SavedPackage,nullptr,REN_DontCreateRedirectors|REN_NonTransactional);
 const auto* Verified=NativeWadCharacters::ReadValidatedCheckpoint(Slot);
 if(!TestNotNull(TEXT("Disk checkpoint passes production payload/schema validation"),Verified)) { return false; }
 const FString CurrentMap=FPackageName::GetLongPackagePath(Fresh.World->GetOutermost()->GetName())/Fresh.World->RemovePIEPrefix(Fresh.World->GetMapName());
 TestEqual(TEXT("Fresh physical map identity exactly matches the saved package"),CurrentMap,Verified->LevelPackage);
 TestFalse(TEXT("Controlled stair checkpoint is a gameplay level, not Town"),Verified->bTown);
 TestTrue(TEXT("Fresh authored level accepts the production saved world snapshot"),Fresh.Level->RestoreCheckpoint(Verified->Level));
 Fresh.Player->Tick(0.0f);
 if(!TestTrue(TEXT("Fresh world restores through public production URL path"),Fresh.Player->HasRestoredWadCheckpoint())) { return false; }
 TestEqual(TEXT("Reload retains exact saved location without a free step"),Fresh.Player->GetActorLocation(),SavedPosition);
 auto* Movement=Fresh.Player->GetCharacterMovement();FFindFloorResult Floor;
 Movement->ComputeFloorDist(SavedPosition,5,5,Floor,10);
 TestTrue(TEXT("Real physical upper floor reconstructs partial support with no cached prior step"),Floor.IsWalkableFloor());
 TestEqual(TEXT("Reconstructing floor does not alter saved actor elevation"),Fresh.Player->GetActorLocation(),SavedPosition);
 double Peak;FVector Final;int32 Frames;
 TestTrue(TEXT("Normal walking resumes across the riser after fresh-world restore"),Fresh.Run(true,1.0/60,Peak,Final,Frames));
 return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalStairRetrace,"AAOriginal.WAD.Campaign.StairRetraceController",
 EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalStairRetrace::RunTest(const FString&)
{
 for(double Delta:{1.0/60.0,1.0/120.0})
 {
  for(bool Close:{false,true})
  {
   FStairRetraceFixture F;if(!TestTrue(TEXT("Controlled real L12 stair fixture has a possessed native character"),F.Valid())){return false;}
   TestEqual(TEXT("Capsule radius retains authored native value"),F.Player->GetCapsuleComponent()->GetScaledCapsuleRadius(),10.0f);
   TestEqual(TEXT("Capsule half-height retains authored native value"),F.Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight(),27.0f);
   TestEqual(TEXT("Fixture resolves source friction 2 without replacing production physics"),F.Player->GetWadGroundFriction(nullptr),2);
   double Peak=0;FVector Final;int32 Frames=0;const bool Reached=F.Run(Close,Delta,Peak,Final,Frames);
   AddInfo(FString::Printf(TEXT("Declared L12 Walk 101 controlled fixture: mode %s, dt %.6f, reached %d, frames %d, final %s, peak Z %.3f, velocity %s, grounded %d, floor %s, max step %.2f."),
    Close?TEXT("close-error steering"):TEXT("sustained direct west input"),Delta,Reached,Frames,*Final.ToString(),Peak,*F.Player->GetCharacterMovement()->Velocity.ToString(),F.Player->GetCharacterMovement()->IsMovingOnGround(),*GetNameSafe(F.Player->GetCharacterMovement()->CurrentFloor.HitResult.GetComponent()),F.Player->GetCharacterMovement()->MaxStepHeight));
   TestTrue(Close?TEXT("Close-point controller physically reaches the 16-unit stair breadcrumb"):TEXT("Sustained ordinary movement physically steps onto the upper floor"),Reached);
  }
 }
 {
  FStairRetraceFixture F(16,-476);if(!TestTrue(TEXT("Exact-source-headroom fixture valid"),F.Valid())){return false;}
  double Peak;FVector Final;int32 Frames;
  TestTrue(TEXT("Exact source 60-unit headroom remains a permitted ordinary step"),F.Run(true,1.0/60.0,Peak,Final,Frames));
 }
 {
  FStairRetraceFixture F;if(!TestTrue(TEXT("Bounded source support fixture valid"),F.Valid())){return false;}
  double Peak;FVector Final;int32 Frames;const bool Reached=F.Run(false,1.0/60.0,Peak,Final,Frames);
  TestTrue(TEXT("First establish cached support through actual ordinary movement"),Reached);
  // Query another real thin top far from the accepted step. No actor is moved:
  // this uses the normal virtual floor-query API and compares its UE base path.
  const FVector QueryPosition(-4000,3636,-506.85);
  auto* Unrelated=NewObject<UBoxComponent>(F.Level);Unrelated->SetupAttachment(F.Level->GetRootComponent());
  Unrelated->SetBoxExtent(FVector(0.01,20,8));Unrelated->SetRelativeLocation(FVector(-4009.999,3636,-544));
  Unrelated->SetCollisionProfileName(TEXT("BlockAll"));Unrelated->CanCharacterStepUpOn=ECB_Yes;Unrelated->RegisterComponent();F.Level->AddInstanceComponent(Unrelated);
  FHitResult Floor;TestTrue(TEXT("Unrelated same-height thin top really exists under the source footprint probe"),F.World->LineTraceSingleByChannel(Floor,FVector(-4009.999,3636,-533),FVector(-4009.999,3636,-539),ECC_Pawn));
  FFindFloorResult Native,Base;auto* Movement=F.Player->GetCharacterMovement();
  Movement->ComputeFloorDist(QueryPosition,5,5,Native,10);
  Movement->UCharacterMovementComponent::ComputeFloorDist(QueryPosition,5,5,Base,10);
  TestEqual(TEXT("Old step support cannot extend onto a same-height thin top outside the accepted vicinity"),Native.IsWalkableFloor(),Base.IsWalkableFloor());
  TestEqual(TEXT("Outside step vicinity retains ordinary engine floor distance"),Native.FloorDist,Base.FloorDist);
 }
 for(int32 Guard=0;Guard<4;++Guard)
 {
  FStairRetraceFixture F(Guard==1?48:16,Guard==2?-478:-400,Guard!=3,true);
  if(!TestTrue(TEXT("Negative step fixture is valid"),F.Valid())){return false;}
  auto* Movement=F.Player->GetCharacterMovement();
  for(int32 Frame=0;Frame<120;++Frame)
  {
   if(Guard!=0){F.Player->AddMovementInput(FVector(-1,0,0),1);}
   F.World->DeltaTimeSeconds=1.0f/60.0f;F.World->TimeSeconds+=1.0f/60.0f;
   Movement->TickComponent(1.0f/60.0f,LEVELTICK_All,nullptr);
  }
  const TCHAR* Why=Guard==0?TEXT("No input never raises the player onto a step"):
   Guard==1?TEXT("Above-max-height 48 ledge remains blocked at walking max 44"):
   Guard==2?TEXT("Source 60 headroom blocks a 58-unit gap even though UE capsule 54 could fit"):
   TEXT("Explicitly non-step-up ceiling components never become walking floors");
  TestTrue(Why,F.Player->GetActorLocation().Z<F.Start.Z+4);
  AddInfo(FString::Printf(TEXT("Controlled step guard %d ended %s."),Guard,*F.Player->GetActorLocation().ToString()));
 }
 {
  FStairRetraceFixture F(16,-400,true,false);if(!TestTrue(TEXT("Missing landing floor fixture valid"),F.Valid())){return false;}
  for(int32 Frame=0;Frame<120;++Frame)
  {F.Player->AddMovementInput(FVector(-1,0,0),1);F.World->DeltaTimeSeconds=1.0f/60.0f;F.World->TimeSeconds+=1.0f/60.0f;F.Player->GetCharacterMovement()->TickComponent(1.0f/60.0f,LEVELTICK_All,nullptr);}
  TestTrue(TEXT("Source metadata alone cannot create support across a missing physical landing floor"),F.Player->GetActorLocation().Z<F.Start.Z+4);
 }
 return true;
}
#endif
