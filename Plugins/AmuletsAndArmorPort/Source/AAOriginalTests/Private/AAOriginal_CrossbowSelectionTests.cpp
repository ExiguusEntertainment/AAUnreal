#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Components/InputComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "NativeWadPlayer.h"
#include "NativeWadEncounter.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalCrossbowSelectedAmmo,"AAOriginal.WAD.Gameplay.CrossbowSelectedAmmo",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalCrossbowSelectedAmmo::RunTest(const FString& Parameters)
{
    FString Source;const FString Root=FPaths::ProjectDir()/TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor");
    if(!FFileHelper::LoadFileToString(Source,*(Root/TEXT("Source/INVENTOR.C")))){return false;}
    TestTrue(TEXT("Source uses the banner-selected ammo pool"),Source.Contains(TEXT("bolttype=BannerGetSelectedAmmoType();")));
    TestTrue(TEXT("Source refusal is explicit and does not choose another pool"),Source.Contains(TEXT("MessageAdd(\"You are out of ammo!\")")));
    auto* Instance=NewObject<UGameInstance>(GEngine);Instance->InitializeStandalone();auto* World=Instance->GetWorld();
    if(!World){Instance->Shutdown();return false;}
    World->URL=FURL(nullptr,TEXT("/Game/Maps/L30?WadClass=5?WadCreated=1?WadRuneRules=1?WadItems=28,206,206?WadReady=0?WadAmmo=3"),TRAVEL_Absolute);
    auto* P=World->SpawnActor<ANativeWadPlayer>();auto* C=World->SpawnActor<APlayerController>();
    if(!P||!C){Instance->Shutdown();GEngine->DestroyWorldContext(World);World->DestroyWorld(false);return false;}
    World->AddController(C);C->Possess(P);P->DispatchBeginPlay();auto* Input=NewObject<UInputComponent>(P);P->SetupPlayerInputComponent(Input);
    const auto Attack=[&](){for(const auto& B:Input->KeyBindings){if(B.KeyEvent==IE_Pressed&&B.Chord==FInputChord(EKeys::LeftControl)){B.KeyDelegate.Execute(EKeys::LeftControl);return true;}}return false;};
    const auto Bolts=[&](){int32 N=0;for(TActorIterator<ANativeWadBolt> B(World);B;++B){if(!B->IsActorBeingDestroyed()){++N;}}return N;};
    TestEqual(TEXT("Fixture restores exhausted selected fire pool"),P->GetSelectedAmmo(),3);
    TestEqual(TEXT("A different normal pool is actually available"),P->GetAmmoCount(0),2);
    const int32 Existing=Bolts();const auto Items=P->GetCarriedItems();const int32 HP=P->GetHealth(),Mana=P->GetMana();
    TestTrue(TEXT("Actual ready-hand attack input is bound"),Attack());
    TestEqual(TEXT("Refusal preserves selected ammo rather than silently cycling"),P->GetSelectedAmmo(),3);
    TestTrue(TEXT("Refusal consumes no available other-family objects"),P->GetCarriedItems()==Items);
    TestEqual(TEXT("Refusal creates no projectile"),Bolts(),Existing);
    TestEqual(TEXT("Refusal preserves health"),P->GetHealth(),HP);TestEqual(TEXT("Refusal preserves mana"),P->GetMana(),Mana);
    TestEqual(TEXT("Refusal uses exact original text"),P->GetInteractionMessage(),FString(TEXT("You are out of ammo!")));
    P->SelectAmmo(0);TestEqual(TEXT("Explicit player selection changes to available ammunition"),P->GetSelectedAmmo(),0);
    TestTrue(TEXT("Fresh explicit attack uses chosen pool"),Attack());TestEqual(TEXT("Exactly one projectile is created"),Bolts(),Existing+1);
    TestEqual(TEXT("Successful attack consumes only one chosen normal bolt"),P->GetAmmoCount(0),1);
    Instance->Shutdown();GEngine->DestroyWorldContext(World);World->DestroyWorld(false);
    return true;
}
