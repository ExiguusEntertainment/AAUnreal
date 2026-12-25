#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "Internationalization/Regex.h"
#include "NativeWadEncounter.h"
#include "Engine/World.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalEvilKnightArmor,"AAOriginal.WAD.Gameplay.EvilKnightPlateArmor",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalEvilKnightArmor::RunTest(const FString& Parameters)
{
    FString Source;
    if(!TestTrue(TEXT("Read independent original creature data"),FFileHelper::LoadFileToString(Source,
        *(FPaths::ProjectDir()/TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Include/CREDATA.H"))))){return false;}
    FRegexMatcher Match(FRegexPattern(TEXT("/\\* Evil Knight \\*/\\s*4080\\s*,([^}]+)")),Source);
    if(!TestTrue(TEXT("Exact base Evil Knight source record exists"),Match.FindNext())){return false;}
    TestTrue(TEXT("Source record explicitly selects plate"),Match.GetCaptureGroup(1).Contains(TEXT("EQUIP_ARMOR_TYPE_BREASTPLATE_PLATE")));
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);if(!World){return false;}
    ON_SCOPE_EXIT{World->DestroyWorld(false);};
    auto* Knight=World->SpawnActor<ANativeWadGuardian>();if(!Knight){return false;}
    FWadEncounterProfile P;P.SourceType=4080;P.Name=TEXT("Preserved custom name");P.ArmorClass=0;P.MaxHealth=2345;P.RetreatHealth=222;
    auto Expected=P;Expected.ArmorClass=2;
    Knight->Configure(nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,P);P=Knight->GetEncounterProfile();
    TestTrue(TEXT("Only armor changes in a legacy4080 profile"),FWadEncounterProfile::StaticStruct()->CompareScriptStruct(&P,&Expected,0));
    Knight->Configure(nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,P);P=Knight->GetEncounterProfile();
    TestTrue(TEXT("Correction is idempotent"),FWadEncounterProfile::StaticStruct()->CompareScriptStruct(&P,&Expected,0));
    auto Untouched=Expected;Untouched.SourceType=0;Untouched.ArmorClass=0;auto Unrelated=Untouched;
    Knight->Configure(nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,Untouched);Untouched=Knight->GetEncounterProfile();
    TestTrue(TEXT("Unidentified actor is not guessed from armor or name"),FWadEncounterProfile::StaticStruct()->CompareScriptStruct(&Untouched,&Unrelated,0));
    P.ArmorClass=0;Knight->Configure(nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,P);Knight->RestoreEncounterHealth(1234);
    TestEqual(TEXT("Configuration corrects old serialized armor"),Knight->GetEncounterProfile().ArmorClass,2);
    TestEqual(TEXT("Actual checkpoint health survives independent restore"),Knight->GetEncounterHealth(),1234);
    Knight->TakeHit(100,nullptr,NativeWadRules::DamageFlag(NativeWadRules::EProjectileDamage::Electricity));
    TestEqual(TEXT("Plate receives source50% electrical bonus"),Knight->GetEncounterHealth(),1084);
    Knight->TakeHit(100,nullptr,NativeWadRules::DamageFlag(NativeWadRules::EProjectileDamage::Piercing));
    TestEqual(TEXT("Base full type plate receives source8% piercing bonus"),Knight->GetEncounterHealth(),976);
    Knight->ResetForGenerator();TestEqual(TEXT("Generator reuse retains plate"),Knight->GetEncounterProfile().ArmorClass,2);
    TestEqual(TEXT("Generator reuse keeps authored health"),Knight->GetEncounterHealth(),2345);
    auto* Clone=World->SpawnActor<ANativeWadGuardian>();if(!Clone){return false;}Clone->ConfigureFrom(*Knight);
    TestEqual(TEXT("Pool clone retains exact source identity"),Clone->GetSourceType(),4080);
    TestEqual(TEXT("Pool clone retains source plate"),Clone->GetEncounterProfile().ArmorClass,2);
    return true;
}
