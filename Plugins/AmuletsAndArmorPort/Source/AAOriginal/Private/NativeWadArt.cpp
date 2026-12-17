#include "NativeWadArt.h"
#include "NativeWadReservedPalette.h"
#include "Engine/Texture2D.h"
#include "TextureResource.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/SecureHash.h"
#include "UObject/StrongObjectPtr.h"
#include "Materials/MaterialInterface.h"
#include "Materials/Material.h"
#if WITH_EDITOR
#include "Materials/MaterialExpressionTextureSample.h"
#include "Materials/MaterialExpressionTextureSampleParameter2D.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Materials/MaterialExpressionMultiply.h"
#endif

namespace
{
    UNativeWadPickingData* PickingLibrary()
    {
        static bool Attempted=false;
        static TStrongObjectPtr<UNativeWadPickingData> Library;
        if(!Attempted)
        {
            Attempted=true;
            Library.Reset(LoadObject<UNativeWadPickingData>(nullptr,UNativeWadPickingData::ObjectPath,nullptr,LOAD_NoWarn|LOAD_Quiet));
        }
        return Library.Get();
    }
    const FWadPickingCoverage* StoredCoverage(const UTexture2D& Texture,const FWadArtProvenance& Source)
    {
        const auto* Library=PickingLibrary();
        const auto* Entry=Library?Library->Textures.Find(Texture.GetPathName()):nullptr;
        return Entry&&Entry->Size==Source.OriginalSize&&!Source.MipSHA1.IsEmpty()
            &&Entry->SourceMipSHA1==Source.MipSHA1[0]?Entry:nullptr;
    }
    bool HexHash(const FString& Text)
    {
        if(Text.Len()!=40){return false;}
        for(TCHAR C:Text){if(!((C>=TEXT('0')&&C<=TEXT('9'))||(C>=TEXT('A')&&C<=TEXT('F')))){return false;}}
        return true;
    }
    int32 Word(TConstArrayView<uint8> Bytes,int32 At)
    {return int32(Bytes[At])|(int32(Bytes[At+1])<<8);}
}
int32 FWadIndexedMipChain::UploadMipCount() const
{
    int32 Count=0;
    for(const auto& Mip:Mips){if(Mip.Size.X<=0||Mip.Size.Y<=0){break;}++Count;}
    return Count;
}
bool FWadArtProvenance::IsValid() const
{
    if(Version!=1||uint8(Palette)>uint8(EWadArtPalette::WorldStandard)||uint8(Encoding)>uint8(EWadArtEncoding::Backdrop)
        ||ResourcePath.IsEmpty()||ResourcePath.Len()>512||ResourcePath.Contains(TEXT(".."))||ResourcePath.Contains(TEXT("\\"))
        ||ResourcePath.Contains(TEXT(":"))||ResourcePath.StartsWith(TEXT("/"))||ResourcePath.EndsWith(TEXT("/"))
        ||OriginalSize.X<=0||OriginalSize.Y<=0||OriginalSize.X>4096||OriginalSize.Y>4096
        ||(!ColorTable.IsEmpty()&&ColorTable.Num()!=256)||!HexHash(SourceSHA1)||MipSHA1.IsEmpty()||MipSHA1.Num()>5)
    {return false;}
    if(SourceTypes.Num()>256){return false;}TSet<int32> Identities;
    for(int32 Type:SourceTypes){if(Type<=0||Type>MAX_uint16||Identities.Contains(Type)){return false;}Identities.Add(Type);}
    for(TCHAR C:ResourcePath){if(C<=32||C>126){return false;}}
    for(TCHAR C:ArchiveEntry){if(!((C>=TEXT('A')&&C<=TEXT('Z'))||(C>=TEXT('0')&&C<=TEXT('9'))||C==TEXT('_'))){return false;}}
    if(Encoding==EWadArtEncoding::Surface)
    {
        if(!ResourcePath.Equals(TEXT("PICS.RES"),ESearchCase::IgnoreCase)||ArchiveEntry.IsEmpty()||ArchiveEntry.Len()>8
            ||ArchiveEntry.Contains(TEXT("/"))||ArchiveEntry.Contains(TEXT("\\"))){return false;}
        int32 Upload=0;
        for(int32 I=0;I<5;++I){if((OriginalSize.X>>I)<=0||(OriginalSize.Y>>I)<=0){break;}++Upload;}
        if(MipSHA1.Num()!=(bAuthoredMips?Upload:1)){return false;}
    }
    else if(!ArchiveEntry.IsEmpty()||bAuthoredMips||MipSHA1.Num()!=1){return false;}
    for(const auto& Hash:MipSHA1){if(!HexHash(Hash)){return false;}}
    return true;
}
namespace NativeWadArt
{
    UTexture2D* PickingTexture(UMaterialInterface& Interface)
    {
        UMaterial* Material=Interface.GetMaterial();if(!Material){return nullptr;}
        // A material instance can alter rendered coverage without changing its
        // parent's expressions. Unknown coverage overrides retain wall queries.
        if(Interface.GetBlendMode()!=Material->GetBlendMode()
            ||Interface.IsTwoSided()!=Material->IsTwoSided()
            ||Interface.GetOpacityMaskClipValue()!=Material->GetOpacityMaskClipValue()){return nullptr;}
#if WITH_EDITOR
        // Read the actual connected source graph. Shader reflection is absent
        // in null-RHI/asset commandlets; unknown artist graphs fail closed.
        auto* Data=Material->GetEditorOnlyData();
        if(!Data||!Material->GetShadingModels().HasOnlyShadingModel(MSM_Unlit)
            ||Data->WorldPositionOffset.Expression||Data->PixelDepthOffset.Expression){return nullptr;}
        for(const auto& UV:Data->CustomizedUVs){if(UV.Expression){return nullptr;}}
        UTexture2D* ReservedColor=nullptr;
        const bool KnownReserved=NativeWadReservedPalette::IsKnownGraph(*Material,ReservedColor);
        UMaterialExpressionTextureSample* Sample=nullptr;
        for(const auto& E:Material->GetExpressionCollection().Expressions)
        {
            auto* Candidate=Cast<UMaterialExpressionTextureSample>(E);
            if(!Candidate){continue;}
            if(KnownReserved&&Candidate->Texture!=ReservedColor){continue;}
            if(Sample||Candidate->IsA<UMaterialExpressionTextureSampleParameter2D>()){return nullptr;}
            Sample=Candidate;
        }
        if(!Sample){return nullptr;}
        if(Sample->Coordinates.Expression)
        {
            const auto* UV=Cast<UMaterialExpressionTextureCoordinate>(Sample->Coordinates.Expression);
            if(!UV||UV->CoordinateIndex!=0||UV->UTiling!=1||UV->VTiling!=1||UV->UnMirrorU||UV->UnMirrorV){return nullptr;}
        }
        else if(Sample->ConstCoordinate!=0){return nullptr;}
        const FExpressionInput* Alpha=Material->BlendMode==BLEND_Masked?&Data->OpacityMask
            :Material->BlendMode==BLEND_Translucent?&Data->Opacity:nullptr;
        if(!Alpha){return nullptr;}
        bool Match=Alpha->Expression==Sample&&Alpha->OutputIndex==4;
        if(!Match&&Material->BlendMode==BLEND_Translucent)
        {
            const auto* M=Cast<UMaterialExpressionMultiply>(Alpha->Expression);
            Match=M&&M->A.Expression==Sample&&M->A.OutputIndex==4&&!M->B.Expression&&M->ConstB==0.5f;
        }
        auto* Texture=Cast<UTexture2D>(Sample->Texture);const auto* Source=Texture?GetSource(*Texture):nullptr;
        return Match&&Source&&Source->Encoding==EWadArtEncoding::Sprite?Texture:nullptr;
#else
        const auto* Library=PickingLibrary();
        const auto* Path=Library?Library->Materials.Find(Material->GetPathName()):nullptr;
        return Path?LoadObject<UTexture2D>(nullptr,**Path,nullptr,LOAD_NoWarn|LOAD_Quiet):nullptr;
#endif
    }
    bool DecodePalette(TConstArrayView<uint8> Game,TConstArrayView<uint8> View,EWadArtPalette Domain,TArray<FColor>& Out)
    {
        if(Game.Num()!=PaletteBytes||uint8(Domain)>uint8(EWadArtPalette::WorldStandard)
            ||(Domain==EWadArtPalette::WorldStandard&&View.Num()!=PaletteBytes)){return false;}
        TArray<FColor> Parsed;Parsed.Reserve(256);
        for(int32 I=0;I<256;++I)
        {
            const auto Bytes=Domain==EWadArtPalette::WorldStandard&&I<ViewColors?View:Game;
            const auto Channel=[&](int32 Offset){return uint8((int32(Bytes[I*3+Offset])&63)*255/63);};
            Parsed.Add(FColor(Channel(0),Channel(1),Channel(2),255));
        }
        Out=MoveTemp(Parsed);return true;
    }
    bool LoadPalette(EWadArtPalette Domain,TArray<FColor>& Out)
    {
        const FString Root=FPaths::ProjectDir()/TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Resources/ArtFinal");
        TArray<uint8> Game,View;
        if(!FFileHelper::LoadFileToArray(Game,*(Root/TEXT("GAME.PAL")))){return false;}
        if(Domain==EWadArtPalette::WorldStandard&&!FFileHelper::LoadFileToArray(View,*(Root/TEXT("VIEW00.PAL")))){return false;}
        return DecodePalette(Game,View,Domain,Out);
    }
    bool DecodeSpriteIndices(TConstArrayView<uint8> Resource,FWadIndexedMipChain& Out)
    {
        if(Resource.Num()<4){return false;}
        const FIntPoint Size(Word(Resource,2),Word(Resource,0));
        const int64 Start=4+int64(Size.X)*4;
        if(Size.X<1||Size.X>4096||Size.Y<1||Size.Y>256||Start>Resource.Num()){return false;}
        FWadIndexedMipChain Parsed;Parsed.OriginalSize=Size;
        auto& Mip=Parsed.Mips.AddDefaulted_GetRef();Mip.Size=Size;Mip.Indices.SetNumZeroed(Size.X*Size.Y);
        for(int32 X=0;X<Size.X;++X)
        {
            const int32 At=4+X*4,Top=Resource[At+2],Bottom=Resource[At+3];
            if(Top==255&&Bottom==255){continue;}
            const int32 Offset=Word(Resource,At);
            if(Top>Bottom||Bottom>=Size.Y||Offset<Start||int64(Offset)+Bottom-Top>=Resource.Num()){return false;}
            for(int32 Y=Top;Y<=Bottom;++Y){Mip.Indices[Y*Size.X+X]=Resource[Offset+Y-Top];}
        }
        Out=MoveTemp(Parsed);return true;
    }
    FColor ReservedMaskPixel(uint8 Raw,bool Zero,TConstArrayView<uint8> Table)
    {
        if((!Table.IsEmpty()&&Table.Num()!=256)||(Zero&&Raw==0)){return FColor(0,0,0,0);}
        const uint8 I=Table.IsEmpty()?Raw:Table[Raw];
        if(I<224){return FColor(0,0,0,255);}
        uint8 Role=0,Phase=0;
        if(I>=226&&I<=233){Role=1;Phase=I-226;}
        else if(I>=234&&I<=236){Role=2;Phase=I-234;}
        else if(I>=237&&I<=238){Role=3;Phase=I-237;}
        else if(I>=239&&I<=240){Role=4;Phase=I-239;}
        else if(I==241){Role=5;}
        else if(I==242){Role=6;}
        else if(I==243){Role=7;}
        else if(I>=244&&I<=246){Role=I==245?9:8;Phase=I-244;}
        else if(I>=247&&I<=254){Role=10+I-247;}
        return FColor(255,Role,Phase,255);
    }
    bool BuildReservedMasks(const FWadIndexedMipChain& Source,bool Zero,TConstArrayView<uint8> Table,
        TArray<TArray<FColor>>& Out,int64& ReservedPixels)
    {
        if(Source.Mips.IsEmpty()||Source.Mips.Num()>AuthoredMipLevels||Source.OriginalSize.X<1||Source.OriginalSize.Y<1
            ||Source.OriginalSize.X>4096||Source.OriginalSize.Y>4096||(!Table.IsEmpty()&&Table.Num()!=256)){return false;}
        TArray<TArray<FColor>> Parsed;int64 Count=0;
        for(int32 L=0;L<Source.UploadMipCount();++L)
        {
            const auto& Mip=Source.Mips[L];
            if(Mip.Size!=FIntPoint(Source.OriginalSize.X>>L,Source.OriginalSize.Y>>L)
                ||int64(Mip.Size.X)*Mip.Size.Y!=Mip.Indices.Num()){return false;}
            auto& Pixels=Parsed.AddDefaulted_GetRef();Pixels.Reserve(Mip.Indices.Num());
            for(uint8 I:Mip.Indices){const auto P=ReservedMaskPixel(I,Zero,Table);Pixels.Add(P);Count+=P.R!=0;}
        }
        if(Parsed.IsEmpty()){return false;}Out=MoveTemp(Parsed);ReservedPixels=Count;return true;
    }
    bool DecodeSurfaceMips(TConstArrayView<uint8> Resource,FWadIndexedMipChain& Out)
    {
        if(Resource.Num()<4){return false;}
        const FIntPoint Size(Word(Resource,2),Word(Resource,0));
        if(Size.X<=0||Size.Y<=0||Size.X>4096||Size.Y>4096){return false;}
        int64 Expected=0;
        for(int32 Level=0;Level<AuthoredMipLevels;++Level){Expected+=4+int64(Size.X>>Level)*(Size.Y>>Level);}
        if(Expected!=Resource.Num()){return false;}
        FWadIndexedMipChain Parsed;Parsed.OriginalSize=Size;int32 At=0;
        for(int32 Level=0;Level<AuthoredMipLevels;++Level)
        {
            // The shipped resource repeats ORIGINAL height,width at every level.
            // Reduced dimensions come from the level, not the repeated header.
            if(Word(Resource,At)!=Size.Y||Word(Resource,At+2)!=Size.X){return false;}At+=4;
            FWadIndexedMip& Mip=Parsed.Mips.AddDefaulted_GetRef();Mip.Size={Size.X>>Level,Size.Y>>Level};
            const int32 Count=Mip.Size.X*Mip.Size.Y;Mip.Indices.SetNumUninitialized(Count);
            for(int32 Y=0;Y<Mip.Size.Y;++Y)for(int32 X=0;X<Mip.Size.X;++X)
            {Mip.Indices[Y*Mip.Size.X+X]=Resource[At+X*Mip.Size.Y+Y];}
            At+=Count;
        }
        Out=MoveTemp(Parsed);return true;
    }
    bool ExpandPixels(TConstArrayView<uint8> Indices,TConstArrayView<FColor> Palette,bool bZeroTransparent,
        TConstArrayView<uint8> ColorTable,TArray<FColor>& Out)
    {
        if(Palette.Num()!=256||(!ColorTable.IsEmpty()&&ColorTable.Num()!=256)){return false;}
        TArray<FColor> Parsed;Parsed.Reserve(Indices.Num());
        for(uint8 Index:Indices)
        {
            if(Index==0&&bZeroTransparent){Parsed.Add(FColor(0,0,0,0));continue;}
            FColor Pixel=Palette[ColorTable.IsEmpty()?Index:ColorTable[Index]];Pixel.A=255;Parsed.Add(Pixel);
        }
        Out=MoveTemp(Parsed);return true;
    }
    int32 SelectSurfaceMip(FIntPoint Size,bool bPlane,int32 StepX,int32 StepY)
    {
        if(Size.X<=0||Size.Y<=0){return 0;}
        if(bPlane&&(Size.X<64||Size.Y<64||Size.X==256)){return 0;}
        if(!bPlane&&Size.Y==256){return 0;}
        int32 Level=0;FIntPoint Mask=Size-FIntPoint(1,1);
        const auto Large=[](int32 Step){return Step<=-MipStep||Step>=MipStep;};
        while(Level<4)
        {
            if(!bPlane&&(Mask.X<=2||Mask.Y<=2)){break;}
            if(!Large(StepX)&&(!bPlane||!Large(StepY))){break;}
            StepX>>=1;StepY>>=1;Mask.X>>=1;Mask.Y>>=1;++Level;
        }
        return Level;
    }
    FString SHA1(TConstArrayView<uint8> Bytes)
    {
        FSHAHash Hash;FSHA1::HashBuffer(Bytes.GetData(),Bytes.Num(),Hash.Hash);return Hash.ToString();
    }
    UTexture2D* CreateSurfaceTexture(TConstArrayView<uint8> Resource,const FString& Entry,EWadArtPalette Domain)
    {
        FWadIndexedMipChain Chain;TArray<FColor> Palette;
        if(!DecodeSurfaceMips(Resource,Chain)||!LoadPalette(Domain,Palette)){return nullptr;}
        TArray<TArray<FColor>> Pixels;
        FWadArtProvenance Provenance;Provenance.Palette=Domain;Provenance.Encoding=EWadArtEncoding::Surface;
        Provenance.ResourcePath=TEXT("PICS.RES");Provenance.ArchiveEntry=Entry;Provenance.OriginalSize=Chain.OriginalSize;
        Provenance.bZeroTransparent=true;Provenance.bAuthoredMips=true;Provenance.SourceSHA1=SHA1(Resource);
        for(int32 I=0;I<Chain.UploadMipCount();++I)
        {
            auto& Mip=Pixels.AddDefaulted_GetRef();if(!ExpandPixels(Chain.Mips[I].Indices,Palette,true,{},Mip)){return nullptr;}
            const auto Bytes=MakeArrayView(reinterpret_cast<const uint8*>(Mip.GetData()),Mip.Num()*int32(sizeof(FColor)));
            Provenance.MipSHA1.Add(SHA1(Bytes));
        }
        if(!Provenance.IsValid()){return nullptr;}
        auto* Texture=UTexture2D::CreateTransient(Chain.OriginalSize.X,Chain.OriginalSize.Y,PF_B8G8R8A8);
        if(!Texture){return nullptr;}auto* Platform=Texture->GetPlatformData();Platform->Mips.Empty();
        for(int32 I=0;I<Pixels.Num();++I)
        {
            auto* Mip=new FTexture2DMipMap();Platform->Mips.Add(Mip);Mip->SizeX=Chain.Mips[I].Size.X;Mip->SizeY=Chain.Mips[I].Size.Y;Mip->SizeZ=1;
            Mip->BulkData.Lock(LOCK_READ_WRITE);void* Data=Mip->BulkData.Realloc(Pixels[I].Num()*sizeof(FColor));
            FMemory::Memcpy(Data,Pixels[I].GetData(),Pixels[I].Num()*sizeof(FColor));Mip->BulkData.Unlock();
        }
#if WITH_EDITORONLY_DATA
        // Transient preview data stays in the explicitly populated platform mips;
        // no editor Source compilation/placeholder can alter its dimensions.
        Texture->MipGenSettings=TMGS_LeaveExistingMips;
#endif
        Texture->Filter=TF_Nearest;Texture->NeverStream=true;Texture->AddressX=TA_Wrap;Texture->AddressY=TA_Wrap;Texture->SRGB=true;
        RecordSource(*Texture,Provenance);Texture->UpdateResource();return Texture;
    }
    bool RecordSource(UTexture2D& Texture,const FWadArtProvenance& Source)
    {
        if(!Source.IsValid()){return false;}
        auto* Data=Cast<UNativeWadArtSource>(Texture.GetAssetUserDataOfClass(UNativeWadArtSource::StaticClass()));
        if(!Data){Data=NewObject<UNativeWadArtSource>(&Texture);Texture.AddAssetUserData(Data);}
        // A different frame invalidates the old coverage until its pixels are
        // supplied. Metadata-only repeats retain a matching mask.
        if(Data->Source.OriginalSize!=Source.OriginalSize||Data->Source.MipSHA1!=Source.MipSHA1)
        {Data->OpaquePixels.Reset();}
        Data->Source=Source;return true;
    }
    bool RecordPicture(UTexture2D& Texture,EWadArtEncoding Encoding,EWadArtPalette Palette,
        const FString& RelativePath,FIntPoint Size,TConstArrayView<FColor> Pixels,
        bool bZeroTransparent,TConstArrayView<uint8> ColorTable)
    {
        if(Encoding==EWadArtEncoding::Surface||Size.X<=0||Size.Y<=0||int64(Size.X)*Size.Y!=Pixels.Num())
        {return false;}
        const FString Root=FPaths::ProjectDir()/TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Resources/ArtFinal");
        FWadArtProvenance Source;Source.Encoding=Encoding;Source.Palette=Palette;Source.ResourcePath=RelativePath;
        Source.ResourcePath.ReplaceInline(TEXT("\\"),TEXT("/"));Source.OriginalSize=Size;
        Source.bZeroTransparent=bZeroTransparent;Source.ColorTable.Append(ColorTable.GetData(),ColorTable.Num());
        // Validate the relative path before opening it.
        Source.SourceSHA1=FString::ChrN(40,TEXT('0'));Source.MipSHA1.Add(Source.SourceSHA1);
        if(!Source.IsValid()){return false;}
        TArray<uint8> Raw;if(!FFileHelper::LoadFileToArray(Raw,*(Root/Source.ResourcePath))){return false;}
        Source.SourceSHA1=SHA1(Raw);
        Source.MipSHA1[0]=SHA1(MakeArrayView(reinterpret_cast<const uint8*>(Pixels.GetData()),Pixels.Num()*int32(sizeof(FColor))));
        return RecordSource(Texture,Source)&&RecordOpacity(Texture,Size,Pixels);
    }
    bool RecordOpacity(UTexture2D& Texture,FIntPoint Size,TConstArrayView<FColor> Pixels)
    {
        auto* Data=Cast<UNativeWadArtSource>(Texture.GetAssetUserDataOfClass(UNativeWadArtSource::StaticClass()));
        if(!Data||Data->Source.OriginalSize!=Size||Size.X<=0||Size.Y<=0||Size.X>4096||Size.Y>4096
            ||int64(Size.X)*Size.Y!=Pixels.Num()){return false;}
        TArray<uint8> Bits;Bits.SetNumZeroed((Pixels.Num()+7)/8);
        for(int32 I=0;I<Pixels.Num();++I){if(Pixels[I].A!=0){Bits[I/8]|=uint8(1u<<(I%8));}}
        Data->OpaquePixels=MoveTemp(Bits);return true;
    }
    bool HasOpacity(const UTexture2D& Texture)
    {
        const auto* Data=Cast<UNativeWadArtSource>(const_cast<UTexture2D&>(Texture).GetAssetUserDataOfClass(UNativeWadArtSource::StaticClass()));
        if(!Data){return false;}const auto S=Data->Source.OriginalSize;
        if(S.X<=0||S.Y<=0||S.X>4096||S.Y>4096){return false;}
        const int64 Count=(int64(S.X)*S.Y+7)/8;
        if(Data->OpaquePixels.Num()==Count){return true;}
        const auto* Stored=StoredCoverage(Texture,Data->Source);
        return Stored&&Stored->Bits.Num()==Count;
    }
    bool IsOpaque(const UTexture2D& Texture,int32 X,int32 Y)
    {
        if(!HasOpacity(Texture)){return false;}
        const auto* Data=Cast<UNativeWadArtSource>(const_cast<UTexture2D&>(Texture).GetAssetUserDataOfClass(UNativeWadArtSource::StaticClass()));
        const auto S=Data->Source.OriginalSize;if(X<0||Y<0||X>=S.X||Y>=S.Y){return false;}
        const int32 I=Y*S.X+X;
        if(Data->OpaquePixels.Num()==(int64(S.X)*S.Y+7)/8){return (Data->OpaquePixels[I/8]&(1u<<(I%8)))!=0;}
        const auto* Stored=StoredCoverage(Texture,Data->Source);
        return Stored&&(Stored->Bits[I/8]&(1u<<(I%8)))!=0;
    }
    const FWadArtProvenance* GetSource(const UTexture2D& Texture)
    {
        const auto* Data=Cast<UNativeWadArtSource>(const_cast<UTexture2D&>(Texture).GetAssetUserDataOfClass(UNativeWadArtSource::StaticClass()));
        return Data?&Data->Source:nullptr;
    }
}
