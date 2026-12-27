#pragma once
#include "CoreMinimal.h"

// Exact original escape-menu resources missing from the loose ArtFinal tree.
namespace NativeWadHudArchive
{
    // Entry paths are relative to the in-memory resource tree, with no disk fallback.
    AAORIGINAL_API TConstArrayView<uint8> FindEntry(TConstArrayView<uint8> Archive, const FString& Path);
    AAORIGINAL_API bool ReadNormalFont(TArray<uint8>& Bytes);
    AAORIGINAL_API bool ReadPicture(const FString& Path, TArray<uint8>& Bytes);
    AAORIGINAL_API bool DecodePicture(TConstArrayView<uint8> Archive, const FString& Path, TArray<uint8>& Bytes);
}
