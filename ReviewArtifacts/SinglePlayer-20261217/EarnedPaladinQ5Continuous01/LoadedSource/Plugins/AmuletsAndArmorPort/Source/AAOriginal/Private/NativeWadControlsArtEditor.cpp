#include "NativeWadControlsArtEditor.h"
#if WITH_EDITOR
#include "NativeWadHudArchive.h"
#include "NativeWadHudData.h"
#include "NativeWadArt.h"
#include "WadSurfaceTextures.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetCompilingManager.h"
#include "Dom/JsonObject.h"
#include "Engine/Texture2D.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Misc/OutputDevice.h"
#include "Serialization/JsonSerializer.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#include "UObject/UnrealType.h"
namespace
{
FString NonControls(UNativeWadHudData& Catalog)
{
    FString Text;
    for(TFieldIterator<FProperty> P(Catalog.GetClass());P;++P)
    {
        if(P->GetFName()==TEXT("Pictures")||P->GetFName()==TEXT("Normal")){continue;}
        Text+=P->GetName()+TEXT("=");const void* Value=P->ContainerPtrToValuePtr<void>(&Catalog);
        P->ExportTextItem_Direct(Text,Value,nullptr,&Catalog,PPF_None);Text+=TEXT("\n");
    }
    TArray<FName> Keys;Catalog.Pictures.GetKeys(Keys);Keys.Sort(FNameLexicalLess());
    for(FName K:Keys){if(K!=TEXT("KEYBUT")&&K!=TEXT("ESCMLINE")){Text+=K.ToString()+TEXT("=")+GetPathNameSafe(Catalog.Pictures.FindRef(K).Get())+TEXT("\n");}}
    return Text;
}
bool Matches(UTexture2D* Texture,FIntPoint Size,const TArray<FColor>& Pixels)
{
    if(!Texture||Texture->Source.GetSizeX()!=Size.X||Texture->Source.GetSizeY()!=Size.Y||Texture->Source.GetFormat()!=TSF_BGRA8){return false;}
    TArray64<uint8> Bytes;
    return Texture->Source.GetMipData(Bytes,0)&&Bytes.Num()==int64(Pixels.Num())*sizeof(FColor)
        &&FMemory::Memcmp(Bytes.GetData(),Pixels.GetData(),Bytes.Num())==0;
}
struct FControlSaveErrors final: FOutputDevice
{
    FString Text;
    virtual void Serialize(const TCHAR* Message,ELogVerbosity::Type,const FName&) override
    {Text+=Message;Text+=TEXT("\n");}
};
bool Save(UObject& Asset,FString& Error)
{
    Error.Reset();
    const FString File=FPackageName::LongPackageNameToFilename(Asset.GetOutermost()->GetName(),FPackageName::GetAssetPackageExtension());
    if(!IFileManager::Get().MakeDirectory(*FPaths::GetPath(File),true)){Error=TEXT("Could not create ")+FPaths::GetPath(File);return false;}
    FControlSaveErrors Errors;
    FSavePackageArgs Args;Args.TopLevelFlags=RF_Public|RF_Standalone;Args.SaveFlags=SAVE_NoError;Args.Error=&Errors;
    const bool bSaved=UPackage::SavePackage(Asset.GetOutermost(),&Asset,*File,Args);
    Error=MoveTemp(Errors.Text);return bSaved;
}
struct FPlan
{
    FName Name;FString Resource,Archive,RawSHA,Package;FIntPoint Size;TArray<FColor> Pixels;
    UTexture2D* Existing=nullptr;bool bBind=false,bCreate=false,bArtist=false;FWadTownFont Font;
};
}
bool RefreshNativeWadControlsArt(const FString& ReportPath,bool bApply,FOutputDevice& Output)
{
    if(ReportPath.IsEmpty()){return false;}
    UNativeWadHudData* Catalog=nullptr;TMap<FName,TObjectPtr<UTexture2D>> BeforePictures;FWadTownFont BeforeNormal;
    bool bSnapshot=false,bWasDirty=false;
    auto Report=MakeShared<FJsonObject>();Report->SetBoolField(TEXT("applied"),bApply);
    Report->SetStringField(TEXT("scope"),TEXT("Exact original controls buttons and FontNormal only; all other catalog properties and artist overrides retained."));
    const auto Finish=[&](const FString& Error)
    {
        if(!Error.IsEmpty()&&bApply&&bSnapshot)
        {
            for(FName Name:{FName(TEXT("KEYBUT")),FName(TEXT("ESCMLINE"))})
            {if(const auto* Old=BeforePictures.Find(Name)){Catalog->Pictures.Add(Name,*Old);}else{Catalog->Pictures.Remove(Name);}}
            Catalog->Normal=BeforeNormal;Catalog->GetOutermost()->SetDirtyFlag(bWasDirty);
        }
        Report->SetBoolField(TEXT("passed"),Error.IsEmpty());Report->SetStringField(TEXT("error"),Error);
        Report->SetBoolField(TEXT("nonfatal_save_error_capture"),true);
        if(!Error.IsEmpty()){Output.Logf(TEXT("Controls art refresh: %s"),*Error);}
        IFileManager::Get().MakeDirectory(*FPaths::GetPath(ReportPath),true);
        FString Text;const bool bWritten=FJsonSerializer::Serialize(Report,TJsonWriterFactory<>::Create(&Text))&&FFileHelper::SaveStringToFile(Text,*ReportPath);
        return Error.IsEmpty()&&bWritten;
    };
    Catalog=LoadObject<UNativeWadHudData>(nullptr,UNativeWadHudData::ObjectPath);
    if(!Catalog){return Finish(TEXT("Existing classic HUD catalog is required; this command does not rebuild it."));}
    BeforePictures=Catalog->Pictures;BeforeNormal=Catalog->Normal;bSnapshot=true;bWasDirty=Catalog->GetOutermost()->IsDirty();
    const FString Before=NonControls(*Catalog);TArray<FPlan> Plans;
    for(const TCHAR* Name:{TEXT("KEYBUT"),TEXT("ESCMLINE")})
    {
        FPlan& P=Plans.AddDefaulted_GetRef();P.Name=Name;P.Resource=TEXT("UI/3DUI/")+FString(Name);P.Archive=TEXT("Exe/PICS.RES");
        TArray<uint8> Raw;
        TArray<FColor> Palette;
        if(!NativeWadHudArchive::ReadPicture(P.Resource,Raw)||!LoadWadInterfacePalette(Palette)){return Finish(TEXT("Missing or malformed original control button resource."));}
        P.Size={Raw[0]|(Raw[1]<<8),Raw[2]|(Raw[3]<<8)};P.Pixels.SetNumUninitialized(Raw.Num()-4);
        for(int32 I=0;I<P.Pixels.Num();++I){P.Pixels[I]=Palette[Raw[I+4]];}
        P.RawSHA=NativeWadArt::SHA1(Raw);P.Existing=Catalog->Pictures.FindRef(P.Name);
    }
    {
        FPlan& P=Plans.AddDefaulted_GetRef();P.Name=TEXT("FONTNORMAL");P.Resource=TEXT("FontNormal");P.Archive=TEXT("Exe/SAMPLE.RES");
        TArray<uint8> Raw;if(!NativeWadHudArchive::ReadNormalFont(Raw)){return Finish(TEXT("Missing exact source FontNormal resource."));}
        P.RawSHA=NativeWadArt::SHA1(Raw);P.Font.Height=Raw[4];P.Font.Widths.Append(Raw.GetData()+5,256);
        P.Size={128,16*P.Font.Height};P.Pixels.Init(FColor(255,255,255,0),P.Size.X*P.Size.Y);
        for(int32 Glyph=0;Glyph<256;++Glyph){for(int32 Y=0;Y<P.Font.Height;++Y){const uint8 Bits=Raw[261+Glyph*P.Font.Height+Y];for(int32 X=0;X<8;++X){P.Pixels[(Glyph/16*P.Font.Height+Y)*128+(Glyph%16)*8+X].A=(Bits&(0x80>>X))?255:0;}}}
        P.Existing=Catalog->Normal.Atlas;
    }
    // Complete validation precedes any write. Existing catalog art, including artist
    // overrides, is retained; a wrong occupied destination is never overwritten.
    for(auto& P:Plans)
    {
        P.Package=TEXT("/Game/WadInterface/Graphics/Controls/T_")+P.Name.ToString();
        if(P.Existing)
        {
            P.bArtist=!Matches(P.Existing,P.Size,P.Pixels)||(P.Name==TEXT("FONTNORMAL")
                &&(Catalog->Normal.Height!=P.Font.Height||Catalog->Normal.Widths!=P.Font.Widths));
            continue;
        }
        P.bBind=true;
        if(FPackageName::DoesPackageExist(P.Package))
        {
            P.Existing=LoadObject<UTexture2D>(nullptr,*(P.Package+TEXT(".T_")+P.Name.ToString()));
            if(!Matches(P.Existing,P.Size,P.Pixels)){return Finish(TEXT("Reserved control destination contains an artist override; preserved without changes."));}
        }
        else {P.bCreate=true;}
    }
    TArray<TSharedPtr<FJsonValue>> Rows;int32 Overrides=0;bool bCatalogChanged=false;
    for(auto& P:Plans)
    {
        auto Row=MakeShared<FJsonObject>();Row->SetStringField(TEXT("name"),P.Name.ToString());Row->SetStringField(TEXT("archive"),P.Archive);
        Row->SetStringField(TEXT("entry"),P.Resource);Row->SetStringField(TEXT("source_sha1"),P.RawSHA);
        Row->SetNumberField(TEXT("width"),P.Size.X);Row->SetNumberField(TEXT("height"),P.Size.Y);
        Row->SetBoolField(TEXT("artist_override_preserved"),P.bArtist);Overrides+=P.bArtist?1:0;
        if(bApply&&P.bCreate)
        {
            UPackage* Package=CreatePackage(*P.Package);
            const FString Name=TEXT("T_")+P.Name.ToString();P.Existing=FindObject<UTexture2D>(Package,*Name);
            if(P.Existing&&!Matches(P.Existing,P.Size,P.Pixels)){return Finish(TEXT("Unsaved control destination is an artist override; preserved."));}
            if(!P.Existing)
            {
            P.Existing=NewObject<UTexture2D>(Package,*Name,RF_Public|RF_Standalone);
            P.Existing->Source.Init(P.Size.X,P.Size.Y,1,1,TSF_BGRA8,reinterpret_cast<const uint8*>(P.Pixels.GetData()));
            P.Existing->CompressionSettings=TC_EditorIcon;P.Existing->MipGenSettings=TMGS_NoMipmaps;P.Existing->Filter=TF_Nearest;
            P.Existing->AddressX=TA_Clamp;P.Existing->AddressY=TA_Clamp;P.Existing->NeverStream=true;P.Existing->SRGB=true;
            FAssetRegistryModule::AssetCreated(P.Existing);P.Existing->PostEditChange();P.Existing->MarkPackageDirty();
            }
        }
        if(bApply&&P.bBind)
        {
            if(P.Name==TEXT("FONTNORMAL")){P.Font.Atlas=P.Existing;Catalog->Normal=P.Font;}
            else {Catalog->Pictures.Add(P.Name,P.Existing);}
            bCatalogChanged=true;
        }
        Row->SetBoolField(TEXT("new_texture"),P.bCreate);Row->SetBoolField(TEXT("catalog_binding_added"),P.bBind);
        Row->SetStringField(TEXT("texture"),P.Existing?P.Existing->GetPathName():P.Package);Rows.Add(MakeShared<FJsonValueObject>(Row));
    }
    if(NonControls(*Catalog)!=Before){return Finish(TEXT("Non-control catalog fields changed unexpectedly."));}
    if(bApply)
    {
        FAssetCompilingManager::Get().FinishAllCompilation();
        FString SaveError;
        for(auto& P:Plans){if(P.bCreate&&!Save(*P.Existing,SaveError)){return Finish(TEXT("Could not save bounded control texture: ")+SaveError);}}
        if(bCatalogChanged){Catalog->MarkPackageDirty();if(!Save(*Catalog,SaveError)){return Finish(TEXT("Could not save bounded HUD control bindings: ")+SaveError);}}
    }
    Report->SetBoolField(TEXT("noncontrol_fields_exact"),true);Report->SetNumberField(TEXT("artist_overrides_preserved"),Overrides);
    Report->SetArrayField(TEXT("controls"),Rows);return Finish(FString());
}
#endif
