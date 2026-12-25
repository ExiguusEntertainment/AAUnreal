#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR

#include "NativeWadHudData.h"

struct AAORIGINAL_API FWadAuthoredItem
{
    FWadInventoryDetails Details;
    FString Picture;
    int32 FullType = 0;
    TArray<uint8> ColorTable;
    int32 Weight = 0;
    int32 Radius = 0;
    uint16 MoveAttributes = 0;
    bool bPassable = true;
    bool bHanging = false;
    bool bRaised = false;

    FString AssetName() const;
    FString WorldMaterialPackage() const;
};

// Validates the complete source INF numeric layout and returns stance0/frame0/angle0.
// Negative picture IDs retain the original mirrored-orientation sign.
AAORIGINAL_API bool ParseWadObjectInitialPicture(TConstArrayView<int32> Values, int32& SignedPicture);

// Shipped DES00826 differs from its authoring TXT. Strict71-byte validation,
// transactional override; missing/malformed data never becomes a TXT fallback.
AAORIGINAL_API bool ApplyWadShippedPotion826Rule(TConstArrayView<uint8> Bytes,FWadInventoryDetails& Details,FString& Error);

AAORIGINAL_API bool ReadWadAuthoredItems(const TSet<int32>& ThingTypes, TMap<int32, FWadAuthoredItem>& Items, FOutputDevice& Output);
AAORIGINAL_API bool ReadWadShopStock(bool bBank, TMap<int32, int32>& Tiers, FOutputDevice& Output);
bool ReadWadStartingEquipment(TArray<FWadStartingEquipment>& Equipment, FOutputDevice& Output);

#endif
