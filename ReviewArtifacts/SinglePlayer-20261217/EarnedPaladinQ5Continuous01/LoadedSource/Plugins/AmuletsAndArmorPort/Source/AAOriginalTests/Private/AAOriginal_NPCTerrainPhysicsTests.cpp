#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "Misc/SecureHash.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NativeWadEncounter.h"
#include "NativeWadLevel.h"
#include "UObject/UnrealType.h"
#include "UObject/StrongObjectPtr.h"
#include "../../AAOriginal/Private/NativeWadCreaturePhysics.h"
#include "../../AAOriginal/Private/NativeWadSpriteLighting.h"
#include "../../AAOriginal/Private/NativeWadForces.h"
namespace
{
struct FPhysicsWorld
{
 UGameInstance* Instance=NewObject<UGameInstance>(GEngine);UWorld* World=nullptr;ANativeWadLevel* Level=nullptr;ANativeWadGuardian* Creature=nullptr;FAAWadNativeSector* Sector=nullptr;
 FPhysicsWorld(int32 Friction,FVector2D Flow=FVector2D::ZeroVector)
 {
  Instance->InitializeStandalone();World=Instance->GetWorld();if(!World){return;}
#if UE_SUPPORT_FOR_ACTOR_TICK_DISABLE
  World->EnableActorTickAndUserCallbacks(true);
#endif
  Level=World->SpawnActor<ANativeWadLevel>();auto* P=FindFProperty<FArrayProperty>(ANativeWadLevel::StaticClass(),TEXT("Sectors"));
  Sector=&P->ContainerPtrToValuePtr<TArray<FAAWadNativeSector>>(Level)->AddDefaulted_GetRef();
  Sector->RepairedBoundaryPoints={{-1000,-1000},{1000,-1000},{1000,-1000},{1000,1000},{1000,1000},{-1000,1000},{-1000,1000},{-1000,-1000}};
  Sector->Floor=NewObject<UStaticMeshComponent>(Level);Sector->Ceiling=NewObject<UStaticMeshComponent>(Level);
  for(auto* C:{Sector->Floor.Get(),Sector->Ceiling.Get()}){C->SetupAttachment(Level->GetRootComponent());C->RegisterComponent();}
  Sector->Ceiling->SetRelativeLocation(FVector(0,0,500));Sector->SourceFriction=Friction;Sector->FlowImpulse=Flow;Level->SetSectorFloorZ(0,0);
  auto* A=World->SpawnActor<AActor>();auto* Floor=NewObject<UBoxComponent>(A);A->SetRootComponent(Floor);Floor->SetBoxExtent(FVector(1000,1000,5));Floor->SetCollisionProfileName(TEXT("BlockAll"));Floor->RegisterComponent();A->SetActorLocation(FVector(0,0,-5));
  World->InitializeActorsForPlay(World->URL);Creature=World->SpawnActor<ANativeWadGuardian>(FVector(0,0,22.15),FRotator::ZeroRotator);
  FWadEncounterProfile Profile;Profile.SourceType=1002;Profile.MaxHealth=5000;Profile.RetreatHealth=0;Profile.CollisionRadius=10;Profile.CollisionHalfHeight=20;Profile.SpriteSize={20,40};Profile.WalkSpeed=500;
  Creature->Configure(nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,Profile);Creature->DispatchBeginPlay();Creature->GetCharacterMovement()->SetMovementMode(MOVE_Walking);Tick(1);
 }
 ~FPhysicsWorld(){Instance->Shutdown();if(World){GEngine->DestroyWorldContext(World);World->DestroyWorld(false);}}
 void Tick(int32 Count,bool Input=false)
 {
  uint64 Counter=GFrameCounter;
  for(int32 I=0;I<Count;++I)
  {
   TGuardValue<uint64> Frame(GFrameCounter,++Counter);World->DeltaTimeSeconds=1.f/120;World->TimeSeconds+=1.f/120;
   if(Input){Creature->AddMovementInput(FVector::ForwardVector,1,true);}Creature->GetCharacterMovement()->TickComponent(1.f/120,LEVELTICK_All,nullptr);
  }
 }
};
UNativeWadSpriteLightingData* FlagsCopy(UNativeWadSpriteLightingData& Original,uint16 Flags)
{
 auto* Data=NewObject<UNativeWadSpriteLightingData>();Data->ObjectDescriptorVersion=1;Data->ObjectDescriptors=Original.ObjectDescriptors;Data->ObjectAttributes=Original.ObjectAttributes;
 Data->ObjectDescriptors.FindChecked(1002).MoveAttributes=Flags;NativeWadSpriteLighting::InstallMetadataCache(*Data);return Data;
}
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalObjectDescriptors,"AAOriginal.WAD.Combat.OriginalSharedObjectDescriptors",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalObjectDescriptors::RunTest(const FString&)
{
 const auto* Data=LoadObject<UNativeWadSpriteLightingData>(nullptr,UNativeWadSpriteLightingData::ObjectPath);
 if(!TestNotNull(TEXT("Actual cooked shared object metadata"),Data)||!TestEqual(TEXT("Original descriptor schema is populated"),Data->ObjectDescriptorVersion,1)){return false;}
 TestEqual(TEXT("All original object headers have one shared descriptor"),Data->ObjectDescriptors.Num(),542);
 const FString Root=FPaths::ProjectDir()/TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Resources/ArtFinal");
 for(const auto& Pair:Data->ObjectDescriptors)
 {
  const auto& D=Pair.Value;TArray<uint8> Raw;TArray<FString> Lines;
  if(!FFileHelper::LoadFileToArray(Raw,*(Root/D.HeaderPath))||!FFileHelper::LoadFileToStringArray(Lines,*(Root/D.HeaderPath))){return false;}
  TArray<int32> Header;for(auto Line:Lines){const int32 Comment=Line.Find(TEXT(";"));if(Comment!=INDEX_NONE){Line=Line.Left(Comment);}Line.TrimStartAndEndInline();if(Line.IsEmpty()){continue;}if(!Line.IsNumeric()){return false;}Header.Add(FCString::Atoi(*Line));if(Header.Num()==8){break;}}
  if(Header.Num()!=8){return false;}FSHAHash Hash;FSHA1::HashBuffer(Raw.GetData(),Raw.Num(),Hash.Hash);
  TestEqual(TEXT("Shared descriptor preserves exact original header bytes"),D.HeaderSha1,Hash.ToString());
  TestEqual(TEXT("Shared descriptor radius comes from original object header"),D.Radius,Header[1]);
  TestEqual(TEXT("Shared descriptor attributes equal existing source shading/picking flags"),int32(D.Attributes),Data->ObjectAttributes.FindChecked(Pair.Key));
  TestEqual(TEXT("Shared movement flags preserve original no-flow/friction/gravity bits"),int32(D.MoveAttributes),Header[7]);
 }
 return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalNPCFriction,"AAOriginal.WAD.Combat.NPCActualSourceFriction",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalNPCFriction::RunTest(const FString&)
{
 TStrongObjectPtr<UNativeWadSpriteLightingData> Original(LoadObject<UNativeWadSpriteLightingData>(nullptr,UNativeWadSpriteLightingData::ObjectPath));
 if(!Original.IsValid()||Original->ObjectDescriptorVersion!=1||!Original->ObjectDescriptors.Contains(1002)){return false;}ON_SCOPE_EXIT{NativeWadSpriteLighting::InstallMetadataCache(*Original);};
 double Ice=0,Dirt=0,Mud=0;
 for(int32 Friction:{2,12,24})
 {
  TStrongObjectPtr<UNativeWadSpriteLightingData> Control(FlagsCopy(*Original,0));FPhysicsWorld F(Friction);if(!F.Creature){return false;}
  TestEqual(TEXT("Guardian uses one existing native movement owner"),F.Creature->GetCharacterMovement()->GetClass()->GetName(),FString(TEXT("NativeWadMovement")));
  NativeWadForces::AddImpulse(*F.Creature,FVector(200,0,0),true);F.Tick(60);const double Speed=F.Creature->GetVelocity().X;
  if(Friction==2){Ice=Speed;}else if(Friction==12){Dirt=Speed;}else{Mud=Speed;}
  TestTrue(TEXT("Actual residual impulse produces physical travel"),F.Creature->GetActorLocation().X>1);
 }
 TestTrue(TEXT("Real NPC retains substantially more pushed speed on source ice than dirt"),Ice>Dirt*2);
 TestTrue(TEXT("Real source mud slows pushed NPC more than dirt"),Mud<Dirt*.5);
 TStrongObjectPtr<UNativeWadSpriteLightingData> Forced(FlagsCopy(*Original,0x0010));FPhysicsWorld Normal(2);NativeWadForces::AddImpulse(*Normal.Creature,FVector(200,0,0),true);Normal.Tick(60);
 TestTrue(TEXT("Original FORCE_NORMAL_FRICTION overrides icy sector damping"),FMath::IsNearlyEqual(Normal.Creature->GetVelocity().X,Dirt,.1));
 TStrongObjectPtr<UNativeWadSpriteLightingData> Ignored(FlagsCopy(*Original,0x0004));FPhysicsWorld NoFriction(24);NativeWadForces::AddImpulse(*NoFriction.Creature,FVector(200,0,0),true);NoFriction.Tick(60);
 TestTrue(TEXT("Original IGNORE_FRICTION retains actual residual speed"),NoFriction.Creature->GetVelocity().X>190);
 return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalNPCFlow,"AAOriginal.WAD.Combat.NPCActualSourceFlowAndOwnership",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalNPCFlow::RunTest(const FString&)
{
 TStrongObjectPtr<UNativeWadSpriteLightingData> Original(LoadObject<UNativeWadSpriteLightingData>(nullptr,UNativeWadSpriteLightingData::ObjectPath));
 if(!Original.IsValid()||Original->ObjectDescriptorVersion!=1||!Original->ObjectDescriptors.Contains(1002)){return false;}ON_SCOPE_EXIT{NativeWadSpriteLighting::InstallMetadataCache(*Original);};
 {
  TStrongObjectPtr<UNativeWadSpriteLightingData> Control(FlagsCopy(*Original,0));FPhysicsWorld F(12,{4,0});if(!F.Creature){return false;}const double Start=F.Creature->GetActorLocation().X;F.Tick(120);
  TestTrue(TEXT("Idle NPC physically drifts in its authored current without input"),F.Creature->GetActorLocation().X>Start+10);
  TestTrue(TEXT("Actual current drift has external movement provenance"),F.Creature->HasSourceExternalGroundMotion());
  NativeWadCreaturePhysics::FEnvironment E;F.Sector->bWater=true;F.Creature->GetCharacterMovement()->SetMovementMode(MOVE_Flying);F.Creature->SetActorLocation(FVector(0,0,100));
  TestTrue(TEXT("Source environment resolves an airborne NPC over water"),NativeWadCreaturePhysics::Query(*F.Creature,E));TestTrue(TEXT("Water current cannot pull a flyer above its actual surface"),E.FlowAcceleration.IsNearlyZero());
  F.Sector->bWater=false;F.Sector->bLava=true;NativeWadCreaturePhysics::Query(*F.Creature,E);TestTrue(TEXT("Lava current also respects actual airborne feet height"),E.FlowAcceleration.IsNearlyZero());
  F.Sector->bLava=false;NativeWadCreaturePhysics::Query(*F.Creature,E);TestTrue(TEXT("Non-liquid conveyor still influences an airborne source object"),E.FlowAcceleration.X>0);
  F.Level->GetRootComponent()->SetMobility(EComponentMobility::Movable);F.Level->SetActorRotation(FRotator(0,90,0));TestTrue(TEXT("Declared transform fixture actually rotates its temporary map"),FMath::IsNearlyEqual(F.Level->GetActorRotation().Yaw,90.0,.001));NativeWadCreaturePhysics::Query(*F.Creature,E);TestTrue(TEXT("Raw source flow is transformed into world direction"),E.FlowAcceleration.Y>0&&FMath::Abs(E.FlowAcceleration.X)<.001);
 }
 {
  TStrongObjectPtr<UNativeWadSpriteLightingData> NoFlowFlags(FlagsCopy(*Original,0x4000));FPhysicsWorld F(12,{4,0});const FVector Start=F.Creature->GetActorLocation();F.Tick(120);
  TestTrue(TEXT("Original DOES_NOT_FLOW flag prevents real current drift"),FVector::Dist2D(Start,F.Creature->GetActorLocation())<.01);
  TestFalse(TEXT("A no-flow owner gains no invented external-motion lease"),F.Creature->HasSourceExternalGroundMotion());
 }
 {
  TStrongObjectPtr<UNativeWadSpriteLightingData> Control(FlagsCopy(*Original,0));FPhysicsWorld F(2);NativeWadForces::AddImpulse(*F.Creature,FVector(200,0,0),true);F.Tick(120,true);
  TestFalse(TEXT("Ordinary continued AI input cannot renew external-current immunity"),F.Creature->HasSourceExternalGroundMotion());
 }
 return true;
}
