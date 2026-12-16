#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "NativeWadEncounter.h"
#include "NativeWadRules.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalLegacyColorPiercing,"AAOriginal.WAD.Combat.LegacyColorPiercing",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalLegacyColorPiercing::RunTest(const FString&)
{
    auto* Instance=NewObject<UGameInstance>(GEngine);Instance->InitializeStandalone();
    auto* World=Instance->GetWorld();if(!World){return false;}
    for(int32 Armor:{1,2})
    {
        int32 Loss[2]={};
        for(int32 Legacy=0;Legacy<2;++Legacy)
        {
            auto* Enemy=World->SpawnActor<ANativeWadGuardian>();
            FWadEncounterProfile P;P.Name=TEXT("Elymas");P.SourceType=Legacy?0:50158;
            P.MaxHealth=10000;P.ArmorClass=Armor;
            Enemy->Configure(nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,P);Enemy->ResetForGenerator();
            const int32 Before=Enemy->GetEncounterHealth();
            TestTrue(TEXT("Actual actor accepts unresisted piercing"),Enemy->TakeHit(100,nullptr,NativeWadRules::DamageFlag(NativeWadRules::EProjectileDamage::Piercing)));
            Loss[Legacy]=Before-Enemy->GetEncounterHealth();
            // CRELOGIC.C adds 2/4 percent per (2 + full-type color table).
            TestEqual(TEXT("Known source color 12 contributes independently of serialized legacy ID"),Loss[Legacy],100+(Armor==1?2:4)*14);
            TestEqual(TEXT("Legacy source ID is never rewritten to repair damage"),Enemy->GetSourceType(),Legacy?0:50158);
            Enemy->Destroy();
        }
        TestEqual(TEXT("Legacy and explicit colored actors take identical real damage"),Loss[0],Loss[1]);
    }
    Instance->Shutdown();GEngine->DestroyWorldContext(World);World->DestroyWorld(false);return true;
}
