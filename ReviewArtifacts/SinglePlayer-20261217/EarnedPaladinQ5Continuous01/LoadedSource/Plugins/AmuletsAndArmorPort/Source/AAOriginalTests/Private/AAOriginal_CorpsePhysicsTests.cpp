#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/UnrealType.h"
#include "UObject/StrongObjectPtr.h"
#include "NativeWadEncounter.h"
#include "NativeWadLevel.h"
#include "../../AAOriginal/Private/NativeWadCheckpoint.h"
#include "../../AAOriginal/Private/NativeWadCreaturePhysics.h"
#include "../../AAOriginal/Private/NativeWadCorpsePhysics.h"
#include "../../AAOriginal/Private/NativeWadSpriteLighting.h"
namespace
{
struct FCorpseWorld
{
 UGameInstance* Instance=NewObject<UGameInstance>(GEngine);UWorld* World=nullptr;ANativeWadLevel* Level=nullptr;ANativeWadGuardian* Creature=nullptr;
 FCorpseWorld(int32 Type=1021,FVector2D Flow=FVector2D::ZeroVector)
 {
  Instance->InitializeStandalone();World=Instance->GetWorld();if(!World){return;}
#if UE_SUPPORT_FOR_ACTOR_TICK_DISABLE
  World->EnableActorTickAndUserCallbacks(true);
#endif
  World->URL=FURL(nullptr,TEXT("/Game/Maps/L30?WadRngSeed=723"),TRAVEL_Absolute);
  Level=World->SpawnActor<ANativeWadLevel>();auto* Property=FindFProperty<FArrayProperty>(ANativeWadLevel::StaticClass(),TEXT("Sectors"));if(!Level||!Property){return;}
  auto& S=Property->ContainerPtrToValuePtr<TArray<FAAWadNativeSector>>(Level)->AddDefaulted_GetRef();
  S.RepairedBoundaryPoints={{-1000,-1000},{1000,-1000},{1000,-1000},{1000,1000},{1000,1000},{-1000,1000},{-1000,1000},{-1000,-1000}};
  S.Floor=NewObject<UStaticMeshComponent>(Level);S.Ceiling=NewObject<UStaticMeshComponent>(Level);
  for(auto* C:{S.Floor.Get(),S.Ceiling.Get()}){C->SetupAttachment(Level->GetRootComponent());C->RegisterComponent();}
  S.Ceiling->SetRelativeLocation(FVector(0,0,600));S.SourceFriction=12;S.FlowImpulse=Flow;Level->SetSectorFloorZ(0,0);
  auto* A=World->SpawnActor<AActor>();auto* Floor=NewObject<UBoxComponent>(A);A->SetRootComponent(Floor);Floor->SetBoxExtent(FVector(1000,1000,5));Floor->SetCollisionProfileName(TEXT("BlockAll"));Floor->RegisterComponent();A->SetActorLocation(FVector(0,0,-5));
  World->InitializeActorsForPlay(World->URL);Creature=World->SpawnActor<ANativeWadGuardian>(FVector(0,0,300),FRotator::ZeroRotator);if(!Creature){return;}
  FWadEncounterProfile Profile;Profile.SourceType=Type;Profile.MaxHealth=1000;Profile.CollisionRadius=16;Profile.CollisionHalfHeight=32;Profile.SpriteSize={32,64};Profile.bCanFly=Type==1021;Profile.RetreatHealth=0;
  Creature->Configure(nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,Profile);Creature->Tags.Add(TEXT("CorpsePhysicsFixture"));Creature->DispatchBeginPlay();
  Creature->GetCharacterMovement()->SetMovementMode(Profile.bCanFly?MOVE_Flying:MOVE_Falling);
 }
 ~FCorpseWorld(){Instance->Shutdown();if(World){GEngine->DestroyWorldContext(World);World->DestroyWorld(false);}}
 void Tick(int32 Count)
 {
  uint64 Counter=GFrameCounter;
  for(int32 I=0;I<Count;++I){TGuardValue<uint64> Frame(GFrameCounter,++Counter);const float Dt=1.f/120;World->DeltaTimeSeconds=Dt;World->TimeSeconds+=Dt;Creature->GetCharacterMovement()->TickComponent(Dt,LEVELTICK_All,nullptr);Creature->Tick(Dt);}
 }
 bool Kill(){return Creature&&Creature->TakeHit(100000,nullptr,127)&&Creature->IsDefeated();}
};
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalCorpseLanding,"AAOriginal.WAD.Gameplay.SourceAirborneCorpseLanding",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalCorpseLanding::RunTest(const FString&)
{
 const auto* Dragon=NativeWadObjectMetadata::FindDeath(1021);const auto* Wizard=NativeWadObjectMetadata::FindDeath(1002);
 if(!TestNotNull(TEXT("Fresh shared metadata has source death descriptors"),Dragon)||!TestNotNull(TEXT("Source REDWIZ death descriptor"),Wizard)){return false;}
 TestEqual(TEXT("Original DRAGON2 header retains authored ignore gravity"),int32(Dragon->MoveAttributes&8),8);
 TestEqual(TEXT("Original DRAGON2 death frames remain solid"),int32(Dragon->DeathFinalAttributes),0);
 TestTrue(TEXT("Original REDWIZ final death frame is passable"),(Wizard->DeathFinalAttributes&1)!=0);
 FCorpseWorld F;if(!TestTrue(TEXT("Actual airborne Orange Dragon accepts a lethal typed hit"),F.Kill())){return false;}
 NativeWadCreaturePhysics::FEnvironment Environment;
 TestTrue(TEXT("Dead airborne creature still uses normal source environment"),NativeWadCreaturePhysics::Query(*F.Creature,Environment));
 TestEqual(TEXT("Lethal source transition clears only effective gravity suppression"),int32(Environment.MoveAttributes&0x2008),0);
 TestEqual(TEXT("Shared original source header is never mutated by death"),int32(Dragon->MoveAttributes&8),8);
 TestTrue(TEXT("Ordinary killed flyer enters actual falling movement"),F.Creature->GetCharacterMovement()->MovementMode==MOVE_Falling);
 TestEqual(TEXT("Solid dragon final frame retains Pawn collision"),F.Creature->GetCapsuleComponent()->GetCollisionResponseToChannel(ECC_Pawn),ECR_Block);
 F.Tick(8);const auto SavedPhysics=F.Creature->GetSourceDeathState();
 TestTrue(TEXT("Actual airborne corpse acquires downward physical velocity"),SavedPhysics.PhysicsVersion==1&&SavedPhysics.Velocity.Z<0&&!SavedPhysics.bGrounded);
 FWadLevelCheckpoint Snapshot;if(!TestTrue(TEXT("Actual level captures airborne corpse"),F.Level->WriteCheckpoint(Snapshot,true))){return false;}
 auto* Save=NewObject<UNativeWadCheckpoint>();Save->Level=Snapshot;TArray<uint8> Bytes;
 if(!TestTrue(TEXT("Corpse physical continuation serializes as tagged save bytes"),UGameplayStatics::SaveGameToMemory(Save,Bytes))){return false;}
 auto* Loaded=Cast<UNativeWadCheckpoint>(UGameplayStatics::LoadGameFromMemory(Bytes));FCorpseWorld Fresh;
 if(!TestTrue(TEXT("Fresh world restores airborne corpse through public checkpoint API"),Loaded&&Fresh.Level->RestoreCheckpoint(Loaded->Level))){return false;}
 TestTrue(TEXT("Fresh corpse retains exact persisted velocity"),Fresh.Creature->GetVelocity().Equals(SavedPhysics.Velocity,.0001));
 F.Tick(360);Fresh.Tick(360);
 TestTrue(TEXT("Actual killed dragon lands on physical floor rather than floating"),F.Creature->GetCharacterMovement()->IsMovingOnGround()&&F.Creature->GetActorLocation().Z<36&&F.Creature->GetActorLocation().Z>31);
 TestTrue(TEXT("Fresh save continuation lands at the same physical support"),Fresh.Creature->GetCharacterMovement()->IsMovingOnGround()&&F.Creature->GetActorLocation().Equals(Fresh.Creature->GetActorLocation(),.05));
 TestTrue(TEXT("Landing does not revive or repeat defeat treasure"),Fresh.Creature->IsDefeated()&&Fresh.Creature->HasHandledDefeatTreasure());
 auto Invalid=Snapshot;Invalid.Encounters.FindChecked(TEXT("CorpsePhysicsFixture")).SourceDeath.Velocity=FVector(0,0,1.e9);const FVector Before=Fresh.Creature->GetActorLocation();
 TestFalse(TEXT("Invalid modern corpse velocity is rejected atomically"),Fresh.Level->RestoreCheckpoint(Invalid));TestTrue(TEXT("Rejected corpse restore leaves live world untouched"),Fresh.Creature->GetActorLocation()==Before);
 return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalCorpseFlow,"AAOriginal.WAD.Gameplay.SourceCorpseFlowAndFinalAttributes",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalCorpseFlow::RunTest(const FString&)
{
 FCorpseWorld Flow(1002,{4,0}),Still(1002);if(!TestTrue(TEXT("Actual passable source corpses accept lethal hits"),Flow.Kill()&&Still.Kill())){return false;}
 TestEqual(TEXT("REDWIZ presented final frame is nonblocking to player"),Flow.Creature->GetCapsuleComponent()->GetCollisionResponseToChannel(ECC_Pawn),ECR_Ignore);
 TestEqual(TEXT("Passable corpse still physically collides with source floor"),Flow.Creature->GetCapsuleComponent()->GetCollisionResponseToChannel(ECC_WorldStatic),ECR_Block);
 Flow.Tick(240);Still.Tick(240);TestTrue(TEXT("Source floor current physically carries a dead object"),Flow.Creature->GetActorLocation().X>Still.Creature->GetActorLocation().X+10);
 TestTrue(TEXT("Passable corpse remains floor-supported"),Flow.Creature->GetCharacterMovement()->IsMovingOnGround());
 TStrongObjectPtr<UNativeWadSpriteLightingData> Original(LoadObject<UNativeWadSpriteLightingData>(nullptr,UNativeWadSpriteLightingData::ObjectPath));
 if(!TestTrue(TEXT("Shared corpse metadata remains available"),Original.IsValid())){return false;}
 ON_SCOPE_EXIT{NativeWadSpriteLighting::InstallMetadataCache(*Original);};
 TStrongObjectPtr<UNativeWadSpriteLightingData> NoFlow(NewObject<UNativeWadSpriteLightingData>());
 NoFlow->ObjectDescriptorVersion=Original->ObjectDescriptorVersion;NoFlow->DeathDescriptorVersion=Original->DeathDescriptorVersion;NoFlow->ObjectDescriptors=Original->ObjectDescriptors;NoFlow->ObjectAttributes=Original->ObjectAttributes;
 NoFlow->ObjectDescriptors.FindChecked(1002).MoveAttributes|=0x4000;NativeWadSpriteLighting::InstallMetadataCache(*NoFlow);
 FCorpseWorld Anchored(1002,{4,0});if(!TestTrue(TEXT("No-flow corpse fixture accepts actual lethal damage"),Anchored.Kill())){return false;}Anchored.Tick(240);
 TestTrue(TEXT("Death retains source DOES_NOT_FLOW movement restriction"),FMath::Abs(Anchored.Creature->GetActorLocation().X)<.01);
 NativeWadSpriteLighting::InstallMetadataCache(*Original);
 const int32 Life=Flow.Creature->GetCreatureLife();Flow.Creature->ResetForGenerator();Flow.Creature->SetSpawned(true);
 TestTrue(TEXT("Generator reuse clears dead physical payload and retains source identity"),!Flow.Creature->IsDefeated()&&Flow.Creature->GetSourceType()==1002&&Flow.Creature->GetCreatureLife()==Life+1&&Flow.Creature->GetSourceDeathState().PhysicsVersion==0);
 TestEqual(TEXT("Generator reuse restores original living Pawn collision"),Flow.Creature->GetCapsuleComponent()->GetCollisionResponseToChannel(ECC_Pawn),ECR_Block);
 FCorpseWorld Shadow(1003);if(!TestTrue(TEXT("Actual source Shadow death completes native final-frame destruction"),Shadow.Kill())){return false;}
 TestTrue(TEXT("Source mark-for-destroy final death picture removes corpse instead of creating collider"),Shadow.Creature->IsHidden()&&Shadow.Creature->GetSourceDeathState().Phase==EWadSourceDeathPhase::Removed);
 return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalUnknownCorpseReload,"AAOriginal.WAD.Checkpoint.UnknownCorpsePhysicsFallback",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalUnknownCorpseReload::RunTest(const FString&)
{
 FCorpseWorld Unknown(0);if(!TestTrue(TEXT("Actual custom source-zero fixture is defeated"),Unknown.Kill())){return false;}
 TestEqual(TEXT("Custom fixture does not infer an original named boss"),Unknown.Creature->GetLookSourceType(),0);
 TestEqual(TEXT("Unsupported corpse retains existing disabled movement"),uint8(Unknown.Creature->GetCharacterMovement()->MovementMode),uint8(MOVE_None));
 TestEqual(TEXT("Unsupported corpse retains existing no-collision fallback"),Unknown.Creature->GetCapsuleComponent()->GetCollisionEnabled(),ECollisionEnabled::NoCollision);
 TestEqual(TEXT("Unsupported body never captures physical continuation"),Unknown.Creature->GetSourceDeathState().PhysicsVersion,0);
 FWadLevelCheckpoint State;if(!TestTrue(TEXT("Actual custom corpse captures through public checkpoint API"),Unknown.Level->WriteCheckpoint(State,true))){return false;}
 auto* Save=NewObject<UNativeWadCheckpoint>();Save->Level=State;TArray<uint8> Bytes;
 if(!TestTrue(TEXT("Actual custom corpse serializes tagged save bytes"),UGameplayStatics::SaveGameToMemory(Save,Bytes))){return false;}
 auto* Read=Cast<UNativeWadCheckpoint>(UGameplayStatics::LoadGameFromMemory(Bytes));FCorpseWorld Fresh(0);
 if(!TestTrue(TEXT("Fresh custom world reloads actual saved corpse"),Read&&Fresh.Level->RestoreCheckpoint(Read->Level))){return false;}
 const FVector Position=Fresh.Creature->GetActorLocation();Fresh.Tick(120);
 TestTrue(TEXT("Reloaded unsupported corpse stays fixed rather than falling through floor"),Fresh.Creature->GetActorLocation()==Position&&Fresh.Creature->GetCharacterMovement()->MovementMode==MOVE_None);
 TestEqual(TEXT("Reload does not enable unsupported corpse collision"),Fresh.Creature->GetCapsuleComponent()->GetCollisionEnabled(),ECollisionEnabled::NoCollision);
 // Also tolerate an erroneously captured early-version physical payload
 // without enabling physics for an actor whose setup cannot support it.
 auto Early=State;auto& Death=Early.Encounters.FindChecked(TEXT("CorpsePhysicsFixture")).SourceDeath;Death.PhysicsVersion=1;Death.Velocity={0,0,-20};Death.bGrounded=false;
 TestTrue(TEXT("Valid old accidental physical marker cannot override fallback"),Fresh.Level->RestoreCheckpoint(Early));
 TestTrue(TEXT("Unsupported restore still uses disabled movement and clears recaptured physical marker"),Fresh.Creature->GetCharacterMovement()->MovementMode==MOVE_None&&Fresh.Creature->GetSourceDeathState().PhysicsVersion==0);
 return true;
}
