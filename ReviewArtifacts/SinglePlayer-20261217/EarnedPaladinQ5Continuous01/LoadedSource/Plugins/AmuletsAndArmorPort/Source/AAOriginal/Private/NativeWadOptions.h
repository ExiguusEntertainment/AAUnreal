#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"

class UAudioComponent;
struct FWadTownFont;

namespace NativeWadOptions
{
    enum class EAudioChannel : uint8 { Music, Effects };
    struct FAudioPreferences
    {
        bool bMusic = true;
        bool bEffects = true;
        float MusicVolume = 1.0f;
        float EffectsVolume = 1.0f;
    };

    struct FGameplayPreferences
    {
        TMap<FName,FKey> Keys;
        bool bInvertMouse = false;
        bool bHeadBob = false;
        bool bDyingDropsItems = true;
        float MouseSensitivity = 1.0f;
        float KeyboardTurnDegrees = 120.0f;
    };
    AAORIGINAL_API const FGameplayPreferences& GetGameplayPreferences();
    AAORIGINAL_API TArray<FName> GameplayActions();
    AAORIGINAL_API FKey GetGameplayKey(FName Action);
    AAORIGINAL_API bool RebindGameplayKey(FName Action,FKey Key);
    AAORIGINAL_API bool UnbindGameplayKey(FName Action);

    AAORIGINAL_API void SetGameplayPreferences(FGameplayPreferences Preferences);

    // These are user preferences, separate from any character or campaign checkpoint.
    AAORIGINAL_API const FAudioPreferences& GetAudioPreferences();
    AAORIGINAL_API FString AudioSettingsPath();
    AAORIGINAL_API void SetAudioPreferences(FAudioPreferences Preferences);
    AAORIGINAL_API float EffectiveVolume(EAudioChannel Channel, float AuthoredVolume);
    AAORIGINAL_API void TrackAudio(UAudioComponent* Audio, EAudioChannel Channel, float AuthoredVolume);

    const FString& Credits();
    const FString& Controls();
    AAORIGINAL_API int32 TextLineCount(const FString& Text, const FWadTownFont& Font, int32 Width);
}
