#include "NativeWadCharacterMiniatureEditor.h"
#if WITH_EDITOR
#include "NativeWadCharacterMiniature.h"
#include "NativeWadTown.h"
#include "NativeWadArt.h"
#include "WadSurfaceTextures.h"
#include "AssetCompilingManager.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/Texture2D.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"

namespace AAOriginalMiniatureImport
{
    FString Art(){return FPaths::ProjectDir()/TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Resources/ArtFinal");}
    const int32 BaseParts[]={510,511,512,513,514,515,516,520,521,522,523,524,526,530,531,532,533,534,535,540,541,542,543,544};
    bool ReadEntries(const FString& File,TMap<int32,FString>& Entries)
    {
        TArray<FString> Lines;if(!FFileHelper::LoadFileToStringArray(Lines,*File)){return false;}
        TMap<int32,FString> Candidate;
        for(auto& Line:Lines)
        {
            int32 Comment=INDEX_NONE;if(Line.FindChar(TCHAR('/'),Comment)&&Line.Mid(Comment,2)==TEXT("//")){Line.LeftInline(Comment);}
            TArray<FString> Words;Line.ParseIntoArrayWS(Words);
            if(Words.IsEmpty()){continue;}
            if(Words.Num()==2&&Words[1].Equals(TEXT("Info"),ESearchCase::IgnoreCase)&&Words[0].EndsWith(TEXT(".OAF"),ESearchCase::IgnoreCase)){continue;}
            int32 Id=0;if(Words.Num()!=2||!LexTryParseString(Id,*Words[1])||Id<0||Id>MAX_uint16||Candidate.Contains(Id)){return false;}
            FString Resource=Words[0].Replace(TEXT("\\"),TEXT("/"));
            if(Resource.Contains(TEXT(".."))||Resource.StartsWith(TEXT("/"))||Resource.Contains(TEXT(":"))){return false;}
            Candidate.Add(Id,Resource);
        }
        Entries=MoveTemp(Candidate);return true;
    }
    struct FRecipe
    {
        int32 Packed=0;FString Picture,Resource,Name,Package;TArray<uint8> Table;TArray<FColor> Pixels;UTexture2D* Existing=nullptr;
    };
    bool Matches(FRecipe& R)
    {
        if(!R.Existing){return true;}
        const auto* S=NativeWadArt::GetSource(*R.Existing);TArray64<uint8> Bytes;
        return S&&S->Encoding==EWadArtEncoding::Sprite&&S->Palette==EWadArtPalette::InterfaceGame
            &&S->ResourcePath==R.Resource&&S->ColorTable==R.Table&&S->OriginalSize==FIntPoint(64,64)&&S->bZeroTransparent
            &&R.Existing->Source.GetFormat()==TSF_BGRA8&&R.Existing->Source.GetMipData(Bytes,0)
            &&Bytes.Num()==R.Pixels.Num()*sizeof(FColor)&&FMemory::Memcmp(Bytes.GetData(),R.Pixels.GetData(),Bytes.Num())==0;
    }
}

bool ReadWadCharacterMiniaturePicture(int32 BasePart,FString& OutPicture)
{
    using namespace AAOriginalMiniatureImport;
    if(!MakeArrayView(BaseParts).Contains(BasePart)){return false;}
    TMap<int32,FString> Objects,Frames;if(!ReadEntries(Art()/TEXT("OBJS/OBJS.FL"),Objects)){return false;}
    const FString* Resource=Objects.Find(BasePart);if(!Resource||!Resource->EndsWith(TEXT(".RES"),ESearchCase::IgnoreCase)){return false;}
    const FString Stem=Resource->LeftChop(4);
    if(!ReadEntries(Art()/TEXT("OBJS")/(Stem+TEXT(".FL")),Frames)){return false;}
    const FString* Picture=Frames.Find(32000);if(!Picture){return false;}
    const FString Candidate=FPaths::GetPath(*Resource)/(*Picture);
    if(!IFileManager::Get().FileExists(*(Art()/TEXT("OBJS")/Candidate))){return false;}
    OutPicture=Candidate;return true;
}

bool ReadWadCharacterMiniatureItems(TMap<int32,int32>& Armor,TMap<int32,int32>& Weapons)
{
    using namespace AAOriginalMiniatureImport;
    TMap<int32,int32> NewArmor,NewWeapons;
    const TMap<FString,int32> ArmorTable={{TEXT("NONE"),0},{TEXT("BRACING CLOTH"),522},{TEXT("BRACING CHAIN"),532},
        {TEXT("BRACING PLATE"),512},{TEXT("LEGGINGS CLOTH"),524},{TEXT("LEGGINGS CHAIN"),534},{TEXT("LEGGINGS PLATE"),514},
        {TEXT("HELMET CLOTH"),520},{TEXT("HELMET CHAIN"),530},{TEXT("HELMET PLATE"),510},{TEXT("BREASTPLATE CLOTH"),521},
        {TEXT("BREASTPLATE CHAIN"),531},{TEXT("BREASTPLATE PLATE"),511},{TEXT("SHIELD"),526}};
    const TMap<FString,int32> WeaponTable={{TEXT("NONE"),516},{TEXT("AXE"),540},{TEXT("DAGGER"),542},
        {TEXT("LONGSWORD"),535},{TEXT("SHORTSWORD"),535},{TEXT("MACE"),543},{TEXT("STAFF"),544},{TEXT("CROSSBOW"),541},{TEXT("WAND"),542}};
    TArray<FString> Files;IFileManager::Get().FindFiles(Files,*(Art()/TEXT("INVDESC/DES*.TXT")),true,false);
    if(Files.IsEmpty()){return false;}
    for(const auto& File:Files)
    {
        const FString Name=FPaths::GetBaseFilename(File);int32 Type=0;
        if(Name.Len()!=8||!Name.StartsWith(TEXT("DES"))||!LexTryParseString(Type,*Name.Mid(3))||Type<0||Type>MAX_uint16){return false;}
        TArray<FString> Raw,Lines;if(!FFileHelper::LoadFileToStringArray(Raw,*(Art()/TEXT("INVDESC")/File))){return false;}
        for(const auto& Input:Raw){const FString Line=Input.TrimStartAndEnd().ToUpper();if(!Line.IsEmpty()&&!Line.StartsWith(TEXT("#"))){Lines.Add(Line);}}
        const auto Field=[&](const TCHAR* Key){const int32 I=Lines.Find(Key);return Lines.IsValidIndex(I+1)&&I!=INDEX_NONE?Lines[I+1]:FString();};
        const FString Category=Field(TEXT("TYPE"));
        if(Category!=TEXT("ARMOR")&&Category!=TEXT("WEAPON")){continue;}
        const FString Subtype=Field(TEXT("SUBTYPE"));const auto& Table=Category==TEXT("ARMOR")?ArmorTable:WeaponTable;
        const int32* Part=Table.Find(Subtype);if(!Part){return false;}
        (Category==TEXT("ARMOR")?NewArmor:NewWeapons).Add(Type,*Part);
    }
    Armor=MoveTemp(NewArmor);Weapons=MoveTemp(NewWeapons);return true;
}

bool ImportWadCharacterMiniatureArt(UNativeWadTownData& Catalog,FOutputDevice& Output)
{
    using namespace AAOriginalMiniatureImport;
    TMap<int32,int32> Armor,Weapons;if(!ReadWadCharacterMiniatureItems(Armor,Weapons)){return false;}
    TArray<FRecipe> Recipes;
    for(int32 Part:BaseParts)
    {
        FString Picture;if(!ReadWadCharacterMiniaturePicture(Part,Picture)){Output.Logf(TEXT("Missing original miniature body part%d/32000."),Part);return false;}
        for(int32 Color=0;Color<16;++Color)
        {
            FRecipe R;R.Packed=Part|(Color<<12);R.Picture=Picture;R.Resource=TEXT("OBJS")/Picture;
            R.Name=TEXT("T_")+NativeWadCharacterMiniature::PictureKey(R.Packed).ToString();
            R.Package=TEXT("/Game/WadInterface/Characters/Body")/R.Name;
            if(Color!=0&&(!FFileHelper::LoadFileToArray(R.Table,*(Art()/FString::Printf(TEXT("COLORIZE/COLORT%02d"),Color)))||R.Table.Num()!=256)){return false;}
            FIntPoint Size;if(!LoadWadSprite(Picture,Size,R.Pixels,R.Table,EWadArtPalette::InterfaceGame)||Size!=FIntPoint(64,64)){return false;}
            const FString ObjectPath=R.Package+TEXT(".")+R.Name;
            R.Existing=FindObject<UTexture2D>(nullptr,*ObjectPath);
            if(!R.Existing&&FPackageName::DoesPackageExist(R.Package)){R.Existing=LoadObject<UTexture2D>(nullptr,*ObjectPath);}
            const auto* Binding=Catalog.Pictures.FindRef(NativeWadCharacterMiniature::PictureKey(R.Packed)).Get();
            if((Binding&&Binding!=R.Existing)||!Matches(R)){Output.Logf(TEXT("Miniature import preserves custom art/binding%s."),*R.Name);return false;}
            Recipes.Add(MoveTemp(R));
        }
    }
    TArray<UTexture2D*> Created;
    for(auto& R:Recipes)
    {
        UTexture2D* Texture=R.Existing;
        if(!Texture)
        {
            UPackage* Package=CreatePackage(*R.Package);Texture=NewObject<UTexture2D>(Package,*R.Name,RF_Public|RF_Standalone);
            Texture->Source.Init(64,64,1,1,TSF_BGRA8,reinterpret_cast<const uint8*>(R.Pixels.GetData()));
            Texture->CompressionSettings=TC_EditorIcon;Texture->MipGenSettings=TMGS_NoMipmaps;Texture->Filter=TF_Nearest;
            Texture->AddressX=TA_Clamp;Texture->AddressY=TA_Clamp;Texture->SRGB=true;Texture->NeverStream=true;
            if(!NativeWadArt::RecordPicture(*Texture,EWadArtEncoding::Sprite,EWadArtPalette::InterfaceGame,R.Resource,{64,64},R.Pixels,true,R.Table)){return false;}
            Texture->PostEditChange();Texture->MarkPackageDirty();FAssetRegistryModule::AssetCreated(Texture);Created.Add(Texture);
        }
        Catalog.Pictures.Add(NativeWadCharacterMiniature::PictureKey(R.Packed),Texture);
    }
    Catalog.MiniatureArmorParts=MoveTemp(Armor);Catalog.MiniatureWeaponParts=MoveTemp(Weapons);
    FAssetCompilingManager::Get().FinishAllCompilation();
    for(UTexture2D* Texture:Created)
    {
        FSavePackageArgs Args;Args.TopLevelFlags=RF_Public|RF_Standalone;Args.SaveFlags=SAVE_NoError;
        const FString File=FPackageName::LongPackageNameToFilename(Texture->GetOutermost()->GetName(),FPackageName::GetAssetPackageExtension());
        if(!IFileManager::Get().MakeDirectory(*FPaths::GetPath(File),true)||!UPackage::SavePackage(Texture->GetOutermost(),Texture,*File,Args)){return false;}
    }
    Output.Logf(TEXT("Imported source PLAYER miniature:24 body sprites x16 original color mappings, %d armor and%d weapon identities (%d new packages)."),Catalog.MiniatureArmorParts.Num(),Catalog.MiniatureWeaponParts.Num(),Created.Num());
    return true;
}
#endif
