#include "Misc/AutomationTest.h"
#include "NativeWadMapHazard.h"
#include "NativeWadLevel.h"
#include "NativeWadPlayer.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Components/CapsuleComponent.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalCloudSourceArea,"AAOriginal.WAD.Gameplay.CloudSourceArea",
 EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalCloudSourceArea::RunTest(const FString&)
{
 TestTrue(TEXT("XY radius includes target footprint"),ANativeWadMapHazard::IsInSourceArea({0,0,32},15,{25,0,0},60,10));
 TestFalse(TEXT("Outside XY radius rejected"),ANativeWadMapHazard::IsInSourceArea({0,0,32},15,{26,0,0},60,10));
 TestTrue(TEXT("Vertical boundary is inclusive"),ANativeWadMapHazard::IsInSourceArea({0,0,32},15,{0,0,47},60,10));
 TestFalse(TEXT("Cloud never damages far above its source Z span"),ANativeWadMapHazard::IsInSourceArea({0,0,32},15,{0,0,48},60,10));
 return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalCloudRuntime,"AAOriginal.WAD.Gameplay.CloudRuntime",
 EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalCloudRuntime::RunTest(const FString&)
{
 UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);if(!World) { return false; }
 World->SetGameInstance(NewObject<UGameInstance>());
 World->URL=FURL(nullptr,TEXT("/Game/Maps/L30?WadCreated=1?WadHealth=10000?WadMaxHealth=10000?WadItems=?WadWorn=-1,-1,-1,-1,-1,-1"),TRAVEL_Absolute);
 auto* Level=World->SpawnActor<ANativeWadLevel>();
 auto* Player=World->SpawnActor<ANativeWadPlayer>(FVector(0,0,27),FRotator::ZeroRotator);Player->DispatchBeginPlay();
 auto* Cloud=World->SpawnActor<ANativeWadMapHazard>();
 FWadSceneryDefinition D;D.Radius=15;D.bPassable=true;D.SourceAttributes=321;
 D.Frames.AddDefaulted_GetRef().Views.AddDefaulted_GetRef().Size={32,64};
 Cloud->Configure(*Level,nullptr,D,INDEX_NONE,11,false,88);
 const int32 Before=Player->GetHealth();
 Cloud->Tick(5.0f/70.0f);
 TestEqual(TEXT("Cloud phase waits for full source update"),Player->GetHealth(),Before);
 const double Phase=Cloud->GetSourcePhase();Cloud->Destroy();
 Cloud=World->SpawnActor<ANativeWadMapHazard>();Cloud->Configure(*Level,nullptr,D,INDEX_NONE,11,false,88);
 Cloud->RestoreSourcePhase(Phase,false);
 Cloud->Tick(5.0f/70.0f);
 TestEqual(TEXT("Restored half-phase finishes Fire200 through the source player quarter bonus"),Player->GetHealth(),Before-250);
 Cloud->RestoreSourcePhase(0,true);Cloud->Tick(1);
 TestEqual(TEXT("Consumed/hidden hazard cannot deal repeated damage"),Player->GetHealth(),Before-250);
 Cloud->Destroy();
 auto* Push=World->SpawnActor<ANativeWadMapHazard>();Push->Configure(*Level,nullptr,D,INDEX_NONE,12,false,31);
 Push->Tick(0.01f);TestTrue(TEXT("Actual stationary Push collision consumes the hazard"),Push->IsConsumed());
 const bool Consumed=Push->IsConsumed();Push->Destroy();
 Push=World->SpawnActor<ANativeWadMapHazard>();Push->Configure(*Level,nullptr,D,INDEX_NONE,12,false,31);
 Push->RestoreSourcePhase(0,Consumed);Push->Tick(0.01f);
 TestTrue(TEXT("Fresh restored consumed Push remains hidden and consumed"),Push->IsConsumed()&&Push->IsHidden());
 TestEqual(TEXT("Special Push never changes hit points"),Player->GetHealth(),Before-250);
 World->DestroyWorld(false);return true;
}
