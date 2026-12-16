#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/WorldSettings.h"
#include "GameFramework/GameModeBase.h"
#include "Kismet/GameplayStatics.h"
#include "NativeWadPlayer.h"
#include "NativeWadPlayerEffects.h"
#include "../../AAOriginal/Private/NativeWadEffectClock.h"
#include <limits>

namespace
{
    struct FClockWorld
    {
        UGameInstance* Instance=nullptr;UWorld* World=nullptr;ANativeWadPlayer* Player=nullptr;
        FClockWorld(const FString& Effects,bool Town)
        {
            Instance=NewObject<UGameInstance>(GEngine);Instance->InitializeStandalone();World=Instance->GetWorld();if(!World){return;}
            const FString URL=(Town?TEXT("/Game/Maps/WadTown?game=/Script/AAOriginal.NativeWadTownGameMode"):TEXT("/Game/Maps/L30"))
                +FString(TEXT("?WadCreated=1?WadClass=4?WadHealth=100?WadFood=0?WadWater=0?WadItems=309?WadOwnedEffects="))+Effects;
            World->URL=FURL(nullptr,*URL,TRAVEL_Absolute);if(Town&&!World->SetGameMode(World->URL)){return;}
            auto* Controller=World->SpawnActor<APlayerController>();Player=World->SpawnActor<ANativeWadPlayer>();
            if(!Controller||!Player){Player=nullptr;return;}World->AddController(Controller);Controller->Possess(Player);Player->DispatchBeginPlay();
        }
        ~FClockWorld(){if(Instance){Instance->Shutdown();}if(World){GEngine->DestroyWorldContext(World);World->DestroyWorld(false);}}
    };
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalTownPauseClock,"AAOriginal.WAD.Gameplay.TownPauseEffectClock",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalTownPauseClock::RunTest(const FString&)
{
    using namespace NativeWadEffectClock;
    TestEqual(TEXT("Source Town view has no effect-clock advancement"),ModeDelta(30,true,false),0.0);
    TestEqual(TEXT("Paused elapsed time never becomes effect-clock debt"),ModeDelta(30,false,true),0.0);
    TestEqual(TEXT("Negative time cannot extend an owner"),ModeDelta(-1,false,false),0.0);
    TestEqual(TEXT("Nonfinite time is refused"),ModeDelta(std::numeric_limits<double>::infinity(),false,false),0.0);
    FWadPlayerEffects Seed;Seed.Apply({TEXT("spell:36"),EWadTimedEffectKind::Status,NativeWadRules::NightVisionStatus,80,10.0});
    FClockWorld Dungeon(Seed.Encode(),false);if(!TestNotNull(TEXT("Actual controlled dungeon pawn"),Dungeon.Player)){return false;}
    Dungeon.Player->Tick(.25f);
    TestEqual(TEXT("Normal native Player.Tick advances actual timed ownership"),Dungeon.Player->GetOwnedEffectRemaining(TEXT("spell:36")),9.75);
    auto* Pauser=Dungeon.World->SpawnActor<APlayerState>();Dungeon.World->GetWorldSettings()->SetPauserPlayerState(Pauser);
    TestTrue(TEXT("Fixture uses the actual Unreal paused-world state"),UGameplayStatics::IsGamePaused(Dungeon.World));
    Dungeon.Player->Tick(30.0f);
    TestEqual(TEXT("Even an explicitly dispatched paused player tick cannot expire an owner"),Dungeon.Player->GetOwnedEffectRemaining(TEXT("spell:36")),9.75);
    Dungeon.World->GetWorldSettings()->SetPauserPlayerState(nullptr);Dungeon.Player->Tick(.25f);
    TestEqual(TEXT("First resumed tick applies its own delta with no paused catch-up"),Dungeon.Player->GetOwnedEffectRemaining(TEXT("spell:36")),9.5);
    FClockWorld Town(Dungeon.Player->GetOwnedEffects().Encode(),true);
    if(!TestNotNull(TEXT("Actual Town-mode pawn"),Town.Player)){return false;}
    TestTrue(TEXT("Real native Town game mode selects the form-only path"),Town.World->GetAuthGameMode()
        &&Town.World->GetAuthGameMode()->GetClass()->GetPathName()==TEXT("/Script/AAOriginal.NativeWadTownGameMode"));
    Town.Player->Tick(30.0f);
    TestEqual(TEXT("Town does not advance retained native timed ownership"),Town.Player->GetOwnedEffectRemaining(TEXT("spell:36")),9.5);
    TestEqual(TEXT("Town does not discard the native persistence extension"),Town.Player->GetOwnedEffectCount(),1);
    FClockWorld Return(Town.Player->GetOwnedEffects().Encode(),false);
    if(!TestNotNull(TEXT("Actual new dungeon pawn with retained travel payload"),Return.Player)){return false;}
    Return.Player->Tick(.25f);
    TestEqual(TEXT("Town travel restoration has no accumulated form-time debt"),Return.Player->GetOwnedEffectRemaining(TEXT("spell:36")),9.25);
    TestEqual(TEXT("The same source owner identity survives pause and the native Town extension"),Return.Player->GetOwnedEffectCount(),1);
    return true;
}
