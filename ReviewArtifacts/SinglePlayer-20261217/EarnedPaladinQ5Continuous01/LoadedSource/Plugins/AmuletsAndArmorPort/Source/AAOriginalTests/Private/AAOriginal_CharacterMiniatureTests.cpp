#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Engine/DataAsset.h"
#include "Engine/Texture2D.h"
#include "NativeWadArt.h"
#include "../../AAOriginal/Private/NativeWadCharacterMiniature.h"
#include "../../AAOriginal/Private/NativeWadCharacterMiniatureEditor.h"
#include "../../AAOriginal/Private/NativeWadCharacters.h"
#include "../../AAOriginal/Private/NativeWadTown.h"
#include "NativeWadRules.h"

namespace AAOriginalCharacterMiniatureTests
{
    const TCHAR* CatalogPath=TEXT("/Game/Maps/WadTown_Assets/Town/TownData.TownData");
    UNativeWadTownData* Catalog()
    {
        // TownData is an internal reflected class; avoid a new exported class API
        // solely for a fixture while still checking its exact reflected identity.
        UObject* Object=StaticLoadObject(UDataAsset::StaticClass(),nullptr,CatalogPath);
        return Object&&Object->GetClass()->GetFName()==TEXT("NativeWadTownData")?static_cast<UNativeWadTownData*>(Object):nullptr;
    }
    FString Art(){return FPaths::ProjectDir()/TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Resources/ArtFinal");}
    bool ReferencePixels(const FString& Picture,int32 Color,TArray<FColor>& Pixels)
    {
        TArray<uint8> Bytes,Table;TArray<FColor> Palette;
        if(!FFileHelper::LoadFileToArray(Bytes,*(Art()/TEXT("OBJS")/Picture))||Bytes.Num()<260
            ||!NativeWadArt::LoadPalette(EWadArtPalette::InterfaceGame,Palette)){return false;}
        if(Color!=0&&(!FFileHelper::LoadFileToArray(Table,*(Art()/FString::Printf(TEXT("COLORIZE/COLORT%02d"),Color)))||Table.Num()!=256)){return false;}
        const int32 H=Bytes[0]+256*Bytes[1],W=Bytes[2]+256*Bytes[3];if(H!=64||W!=64){return false;}
        Pixels.Init(FColor(0,0,0,0),W*H);
        for(int32 X=0;X<W;++X)
        {
            const auto* Column=Bytes.GetData()+4+4*X;
            const int32 Top=Column[2],Bottom=Column[3],Start=Column[0]+256*Column[1];
            if(Top==255&&Bottom==255){continue;}
            if(Top>Bottom||Bottom>=H||Start<4+4*W||Start+Bottom-Top>=Bytes.Num()){return false;}
            for(int32 Y=Top;Y<=Bottom;++Y)
            {
                const uint8 Index=Bytes[Start+Y-Top];
                if(Index){Pixels[Y*W+X]=Palette[Color==0?Index:Table[Index]];}
            }
        }
        return true;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalCharacterMiniatureSource,"AAOriginal.WAD.Characters.MiniatureSource",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalCharacterMiniatureSource::RunTest(const FString& Parameters)
{
    const TPair<int32,const TCHAR*> Expected[]={
        {510,TEXT("head002/ph03.cpc")},{511,TEXT("chest002/pcst03.cpc")},{512,TEXT("larm002/pla03.cpc")},
        {513,TEXT("rarm002/pra03.cpc")},{514,TEXT("legs002/plgs03.cpc")},{515,TEXT("weapon02/rhwlk003.cpc")},
        {516,TEXT("shield02/plh03.cpc")},{520,TEXT("head003/cwh03.cpc")},{521,TEXT("chest003/ccst03.cpc")},
        {522,TEXT("larm003/cla03.cpc")},{523,TEXT("rarm003/cra03.cpc")},{524,TEXT("legs003/clgs03.cpc")},
        {526,TEXT("shield03/clh03.cpc")},{530,TEXT("head004/mwhed003.cpc")},{531,TEXT("chest004/mwcst03.cpc")},
        {532,TEXT("larm004/mwla03.cpc")},{533,TEXT("rarm004/mwra03.cpc")},{534,TEXT("legs004/mwlgs03.cpc")},
        {535,TEXT("weapon04/crh03.cpc")},{540,TEXT("weapon05/cwha003.cpc")},{541,TEXT("weapon06/cwhcb003.cpc")},
        {542,TEXT("weapon07/cwhd003.cpc")},{543,TEXT("weapon08/cwhm003.cpc")},{544,TEXT("weapon09/cwhs003.cpc")}};
    for(const auto& Entry:Expected)
    {
        FString Picture;
        if(!TestTrue(TEXT("Actual OBJS resource and frame32000 resolve"),ReadWadCharacterMiniaturePicture(Entry.Key,Picture))){return false;}
        TestTrue(TEXT("Frame32000 path is exact original, not initial inventory frame"),Picture.Equals(Entry.Value,ESearchCase::IgnoreCase));
    }
    FString Unknown=TEXT("unchanged");TestFalse(TEXT("Unknown body part refuses"),ReadWadCharacterMiniaturePicture(999,Unknown));
    TestEqual(TEXT("Source refusal is atomic"),Unknown,FString(TEXT("unchanged")));
    TMap<int32,int32> Armor,Weapons;if(!ReadWadCharacterMiniatureItems(Armor,Weapons)){return false;}
    TestEqual(TEXT("All original armor descriptions"),Armor.Num(),107);TestEqual(TEXT("All original weapon descriptions"),Weapons.Num(),91);
    TestEqual(TEXT("Dagger subtype"),Weapons.FindRef(200),542);TestEqual(TEXT("Cloth helmet subtype"),Armor.FindRef(700),520);
    TestEqual(TEXT("Packed full item variants retain mapping"),Armor.FindRef(12988),520);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalCharacterMiniatureEquipment,"AAOriginal.WAD.Characters.MiniatureEquipment",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalCharacterMiniatureEquipment::RunTest(const FString& Parameters)
{
    using namespace NativeWadCharacterMiniature;using namespace NativeWadRules;
    auto* Data=AAOriginalCharacterMiniatureTests::Catalog();if(!TestNotNull(TEXT("Saved original Town catalog"),Data)){return false;}
    FNativeWadCharacterPreview Preview;Preview.WornSlots.Init(INDEX_NONE,6);
    const auto Empty=ResolveParts(*Data,Preview);
    TestEqual(TEXT("Exactly seven source body locations"),Empty.Num(),7);
    const int32 Expected[]={520,521,522,523,524,515,526};
    for(int32 I=0;I<7;++I){TestEqual(TEXT("Empty slots use source standard/color14"),Empty[I],Expected[I]|(14<<12));}
    Preview.CarriedItems={200,700,702,702,703,701,712};Preview.ReadySlot=0;
    Preview.WornSlots={1,2,3,4,5,6};const auto Worn=ResolveParts(*Data,Preview);
    TestEqual(TEXT("Dagger exact weapon body"),Worn[Weapon],542);
    TestEqual(TEXT("Head"),Worn[Head],520);TestEqual(TEXT("Chest"),Worn[Chest],521);
    TestEqual(TEXT("Source right bracing is body left"),Worn[LeftArm],522);
    TestEqual(TEXT("Source left bracing selects following right frame"),Worn[RightArm],523);
    Preview.CarriedItems[0]=351|(3<<12);const auto NonWeapon=ResolveParts(*Data,Preview);
    TestEqual(TEXT("Nonweapon ready uses515 and original object color, no thumbnail"),NonWeapon[Weapon],515|(3<<12));
    Preview.CarriedItems[1]=12988;TestEqual(TEXT("Packed armor color preserved"),ResolveParts(*Data,Preview)[Head],520|(3<<12));
    Preview.WornSlots[HeadSlot]=9000;TestEqual(TEXT("Invalid location falls back safely"),ResolveParts(*Data,Preview)[Head],520|(14<<12));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalCharacterMiniatureSavedPixels,"AAOriginal.WAD.Characters.MiniatureSavedPixels",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalCharacterMiniatureSavedPixels::RunTest(const FString& Parameters)
{
    using namespace AAOriginalCharacterMiniatureTests;using namespace NativeWadCharacterMiniature;
    auto* Data=Catalog();if(!TestNotNull(TEXT("Town catalog after original-art import"),Data)){return false;}
    const int32 Parts[]={510,511,512,513,514,515,516,520,521,522,523,524,526,530,531,532,533,534,535,540,541,542,543,544};
    int32 Checked=0;
    for(int32 Base:Parts)
    {
        FString Picture;if(!ReadWadCharacterMiniaturePicture(Base,Picture)){return false;}
        for(int32 Color=0;Color<16;++Color)
        {
            auto* Texture=Data->Pictures.FindRef(PictureKey(Base|(Color<<12))).Get();
            if(!TestNotNull(TEXT("Saved source body/color bitmap"),Texture)){return false;}
            TArray<FColor> Expected;TArray64<uint8> Actual;
            if(!ReferencePixels(Picture,Color,Expected)||!Texture->Source.GetMipData(Actual,0)
                ||Texture->Source.GetFormat()!=TSF_BGRA8||Actual.Num()!=Expected.Num()*sizeof(FColor)
                ||FMemory::Memcmp(Actual.GetData(),Expected.GetData(),Actual.Num())){AddError(TEXT("Miniature differs from original CPC/Colorize bytes"));return false;}
            const auto* Provenance=NativeWadArt::GetSource(*Texture);
            if(!Provenance||Provenance->Palette!=EWadArtPalette::InterfaceGame||Provenance->OriginalSize!=FIntPoint(64,64))
            {AddError(TEXT("Missing source UI provenance"));return false;}
            ++Checked;
        }
    }
    TestEqual(TEXT("All original body/color combinations preserved"),Checked,384);return true;
}
