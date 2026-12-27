#include "ImportNativeWadInterfaceCommandlet.h"

#include "../../AAOriginal/Private/NativeWadHudArchive.h"
#include "../../AAOriginal/Private/NativeWadInterface.h"
#include "NativeWadArt.h"
#include "Misc/FileHelper.h"
#include "Misc/OutputDeviceRedirector.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"

UImportNativeWadInterfaceCommandlet::UImportNativeWadInterfaceCommandlet()
{
    IsClient = false;
    IsServer = false;
    IsEditor = true;
    LogToConsole = true;
}

int32 UImportNativeWadInterfaceCommandlet::Main(const FString& Params)
{
    using namespace NativeWadInterface;
    const FString Root = FPaths::ProjectDir() / TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Exe");
    TArray<uint8> Archive;
    TArray<FColor> Palette, EyePalette;
    TMap<int32, FWadSoundSample> Sounds;
    TMap<int32, FWadItemGlowMask> ItemGlows;
    if (!FFileHelper::LoadFileToArray(Archive, *(Root / TEXT("PICS.RES")))
        || !NativeWadArt::LoadPalette(EWadArtPalette::WorldStandard, Palette)
        || !NativeWadArt::LoadPalette(EWadArtPalette::InterfaceGame, EyePalette)
        || !ImportWadSoundSamples(Root / TEXT("SOUNDS.RES"), {3501, 6003}, Sounds, *GLog)
        || !NativeWadItemGlow::Import(ItemGlows, *GLog))
    {
        UE_LOG(LogTemp, Error, TEXT("Cannot import the original interface resources."));
        return 1;
    }
    TArray<uint8> Indices;
    for (const TCHAR* Path : {TEXT("UI/SCREENS/COMPANY"), TEXT("UI/SCREENS/PRESENTS"), TEXT("UI/SCREENS/BEGIN1")})
    {
        const auto Entry = NativeWadHudArchive::FindEntry(Archive, Path);
        if (Entry.Num() != 4 + PagePixels || (Entry[0] | Entry[1] << 8) != TitleWidth || (Entry[2] | Entry[3] << 8) != TitleHeight)
        {
            UE_LOG(LogTemp, Error, TEXT("Missing or malformed original title picture %s."), Path);
            return 1;
        }
        Indices.Append(Entry.GetData() + 4, PagePixels);
    }
    const auto ReadEye = [&](const TCHAR* Path, TArray<FColor>& Colors)
    {
        FWadIndexedMipChain Sprite;
        if (!NativeWadArt::DecodeSpriteIndices(NativeWadHudArchive::FindEntry(Archive, Path), Sprite)
            || Sprite.OriginalSize != FIntPoint(EyeWidth, EyeHeight)) { return false; }
        for (uint8 Index : Sprite.Mips[0].Indices) { Colors.Add(Index ? EyePalette[Index] : FColor::Transparent); }
        return true;
    };
    TArray<FColor> Look, NoLook;
    if (!ReadEye(TEXT("UI/MOUSE/LOOK"), Look) || !ReadEye(TEXT("UI/MOUSE/NOLOOK"), NoLook))
    {
        UE_LOG(LogTemp, Error, TEXT("Missing or malformed original inspection cursor."));
        return 1;
    }

    const FString PackageName = FPackageName::ObjectPathToPackageName(FString(UNativeWadInterfaceData::ObjectPath));
    const FString File = FPackageName::LongPackageNameToFilename(PackageName, FPackageName::GetAssetPackageExtension());
    UNativeWadInterfaceData* Data = nullptr;
    if (FPaths::FileExists(File))
    {
        Data = LoadObject<UNativeWadInterfaceData>(nullptr, UNativeWadInterfaceData::ObjectPath);
        if (!Data)
        {
            UE_LOG(LogTemp, Error, TEXT("Cannot safely update existing interface package %s."), *File);
            return 1;
        }
        Data->GetOutermost()->FullyLoad();
    }
    else
    {
        Data = NewObject<UNativeWadInterfaceData>(CreatePackage(*PackageName),
            FName(*FPackageName::GetLongPackageAssetName(PackageName)), RF_Public | RF_Standalone);
    }
    Data->TitleIndices = MoveTemp(Indices);
    Data->TitlePalette = MoveTemp(Palette);
    Data->Look = MoveTemp(Look);
    Data->NoLook = MoveTemp(NoLook);
    Data->Lightning = MoveTemp(Sounds.FindChecked(3501));
    Data->Button = MoveTemp(Sounds.FindChecked(6003));
    Data->ItemGlows = MoveTemp(ItemGlows);
    FSavePackageArgs Args;
    Args.TopLevelFlags = RF_Public | RF_Standalone;
    if (!UPackage::SavePackage(Data->GetOutermost(), Data, *File, Args))
    {
        UE_LOG(LogTemp, Error, TEXT("Failed to save %s."), *File);
        return 1;
    }
    UE_LOG(LogTemp, Display, TEXT("Saved 3 title pictures, 2 eye cursors, 2 original cues and %d glow masks to %s."),
        Data->ItemGlows.Num(), *File);
    return 0;
}
