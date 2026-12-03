#pragma once
#include "CoreMinimal.h"
class UCanvas;
class UNativeWadTownData;
struct FNativeWadCharacterPreview;
namespace NativeWadCharacterMiniature
{
    inline constexpr int32 PartCount=7;
    // PLAYER.C draws numeric VIEWFILE body order; its unused reorder[] is not applied.
    enum EPart : int32 { Head,Chest,LeftArm,RightArm,Legs,Weapon,Shield };
    AAORIGINAL_API FName PictureKey(int32 PackedBodyPart);
    AAORIGINAL_API TArray<int32> ResolveParts(const UNativeWadTownData& Catalog,const FNativeWadCharacterPreview& Preview);
}
AAORIGINAL_API void DrawWadCharacterMiniature(UCanvas& Canvas,const UNativeWadTownData& Catalog,
    const FNativeWadCharacterPreview& Preview,FVector2D ScreenOrigin,double ScreenScale);
