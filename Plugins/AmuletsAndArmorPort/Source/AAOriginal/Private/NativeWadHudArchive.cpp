#include "NativeWadHudArchive.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace NativeWadHudArchive
{
    TConstArrayView<uint8> FindEntry(TConstArrayView<uint8> Archive, const FString& Path)
    {
        const auto U16 = [&Archive](int64 At) { return uint16(Archive[At]) | (uint16(Archive[At+1]) << 8); };
        const auto U32 = [&Archive](int64 At) { return uint32(Archive[At]) | (uint32(Archive[At+1]) << 8) | (uint32(Archive[At+2]) << 16) | (uint32(Archive[At+3]) << 24); };
        TArray<FString> Parts; Path.ParseIntoArray(Parts,TEXT("/"));
        int64 Directory = 0;
        for (int32 Part = 0; Part < Parts.Num(); ++Part)
        {
            if (Directory < 0 || Directory+14 > Archive.Num() || U32(Directory) != 0x21736552u) { return {}; }
            const uint32 Index = U32(Directory+4), Size = U32(Directory+8);
            const uint16 Count = U16(Directory+12);
            if (Size != uint32(Count)*39 || int64(Index)+Size > Archive.Num()) { return {}; }
            bool bFound = false;
            for (int32 Entry = 0; Entry < Count; ++Entry)
            {
                const int64 At = int64(Index)+Entry*39;
                if (Archive[At]!='R'||Archive[At+1]!='e'||Archive[At+2]!='S'||Archive[At+3]!=0) { return {}; }
                FString Name;
                for (int32 C=0;C<14&&Archive[At+4+C];++C) { Name.AppendChar(TCHAR(Archive[At+4+C])); }
                if (Name != Parts[Part]) { continue; }
                const uint32 Offset=U32(At+18), Length=U32(At+22);
                if (int64(Offset)+Length > Archive.Num()) { return {}; }
                const bool bDirectory = (Archive[At+28]&0xF0)==0x10;
                if (Part+1 < Parts.Num())
                { if (!bDirectory) { return {}; } Directory=Offset; bFound=true; break; }
                if (bDirectory || Length<4) { return {}; }
                return Archive.Slice(int32(Offset),int32(Length));
            }
            if (!bFound) { return {}; }
        }
        return {};
    }
    bool DecodePicture(TConstArrayView<uint8> Archive, const FString& Path, TArray<uint8>& Bytes)
    {
        if (Path != TEXT("UI/3DUI/KEYBUT") && Path != TEXT("UI/3DUI/ESCMLINE")) { return false; }
        const auto Picture = FindEntry(Archive, Path);
        if (Picture.Num() < 4) { return false; }
        const int32 Width=Picture[0] | (Picture[1]<<8), Height=Picture[2] | (Picture[3]<<8);
        const int64 PixelBytes=int64(Width)*Height;
        // These two controls have an extra allocation row, unlike full startup screens.
        if (Width<=0||Height<=0||Picture.Num()!=PixelBytes+Width+4) { return false; }
        Bytes.Reset(); Bytes.Append(Picture.GetData(),int32(PixelBytes)+4); return true;
    }
    bool ReadNormalFont(TArray<uint8>& Bytes)
    {
        TArray<uint8> Archive;
        if(!FFileHelper::LoadFileToArray(Archive,*(FPaths::ProjectDir()/TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Exe/SAMPLE.RES")))||Archive.Num()<14){return false;}
        const auto U16=[&Archive](int64 At){return uint16(Archive[At])|(uint16(Archive[At+1])<<8);};
        const auto U32=[&Archive](int64 At){return uint32(Archive[At])|(uint32(Archive[At+1])<<8)|(uint32(Archive[At+2])<<16)|(uint32(Archive[At+3])<<24);};
        const uint32 Index=U32(4),Size=U32(8);const uint16 Count=U16(12);
        if(U32(0)!=0x21736552u||Size!=uint32(Count)*39||int64(Index)+Size>Archive.Num()){return false;}
        for(int32 I=0;I<Count;++I)
        {
            const int64 At=int64(Index)+I*39;FString Name;
            for(int32 C=0;C<14&&Archive[At+4+C];++C){Name.AppendChar(TCHAR(Archive[At+4+C]));}
            if(Name!=TEXT("FontNormal")){continue;}
            const uint32 Offset=U32(At+18),Length=U32(At+22);
            if(Archive[At]!='R'||Archive[At+1]!='e'||Archive[At+2]!='S'||Archive[At+3]!=0
                ||(Archive[At+28]&0xF0)!=0||int64(Offset)+Length>Archive.Num()||Length<261){return false;}
            if(Archive[Offset]!='F'||Archive[Offset+1]!='o'||Archive[Offset+2]!='n'||Archive[Offset+3]!=0
                ||Archive[Offset+4]!=8||Length!=5+256*9){return false;}
            Bytes.Reset();Bytes.Append(Archive.GetData()+Offset,Length);return true;
        }
        return false;
    }
    bool ReadPicture(const FString& Path,TArray<uint8>& Bytes)
    {
        if (Path != TEXT("UI/3DUI/KEYBUT") && Path != TEXT("UI/3DUI/ESCMLINE")) { return false; }
        TArray<uint8> Archive;
        return FFileHelper::LoadFileToArray(Archive,*(FPaths::ProjectDir()/TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Exe/PICS.RES")))
            && DecodePicture(Archive,Path,Bytes);
    }
}
