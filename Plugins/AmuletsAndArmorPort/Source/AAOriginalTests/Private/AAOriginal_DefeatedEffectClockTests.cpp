#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NativeWadPlayer.h"
#include "NativeWadPlayerEffects.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalDefeatedEffectClock,"AAOriginal.WAD.Gameplay.DefeatedEffectClock",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalDefeatedEffectClock::RunTest(const FString&)
{
    UGameInstance* Instance=NewObject<UGameInstance>(GEngine);Instance->InitializeStandalone();
    UWorld* World=Instance->GetWorld();if(!TestNotNull(TEXT("Standalone world"),World)){return false;}
    FWadPlayerEffects Effects;
    Effects.Apply({TEXT("spell:36"),EWadTimedEffectKind::Status,NativeWadRules::NightVisionStatus,80,1.0});
    Effects.Apply({TEXT("item:805"),EWadTimedEffectKind::Flight,INDEX_NONE,1,3.0});
    const FString URL=TEXT("/Game/Maps/L30?WadCreated=1?WadClass=4?WadHealth=100?WadFood=0?WadWater=0?WadItems=309")
        +FString(TEXT("?WadOwnedEffects="))+Effects.Encode();
    World->URL=FURL(nullptr,*URL,TRAVEL_Absolute);
    auto* Player=World->SpawnActor<ANativeWadPlayer>();auto* Controller=World->SpawnActor<APlayerController>();
    if(!Player||!Controller){Instance->Shutdown();GEngine->DestroyWorldContext(World);World->DestroyWorld(false);return false;}
    World->AddController(Controller);Controller->Possess(Player);Player->DispatchBeginPlay();
    TestEqual(TEXT("Owned temporary vision restored"),Player->GetNightVisionPower(),80);
    Player->ReceiveEncounterHit(100);
    TestTrue(TEXT("Real lethal damage marks defeated"),Player->IsDefeated());
    const FVector Death=Player->GetActorLocation();
    Player->Tick(1.1f);
    TestEqual(TEXT("Source EffectUpdate expires vision while dead"),Player->GetNightVisionPower(),0);
    TestTrue(TEXT("Longer flight owner continues counting rather than disappearing"),
        Player->GetOwnedEffectRemaining(TEXT("item:805"))>1.8&&Player->GetOwnedEffectRemaining(TEXT("item:805"))<2.0);
    TestEqual(TEXT("An active flight owner cannot re-enable dead movement"),Player->GetCharacterMovement()->MovementMode,MOVE_None);
    Player->Tick(2.0f);
    TestEqual(TEXT("All temporary effects eventually expire without revival"),Player->GetOwnedEffectCount(),0);
    TestTrue(TEXT("Effect clock did not revive/move the pawn"),Player->IsDefeated()&&Player->GetActorLocation().Equals(Death));
    TestEqual(TEXT("Rune ownership survives the entire defeated wait"),Player->GetItemCount(309),1);
    Instance->Shutdown();GEngine->DestroyWorldContext(World);World->DestroyWorld(false);return true;
}
