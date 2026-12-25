#include "Misc/AutomationTest.h"
#include "NativeWadGameplayRngFixture.h"
#include "Misc/ScopeExit.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "NativeWadPlayer.h"
#include "NativeWadRules.h"
#include "../../AAOriginal/Private/NativeWadCheckpoint.h"

namespace
{
    // STATS.C G_statsCharacterAttributes and G_statsCharacterAdvancements,
    // in original STR/SPD/MAG/ACC/STL/CON order. These are an independent
    // source reference, rather than the runtime class table under test.
    constexpr int32 SourceBases[11][6] = {
        {25,25,25,25,25,25}, {35,15,10,20,15,35}, {10,25,35,25,20,15},
        {25,20,30,20,15,20}, {15,20,35,15,20,25}, {15,30,15,25,30,15},
        {20,20,15,35,20,20}, {25,25,10,20,15,35}, {30,20,25,15,10,30},
        {30,20,10,25,20,25}, {15,30,30,20,20,15},
    };
    constexpr int32 SourceWeights[11][6] = {
        {2,2,2,2,2,2}, {3,2,1,2,1,3}, {1,2,3,3,2,1},
        {2,2,2,2,2,2}, {2,1,3,2,2,2}, {2,2,1,2,3,2},
        {2,2,2,3,1,2}, {2,2,1,2,2,3}, {3,2,2,2,1,2},
        {2,2,2,2,2,2}, {1,3,3,2,1,2},
    };

