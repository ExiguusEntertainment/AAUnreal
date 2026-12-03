#include "NativeWadEffectIconsEditor.h"
#if WITH_EDITOR
#include "NativeWadArt.h"
#include "NativeWadEffectIcons.h"
#include "NativeWadHudData.h"
#include "AssetCompilingManager.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/Texture2D.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"

namespace AAOriginalEffectIconImport
{
    struct FRecipe
    {
        int32 Type=0;
        NativeWadEffectIcons::EVariant Variant=NativeWadEffectIcons::EVariant::Bright;
        FString Resource,Package,Name;
        FIntPoint Size=FIntPoint::ZeroValue;
        TArray<uint8> Table;
        TArray<FColor> Pixels;
        UTexture2D* Existing=nullptr;
    };
    bool ExistingMatches(const FRecipe& Recipe)
    {
        if (!Recipe.Existing) { return true; }
        const auto* Source=NativeWadArt::GetSource(*Recipe.Existing);
        if (!Source||Source->Palette!=EWadArtPalette::InterfaceGame||Source->Encoding!=EWadArtEncoding::InterfacePicture
            ||Source->ResourcePath!=Recipe.Resource||Source->ColorTable!=Recipe.Table||!Source->bZeroTransparent
            ||Source->OriginalSize!=Recipe.Size) { return false; }
        TArray64<uint8> Bytes;
        return Recipe.Existing->Source.GetFormat()==TSF_BGRA8&&Recipe.Existing->Source.GetSizeX()==Recipe.Size.X
            &&Recipe.Existing->Source.GetSizeY()==Recipe.Size.Y&&Recipe.Existing->Source.GetMipData(Bytes,0)
            &&Bytes.Num()==Recipe.Pixels.Num()*sizeof(FColor)
            &&FMemory::Memcmp(Bytes.GetData(),Recipe.Pixels.GetData(),Bytes.Num())==0;
    }
}

bool ImportWadEffectIconArt(UNativeWadHudData& Catalog,FOutputDevice& Output)
{
    using namespace AAOriginalEffectIconImport;
    using namespace NativeWadEffectIcons;
    const FString Art=FPaths::ProjectDir()/TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Resources/ArtFinal");
    TArray<uint8> Shade;TArray<FColor> Palette;
    if (!FFileHelper::LoadFileToArray(Shade,*(Art/TEXT("MDAT/PALINDEX.DAT")))||Shade.Num()!=16384
        ||!NativeWadArt::LoadPalette(EWadArtPalette::InterfaceGame,Palette)) { return false; }
    TArray<FRecipe> Recipes;
    for (int32 Type=1;Type<=SourceTypeCount;++Type)
    {
        const FString Resource=FString::Printf(TEXT("UI/EFICONS/ICO%05d"),Type-1);TArray<uint8> Picture;
        if (!FFileHelper::LoadFileToArray(Picture,*(Art/Resource))) { Output.Logf(TEXT("Missing original effect icon%s."),*Resource);return false; }
        for (EVariant Variant:{EVariant::Bright,EVariant::Dim,EVariant::Shadow})
        {
            FRecipe R;R.Type=Type;R.Variant=Variant;R.Resource=Resource;
            R.Name=TEXT("T_")+PictureKey(Type,Variant).ToString();
            R.Package=TEXT("/Game/WadInterface/Effects/Icons")/R.Name;
            if (!PictureSize(Picture,R.Size)||!DecodePicture(Picture,Palette,Shade,Variant,R.Pixels))
            {
                const int32 Height=Picture.Num()>=4?int32(Picture[0])+(int32(Picture[1])<<8):-1;
                const int32 Width=Picture.Num()>=4?int32(Picture[2])+(int32(Picture[3])<<8):-1;
                Output.Logf(TEXT("Effect icon decode failed: resource%s variant%d width%d height%d bytes%d palette%d shade%d."),
                    *Resource,int32(Variant),Width,Height,Picture.Num(),Palette.Num(),Shade.Num());return false;
            }
            if (Variant!=EVariant::Bright) { R.Table.Append(Shade.GetData()+(Variant==EVariant::Dim?25:0)*256,256); }
            const FString ObjectPath=R.Package+TEXT(".")+R.Name;
            R.Existing=FindObject<UTexture2D>(nullptr,*ObjectPath);
            if (!R.Existing&&FPackageName::DoesPackageExist(R.Package))
            { R.Existing=LoadObject<UTexture2D>(nullptr,*ObjectPath); }
            const auto* Binding=Catalog.Pictures.FindRef(PictureKey(Type,Variant)).Get();
            if ((Binding&&Binding!=R.Existing)||!ExistingMatches(R))
            { Output.Logf(TEXT("Effect icon import preserves existing custom binding/art%s."),*R.Name);return false; }
            Recipes.Add(MoveTemp(R));
        }
    }
    TArray<UTexture2D*> Created;
    for (auto& R:Recipes)
    {
        UTexture2D* Texture=R.Existing;
        if (!Texture)
        {
            UPackage* Package=CreatePackage(*R.Package);
            Texture=NewObject<UTexture2D>(Package,*R.Name,RF_Public|RF_Standalone);
            Texture->Source.Init(R.Size.X,R.Size.Y,1,1,TSF_BGRA8,reinterpret_cast<const uint8*>(R.Pixels.GetData()));
            Texture->CompressionSettings=TC_EditorIcon;Texture->MipGenSettings=TMGS_NoMipmaps;
            Texture->Filter=TF_Nearest;Texture->AddressX=TA_Clamp;Texture->AddressY=TA_Clamp;Texture->SRGB=true;Texture->NeverStream=true;
            if (!NativeWadArt::RecordPicture(*Texture,EWadArtEncoding::InterfacePicture,EWadArtPalette::InterfaceGame,
                R.Resource,R.Size,R.Pixels,true,R.Table)) { return false; }
            Texture->PostEditChange();Texture->MarkPackageDirty();FAssetRegistryModule::AssetCreated(Texture);Created.Add(Texture);
        }
        Catalog.Pictures.Add(PictureKey(R.Type,R.Variant),Texture);
    }
    FAssetCompilingManager::Get().FinishAllCompilation();
    for (UTexture2D* Texture:Created)
    {
        FSavePackageArgs Args;Args.TopLevelFlags=RF_Public|RF_Standalone;Args.SaveFlags=SAVE_NoError;
        const FString File=FPackageName::LongPackageNameToFilename(Texture->GetOutermost()->GetName(),FPackageName::GetAssetPackageExtension());
        if (!IFileManager::Get().MakeDirectory(*FPaths::GetPath(File),true)
            ||!UPackage::SavePackage(Texture->GetOutermost(),Texture,*File,Args)) { return false; }
    }
    Output.Logf(TEXT("Imported41 original effect icons with exact PALINDEX row25 dim / row0 shadow variants (%d new texture packages); original catalog art retained."),Created.Num());
    return true;
}
#endif
