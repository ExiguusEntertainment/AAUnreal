#include "Misc/AutomationTest.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NativeWadLevel.h"
#include "NativeWadPlayer.h"
#include "NativeWadEncounter.h"
#include "UObject/UnrealType.h"
#include "../../AAOriginal/Private/NativeWadCombatPursuitReview.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalRoundedRiserPursuit,"AAOriginal.WAD.Campaign.PursuitActualRoundedRiserSupport",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalRoundedRiserPursuit::RunTest(const FString&)
{
 auto* World=UWorld::CreateWorld(EWorldType::Game,false);if(!World){return false;}World->SetGameInstance(NewObject<UGameInstance>());
 auto* Level=World->SpawnActor<ANativeWadLevel>();
 auto& Sectors=*FindFProperty<FArrayProperty>(ANativeWadLevel::StaticClass(),TEXT("Sectors"))->ContainerPtrToValuePtr<TArray<FAAWadNativeSector>>(Level);
 TArray<UBoxComponent*> Floors;
 const auto Room=[&](double Left,double Right,double Height)
 {
  auto& S=Sectors.AddDefaulted_GetRef();S.RepairedBoundaryPoints={{Left,-128},{Right,-128},{Right,-128},{Right,128},{Right,128},{Left,128},{Left,128},{Left,-128}};
  S.Floor=NewObject<UStaticMeshComponent>(Level);S.Ceiling=NewObject<UStaticMeshComponent>(Level);
  for(auto* C:{S.Floor.Get(),S.Ceiling.Get()}){C->SetupAttachment(Level->GetRootComponent());C->RegisterComponent();}
  S.Floor->SetRelativeLocation({0,0,Height});S.Ceiling->SetRelativeLocation({0,0,128});
  auto* Box=NewObject<UBoxComponent>(Level);Box->SetupAttachment(Level->GetRootComponent());Box->SetBoxExtent({(Right-Left)*.5,128,4});Box->SetRelativeLocation({(Left+Right)*.5,0,Height-4});Box->SetCollisionProfileName(TEXT("BlockAll"));Box->RegisterComponent();Floors.Add(Box);
 };
 Room(-128,0,0);Room(0,128,8);Level->SetSectorFloorZ(0,0);
 FActorSpawnParameters Spawn;Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
 // Translation of actual lower-536/higher-528 contact: radius10, half27,
 // center8.79 units before the riser, feet5.35 above the lower plane.
 auto* Player=World->SpawnActor<ANativeWadPlayer>(FVector(-8.79,0,32.35),FRotator::ZeroRotator,Spawn);Player->GetCapsuleComponent()->SetCapsuleSize(10,27);
 auto* Enemy=World->SpawnActor<ANativeWadGuardian>(FVector(85,0,35),FRotator::ZeroRotator,Spawn);
 Player->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
 const FVector Before=Player->GetActorLocation();const double Floor=FMath::Max(Level->GetWalkingHeight(Level->FindWadSector(FVector2D(Before))),FMath::FloorToDouble(Before.Z-27));
 TestTrue(TEXT("Actual intermediate feet floor is not either source plane"),Floor>0&&Floor<8);
 FCollisionQueryParams Query(SCENE_QUERY_STAT(OriginalFlatProbeRegression),false,Player);Query.AddIgnoredActor(Enemy);int32 OldValid=0;
 for(int32 Sample=0;Sample<25;++Sample)
 {
  const double Angle=(Sample-1)*2*PI/16;const double R=10;
  const FVector2D Square[]={{-R,-R},{0,-R},{R,-R},{R,0},{R,R},{0,R},{-R,R},{-R,0}};
  const FVector2D Offset=Sample==0?FVector2D::ZeroVector:Sample<17?FVector2D(FMath::Cos(Angle),FMath::Sin(Angle))*R:Square[Sample-17];
  const FVector P(FVector2D(Before)+Offset,Floor);FHitResult Hit;
  const bool B=World->LineTraceSingleByChannel(Hit,P+FVector(0,0,3),P-FVector(0,0,3),ECC_Pawn,Query);
  OldValid+=B&&Cast<ANativeWadLevel>(Hit.GetActor())&&Hit.GetComponent()&&Hit.GetComponent()->CanCharacterStepUp(Player)
   &&Hit.ImpactNormal.Z>=Player->GetCharacterMovement()->GetWalkableFloorZ()&&FMath::Abs(Hit.ImpactPoint.Z-Floor)<=2.5;
 }
 TestEqual(TEXT("All 25 old intermediate-plane probes fail their unchanged support predicate"),OldValid,0);
 FFindFloorResult Actual;Player->GetCharacterMovement()->FindFloor(Before,Actual,false);
 TestTrue(TEXT("Fresh real capsule floor query establishes actual walkable native support"),Actual.IsWalkableFloor()&&Actual.HitResult.GetActor()==Level&&Actual.HitResult.GetComponent()&&Actual.HitResult.GetComponent()->CanCharacterStepUp(Player));
 AddInfo(FString::Printf(TEXT("Actual support normal %.4f hitZ %.4f floorDist %.4f lineDist %.4f line %d"),Actual.HitResult.ImpactNormal.Z,Actual.HitResult.ImpactPoint.Z,Actual.FloorDist,Actual.LineDist,Actual.bLineTrace));
 TestTrue(TEXT("Legitimate short 8-unit step accepts real current rounded support"),WadReviewGroundSegmentSafe(*Level,*Player,*Enemy,{16,0},{}));
 TArray<FVector2D> Path;TestTrue(TEXT("Pursuit leaves the actual rounded contact through checked physical steps"),BuildWadCombatPursuitPath(*Level,*Player,*Enemy,Path));
 TestEqual(TEXT("Support validation never raises or relocates the actor"),Player->GetActorLocation(),Before);
 for(auto* Box:Floors){Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);}
 TestFalse(TEXT("Unsupported ledge cannot acquire invented fresh contact"),WadReviewGroundSegmentSafe(*Level,*Player,*Enemy,{16,0},{}));
 World->DestroyWorld(false);return true;
}