    struct FProgressionFixture
    {
        UGameInstance* Instance = nullptr;
        UWorld* World = nullptr;
        ANativeWadPlayer* Player = nullptr;
        explicit FProgressionFixture(int32 Class = NativeWadRules::PriestClass, const TCHAR* SavedOptions = nullptr)
        {
            Instance = NewObject<UGameInstance>(GEngine);
            Instance->InitializeStandalone();
            World = Instance->GetWorld();
            if (!World) { return; }
            const FString Options = SavedOptions ? FString(SavedOptions) : FString::Printf(
                TEXT("/Game/Maps/L30?WadClass=%d?WadCreated=1?WadRuneRules=1?WadFood=2000?WadWater=2000?WadReady=-1?WadItems="), Class);
            World->URL = FURL(nullptr, *Options, TRAVEL_Absolute);
            Player = World->SpawnActor<ANativeWadPlayer>();
            auto* Controller = World->SpawnActor<APlayerController>();
            if (!Player || !Controller) { return; }
            World->AddController(Controller);
            Controller->Possess(Player);
            Player->DispatchBeginPlay();
        }
        ~FProgressionFixture()
        {
            if (Instance) { Instance->Shutdown(); }
            if (World) { GEngine->DestroyWorldContext(World); World->DestroyWorld(false); }
        }
        bool Valid() const { return World && Player; }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalCharacterSourceGrowth, "AAOriginal.WAD.Gameplay.CharacterSourceGrowth",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAAOriginalCharacterSourceGrowth::RunTest(const FString& Parameters)
{
    using namespace NativeWadRules;
    for (int32 Class = 0; Class < 11; ++Class)
    {
        FProgressionFixture Fixture(Class);
        if (!Fixture.Valid()) { return false; }
        auto* Player = Fixture.Player;
        const int32 Health = Player->GetHealth();
        const int32 Mana = Player->GetMana();
        for (int32 Attribute = 0; Attribute < 6; ++Attribute)
        {
            TestEqual(TEXT("Fresh class attributes match STATS.C rather than a supplied advancement fixture"),
                Player->GetAttributes()[Attribute], SourceBases[Class][Attribute]);
        }
        Player->AwardExperience(1999);
        TestEqual(TEXT("The first source threshold is not crossed early"), Player->GetCharacterLevel(), 1);
        TestEqual(TEXT("The first source threshold remains2000"), Player->GetExperienceNeeded(), 2000);

        int32 Expected[6];
        for (int32 Attribute = 0; Attribute < 6; ++Attribute) { Expected[Attribute] = SourceBases[Class][Attribute] + 2; }
        const int32 Seed = 471 + Class;
        FRandomStream ExpectedGrowth(Seed);
        for (int32 Point = 0; Point < 6; ++Point)
        {
            // The source uses rand()%13 and <=0, so bucket0 has its deliberate
            // extra boundary value. Do not silently normalize the twelve weights.
            const int32 Roll=NativeWadGameplayRngFixture::ReferenceRange(ExpectedGrowth,0,12);
            int32 Upper = 0;
            for (int32 Attribute = 0; Attribute < 6; ++Attribute)
            {
                Upper += SourceWeights[Class][Attribute];
                if (Roll <= Upper) { ++Expected[Attribute]; break; }
            }
        }
        if(!TestTrue(TEXT("Select actual Character stream for deterministic branch fixture"),NativeWadGameplayRngFixture::Seed(*Player,EWadGameplayRng::Character,Seed))){return false;}
        Player->AwardExperience(1);
        TestEqual(TEXT("Exact threshold advances the character once"), Player->GetCharacterLevel(), 2);
        TestEqual(TEXT("Source level2 threshold is36000"), Player->GetExperienceNeeded(), 36000);
        TestEqual(TEXT("XP remains cumulative rather than being spent"), Player->GetExperience(), 2000);
        for (int32 Attribute = 0; Attribute < 6; ++Attribute)
        {
            TestEqual(TEXT("All six flat and source-weighted advancements match the original"), Player->GetAttributes()[Attribute], Expected[Attribute]);
        }
        TestEqual(TEXT("Maximum health growth uses the updated Constitution"),
            Player->GetMaxHealth(), Health + (Expected[ConstitutionAttribute] + 10) * 10);
        TestEqual(TEXT("Maximum mana growth uses the updated Magic"),
            Player->GetMaxMana(), Mana + (Expected[MagicAttribute] + 10) * 10);
        TestEqual(TEXT("Level gain does not grant free current health"), Player->GetHealth(), Health);
        TestEqual(TEXT("Level gain does not grant free current mana"), Player->GetMana(), Mana);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalCharacterSignedExperience, "AAOriginal.WAD.Gameplay.CharacterSignedExperience",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAAOriginalCharacterSignedExperience::RunTest(const FString& Parameters)
{
    FProgressionFixture Fixture;
    if (!Fixture.Valid()) { return false; }
    auto* Player = Fixture.Player;
    Player->AwardExperience(500000);
    TestEqual(TEXT("One source grant can cross multiple cumulative thresholds"), Player->GetCharacterLevel(), 7);
    TestEqual(TEXT("The next source threshold after six gains is701000"), Player->GetExperienceNeeded(), 701000);
    const TArray<int32> Attributes(Player->GetAttributes());
    const int32 MaxHealth = Player->GetMaxHealth();
    const int32 MaxMana = Player->GetMaxMana();
    Player->AwardExperience(-1);
    TestEqual(TEXT("Signed source loss is applied"), Player->GetExperience(), 499999);
    Player->AwardExperience(MIN_int32);
    TestEqual(TEXT("The largest signed loss safely clips at zero"), Player->GetExperience(), 0);
    TestEqual(TEXT("Experience loss never removes earned levels"), Player->GetCharacterLevel(), 7);
    TestEqual(TEXT("Experience loss retains the already earned threshold"), Player->GetExperienceNeeded(), 701000);
    TestEqual(TEXT("Experience loss does not recalculate maximum health"), Player->GetMaxHealth(), MaxHealth);
    TestEqual(TEXT("Experience loss does not recalculate maximum mana"), Player->GetMaxMana(), MaxMana);
    for (int32 Attribute = 0; Attribute < Attributes.Num(); ++Attribute)
    { TestEqual(TEXT("Experience loss retains earned attributes"), Player->GetAttributes()[Attribute], Attributes[Attribute]); }

    FProgressionFixture Pending(NativeWadRules::PriestClass,
        TEXT("/Game/Maps/L30?WadClass=4?WadCreated=1?WadRuneRules=1?WadLevel=1?WadXP=2000?WadNextXP=2000?WadItems=?WadReady=-1"));
    if (!Pending.Valid()) { return false; }
    Pending.Player->AwardExperience(0);
    TestEqual(TEXT("A zero source XP change cannot manufacture an advancement"), Pending.Player->GetCharacterLevel(), 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalCharacterProgressionCapsRestart, "AAOriginal.WAD.Gameplay.CharacterProgressionCapsRestart",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAAOriginalCharacterProgressionCapsRestart::RunTest(const FString& Parameters)
{
    FProgressionFixture Fixture(NativeWadRules::PriestClass,
        TEXT("/Game/Maps/L30?WadClass=4?WadCreated=1?WadRuneRules=1?WadLevel=2?WadXP=35999?WadNextXP=36000")
        TEXT("?WadAttributes=99,99,99,99,99,99?WadMaxHealth=29990?WadMaxMana=29990?WadHealth=1234?WadMana=2345")
        TEXT("?WadFood=2000?WadWater=2000?WadItems=?WadReady=-1"));
    if (!Fixture.Valid()) { return false; }
    auto* Player = Fixture.Player;
    Player->AwardExperience(1);
    TestEqual(TEXT("The next cumulative source threshold is95000"), Player->GetExperienceNeeded(), 95000);
    for (const int32 Attribute : Player->GetAttributes()) { TestEqual(TEXT("Permanent attributes clip at100"), Attribute, 100); }
    TestEqual(TEXT("Maximum health clips at30000"), Player->GetMaxHealth(), 30000);
    TestEqual(TEXT("Maximum mana clips at30000"), Player->GetMaxMana(), 30000);
    TestEqual(TEXT("Clipping maxima still does not heal the player"), Player->GetHealth(), 1234);
    TestEqual(TEXT("Clipping maxima still does not refill mana"), Player->GetMana(), 2345);
    const FURL TownURL(nullptr, TEXT("/Game/Maps/WadTown?game=/Script/AAOriginal.NativeWadTownGameMode"), TRAVEL_Absolute);
    if (!Fixture.World->SetGameMode(TownURL)) { return false; }
    const FString Slot = TEXT("NativeProgression-") + FGuid::NewGuid().ToString(EGuidFormats::Digits);
    ON_SCOPE_EXIT { UGameplayStatics::DeleteGameInSlot(Slot,0); };
    if (!TestTrue(TEXT("The production checkpoint writer accepts the character"), Player->SaveWadCheckpoint(Slot))) { return false; }
    auto* Save = Cast<UNativeWadCheckpoint>(UGameplayStatics::LoadGameFromSlot(Slot,0));
    if (!TestNotNull(TEXT("The production progression snapshot reopens"), Save)) { return false; }
    const FString Options = Save->LevelPackage + TEXT("?") + Save->PlayerOptions;
    FProgressionFixture Restored(NativeWadRules::PriestClass, *Options);
    if (!Restored.Valid()) { return false; }
    TestEqual(TEXT("A fresh actor restores the earned level"), Restored.Player->GetCharacterLevel(), 3);
    TestEqual(TEXT("A fresh actor restores exact cumulative XP"), Restored.Player->GetExperience(), 36000);
    TestEqual(TEXT("A fresh actor restores the next threshold"), Restored.Player->GetExperienceNeeded(), 95000);
    TestEqual(TEXT("A fresh actor restores the capped maximum health"), Restored.Player->GetMaxHealth(), 30000);
    TestEqual(TEXT("A fresh actor restores the capped maximum mana"), Restored.Player->GetMaxMana(), 30000);
    for (const int32 Attribute : Restored.Player->GetAttributes()) { TestEqual(TEXT("Saved attributes remain capped100"), Attribute, 100); }
    Restored.Player->AwardExperience(-36000);
    TestEqual(TEXT("A restored character still follows signed source XP loss"), Restored.Player->GetExperience(), 0);
    TestEqual(TEXT("Restored level does not regress on XP loss"), Restored.Player->GetCharacterLevel(), 3);
    return true;
}
