#pragma once
#include "CoreMinimal.h"

// Exact original escape-menu resources missing from the loose ArtFinal tree.
namespace NativeWadHudArchive
{
    AAORIGINAL_API bool ReadNormalFont(TArray<uint8>& Bytes);
    AAORIGINAL_API bool ReadPicture(const FString& Path, TArray<uint8>& Bytes);
    AAORIGINAL_API bool DecodePicture(TConstArrayView<uint8> Archive, const FString& Path, TArray<uint8>& Bytes);
}
