#pragma once

#include "CoreMinimal.h"
#include "NativeWadItemGlow.generated.h"

class UCanvas;

// Compact source-sized mask. Zero keeps the original RGB item icon unchanged.
USTRUCT()
struct FWadItemGlowMask
{
    GENERATED_BODY()

    UPROPERTY() FIntPoint Size = FIntPoint::ZeroValue;
    UPROPERTY() TArray<uint8> Indices;
};

namespace NativeWadItemGlow
{
#if WITH_EDITOR
    AAORIGINAL_API bool Import(TMap<int32, FWadItemGlowMask>& Out, FOutputDevice& Output);
#endif
    void Draw(UCanvas& Canvas, int32 Type, FIntPoint Size, FVector2D Origin, double Scale,
        TConstArrayView<FColor> Palette);
}
