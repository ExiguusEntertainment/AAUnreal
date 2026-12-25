#pragma once

#include "CoreMinimal.h"

class UCanvas;
class ANativeWadPlayer;
class UNativeWadHudData;

struct FWadActiveEffectIcon
{
    FString Owner;
    int32 SourceType=0;
    int32 RemainingTicks=0; // Source0 is a permanent owner, and draws dim.
};
struct FWadPlacedEffectIcon
{
    FWadActiveEffectIcon Effect;
    FIntPoint Position=FIntPoint::ZeroValue;
    bool bBright=false;
};
namespace NativeWadEffectIcons
{
    enum class EVariant : uint8 { Bright, Dim, Shadow };
    inline constexpr int32 SourceTypeCount=41;
    // Spacing is21px up/25px left, independent of the source picture dimensions.
    AAORIGINAL_API bool PictureSize(TConstArrayView<uint8> Picture,FIntPoint& OutSize);
    AAORIGINAL_API int32 RemainingTicks(double Seconds);
    AAORIGINAL_API FName PictureKey(int32 SourceType,EVariant Variant=EVariant::Bright);
    AAORIGINAL_API TArray<FWadPlacedEffectIcon> Layout(TConstArrayView<FWadActiveEffectIcon> Effects,
        bool bBannerOpen,TConstArrayView<int32> AvailableTypes);
    // Exact masked index handling. Shadow/dim map through PALINDEX rows0/25;
    // opacity comes from the original index, not the shaded result.
    AAORIGINAL_API bool DecodePicture(TConstArrayView<uint8> Picture,TConstArrayView<FColor> Palette,
        TConstArrayView<uint8> ShadeIndex,EVariant Variant,TArray<FColor>& Out);
}
AAORIGINAL_API void DrawWadEffectIcons(UCanvas& Canvas,const ANativeWadPlayer& Player,
    const UNativeWadHudData& Catalog,FVector2D Origin,double Scale);
