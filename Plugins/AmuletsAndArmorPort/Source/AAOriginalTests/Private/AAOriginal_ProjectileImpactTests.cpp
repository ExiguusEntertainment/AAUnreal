#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Internationalization/Regex.h"
#include "Engine/World.h"
#include "NativeWadImpact.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalProjectileImpactSource,"AAOriginal.WAD.Combat.ProjectileImpactSource",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalProjectileImpactSource::RunTest(const FString&)
{
    FString Source;
    if(!TestTrue(TEXT("Read actual original CREDATA"),FFileHelper::LoadFileToString(Source,*(FPaths::ProjectDir()/TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Include/CREDATA.H"))))) { return false; }
    const TMap<FString,int32> Objects={{TEXT("EFX_POWER_EXPLOSION"),82},{TEXT("EFX_POISON_EXPLOSION"),83},{TEXT("EFX_ACID_EXPLOSION"),86},{TEXT("EFX_ELECTRIC_EXPLOSION"),87},{TEXT("EFX_MAGIC_EXPLOSION"),97},{TEXT("EFX_FIRE_EXPLOSION"),98}};
    for(int32 Type=4000;Type<=4020;++Type)
    {
        FRegexMatcher Match(FRegexPattern(FString::Printf(TEXT("/\\*[^*]*\\*/\\s*(%d\\s*,[^}]+)"),Type)),Source);
        if(!TestTrue(TEXT("Source projectile record exists"),Match.FindNext())) { return false; }
        TArray<FString> Fields;Match.GetCaptureGroup(1).ParseIntoArray(Fields,TEXT(","),true);
        for(auto& Field:Fields) { Field.TrimStartAndEndInline(); }
        while(!Fields.IsEmpty()&&Fields.Last().IsEmpty()) { Fields.Pop(); }
        if(!TestEqual(TEXT("Original record has 43 fields"),Fields.Num(),43)) { return false; }
        const auto Impact=GetWadProjectileImpact(Type);
        TestEqual(TEXT("Projectile impact sound matches original dieSound"),Impact.Sound,FCString::Atoi(*Fields[31]));
        TestEqual(TEXT("Projectile impact animation matches original death effect"),Impact.ObjectType,Objects.FindRef(Fields[40]));
        TestEqual(TEXT("EFX.C source Z correction"),Impact.ZOffset,Impact.ObjectType==98?-25:Impact.ObjectType==97||Impact.ObjectType==87?-20:0);
    }
    TestEqual(TEXT("Ordinary arrow never invents magic explosion"),GetWadProjectileImpact(886).ObjectType,0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalProjectileImpactAnimation,"AAOriginal.WAD.Combat.ProjectileImpactAnimation",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalProjectileImpactAnimation::RunTest(const FString&)
{
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);if(!World) { return false; }
    auto* Impact=World->SpawnActor<ANativeWadImpact>(FVector(100,200,40),FRotator::ZeroRotator);
    FWadSceneryDefinition Art;Art.FrameTicks=7;
    for(int32 I=0;I<3;++I) { Art.Frames.AddDefaulted_GetRef().Views.AddDefaulted_GetRef().Size={32,32}; }
    Impact->Configure(nullptr,Art);
    TestEqual(TEXT("Impact begins on first original frame"),Impact->GetFrame(),0);
    Impact->Tick(.11f);TestEqual(TEXT("Animation advances at original 70 Hz frame cadence"),Impact->GetFrame(),1);
    TestEqual(TEXT("Impact remains fixed at collision position independent of floor mounting"),Impact->GetActorLocation(),FVector(100,200,40));
    Impact->Tick(.1f);TestEqual(TEXT("Next frame appears before animation removal"),Impact->GetFrame(),2);
    Impact->Tick(.1f);TestTrue(TEXT("Completed impact removes itself rather than looping indefinitely"),Impact->IsActorBeingDestroyed());
    World->DestroyWorld(false);return true;
}

#include "NativeWadEncounter.h"
#include "../../AAOriginal/Private/NativeWadHudData.h"
#include "Components/BoxComponent.h"
#include "EngineUtils.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalFireImpactShrapnel,"AAOriginal.WAD.Combat.FireImpactShrapnel",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalFireImpactShrapnel::RunTest(const FString&)
{
    auto* Catalog=LoadObject<UNativeWadHudData>(nullptr,UNativeWadHudData::ObjectPath);if(!Catalog) { return false; }
    const auto Original=Catalog->ProjectileImpactArt;
    FWadSceneryDefinition Art;Art.FrameTicks=6;
    for(int32 I=0;I<8;++I) { Art.Frames.AddDefaulted_GetRef().Views.AddDefaulted_GetRef().Size={32,32}; }
    Catalog->ProjectileImpactArt.Add(98,Art);Catalog->ProjectileImpactArt.Add(85,Art);
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!World) { Catalog->ProjectileImpactArt=Original;return false; }
    auto* Wall=World->SpawnActor<AActor>();auto* Box=NewObject<UBoxComponent>(Wall);Wall->SetRootComponent(Box);
    Box->SetBoxExtent(FVector(1,100,100));Box->SetCollisionProfileName(TEXT("BlockAll"));Box->RegisterComponent();Wall->SetActorLocation(FVector(50,0,0));
    auto* Bolt=World->SpawnActor<ANativeWadBolt>();Bolt->Launch(nullptr,nullptr,FVector(1000,0,0),0);Bolt->SetSourceProjectileType(4020);Bolt->Tick(.1f);
    int32 Count=0;for(TActorIterator<ANativeWadImpact> It(World);It;++It) { ++Count; }
    TestTrue(TEXT("Real projectile hit consumes colliding projectile"),Bolt->IsActorBeingDestroyed());
    TestEqual(TEXT("Source homing fire impact emits one explosion plus exactly three flames"),Count,4);
    const FVector Velocity=ANativeWadImpact::SourceShrapnelVelocity(32767,0,0,32767,32767);
    TestTrue(TEXT("Original independent signed XY and upward Z launch"),Velocity.X>0&&Velocity.Y<0&&Velocity.Z>0);
    auto* Flame=World->SpawnActor<ANativeWadImpact>();Flame->Configure(nullptr,Art);Flame->ConfigureFlame(Velocity);
    Flame->Tick(.75f);TestFalse(TEXT("Source flame loops beyond a single eight-frame cycle"),Flame->IsActorBeingDestroyed());
    Flame->Tick(.4f);TestTrue(TEXT("Flame group expires after source eighty ticks"),Flame->IsActorBeingDestroyed());
    World->DestroyWorld(false);Catalog->ProjectileImpactArt=Original;return true;
}
