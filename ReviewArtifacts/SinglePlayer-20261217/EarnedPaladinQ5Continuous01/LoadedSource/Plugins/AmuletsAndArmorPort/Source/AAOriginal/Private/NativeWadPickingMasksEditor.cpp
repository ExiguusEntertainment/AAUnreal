#include "NativeWadArtEditor.h"
#if WITH_EDITOR
#include "NativeWadArt.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetRegistry/AssetData.h"
#include "Engine/Texture2D.h"
#include "Materials/Material.h"
#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Misc/OutputDevice.h"
#include "UObject/SavePackage.h"
#include "UObject/UObjectGlobals.h"
#include "UObject/Linker.h"
#include "Serialization/JsonSerializer.h"
#include "HAL/FileManager.h"

bool UNativeWadArtEditor::RefreshPickingMasks(const FString& ReportPath,bool bApply)
{
    auto& Registry=FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
    FARFilter Filter;Filter.PackagePaths={FName(TEXT("/Game/Maps")),FName(TEXT("/Game/WadInterface/Inventory/Things")),FName(TEXT("/Game/WadWorldArt/Items"))};
    Filter.ClassPaths.Add(UTexture2D::StaticClass()->GetClassPathName());Filter.bRecursivePaths=true;
    Filter.ClassPaths.Add(UMaterial::StaticClass()->GetClassPathName());
    TArray<FAssetData> Assets;Registry.GetAssets(Filter,Assets);
    Assets.Sort([](const FAssetData& A,const FAssetData& B){return A.GetObjectPathString()<B.GetObjectPathString();});
    auto* Data=LoadObject<UNativeWadPickingData>(nullptr,UNativeWadPickingData::ObjectPath,nullptr,LOAD_NoWarn|LOAD_Quiet);
    TMap<FString,FWadPickingCoverage> Planned=Data?Data->Textures:TMap<FString,FWadPickingCoverage>();
    TMap<FString,FString> Bindings;
    auto Report=MakeShared<FJsonObject>();TArray<TSharedPtr<FJsonValue>> Rows;int32 Changed=0;
    for(const auto& Asset:Assets)
    {
        auto* Object=Asset.GetAsset();
        if(auto* Material=Cast<UMaterial>(Object))
        {
            if(auto* Texture=NativeWadArt::PickingTexture(*Material)){Bindings.Add(Material->GetPathName(),Texture->GetPathName());}
            continue;
        }
        auto* Texture=Cast<UTexture2D>(Object);if(!Texture){continue;}
        const auto* Source=NativeWadArt::GetSource(*Texture);
        if(!Source||Source->Encoding!=EWadArtEncoding::Sprite||!Source->bZeroTransparent){continue;}
        TArray64<uint8> Bytes;const auto Size=Source->OriginalSize;
        if(!Source->IsValid()||Texture->Source.GetSizeX()!=Size.X||Texture->Source.GetSizeY()!=Size.Y
            ||Texture->Source.GetFormat()!=TSF_BGRA8||!Texture->Source.GetMipData(Bytes,0)
            ||Bytes.Num()!=int64(Size.X)*Size.Y*sizeof(FColor)||Source->MipSHA1.IsEmpty()
            ||NativeWadArt::SHA1(MakeArrayView(Bytes.GetData(),int32(Bytes.Num())))!=Source->MipSHA1[0])
        {UE_LOG(LogTemp,Error,TEXT("Picking coverage refuses changed source pixels: %s"),*Texture->GetPathName());return false;}
        FWadPickingCoverage Entry;Entry.Size=Size;Entry.SourceMipSHA1=Source->MipSHA1[0];Entry.Bits.SetNumZeroed((Size.X*Size.Y+7)/8);
        const auto* Pixels=reinterpret_cast<const FColor*>(Bytes.GetData());
        for(int32 I=0;I<Size.X*Size.Y;++I){if(Pixels[I].A!=0){Entry.Bits[I/8]|=uint8(1u<<(I%8));}}
        const FString Key=Texture->GetPathName();const auto* Previous=Planned.Find(Key);
        const bool Matches=Previous&&Previous->Size==Size&&Previous->SourceMipSHA1==Entry.SourceMipSHA1&&Previous->Bits==Entry.Bits;
        if(!Matches){Planned.Add(Key,MoveTemp(Entry));++Changed;}
        auto Row=MakeShared<FJsonObject>();Row->SetStringField(TEXT("texture"),Key);
        Row->SetStringField(TEXT("source_mip_sha1"),Source->MipSHA1[0]);Row->SetNumberField(TEXT("width"),Size.X);Row->SetNumberField(TEXT("height"),Size.Y);
        Row->SetStringField(TEXT("source_guid"),Texture->Source.GetId().ToString());
        Row->SetBoolField(TEXT("coverage_matches"),Matches||bApply);Rows.Add(MakeShared<FJsonValueObject>(Row));
    }
    if(Rows.IsEmpty()||Bindings.IsEmpty()){return false;}
    bool BindingsMatch=Data&&Data->Materials.Num()==Bindings.Num();
    if(BindingsMatch){for(const auto& Pair:Bindings){const auto* Old=Data->Materials.Find(Pair.Key);if(!Old||*Old!=Pair.Value){BindingsMatch=false;break;}}}
    bool Saved=false;
    if(bApply&&(!Data||Changed>0||!BindingsMatch))
    {
        if(!Data)
        {
            auto* Package=CreatePackage(TEXT("/Game/WadInterface/Metadata/WorldSpritePicking"));
            Data=NewObject<UNativeWadPickingData>(Package,TEXT("WorldSpritePicking"),RF_Public|RF_Standalone);
            FAssetRegistryModule::AssetCreated(Data);
        }
        Data->Modify();Data->Textures=MoveTemp(Planned);Data->Materials=MoveTemp(Bindings);Data->MarkPackageDirty();
        FSavePackageArgs Args;Args.TopLevelFlags=RF_Public|RF_Standalone;Args.SaveFlags=SAVE_NoError;
        FStringOutputDevice Errors;Args.Error=&Errors;
        const FString File=FPackageName::LongPackageNameToFilename(Data->GetOutermost()->GetName(),FPackageName::GetAssetPackageExtension());
        if(!IFileManager::Get().MakeDirectory(*FPaths::GetPath(File),true)){return false;}
        Data->GetOutermost()->FullyLoad();ResetLoaders(Data->GetOutermost());
        if(!UPackage::SavePackage(Data->GetOutermost(),Data,*File,Args))
        {UE_LOG(LogTemp,Error,TEXT("Picking library save refused without changing source textures: %s"),*Errors);return false;}
        Saved=true;
    }
    Report->SetBoolField(TEXT("passed"),true);Report->SetBoolField(TEXT("applied"),bApply);
    Report->SetNumberField(TEXT("textures"),Rows.Num());Report->SetNumberField(TEXT("changed"),Changed);Report->SetArrayField(TEXT("assets"),Rows);
    Report->SetBoolField(TEXT("library_saved"),Saved);Report->SetBoolField(TEXT("source_textures_never_saved"),true);
    Report->SetBoolField(TEXT("material_bindings_match"),BindingsMatch||bApply);
    Report->SetNumberField(TEXT("materials"),Data?Data->Materials.Num():Bindings.Num());
    Report->SetStringField(TEXT("scope"),TEXT("Separate cooked one-bit source-opacity library; source texture files, GUIDs, pixels, filtering, materials and maps are read-only."));
    FString Text;FJsonSerializer::Serialize(Report,TJsonWriterFactory<>::Create(&Text));
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(ReportPath),true);
    return FFileHelper::SaveStringToFile(Text,*ReportPath);
}
#else
bool UNativeWadArtEditor::RefreshPickingMasks(const FString&,bool){return false;}
#endif
