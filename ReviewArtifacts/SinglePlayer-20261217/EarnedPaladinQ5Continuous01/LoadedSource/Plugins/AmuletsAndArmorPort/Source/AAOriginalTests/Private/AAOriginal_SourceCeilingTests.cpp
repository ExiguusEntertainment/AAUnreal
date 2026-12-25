#include "Misc/AutomationTest.h"
#include "NativeWadLevel.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "UObject/UnrealType.h"
#include "NativeWadPlayer.h"
#include "../../AAOriginal/Private/NativeWadMovement.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalSourceCeilingLimit,"AAOriginal.WAD.Gameplay.SourceCeilingLimit",
 EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalSourceCeilingLimit::RunTest(const FString&)
{
 auto* World=UWorld::CreateWorld(EWorldType::Game,false);
 if(!World) { return false; }
 auto* Level=World->SpawnActor<ANativeWadLevel>();
 const auto* Property=FindFProperty<FArrayProperty>(ANativeWadLevel::StaticClass(),TEXT("Sectors"));
 auto& Sectors=*Property->ContainerPtrToValuePtr<TArray<FAAWadNativeSector>>(Level);
 auto& Sector=Sectors.AddDefaulted_GetRef();
 Sector.RepairedBoundaryPoints={{-100,-100},{100,-100},{100,-100},{100,100},{100,100},{-100,100},{-100,100},{-100,-100}};
 Sector.Floor=NewObject<UStaticMeshComponent>(Level);Sector.Ceiling=NewObject<UStaticMeshComponent>(Level);
 Sector.Floor->SetupAttachment(Level->GetRootComponent());Sector.Floor->RegisterComponent();
 Sector.Ceiling->SetupAttachment(Level->GetRootComponent());Sector.Ceiling->SetRelativeLocation(FVector(0,0,200));Sector.Ceiling->RegisterComponent();
 Level->SetSectorFloorZ(0,0);
 Level->SourceCeilingLimits.Add(0,80);
 TestEqual(TEXT("Virtual ceiling limits movement below rendered ceiling"),Level->GetSourceMovementCeiling(0),80.0);
 Level->SetSectorFloorZ(0,20);
 TestEqual(TEXT("Imported limit is absolute and does not follow moving floor"),Level->GetSourceMovementCeiling(0),80.0);
 auto* Player=World->SpawnActor<ANativeWadPlayer>(FVector(0,0,70),FRotator::ZeroRotator);
 FVector Velocity(30,0,100);
 TestTrue(TEXT("Runtime movement constrains original 60-unit player head"),NativeWadMovementRules::ConstrainVirtualCeiling(*Player,*Level,FVector(0,0,47),Velocity));
 TestEqual(TEXT("Player feet stop at virtual limit minus original object height"),Player->GetActorLocation().Z,47.0);
 TestEqual(TEXT("Virtual limit stops only upward velocity"),Velocity,FVector(30,0,0));
 TestFalse(TEXT("Exact source head contact is permitted"),NativeWadMovementRules::ConstrainVirtualCeiling(*Player,*Level,Player->GetActorLocation(),Velocity));
 Level->SetSectorCeilingZ(0,60);
 TestEqual(TEXT("Lower real ceiling still blocks first"),Level->GetSourceMovementCeiling(0),60.0);
 FVector2D Heights;Level->GetSectorSurfaceHeights(0,Heights);
 TestEqual(TEXT("Virtual limit does not replace raw crusher ceiling"),Heights.Y,60.0);
 World->DestroyWorld(false);return true;
}
