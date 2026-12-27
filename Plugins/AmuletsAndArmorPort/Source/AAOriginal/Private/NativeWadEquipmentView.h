#pragma once
#include "CoreMinimal.h"
#include "NativeWadCharacters.h"
class ANativeWadPlayer;
class UNativeWadHudData;
class UNativeWadTownData;
class UCanvas;
namespace NativeWadEquipmentView
{
    struct FPresentation
    {
        FNativeWadCharacterPreview Miniature;
        TArray<int32> Percentages; // Source fields 500 through 507 in form order.
    };
    AAORIGINAL_API FPresentation Build(const ANativeWadPlayer& Player);
    AAORIGINAL_API FVector2D JewelryOrigin(int32 Location,FIntPoint NaturalSize);
    AAORIGINAL_API const UNativeWadTownData* LoadArt();
    AAORIGINAL_API void Draw(UCanvas& Canvas,const UNativeWadHudData& Catalog,const UNativeWadTownData& Art,
        const ANativeWadPlayer& Player,FVector2D Origin,double Scale,TConstArrayView<FColor> Palette = {});
}
