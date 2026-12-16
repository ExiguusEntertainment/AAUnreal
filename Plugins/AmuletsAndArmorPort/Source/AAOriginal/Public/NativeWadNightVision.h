#pragma once

#include "CoreMinimal.h"

class UPrimitiveComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;
struct FPostProcessSettings;

namespace NativeWadNightVision
{
    inline constexpr int32 SkyStencil = 254;
    inline constexpr const TCHAR* MaterialPath = TEXT("/Game/WadInterface/Effects/M_WadNightVision.M_WadNightVision");
    inline constexpr const TCHAR* SwatchMaterialPath = TEXT("/Game/WadInterface/Effects/M_WadNightVisionSwatch.M_WadNightVisionSwatch");
    inline constexpr const TCHAR* PowerParameter = TEXT("NightVisionPower");
    inline constexpr const TCHAR* SourceSpriteModeParameter=TEXT("SourceSpriteMode");
    // Per-view owner/MID; removes duplicate instances of this owned parent only.
    AAORIGINAL_API UMaterialInstanceDynamic* ConfigureView(FPostProcessSettings& Settings,UObject& Owner,
        UMaterialInstanceDynamic* Existing,int32 Power,bool SourceSpriteMode);

    AAORIGINAL_API void MarkSky(UPrimitiveComponent& Component);
    // Startup/first-use priming requests background editor compilation and an
    // asynchronous actual-render-resource proof. Cooked builds only validate.
    AAORIGINAL_API void PrimeRendering(UMaterialInterface& Parent);
    AAORIGINAL_API bool IsRenderingReady(UMaterialInterface& Parent);

    // Native policy: strongest surviving owner, never summed. The source directly
    // assigned the last-started power and reset it when ANY owner stopped.
    inline int32 BoundPower(int32 Power) { return FMath::Clamp(Power, 0, 127); }
    // VIEW.C782 shifts bounded SeeDark power by1; 3D_VIEW.C3261 adds then clamps.
    inline int32 SourceSpriteShade(int32 SectorShade,int32 Power)
    {return FMath::Clamp(FMath::Clamp(SectorShade,0,63)+(BoundPower(Power)>>1),0,63);}

    inline bool IsVisibleSky(int32 Stencil, float CustomDepth, float SceneDepth)
    {
        // UE bIsSky uses SkyPass without scene-depth writes. Clear/far scene depth
        // is sky too; only opaque geometry in FRONT of sky depth cancels the mask.
        return Stencil == SkyStencil && CustomDepth > 0.0f && SceneDepth > 0.0f
            && SceneDepth >= CustomDepth - FMath::Max(1.0f, CustomDepth * 0.0001f);
    }
    inline bool IsVisibleSourceSprite(int32 Stencil,float CustomDepth,float SceneDepth)
    {
        return Stencil>=32&&Stencil<=95&&CustomDepth>0&&SceneDepth>0
            &&FMath::Abs(CustomDepth-SceneDepth)<=FMath::Max(0.02f,FMath::Abs(SceneDepth)*0.0000001f);
    }
    // SDR approximation after tonemapping: neutral luminance-weighted shadow gain,
    // not the original indexed-palette shade table. Black texels remain black.
    inline FLinearColor Lift(FLinearColor Color, int32 Power, bool bVisibleSky)
    {
        if (bVisibleSky || Power <= 0) { return Color; }
        const float Luminance = FMath::Clamp(0.2126f * Color.R + 0.7152f * Color.G + 0.0722f * Color.B, 0.0f, 1.0f);
        const float Gain = 1.0f + 2.0f * BoundPower(Power) / 127.0f * FMath::Square(1.0f - Luminance);
        return FLinearColor(FMath::Clamp(Color.R * Gain, 0.0f, 1.0f), FMath::Clamp(Color.G * Gain, 0.0f, 1.0f),
            FMath::Clamp(Color.B * Gain, 0.0f, 1.0f), Color.A);
    }
}
