#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "NativeWadArt.h"
#include "NativeWadArtRequests.h"
#include "Engine/Texture2D.h"
#include "../../AAOriginal/Private/NativeWadItemSource.h"
#include "../../AAOriginal/Private/WadSurfaceTextures.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalItemPaletteRequests,"AAOriginal.WAD.Art.FullTypeItemPalettes",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalItemPaletteRequests::RunTest(const FString& Parameters)
{
    const FString Root=FPaths::ProjectDir()/TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Resources/ArtFinal");
    FWadArtRequest Base;if(!ReadWadItemArtRequest(200,TEXT("DAGGER/DAGGER.CPC"),Base,*GLog)){return false;}
    TestEqual(TEXT("Palette zero preserves existing generated asset identity"),Base.AssetName,FString(TEXT("DAGGER_DAGGER")));
    TestTrue(TEXT("Palette zero uses original unmodified indices"),Base.ColorTable.IsEmpty());
    TSet<FString> Names;Names.Add(Base.AssetName);
    for(int32 Color=1;Color<16;++Color)
    {
        TArray<uint8> Reference;if(!FFileHelper::LoadFileToArray(Reference,*(Root/TEXT("COLORIZE")/FString::Printf(TEXT("COLORT%02d"),Color)))){return false;}
        FWadArtRequest R;const int32 Full=200+(Color<<12);
        if(!ReadWadItemArtRequest(Full,Base.Picture,R,*GLog)){return false;}
        TestTrue(TEXT("Exact original unsigned full-type table bytes"),R.ColorTable==Reference&&R.ColorTable.Num()==256);
        TestTrue(TEXT("Distinct art request for each palette"),!Names.Contains(R.AssetName));Names.Add(R.AssetName);
        TestTrue(TEXT("Full source identity is not truncated to base type"),R.SourceTypes.Num()==1&&R.SourceTypes[0]==Full);
    }
    FWadArtRequest Out=Base;
    TestFalse(TEXT("Signed negative type is not an unsigned color variant"),ReadWadItemArtRequest(-1,Base.Picture,Out,*GLog));
    TestFalse(TEXT("Out of range type is not silently truncated"),ReadWadItemArtRequest(65536,Base.Picture,Out,*GLog));
    TestEqual(TEXT("Rejected request preserves prior output"),Out.AssetName,Base.AssetName);
    TSet<int32> Types{200,12488,32968,12996};TMap<int32,FWadAuthoredItem> Items;
    if(!TestTrue(TEXT("Actual descriptor importer resolves packed equipment"),ReadWadAuthoredItems(Types,Items,*GLog))){return false;}
    TestEqual(TEXT("Every requested real packed descriptor retained"),Items.Num(),Types.Num());
    for(const auto& P:Items)
    {
        FWadArtRequest R;if(!ReadWadItemArtRequest(P.Key,P.Value.Picture,R,*GLog)){return false;}
        TestEqual(TEXT("Importer asset name equals actual request identity"),P.Value.AssetName(),R.AssetName);
        TestTrue(TEXT("Importer retains full source table and type"),P.Value.ColorTable==R.ColorTable&&P.Value.FullType==P.Key);
        TestTrue(TEXT("Distinct world material uses variant identity"),P.Value.WorldMaterialPackage().EndsWith(TEXT("M_")+R.AssetName));
    }
    TArray<FWadArtRequest> Manifest;if(!ReadWadCreatureArtRequests(Manifest,*GLog)){return false;}
    bool SharedItem=false;TSet<FString> Unique;
    for(const auto& R:Manifest)
    {
        TestFalse(TEXT("Canonical art manifest has no duplicate generated identity"),Unique.Contains(R.AssetName.ToUpper()));Unique.Add(R.AssetName.ToUpper());
        if(R.Role==TEXT("carried_dropped_item")&&R.SourceTypes.Num()>1){SharedItem=true;}
    }
    TestTrue(TEXT("Real shared item CPCs retain all contributing full identities"),SharedItem);
    for(const auto& P:Items)
    {
        const auto* R=Manifest.FindByPredicate([&](const auto& A){return A.AssetName==P.Value.AssetName();});
        TestTrue(TEXT("Importer provenance uses merged canonical full-type requests"),R&&R->SourceTypes.Contains(P.Key)&&R->ColorTable==P.Value.ColorTable);
    }
    if(!Items.Contains(32968)){return false;}
    const auto& Item=Items[32968];FIntPoint Size;TArray<FColor> World,UI,Uncolored;
    if(!LoadWadSprite(Item.Picture,Size,World,Item.ColorTable,EWadArtPalette::WorldStandard)
        ||!LoadWadSprite(Item.Picture,Size,UI,Item.ColorTable,EWadArtPalette::InterfaceGame)
        ||!LoadWadSprite(Item.Picture,Size,Uncolored,{},EWadArtPalette::WorldStandard)){return false;}
    TestTrue(TEXT("Real Mithril item changes original CPC colors"),World!=Uncolored);
    TestTrue(TEXT("Ready/inventory GAME and world VIEW domains remain distinct"),World!=UI);
    for(int32 I=0;I<World.Num();++I){TestEqual(TEXT("Color mapping preserves source transparency in both domains"),World[I].A,UI[I].A);}
    auto* T=NewObject<UTexture2D>();T->Source.Init(Size.X,Size.Y,1,1,TSF_BGRA8,reinterpret_cast<const uint8*>(UI.GetData()));
    TestTrue(TEXT("Generated icon records original remap provenance"),NativeWadArt::RecordPicture(*T,EWadArtEncoding::Sprite,EWadArtPalette::InterfaceGame,TEXT("OBJS/")+Item.Picture,Size,UI,true,Item.ColorTable));
    const auto* Proof=NativeWadArt::GetSource(*T);TestTrue(TEXT("Saved provenance retains exact original256-byte remap"),Proof&&Proof->ColorTable==Item.ColorTable&&Proof->Palette==EWadArtPalette::InterfaceGame);
    return true;
}
