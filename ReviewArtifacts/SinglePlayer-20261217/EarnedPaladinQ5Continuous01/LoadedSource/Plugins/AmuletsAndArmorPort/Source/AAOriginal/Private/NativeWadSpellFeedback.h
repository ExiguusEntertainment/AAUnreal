#pragma once

#include "CoreMinimal.h"
#include "NativeWadPlayerEffects.h"
#include "NativeWadRules.h"

class ANativeWadPlayer;
class UNativeWadHudData;

// Presentation only. The caller remains responsible for costs, ownership and effects.
namespace NativeWadSpellFeedback
{
    enum class ECastResult : uint8 { Fizzle, Exhausted, Invalid, Paused, Defeated };
    struct FCue
    {
        FString Message;
        FIntVector Flash = FIntVector::ZeroValue;
        int32 Sound = 0;
        uint8 Volume = 255;
        bool bAreaSound = true;
        int32 AreaRadius = 500;
    };

    AAORIGINAL_API TArray<FCue> CastResult(ECastResult Result);
    // Source EFFECT.C can emit more than one cue (LOW_GRAVITY falls through LAVA_WALK).
    AAORIGINAL_API TArray<FCue> EffectStarted(const NativeWadRules::FWadSpell& Spell,
        int32 PoisonBefore = 0, bool bCreatedObject = true);
    AAORIGINAL_API int32 SourcePlayerEffectType(const FWadTimedPlayerEffect& Effect);
    AAORIGINAL_API TArray<FCue> PlayerEffectStarted(int32 SourceType, int32 Power);
    // TotalSourcePower includes the owner being removed, as in original EffectStopPlayerEffect.
    AAORIGINAL_API FString PlayerEffectStopped(int32 SourceType, int32 Power, int32 TotalSourcePower);
    AAORIGINAL_API bool IsIconBright(int32 RemainingSourceTicks);
    AAORIGINAL_API void Present(ANativeWadPlayer& Player, TConstArrayView<FCue> Cues);
    AAORIGINAL_API void PresentAt(ANativeWadPlayer& Player,TConstArrayView<FCue> Cues,const FVector& Position);
    AAORIGINAL_API void PresentRemovedSpellEffects(ANativeWadPlayer& Player,
        TConstArrayView<FWadTimedPlayerEffect> Before, TConstArrayView<FWadTimedPlayerEffect> After,
        bool bEquippedEffectsUnready=false);
#if WITH_EDITOR
    AAORIGINAL_API bool ImportCatalogSamples(UNativeWadHudData& Catalog, FOutputDevice& Output);
#endif
}
