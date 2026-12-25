#include "Misc/AutomationTest.h"
#include "NativeWadGameplayRngFixture.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "Internationalization/Regex.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NativeWadEncounter.h"
#include "NativeWadLevel.h"
#include "UObject/UnrealType.h"

#if WITH_DEV_AUTOMATION_TESTS
namespace
{
    bool BossRecord(int32 Type, TArray<FString>& Fields)
    {
        FString Text;
        if (!FFileHelper::LoadFileToString(Text, *(FPaths::ProjectDir()
            / TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Include/CREDATA.H")))) { return false; }
        FRegexMatcher Match(FRegexPattern(FString::Printf(TEXT("/\\*[^*]*\\*/\\s*(%d\\s*,[^}]+)"), Type)), Text);
        if (!Match.FindNext()) { return false; }
        Match.GetCaptureGroup(1).TrimStartAndEnd().ParseIntoArray(Fields, TEXT(","), true);
        for (auto& Field : Fields) { Field.TrimStartAndEndInline(); }
        return Fields.Num() == 43;
    }
    ANativeWadGuardian* SpawnBoss(UWorld& World, int32 Type, bool Legacy)
    {
        auto* Creature = World.SpawnActor<ANativeWadGuardian>();
        if (!Creature) { return nullptr; }
        FWadEncounterProfile Profile;
        Profile.Name = Type == 1032 ? TEXT("Exiguus") : TEXT("Elymas");
        Profile.SourceType = Legacy ? 0 : Type;
        Profile.MaxHealth = 10000;
        Profile.RetreatHealth = Type == 1032 ? 0 : 500;
        Profile.WalkSpeed = Type == 1032 ? 84.0f : 70.0f;
        Profile.RegenPerUpdate = 0;
        Profile.UpdateTicks = Type == 1032 ? 7 : 8;
        Creature->Configure(nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, Profile);
        Creature->DispatchBeginPlay();
        Creature->GetCharacterMovement()->DisableMovement();
        return Creature;
    }
    struct FCreatureCrushFixture
    {
        UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
        ANativeWadLevel* Level = nullptr;
        ANativeWadGuardian* Creature = nullptr;
        FCreatureCrushFixture()
        {
            if (!World) { return; }
            World->SetGameInstance(NewObject<UGameInstance>());
            Level = World->SpawnActor<ANativeWadLevel>();
            const auto* Property = FindFProperty<FArrayProperty>(ANativeWadLevel::StaticClass(), TEXT("Sectors"));
            if (!Level || !Property) { return; }
            auto& Sector = Property->ContainerPtrToValuePtr<TArray<FAAWadNativeSector>>(Level)->AddDefaulted_GetRef();
            Sector.RepairedBoundaryPoints = {{-100,-100},{100,-100},{100,-100},{100,100},
                {100,100},{-100,100},{-100,100},{-100,-100}};
            Sector.Floor = NewObject<UStaticMeshComponent>(Level);
            Sector.Ceiling = NewObject<UStaticMeshComponent>(Level);
            for (auto* Component : {Sector.Floor.Get(), Sector.Ceiling.Get()})
            {
                Component->SetMobility(EComponentMobility::Movable);
                Component->SetupAttachment(Level->GetRootComponent()); Component->RegisterComponent();
            }
            Sector.Ceiling->SetRelativeLocation(FVector(0,0,60));
            Level->SetSectorFloorZ(0,0);
            FActorSpawnParameters Spawn; Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            Creature = World->SpawnActor<ANativeWadGuardian>(FVector(0,0,26), FRotator::ZeroRotator, Spawn);
            if (!Creature) { return; }
            FWadEncounterProfile Profile; Profile.Name = TEXT("Declared crusher fixture");
            Profile.MaxHealth = 10000; Profile.RegenPerUpdate = 0; Profile.UpdateTicks = 7;
            Profile.RetreatHealth = 0; Profile.SpriteSize = FVector2D(30,60);
            Creature->Configure(nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,Profile);
            Creature->DispatchBeginPlay(); Creature->GetCharacterMovement()->DisableMovement();
        }
        ~FCreatureCrushFixture() { if (World) { World->DestroyWorld(false); } }
        bool Valid() const { return Level && Creature; }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalBossSourceBehavior, "AAOriginal.WAD.Gameplay.BossSourceBehavior",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAAOriginalBossSourceBehavior::RunTest(const FString&)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!World) { return false; }
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    for (const int32 Type : {1032,50158})
    {
        TArray<FString> Fields;
        if (!TestTrue(TEXT("Read the actual original boss record"), BossRecord(Type, Fields))) { return false; }
        for (const bool Legacy : {false,true})
        {
            auto* Boss = SpawnBoss(*World,Type,Legacy); if (!Boss) { return false; }
            const auto& Profile = Boss->GetEncounterProfile();
            TestEqual(TEXT("Source update period survives Configure and BeginPlay"), Profile.UpdateTicks, FCString::Atoi(*Fields[7]));
            TestEqual(TEXT("Source regeneration replaces stale imported zero"), Profile.RegenPerUpdate, FCString::Atoi(*Fields[15]));
            TestEqual(TEXT("Source hurt-health threshold"), Profile.RetreatHealth, FCString::Atoi(*Fields[21]));
            TestEqual(TEXT("Step/update source walk speed"), Profile.WalkSpeed,
                float(FCString::Atoi(*Fields[8])) * NativeWadRules::TicksPerSecond / (Profile.UpdateTicks + (Profile.UpdateTicks >> 1)));
            TestEqual(TEXT("Source creature acquisition chance includes legacy identities"), Profile.ChanceAttackCreature, FCString::Atoi(*Fields[38]));
            TestEqual(TEXT("Source continued creature attack chance"), Profile.ChanceContinueAttack, FCString::Atoi(*Fields[39]));
            TestEqual(TEXT("Original serialized source identity is preserved"), Profile.SourceType, Legacy ? 0 : Type);
            TestEqual(TEXT("Real movement cap uses restored source speed"), Boss->GetCharacterMovement()->MaxWalkSpeed, Profile.WalkSpeed);
            Boss->ResetForGenerator();
            TestEqual(TEXT("Generator reuse retains source recovery"), Boss->GetEncounterProfile().RegenPerUpdate, FCString::Atoi(*Fields[15]));
            Boss->Destroy();
        }
    }
    auto* Ordinary = SpawnBoss(*World,1032,false); if (!Ordinary) { return false; }
    FWadEncounterProfile Profile; Profile.SourceType = 1006; Profile.Name = TEXT("Exiguus"); Profile.RetreatHealth = 321;
    Ordinary->Configure(nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,Profile);
    TestEqual(TEXT("Explicit nonboss source type does not inherit Exiguus's retreat threshold"), Ordinary->GetEncounterProfile().RetreatHealth,321);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalBossRegeneration, "AAOriginal.WAD.Gameplay.BossActualRegeneration",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAAOriginalBossRegeneration::RunTest(const FString&)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game,false); if (!World) { return false; }
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    for (const bool Legacy : {false,true})
    {
        auto* Elymas = SpawnBoss(*World,50158,Legacy); if (!Elymas) { return false; }
        Elymas->RestoreEncounterHealth(9900);
        Elymas->Tick(6.0f/70.0f);
        TestEqual(TEXT("Half an ordinary source AI period cannot regenerate early"), Elymas->GetEncounterHealth(),9900);
        Elymas->Tick(6.0f/70.0f + 0.00001f);
        TestEqual(TEXT("Real Elymas update recovers two health"), Elymas->GetEncounterHealth(),9902);
        TestEqual(TEXT("Actual regeneration accounting records two"), Elymas->GetRegeneratedHealth(),2);
        Elymas->RestoreEncounterHealth(9999); Elymas->Tick(12.0f/70.0f + 0.00001f);
        TestEqual(TEXT("Regeneration clamps at original maximum"), Elymas->GetEncounterHealth(),10000);
        Elymas->RestoreEncounterHealth(0); Elymas->Tick(1.0f);
        TestTrue(TEXT("Dead Elymas cannot regenerate or resurrect"), Elymas->IsDefeated());
        Elymas->Destroy();
        auto* Exiguus = SpawnBoss(*World,1032,Legacy); if (!Exiguus) { return false; }
        Exiguus->RestoreEncounterHealth(9900); Exiguus->Tick(1.0f);
        TestEqual(TEXT("Exiguus has no invented recovery while fleeing"), Exiguus->GetEncounterHealth(),9900);
        Exiguus->Destroy();
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalBossRetreat, "AAOriginal.WAD.Gameplay.ExiguusActualRetreatBoundary",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAAOriginalBossRetreat::RunTest(const FString&)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game,false); if (!World) { return false; }
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    auto* Target = World->SpawnActor<ANativeWadGuardian>(); if (!Target) { return false; }
    Target->SetActorLocation(FVector(200,0,0)); Target->DispatchBeginPlay();
    for (const bool Legacy : {false,true})
    {
        auto* Exiguus = SpawnBoss(*World,1032,Legacy); if (!Exiguus) { return false; }
        Exiguus->SetActorLocation(FVector::ZeroVector);
        Exiguus->RestoreBerserkTarget(Target,10,Target->GetCreatureLife());
        Exiguus->Tick(0.001f);
        TestTrue(TEXT("At exact source threshold the combo fighter approaches"), Exiguus->ConsumeMovementInputVector().X>0);
        Exiguus->RestoreEncounterHealth(9999); Exiguus->Tick(0.001f);
        TestTrue(TEXT("One point below the source threshold produces real retreat input"), Exiguus->ConsumeMovementInputVector().X<0);
        Exiguus->Destroy();
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalBossCreatureTargeting, "AAOriginal.WAD.Gameplay.BossActualCreatureTargeting",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAAOriginalBossCreatureTargeting::RunTest(const FString&)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game,false); if (!World) { return false; }
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    auto* Target = World->SpawnActor<ANativeWadGuardian>(); if (!Target) { return false; }
    Target->SetActorLocation(FVector(1000,0,0)); Target->DispatchBeginPlay();
    for (const int32 Type : {1032,50158})
    {
        for (const bool Legacy : {false,true})
        {
            auto* Boss = SpawnBoss(*World,Type,Legacy); if (!Boss) { return false; }
            const auto Profile = Boss->GetEncounterProfile();
            // Declared deterministic branch fixtures; no claim about original
            // cosmetic RNG interleaving. Replay the authoritative actor AI seed.
            int32 Acquired=0, Refused=0, Continued=0, Released=0;
            for (int32 Seed=1;Seed<=64;++Seed)
            {
                Boss->RestoreBerserkTarget(nullptr,0,0);
                FRandomStream ExpectedRoll(Seed); const int32 Draw=NativeWadGameplayRngFixture::ReferenceRange(ExpectedRoll,0,65535)%100;
                if(!TestTrue(TEXT("Select actual AI stream for deterministic branch fixture"),NativeWadGameplayRngFixture::Seed(*Boss,EWadGameplayRng::AI,Seed))){return false;}
                Boss->TakeHit(1,nullptr,NativeWadRules::SpecialDamageFlag(NativeWadRules::ESpecialDamage::Berserk));
                const bool Expected=Draw<Profile.ChanceAttackCreature;
                TestEqual(TEXT("Real berserk application uses source acquisition threshold"),Boss->GetBerserkTarget()==Target,Expected);
                Acquired+=Expected;Refused+=!Expected;
                Boss->RestoreBerserkTarget(Target,0,Target->GetCreatureLife());
                if(!TestTrue(TEXT("Select actual AI stream for deterministic branch fixture"),NativeWadGameplayRngFixture::Seed(*Boss,EWadGameplayRng::AI,Seed))){return false;}
                Boss->Tick(float(Profile.UpdateTicks+(Profile.UpdateTicks>>1))/70.0f+0.00001f);
                const bool Keep=Draw<Profile.ChanceContinueAttack;
                TestEqual(TEXT("Real expired berserk uses source continuation threshold"),Boss->GetBerserkTarget()==Target,Keep);
                Continued+=Keep;Released+=!Keep;
            }
            TestTrue(TEXT("Fixtures exercised both acquisition outcomes"),Acquired>0&&Refused>0);
            TestTrue(TEXT("Fixtures exercised both continuation outcomes"),Continued>0&&Released>0);
            Boss->Destroy();
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalCreatureCrushing, "AAOriginal.WAD.Gameplay.CreatureActualCrusherDamage",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAAOriginalCreatureCrushing::RunTest(const FString&)
{
    FCreatureCrushFixture F; if (!TestTrue(TEXT("Actual native sector and creature"),F.Valid())) { return false; }
    F.Creature->Tick(10.0f/70.0f+0.00001f);
    TestEqual(TEXT("Exact source headroom does not injure NPCs"),F.Creature->GetEncounterHealth(),10000);
    F.Level->SetSectorCeilingZ(0,59);
    F.Creature->Tick(5.0f/70.0f);
    TestEqual(TEXT("NPC crushing waits for its real AI update"),F.Creature->GetEncounterHealth(),10000);
    F.Creature->Tick(5.0f/70.0f+0.00001f);
    TestEqual(TEXT("Source update interval times thirty reaches actual NPC health"),F.Creature->GetEncounterHealth(),9700);
    F.Creature->Tick(20.0f/70.0f+0.00001f);
    TestEqual(TEXT("Catch-up updates preserve source injury budget"),F.Creature->GetEncounterHealth(),9100);
    F.Creature->SetActorLocation(FVector(500,0,26)); F.Creature->Tick(10.0f/70.0f+0.00001f);
    TestEqual(TEXT("An unrelated sector cannot crush a distant actor"),F.Creature->GetEncounterHealth(),9100);
    F.Creature->SetActorLocation(FVector(0,0,26)); F.Creature->RestoreEncounterHealth(100);
    F.Creature->Tick(10.0f/70.0f+0.00001f);
    TestTrue(TEXT("Lethal crushing uses the normal defeat/treasure lifecycle"),F.Creature->IsDefeated()&&F.Creature->HasHandledDefeatTreasure());
    TestEqual(TEXT("Lethal injury returns before regeneration"),F.Creature->GetRegeneratedHealth(),0);
    TestEqual(TEXT("Defeat removes the blocking capsule"),F.Creature->GetCapsuleComponent()->GetCollisionEnabled(),ECollisionEnabled::NoCollision);
    F.Creature->Tick(1.0f); TestEqual(TEXT("A dead life is not injured or regenerated again"),F.Creature->GetEncounterHealth(),0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalCreatureCrusherTiming, "AAOriginal.WAD.Gameplay.CreatureCrusherSlowFleeTiming",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAAOriginalCreatureCrusherTiming::RunTest(const FString&)
{
    FCreatureCrushFixture F; if (!F.Valid()) { return false; }
    F.Level->SetSectorCeilingZ(0,59);
    F.Creature->RestoreControlEffects(10,0);
    F.Creature->Tick(10.0f/70.0f);
    TestEqual(TEXT("Slowed creature has no premature injury"),F.Creature->GetEncounterHealth(),10000);
    F.Creature->Tick(11.0f/70.0f+0.00001f);
    TestEqual(TEXT("Slowed source update charges 21 times 30"),F.Creature->GetEncounterHealth(),9370);
    FWadEncounterProfile Flee; Flee.Name=TEXT("Declared fleeing crusher fixture"); Flee.MaxHealth=10000;
    Flee.RetreatHealth=10000; Flee.RegenPerUpdate=0; Flee.UpdateTicks=7; Flee.SpriteSize=FVector2D(30,60);
    F.Creature->Configure(nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,Flee);
    F.Creature->ResetForGenerator(); F.Creature->RestoreEncounterHealth(9000);
    F.Creature->Tick(8.0f/70.0f+0.00001f);
    TestEqual(TEXT("Fleeing update subtracts a quarter before charging injury"),F.Creature->GetEncounterHealth(),8760);
    F.Creature->SetSpawned(false); F.Creature->Tick(1.0f);
    TestEqual(TEXT("Dormant generator members do not take crusher damage"),F.Creature->GetEncounterHealth(),8760);
    return true;
}
#endif
