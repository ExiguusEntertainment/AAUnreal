#include "Misc/AutomationTest.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "NativeWadLevel.h"
#include "NativeWadPlayer.h"
#include "NativeWadEncounter.h"
#include "UObject/UnrealType.h"
#include "../../AAOriginal/Private/NativeWadCombatPursuitReview.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalCombatPursuitActivityAvoidance,"AAOriginal.WAD.Campaign.CombatPursuitActivityAvoidance",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalCombatPursuitActivityAvoidance::RunTest(const FString&)
{
 auto* World=UWorld::CreateWorld(EWorldType::Game,false);if(!World){return false;}World->SetGameInstance(NewObject<UGameInstance>());
 auto* Level=World->SpawnActor<ANativeWadLevel>();const auto* Property=FindFProperty<FArrayProperty>(ANativeWadLevel::StaticClass(),TEXT("Sectors"));
 auto& Sectors=*Property->ContainerPtrToValuePtr<TArray<FAAWadNativeSector>>(Level);
 const auto Room=[&](double L,double R,double B,double T)
 {
  auto& S=Sectors.AddDefaulted_GetRef();S.RepairedBoundaryPoints={{L,B},{R,B},{R,B},{R,T},{R,T},{L,T},{L,T},{L,B}};
  S.Floor=NewObject<UStaticMeshComponent>(Level);S.Ceiling=NewObject<UStaticMeshComponent>(Level);
  for(auto* C:{S.Floor.Get(),S.Ceiling.Get()}){C->SetupAttachment(Level->GetRootComponent());C->RegisterComponent();}S.Ceiling->SetRelativeLocation({0,0,256});
 };
 Room(-192,192,-192,192);Room(-24,24,-24,24);Level->SetSectorFloorZ(0,0);
 auto* Floor=NewObject<UBoxComponent>(Level);Floor->SetupAttachment(Level->GetRootComponent());Floor->SetBoxExtent({192,192,4});Floor->SetRelativeLocation({0,0,-4});Floor->SetCollisionProfileName(TEXT("BlockAll"));Floor->RegisterComponent();
 FActorSpawnParameters Spawn;Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
 auto* Player=World->SpawnActor<ANativeWadPlayer>(FVector(0,-100,27),FRotator::ZeroRotator,Spawn);
 auto* Enemy=World->SpawnActor<ANativeWadGuardian>(FVector(0,100,27),FRotator::ZeroRotator,Spawn);
 const int32 Forbidden=1;const auto Avoid=MakeArrayView(&Forbidden,1);const double Radius=ANativeWadPlayer::CapsuleRadius;
 TestTrue(TEXT("Both direct endpoints are outside avoided source activity footprint"),WadReviewSegmentAvoidsSectors(*Level,{0,-100},{0,-100},Radius,Avoid)&&WadReviewSegmentAvoidsSectors(*Level,{0,100},{0,100},Radius,Avoid));
 TestFalse(TEXT("Direct segment cannot cross a nonphysical source activity pad"),WadReviewSegmentAvoidsSectors(*Level,{0,-100},{0,100},Radius,Avoid));
 TestFalse(TEXT("Expanded square footprint rejects pad overlap while center remains outside"),WadReviewSegmentAvoidsSectors(*Level,{35,0},{35,0},Radius,Avoid));
 TestTrue(TEXT("Actual supported direct approach outside the pad is allowed without a search goal"),WadReviewGroundSegmentSafe(*Level,*Player,*Enemy,{-100,-100},Avoid));
 TestFalse(TEXT("Direct approach cannot bypass avoided pad when a path is unavailable"),WadReviewGroundSegmentSafe(*Level,*Player,*Enemy,{0,100},Avoid));
 TArray<FVector2D> Path;const FVector Before=Player->GetActorLocation();
 TestTrue(TEXT("Actual supported collision world provides checked melee route around avoided pad"),BuildWadCombatPursuitPath(*Level,*Player,*Enemy,Path,Avoid));
 FVector2D Previous(Before);for(const auto& Point:Path){TestTrue(TEXT("Every returned and smoothed segment retains activity avoidance"),WadReviewSegmentAvoidsSectors(*Level,Previous,Point,Radius,Avoid));Previous=Point;}
 TestEqual(TEXT("Planning never relocates the real player"),Player->GetActorLocation(),Before);
 TArray<FVector2D> Ordinary;TestTrue(TEXT("Default empty policy retains ordinary pursuit"),BuildWadCombatPursuitPath(*Level,*Player,*Enemy,Ordinary));
 TestTrue(TEXT("After defeat empty policy leaves source pad traversable"),WadReviewSegmentAvoidsSectors(*Level,{0,-100},{0,100},Radius,{}));
 Floor->SetCollisionEnabled(ECollisionEnabled::NoCollision);TArray<FVector2D> Unsupported;
 TestFalse(TEXT("Avoidance cannot invent physical floor support"),BuildWadCombatPursuitPath(*Level,*Player,*Enemy,Unsupported,Avoid));
 TestFalse(TEXT("Direct fallback also refuses missing actual physical floor"),WadReviewGroundSegmentSafe(*Level,*Player,*Enemy,{-100,-100},Avoid));
 World->DestroyWorld(false);return true;
}
