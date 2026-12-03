#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/App.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "NativeWadArt.h"
#include "NativeWadEffectIcons.h"
#include "NativeWadPlayer.h"
#include "../../AAOriginal/Private/NativeWadHudData.h"
#include "../../AAOriginal/Private/NativeWadSpellFeedback.h"

namespace AAOriginalEffectIconsTests
{
    FString Art() { return FPaths::ProjectDir()/TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Resources/ArtFinal"); }
    struct FWorld
    {
        UGameInstance* Instance=NewObject<UGameInstance>(GEngine);UWorld* World=nullptr;
        ANativeWadPlayer* A=nullptr;ANativeWadPlayer* B=nullptr;double Volume=FApp::GetVolumeMultiplier();
        FWorld()
        {
            FApp::SetVolumeMultiplier(0);Instance->InitializeStandalone();World=Instance->GetWorld();if (!World) { return; }
            FWadPlayerEffects Effects;
            Effects.Apply({TEXT("spell:48"),EWadTimedEffectKind::Status,NativeWadRules::SpellShieldStatus,40,2});
            Effects.Apply({TEXT("spell:50"),EWadTimedEffectKind::Flight,INDEX_NONE,1,2});
            const FString Options=TEXT("/Game/Maps/L30?WadCreated=1?WadClass=0?WadItems=201,417,417?WadReady=0")
                TEXT("?WadJewelry=-1,1,2,-1,-1?WadFood=0?WadWater=0?WadOwnedEffects=")+Effects.Encode();
            World->URL=FURL(nullptr,*Options,TRAVEL_Absolute);
            FActorSpawnParameters Params;Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            A=World->SpawnActor<ANativeWadPlayer>(FVector(-10000,0,100),FRotator::ZeroRotator,Params);
            auto* PC=World->SpawnActor<APlayerController>();if (!A||!PC) { return; }
            World->AddController(PC);PC->Possess(A);A->DispatchBeginPlay();
            World->URL=FURL(nullptr,TEXT("/Game/Maps/L30?WadCreated=1?WadItems=?WadReady=-1?WadOwnedEffects=1"),TRAVEL_Absolute);
            B=World->SpawnActor<ANativeWadPlayer>(FVector(-20000,0,100),FRotator::ZeroRotator,Params);
            if (B) { B->DispatchBeginPlay(); }
        }
        ~FWorld() { Instance->Shutdown();if(World){GEngine->DestroyWorldContext(World);World->DestroyWorld(false);}FApp::SetVolumeMultiplier(Volume); }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalEffectIconLayout,"AAOriginal.WAD.Interface.EffectIconLayout",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalEffectIconLayout::RunTest(const FString& Parameters)
{
    using namespace NativeWadEffectIcons;
    TArray<FWadActiveEffectIcon> Owners;
    for (int32 I=0;I<8;++I) { Owners.Add({FString::FromInt(I),9,I?701:0}); }
    const int32 Available[]={9};const auto Full=Layout(Owners,false,Available),Banner=Layout(Owners,true,Available);
    TestEqual(TEXT("Distinct owners retain duplicate icons"),Full.Num(),8);
    if (Full.Num()!=8||Banner.Num()!=8) { return false; }
    TestEqual(TEXT("Original full-view lower right"),Full[0].Position,FIntPoint(289,128));
    TestEqual(TEXT("Original21px upward step"),Full[1].Position,FIntPoint(289,107));
    TestEqual(TEXT("Six source icons before next column"),Full[5].Position,FIntPoint(289,23));
    TestEqual(TEXT("Original25px left wrap"),Full[6].Position,FIntPoint(264,128));
    TestEqual(TEXT("Source205-wide view moves icon column left"),Banner[0].Position,FIntPoint(182,128));
    TestFalse(TEXT("Permanent duration0 is source shade100"),Full[0].bBright);
    TestTrue(TEXT("Long timed owner is bright"),Full[1].bBright);
    const TArray<FWadActiveEffectIcon> Large{{TEXT("large"),27,800},{TEXT("short"),39,800}};
    const int32 Varied[]={27,39};const auto ActualSizes=Layout(Large,false,Varied);
    TestEqual(TEXT("25px source icon retained at bottom even though it overlaps opening"),ActualSizes[0].Position,FIntPoint(289,128));
    TestEqual(TEXT("Source spacing stays21 independent of bitmap height"),ActualSizes[1].Position,FIntPoint(289,107));
    TArray<FWadActiveEffectIcon> Missing{{TEXT("missing"),42,1000},{TEXT("present"),9,1000}};
    TestEqual(TEXT("Missing source resource consumes no icon position"),Layout(Missing,false,Available)[0].Position,FIntPoint(289,128));
    for (int32 I=0;I<150;++I) { Owners.Add({FString::FromInt(I+8),9,800}); }
    for (const auto& Icon:Layout(Owners,false,Available))
    { TestTrue(TEXT("Native overflow clips safely to owner's3D opening"),Icon.Position.X>=4&&Icon.Position.Y>=3&&Icon.Position.Y+23<=151); }
    TestEqual(TEXT("Source picture index is type minus1"),PictureKey(41).ToString(),FString(TEXT("ICO00040")));
    TestTrue(TEXT("Unknown type cannot invent an icon"),PictureKey(42).IsNone());
    TestEqual(TEXT("Remaining continuous time uses next whole source tick"),RemainingTicks(699.1/70),700);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalEffectIconPixels,"AAOriginal.WAD.Interface.EffectIconSourcePixels",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalEffectIconPixels::RunTest(const FString& Parameters)
{
    using namespace NativeWadEffectIcons;using namespace AAOriginalEffectIconsTests;
    TArray<uint8> Shade;TArray<FColor> Palette;
    if (!FFileHelper::LoadFileToArray(Shade,*(Art()/TEXT("MDAT/PALINDEX.DAT")))||!NativeWadArt::LoadPalette(EWadArtPalette::InterfaceGame,Palette)) { return false; }
    int32 Compared=0,OpaqueBlack=0;
    for (int32 Type=1;Type<=SourceTypeCount;++Type)
    {
        TArray<uint8> Bytes;const FString File=Art()/FString::Printf(TEXT("UI/EFICONS/ICO%05d"),Type-1);
        if (!TestTrue(TEXT("All41 original finished icons exist"),FFileHelper::LoadFileToArray(Bytes,*File))) { return false; }
        for (EVariant Variant:{EVariant::Bright,EVariant::Dim,EVariant::Shadow})
        {
            TArray<FColor> Pixels;if (!TestTrue(TEXT("Strict source icon decoder"),DecodePicture(Bytes,Palette,Shade,Variant,Pixels))) { return false; }
            FIntPoint Size;if(!PictureSize(Bytes,Size)){return false;}
            const FIntPoint ExpectedSize=Type==27?FIntPoint(21,25):Type==39?FIntPoint(19,20):FIntPoint(19,21);
            TestEqual(TEXT("Exact finished source picture dimensions"),Size,ExpectedSize);
            TestEqual(TEXT("Every source-header pixel expanded"),Pixels.Num(),Size.X*Size.Y);
            for (int32 I=0;I<Size.X*Size.Y;++I)
            {
                const uint8 Original=Bytes[I+4];const int32 Row=Variant==EVariant::Dim?25:0;
                const uint8 Index=Variant==EVariant::Bright?Original:Shade[Row*256+Original];
                FColor Expected=Palette[Index];Expected.A=Original?255:0;
                if (Pixels[I]!=Expected) { AddError(TEXT("Source icon pixel mismatch"));return false; }
                OpaqueBlack+=Original&&Index==0&&Pixels[I].A==255;++Compared;
            }
        }
    }
    TestEqual(TEXT("Every bright/dim/shadow source pixel checked"),Compared,49398);
    TestTrue(TEXT("Mappedblack shadow stays opaque through original mask"),OpaqueBlack>0);
    TArray<FColor> Sentinel{FColor::Red};TArray<uint8> Bad;
    TestFalse(TEXT("Truncated source icon refused"),DecodePicture(Bad,Palette,Shade,EVariant::Bright,Sentinel));
    TestEqual(TEXT("Decoder failure leaves caller data untouched"),Sentinel[0],FColor::Red);
    FIntPoint Untouched(7,8);TestFalse(TEXT("Truncated header refused atomically"),PictureSize(Bad,Untouched));
    TestEqual(TEXT("Dimension refusal leaves caller output unchanged"),Untouched,FIntPoint(7,8));
    Bad.Init(0,4+19*21);Bad[0]=21;Bad[2]=19;Bad.Add(1);
    TestFalse(TEXT("Trailing pixel bytes refuse"),DecodePicture(Bad,Palette,Shade,EVariant::Bright,Sentinel));
    Bad.Init(0,4+22*25);Bad[0]=25;Bad[2]=22;
    TestFalse(TEXT("Unreferenced draft22x25 shape refuses"),DecodePicture(Bad,Palette,Shade,EVariant::Bright,Sentinel));
    for (int32 Tick=0;Tick<=800;++Tick)
    {
        const bool Expected=Tick>=700||(Tick%55>(700-Tick)/10);
        TestEqual(TEXT("Exact original blink/dim equation"),NativeWadSpellFeedback::IsIconBright(Tick),Expected);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalEffectIconOwners,"AAOriginal.WAD.Interface.EffectIconOwners",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalEffectIconOwners::RunTest(const FString& Parameters)
{
    using namespace AAOriginalEffectIconsTests;
    FWorld F;if (!F.A||!F.B) { return false; }
    auto Icons=F.A->GetWadEffectIcons();
    TestEqual(TEXT("Two worn rings and two distinct temporary owners"),Icons.Num(),4);
    TestEqual(TEXT("Independent character has no icons"),F.B->GetWadEffectIcons().Num(),0);
    TestEqual(TEXT("Permanent ring owners remain distinct"),Icons.FilterByPredicate([](const auto& I){return I.SourceType==9&&I.RemainingTicks==0;}).Num(),2);
    TestEqual(TEXT("Timed shield does not merge into equipment icons"),Icons.FilterByPredicate([](const auto& I){return I.SourceType==9&&I.RemainingTicks>0;}).Num(),1);
    F.A->ClickJewelrySlot(NativeWadRules::Ring1Slot);
    TestEqual(TEXT("Unready ring remains owned in the mouse hand"),F.A->GetMouseHandItem(),417);
    TestEqual(TEXT("Held object has no active effect icon"),F.A->GetWadEffectIcons().Num(),3);
    F.A->Tick(2.1f);
    TestEqual(TEXT("Actual native registry expiry removes both temporary icons"),F.A->GetWadEffectIcons().Num(),1);
    TestEqual(TEXT("Permanent surviving ring remains dim"),F.A->GetWadEffectIcons()[0].RemainingTicks,0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalEffectIconSavedArt,"AAOriginal.WAD.Import.EffectIconSavedArt",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalEffectIconSavedArt::RunTest(const FString& Parameters)
{
    using namespace NativeWadEffectIcons;using namespace AAOriginalEffectIconsTests;
    const auto* Data=static_cast<UNativeWadHudData*>(LoadObject<UObject>(nullptr,UNativeWadHudData::ObjectPath));
    if (!TestNotNull(TEXT("Saved classic catalog"),Data)) { return false; }
    TArray<uint8> Shade;TArray<FColor> Palette;
    if (!FFileHelper::LoadFileToArray(Shade,*(Art()/TEXT("MDAT/PALINDEX.DAT")))||!NativeWadArt::LoadPalette(EWadArtPalette::InterfaceGame,Palette)) { return false; }
    int32 Textures=0;
    for (int32 Type=1;Type<=SourceTypeCount;++Type)
    {
        TArray<uint8> Original;
        if (!FFileHelper::LoadFileToArray(Original,*(Art()/FString::Printf(TEXT("UI/EFICONS/ICO%05d"),Type-1)))) { return false; }
        for (EVariant Variant:{EVariant::Bright,EVariant::Dim,EVariant::Shadow})
        {
            auto* Texture=Data->Pictures.FindRef(PictureKey(Type,Variant)).Get();
            if (!TestNotNull(TEXT("Saved original icon variant after HUD import"),Texture)) { return false; }
            TArray<FColor> Expected;TArray64<uint8> Actual;FIntPoint Size;
            if (!PictureSize(Original,Size)||Texture->Source.GetSizeX()!=Size.X||Texture->Source.GetSizeY()!=Size.Y||!DecodePicture(Original,Palette,Shade,Variant,Expected)||Texture->Source.GetFormat()!=TSF_BGRA8
                ||!Texture->Source.GetMipData(Actual,0)||Actual.Num()!=Expected.Num()*sizeof(FColor)
                ||FMemory::Memcmp(Actual.GetData(),Expected.GetData(),Actual.Num())) { AddError(TEXT("Saved icon differs from original indexed source"));return false; }
            const auto* Source=NativeWadArt::GetSource(*Texture);
            TestTrue(TEXT("Source actual dimensions avoid runtime mip fallback"),Source&&Source->OriginalSize==Size);++Textures;
        }
    }
    TestEqual(TEXT("All source bright/dim/shadow variants persist"),Textures,123);return true;
}
