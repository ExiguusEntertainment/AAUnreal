#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "Internationalization/Regex.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Misc/App.h"
#include "NativeWadEncounter.h"
#include "NativeWadPlayer.h"

#if WITH_DEV_AUTOMATION_TESTS
namespace
{
    bool BossSourceMasks(int32 Type, uint8& Melee, uint8& Resistance)
    {
        using namespace NativeWadRules;
        FString Source;
        if (!FFileHelper::LoadFileToString(Source, *(FPaths::ProjectDir()
            / TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Include/CREDATA.H")))) { return false; }
        FRegexMatcher Record(FRegexPattern(FString::Printf(TEXT("/\\*[^*]*\\*/\\s*(%d\\s*,[^}]+)"), Type)), Source);
        if (!Record.FindNext()) { return false; }
        TArray<FString> Fields;
        Record.GetCaptureGroup(1).TrimStartAndEnd().ParseIntoArray(Fields, TEXT(","), true);
        if (Fields.Num() != 43) { return false; }
        const TMap<FString,uint8> Symbols = {
            {TEXT("CRELOGIC_DFT_DAMAGE_TYPE"), NormalDamage}, {TEXT("CRELOGIC_DFT_DAMAGE_RESIST"), 0},
            {TEXT("EFFECT_DAMAGE_NORMAL"), NormalDamage},
            {TEXT("EFFECT_DAMAGE_FIRE"), DamageFlag(EProjectileDamage::Fire)},
            {TEXT("EFFECT_DAMAGE_ELECTRICITY"), DamageFlag(EProjectileDamage::Electricity)},
            {TEXT("EFFECT_DAMAGE_POISON"), DamageFlag(EProjectileDamage::Poison)},
            {TEXT("EFFECT_DAMAGE_PIERCING"), DamageFlag(EProjectileDamage::Piercing)},
            {TEXT("EFFECT_DAMAGE_MANA_DRAIN"), DamageFlag(EProjectileDamage::ManaDrain)}};
        const auto Decode = [&](FString Field, uint8& Mask)
        {
            TArray<FString> Parts; Field.ParseIntoArray(Parts, TEXT("|"), true); Mask = 0;
            for (FString Part : Parts)
            {
                Part.TrimStartAndEndInline(); const auto* Bit = Symbols.Find(Part);
                if (!Bit) { return false; } Mask |= *Bit;
            }
            return !Parts.IsEmpty();
        };
        return Decode(Fields[17], Melee) && Decode(Fields[20], Resistance);
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalBossSourceMasks, "AAOriginal.WAD.Gameplay.BossSourceCombatMasks",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAAOriginalBossSourceMasks::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!World) { return false; }
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    for (const int32 Type : {1032, 1025, 50158})
    {
        uint8 Melee = 0, Resistance = 0;
        if (!TestTrue(TEXT("Read actual original CREDATA damage/resistance expressions"), BossSourceMasks(Type, Melee, Resistance))) { return false; }
        for (const bool Legacy : {false, true})
        {
            if (Legacy && Type == 1025) { continue; }
            FWadEncounterProfile P; P.SourceType = Legacy ? 0 : Type;
            P.Name = Type == 1032 ? TEXT("Exiguus") : Type == 50158 ? TEXT("Elymas") : TEXT("Electric Skeleton");
            auto* Actor = World->SpawnActor<ANativeWadGuardian>(); if (!Actor) { return false; }
            Actor->Configure(nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, P);
            const auto& Applied = Actor->GetEncounterProfile();
            TestEqual(TEXT("Melee matches original expression, including legacy named bosses"), Applied.MeleeDamageMask, Melee);
            TestEqual(TEXT("Resistances match original expression"), Applied.ResistanceMask, Resistance);
            TestEqual(TEXT("Combat correction does not rewrite serialized identity"), Applied.SourceType, Legacy ? 0 : Type);
            Actor->DispatchBeginPlay();
            TestEqual(TEXT("BeginPlay reapplies the same exact melee rule"), Actor->GetEncounterProfile().MeleeDamageMask, Melee);
            Actor->Destroy();
        }
    }
    FWadEncounterProfile Ordinary; Ordinary.SourceType = 1006; Ordinary.Name = TEXT("Elymas");
    auto* Actor = World->SpawnActor<ANativeWadGuardian>(); if (!Actor) { return false; }
    Actor->Configure(nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, Ordinary);
    TestEqual(TEXT("Explicit Orange Wizard identity takes priority over a boss-like name"), Actor->GetEncounterProfile().MeleeDamageMask,
        uint8(NativeWadRules::NormalDamage | NativeWadRules::DamageFlag(NativeWadRules::EProjectileDamage::Fire)));
    FWadEncounterProfile Knight; Knight.SourceType = 1033; Knight.Name = TEXT("Skeleton Knight");
    Actor->Configure(nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, Knight);
    TestEqual(TEXT("Ordinary Skeleton Knight keeps only its original poison resistance"), Actor->GetEncounterProfile().ResistanceMask,
        NativeWadRules::DamageFlag(NativeWadRules::EProjectileDamage::Poison));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalBossTypedResistance, "AAOriginal.WAD.Gameplay.BossActualTypedResistance",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAAOriginalBossTypedResistance::RunTest(const FString& Parameters)
{
    using namespace NativeWadRules;
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Create actual creature test world"), World)) { return false; }
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    for (const int32 Type : {1032, 1025, 50158})
    {
        for (const bool Legacy : {false, true})
        {
            if (Legacy && Type == 1025) { continue; }
            auto* Actor = World->SpawnActor<ANativeWadGuardian>();
            if (!Actor) { return false; }
            FWadEncounterProfile P; P.SourceType = Legacy ? 0 : Type; P.MaxHealth = 10000;
            P.Name = Type == 1032 ? TEXT("Exiguus") : Type == 50158 ? TEXT("Elymas") : TEXT("Electric Skeleton");
            Actor->Configure(nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, P); Actor->DispatchBeginPlay();
            uint8 Melee = 0, Resistance = 0; if (!BossSourceMasks(Type, Melee, Resistance)) { return false; }
            for (const auto Element : {EProjectileDamage::Fire, EProjectileDamage::Electricity, EProjectileDamage::Poison})
            {
                if (!(Resistance & DamageFlag(Element))) { continue; }
                const int32 HP = Actor->GetEncounterHealth();
                TestFalse(TEXT("Actual actor rejects fully resisted damage"), Actor->TakeHit(100, nullptr, DamageFlag(Element)));
                TestEqual(TEXT("Resisted damage preserves actual health"), Actor->GetEncounterHealth(), HP);
                TestEqual(TEXT("Resisted poison cannot install poison buildup"), Actor->GetPoisonLevel(), 0);
            }
            const int32 HP = Actor->GetEncounterHealth();
            TestTrue(TEXT("Normal melee remains a valid earned-player counter"), Actor->TakeHit(100));
            TestEqual(TEXT("Normal hit reaches real creature health"), Actor->GetEncounterHealth(), HP - 100);
            Actor->ResetForGenerator();
            TestEqual(TEXT("Generator reuse preserves corrected resistance rules"), Actor->GetEncounterProfile().ResistanceMask, Resistance);
            Actor->Destroy();
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalBossIncomingDamage, "AAOriginal.WAD.Gameplay.BossIncomingPriestPaladinDamage",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAAOriginalBossIncomingDamage::RunTest(const FString& Parameters)
{
    using namespace NativeWadRules;
    const double Volume = FApp::GetVolumeMultiplier(); FApp::SetVolumeMultiplier(0.0);
    ON_SCOPE_EXIT { FApp::SetVolumeMultiplier(Volume); };
    for (const int32 Class : {PriestClass, PaladinClass})
    {
        auto* Instance = NewObject<UGameInstance>(GEngine); Instance->InitializeStandalone();
        UWorld* World = Instance->GetWorld();
        if (!World) { Instance->Shutdown(); return false; }
        ON_SCOPE_EXIT { Instance->Shutdown(); GEngine->DestroyWorldContext(World); World->DestroyWorld(false); };
        World->URL = FURL(nullptr, *FString::Printf(TEXT("/Game/Maps/L12?WadCreated=1?WadClass=%d?WadHealth=5000?WadMaxHealth=5000?WadMana=5000?WadMaxMana=5000?WadItems=?WadReady=-1"), Class), TRAVEL_Absolute);
        auto* Player = World->SpawnActor<ANativeWadPlayer>(); if (!Player) { return false; }
        Player->DispatchBeginPlay();
        auto* Enemy = World->SpawnActor<ANativeWadGuardian>(); if (!Enemy) { return false; }
        FWadEncounterProfile Exiguus; Exiguus.Name = TEXT("Exiguus");
        Enemy->Configure(nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, Exiguus);
        const int32 Before = Player->GetMana(), HP = Player->GetHealth();
        // Controlled fixture, not earned campaign progress: exercise the same
        // production damage entry point used by the creature's melee resolution.
        Player->ReceiveTypedHit(400, Enemy->GetEncounterProfile().MeleeDamageMask);
        TestEqual(TEXT("Actual incoming Exiguus melee drains Priest/Paladin mana"), Player->GetMana(), Before - 400);
        TestTrue(TEXT("The same mixed melee also injures the actual player"), Player->GetHealth() < HP);
        FWadEncounterProfile Elymas; Elymas.Name = TEXT("Elymas");
        Enemy->Configure(nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, Elymas);
        const int32 Mana = Player->GetMana(), Health = Player->GetHealth();
        Player->ReceiveTypedHit(100, Enemy->GetEncounterProfile().MeleeDamageMask);
        TestEqual(TEXT("Unresisted Elymas piercing bypasses armor in the actual player path"), Player->GetHealth(), Health - 100);
        TestEqual(TEXT("Elymas melee does not acquire an invented mana-drain component"), Player->GetMana(), Mana);
    }
    return true;
}
#endif
