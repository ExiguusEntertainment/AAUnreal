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

#include "NativeWadArt.h"
#include "NativeWadScript.h"
#include "NativeWadPlayer.h"
#include "Engine/Texture2D.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "GameFramework/PlayerController.h"
#include "Engine/Engine.h"
#include "Misc/DefaultValueHelper.h"
#include "Sound/SoundWaveProcedural.h"
#include "UObject/UObjectIterator.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalSavedImpactArt,"AAOriginal.WAD.Combat.SavedImpactArtAndPCM",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalSavedImpactArt::RunTest(const FString&)
{
    const auto* Catalog=LoadObject<UNativeWadHudData>(nullptr,UNativeWadHudData::ObjectPath);if(!TestNotNull(TEXT("Actual saved impact catalog"),Catalog)){return false;}
    const FString Base=FPaths::ProjectDir()/TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor");
    const TMap<int32,FString> Families={{82,TEXT("EFXA")},{83,TEXT("EFXB")},{85,TEXT("EFXD")},{86,TEXT("EFXE")},{87,TEXT("EFXF")},{97,TEXT("EFXN")},{98,TEXT("EFXO")}};
    int32 Frames=0,Views=0;
    for(const auto& Family:Families)
    {
        const auto* Art=Catalog->ProjectileImpactArt.Find(Family.Key);if(!TestNotNull(TEXT("Saved source effect family"),Art)){return false;}
        const FString Dir=Base/TEXT("Resources/ArtFinal/OBJS")/Family.Value;
        TArray<FString> Lines;TArray<int32> Values;
        if(!FFileHelper::LoadFileToStringArray(Lines,*(Dir/(Family.Value+TEXT(".INF"))))){return false;}
        for(auto Line:Lines){int32 Comment=Line.Find(TEXT(";"));if(Comment!=INDEX_NONE){Line=Line.Left(Comment);}Line.TrimStartAndEndInline();if(Line.IsEmpty()){continue;}int32 Value;if(!FDefaultValueHelper::ParseInt(Line,Value)){return false;}Values.Add(Value);}
        if(Values.Num()<12){return false;}
        TestEqual(TEXT("Saved frame cadence equals original INF"),Art->FrameTicks,Values[9]);
        if(!TestEqual(TEXT("Saved frame count equals original INF"),Art->Frames.Num(),Values[8])){return false;}
        TestEqual(TEXT("Saved original attributes retained"),int32(Art->SourceAttributes),Values[2]);
        TMap<int32,FString> Pictures;
        if(!FFileHelper::LoadFileToStringArray(Lines,*(Dir/(Family.Value+TEXT(".FL"))))){return false;}
        for(const auto& Line:Lines)
        {
            TArray<FString> Words;Line.ParseIntoArrayWS(Words);
            if(Words.Num()>=2&&FPaths::GetExtension(Words[0]).Equals(TEXT("CPC"),ESearchCase::IgnoreCase)&&Words[1].IsNumeric())
            {Pictures.Add(FCString::Atoi(*Words[1]),Words[0].ToUpper());}
        }
        int32 PictureOffset=12+4*Values[8];
        for(int32 Frame=0;Frame<Art->Frames.Num();++Frame)
        {
            ++Frames;if(!Values.IsValidIndex(12+4*Frame)||!TestEqual(TEXT("Every original frame view count retained"),Art->Frames[Frame].Views.Num(),Values[12+4*Frame])){return false;}
            for(const auto& View:Art->Frames[Frame].Views)
            {
                if(!Values.IsValidIndex(PictureOffset)){AddError(TEXT("Source INF frame picture list is truncated"));return false;}
                const int32 SignedPicture=Values[PictureOffset++];
                const auto* OriginalFile=Pictures.Find(FMath::Abs(SignedPicture));
                if(!TestNotNull(TEXT("Original INF picture ID resolves through its actual FL file"),OriginalFile)){return false;}
                ++Views;auto* Texture=View.Material?NativeWadArt::PickingTexture(*View.Material):nullptr;
                if(!TestNotNull(TEXT("Actual effect material resolves its saved source texture"),Texture)){return false;}
                const auto* Provenance=NativeWadArt::GetSource(*Texture);if(!TestNotNull(TEXT("Saved GameWorld provenance"),Provenance)){return false;}
                TestTrue(TEXT("World sprite palette and encoding are retained"),Provenance->Palette==EWadArtPalette::WorldStandard&&Provenance->Encoding==EWadArtEncoding::Sprite);
                TestEqual(TEXT("Frame view dimensions equal actual source provenance"),View.Size,Provenance->OriginalSize);
                TestEqual(TEXT("Every saved frame/view preserves exact original INF to FL picture ordering"),Provenance->ResourcePath,TEXT("OBJS/")+Family.Value+TEXT("/")+*OriginalFile);
                TestEqual(TEXT("Every saved view preserves signed original picture mirroring"),View.bMirrored,SignedPicture<0);
                TArray<uint8> Bytes;FWadIndexedMipChain Decoded;
                if(!FFileHelper::LoadFileToArray(Bytes,*(Base/TEXT("Resources/ArtFinal")/Provenance->ResourcePath))||!NativeWadArt::DecodeSpriteIndices(Bytes,Decoded)){return false;}
                TestEqual(TEXT("Actual source CPC dimensions"),View.Size,Decoded.OriginalSize);
                TestEqual(TEXT("Saved frame identifies exact original CPC bytes"),Provenance->SourceSHA1,NativeWadArt::SHA1(Bytes));
            }
        }
    }
    TSet<int32> Ids;for(int32 Id=9100;Id<=9113;++Id){Ids.Add(Id);}TMap<int32,FWadSoundSample> Source;
    if(!ImportWadSoundSamples(Base/TEXT("Exe/SOUNDS.RES"),Ids,Source,*GLog)){return false;}
    for(int32 Id:Ids){const auto* Saved=Catalog->SpellFeedbackSounds.Find(Id);if(!TestNotNull(TEXT("Saved original projectile death sample"),Saved)){return false;}TestTrue(TEXT("Saved death PCM matches original archive exactly"),!Saved->UnsignedSamples.IsEmpty()&&Saved->UnsignedSamples==Source.FindChecked(Id).UnsignedSamples);}
    AddInfo(FString::Printf(TEXT("Validated 7 saved families, %d frames, %d views, and 14 original PCM samples."),Frames,Views));return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalActualImpactCollisions,"AAOriginal.WAD.Combat.AllProjectileImpactCollisions",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalActualImpactCollisions::RunTest(const FString&)
{
    const auto* Catalog=LoadObject<UNativeWadHudData>(nullptr,UNativeWadHudData::ObjectPath);if(!Catalog){return false;}
    auto* Instance=NewObject<UGameInstance>(GEngine);Instance->InitializeStandalone();auto* World=Instance->GetWorld();if(!World){Instance->Shutdown();return false;}
    auto* Player=World->SpawnActor<ANativeWadPlayer>(FVector(-500,0,0),FRotator::ZeroRotator);auto* Controller=World->SpawnActor<APlayerController>();World->AddController(Controller);Controller->Possess(Player);
    auto* Wall=World->SpawnActor<AActor>();auto* Box=NewObject<UBoxComponent>(Wall);Wall->SetRootComponent(Box);Box->SetBoxExtent(FVector(1,100,100));Box->SetCollisionProfileName(TEXT("BlockAll"));Box->RegisterComponent();Wall->SetActorLocation(FVector(50,0,0));
    const auto Sounds=[](){int32 Count=0;for(TObjectIterator<USoundWaveProcedural> I;I;++I){if(!I->HasAnyFlags(RF_ClassDefaultObject)){++Count;}}return Count;};
    auto* Plane=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane"));
    for(int32 Type=4000;Type<=4020;++Type)
    {
        const auto Mapping=GetWadProjectileImpact(Type);const auto* Art=Catalog->ProjectileImpactArt.Find(Mapping.ObjectType);if(!Art||Art->Frames.IsEmpty()){AddError(TEXT("Saved impact art missing"));break;}
        const int32 Before=Sounds();auto* Bolt=World->SpawnActor<ANativeWadBolt>();Bolt->Launch(Plane,Art->Frames[0].Views[0].Material,FVector(1000,0,0),0);Bolt->SetSourceProjectileType(Type);Bolt->Tick(.1f);
        TestTrue(TEXT("Actual wall collision consumes projectile"),Bolt->IsActorBeingDestroyed());TestEqual(TEXT("Actual impact queues exactly one source death PCM"),Sounds()-Before,1);
        int32 Count=0,Explosions=0;TArray<ANativeWadImpact*> Impacts;
        for(TActorIterator<ANativeWadImpact> I(World);I;++I)
        {
            if(I->IsActorBeingDestroyed()){continue;}++Count;Impacts.Add(*I);auto* Sprite=I->FindComponentByClass<UStaticMeshComponent>();
            if(Sprite&&Sprite->GetMaterial(0)==Art->Frames[0].Views[0].Material)
            {++Explosions;TestEqual(TEXT("Collision impact applies original Z offset"),I->GetActorLocation().Z,double(Mapping.ZOffset));TestEqual(TEXT("Actual saved first frame bound"),I->GetFrame(),0);}
        }
        TestEqual(TEXT("Exactly one original explosion"),Explosions,1);TestEqual(TEXT("Only fire adds three native flames"),Count,Mapping.ObjectType==98?4:1);
        for(auto* Impact:Impacts){Impact->Destroy();}
    }
    Instance->Shutdown();GEngine->DestroyWorldContext(World);World->DestroyWorld(false);return true;
}
