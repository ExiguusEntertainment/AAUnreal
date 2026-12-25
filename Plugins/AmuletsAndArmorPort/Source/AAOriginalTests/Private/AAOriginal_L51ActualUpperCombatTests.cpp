#include "Misc/AutomationTest.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Engine/Level.h"
#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "PhysicsEngine/BodySetup.h"
#include "GameFramework/CharacterMovementComponent.h"
#if WITH_EDITOR
#include "StaticMeshCompiler.h"
#endif
#include "NativeWadLevel.h"
#include "NativeWadPlayer.h"
#include "../../AAOriginal/Private/NativeWadCombatPursuitReview.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalL51ActualUpperCombat,
 "AAOriginal.WAD.Campaign.L51ActualUpperCombatSupport",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalL51ActualUpperCombat::RunTest(const FString&)
{
 auto* Saved=LoadObject<UWorld>(nullptr,TEXT("/Game/Maps/L51.L51"));
 if(!TestNotNull(TEXT("Actual saved L51 asset"),Saved)||!Saved->PersistentLevel){return false;}
 ANativeWadLevel* Template=nullptr;
 for(const auto& Actor:Saved->PersistentLevel->Actors)
 {if(auto* Found=Cast<ANativeWadLevel>(Actor.Get())){Template=Found;break;}}
 if(!TestNotNull(TEXT("Actual source L51 geometry"),Template)){return false;}
 Template->GetRootComponent()->UpdateComponentToWorld();
 TArray<UStaticMesh*> Meshes;TInlineComponentArray<UStaticMeshComponent*> SourceMeshes;Template->GetComponents(SourceMeshes);
 for(auto* C:SourceMeshes){if(UStaticMesh* Mesh=C->GetStaticMesh()){Meshes.AddUnique(Mesh);}}
#if WITH_EDITOR
 FStaticMeshCompilingManager::Get().FinishCompilation(Meshes);
#endif
 for(auto* Mesh:Meshes){if(UBodySetup* Body=Mesh->GetBodySetup()){Body->CreatePhysicsMeshes();}}
 auto* World=UWorld::CreateWorld(EWorldType::Game,false);if(!World){return false;}
 World->SetGameInstance(NewObject<UGameInstance>());
 FActorSpawnParameters Geometry;Geometry.Template=Template;Geometry.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
 auto* Level=World->SpawnActor<ANativeWadLevel>(ANativeWadLevel::StaticClass(),Template->GetActorTransform(),Geometry);
 // Reproduce only the actual saved source geometry state in this independent
 // fixture. The production fix supplies no heights, resources or movement.
 Level->SetSectorFloorZ(138,96);Level->SetSectorFloorZ(35,0);
 Level->SetSectorFloorZ(124,200);Level->SetSectorFloorZ(144,200);
 Level->SetSectorCeilingZ(81,290.943208f);
 TInlineComponentArray<UStaticMeshComponent*> RuntimeMeshes;Level->GetComponents(RuntimeMeshes);
 for(auto* C:RuntimeMeshes){C->RecreatePhysicsState();}
 FActorSpawnParameters Spawn;Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
 const auto Position=[&](FVector Local){return Level->GetActorTransform().TransformPosition(Local);};
 auto* Player=World->SpawnActor<ANativeWadPlayer>(Position({-958.035,968.740,221.148}),FRotator::ZeroRotator,Spawn);
 Player->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
 const FVector Before=Player->GetActorLocation();
 FFindFloorResult Actual;Player->GetCharacterMovement()->FindFloor(Before,Actual,false);
 TestTrue(TEXT("Recorded pre-fall combat pose has actual native upper-floor support"),Actual.IsWalkableFloor()&&Actual.HitResult.GetActor()==Level);
 TestEqual(TEXT("Pre-fall pose is on original source31 floor192"),Level->GetWalkingHeight(Level->FindWadSector(FVector2D(Before))),192.0);
 FVector2D Door;Level->GetSectorSurfaceHeights(81,Door);
 TestTrue(TEXT("The saved actual doorway is open and was not the retrace obstruction"),Door.X==168&&FMath::IsNearlyEqual(Door.Y,290.943208,0.001)&&Door.Y-Door.X>65);
 const FVector2D Fallen(Position({-938.760,1014.809,29.15}));
 TestFalse(TEXT("Full source and capsule segment validation rejects the observed combat fall across the 192-unit edge"),
  WadReviewGroundSegmentSafe(*Level,*Player,*Player,Fallen));
 TestTrue(TEXT("An ordinary upper-platform lateral melee step remains physically admitted"),
  WadReviewGroundSegmentSafe(*Level,*Player,*Player,FVector2D(Position({-928,968.740,0}))));
 TestEqual(TEXT("Safety validation never relocates the recorded high combat pose"),Player->GetActorLocation(),Before);
 // A following physics frame can still be on the upper floor while its
 // requested 32-unit lookahead points off the edge. Reject before the fall.
 Player->SetActorLocation(Position({-951,980,221.15}));
 const FVector2D ObservedVelocity(12.104,189.614);
 const FVector2D Continued=FVector2D(Player->GetActorLocation())+ObservedVelocity.GetSafeNormal()*32;
 TestFalse(TEXT("Existing full combat lookahead catches the observed northward direction before leaving upper support"),
  WadReviewGroundSegmentSafe(*Level,*Player,*Player,Continued));
 Player->SetActorLocation(Position({-942.100162,1002.989400,29.15}));
 TestEqual(TEXT("Recorded failed retrace is on original lower source143 floor zero"),Level->GetWalkingHeight(Level->FindWadSector(FVector2D(Player->GetActorLocation()))),0.0);
 TestTrue(TEXT("The lower source floor remains valid ordinary geometry"),
  WadReviewGroundSegmentSafe(*Level,*Player,*Player,FVector2D(Position({-938,1030,0}))));
 TestFalse(TEXT("Grounded retrace cannot invent a climb back to the upper pending waypoint"),
  WadReviewGroundSegmentSafe(*Level,*Player,*Player,FVector2D(Position({-919,950,0}))));
 FVector2D After;Level->GetSectorSurfaceHeights(81,After);
 TestEqual(TEXT("Support checks leave the actual open doorway unchanged"),After,Door);
 World->DestroyWorld(false);return true;
}
