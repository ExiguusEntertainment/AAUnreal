#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "NativeWadItemGlow.h"
#include "NativeWadScript.h"
#include "UObject/StrongObjectPtr.h"
#include "NativeWadInterface.generated.h"

class UAudioComponent;
class UCanvas;
class UTexture2D;
class UNativeWadTownData;
struct FURL;

USTRUCT()
struct FWadInterfaceBitmap
{
    GENERATED_BODY()
    UPROPERTY() FIntPoint Size = FIntPoint::ZeroValue;
    UPROPERTY() TArray<FColor> Pixels;
};

// Small, independently cooked originals used by both HUDs. No runtime dependency
// on the loose game archives, and no need to regenerate any maps or inventories.
UCLASS()
class AAORIGINAL_API UNativeWadInterfaceData : public UDataAsset
{
    GENERATED_BODY()

public:
    static constexpr const TCHAR* ObjectPath = TEXT("/Game/WadInterface/Graphics/ClassicInterface.ClassicInterface");
    static const UNativeWadInterfaceData* LoadCatalog();

    UPROPERTY() TArray<uint8> TitleIndices;
    UPROPERTY() TArray<FColor> TitlePalette;
    UPROPERTY() TArray<FColor> Look;
    UPROPERTY() TArray<FColor> NoLook;
    UPROPERTY() FWadSoundSample Lightning;
    UPROPERTY() FWadSoundSample Button;
    UPROPERTY() TMap<FName, FWadInterfaceBitmap> BannerPictures;
    UPROPERTY() TMap<int32, FWadSoundSample> Sayings;
    UPROPERTY() TMap<int32, FWadItemGlowMask> ItemGlows;
};

namespace NativeWadInterface
{
    inline constexpr int32 TitleWidth = 320, TitleHeight = 200, PagePixels = TitleWidth * TitleHeight;
    inline constexpr int32 TitlePageCount = 4;
    inline constexpr int32 EyeWidth = 17, EyeHeight = 11;
    AAORIGINAL_API UTexture2D* Eye(bool bValid);
    AAORIGINAL_API void PlayButton(UWorld& World);
    AAORIGINAL_API UTexture2D* BannerPicture(FName Name);
    AAORIGINAL_API void PlaySaying(UWorld& World, int32 Number);

    struct FTitleFrame
    {
        int32 Page = INDEX_NONE;
        float White = 0.f;
        float Black = 0.f;
    };

    // A negative page finishes the sequence. Times are relative to the first drawn frame.
    AAORIGINAL_API FTitleFrame FrameAt(double Elapsed);
    AAORIGINAL_API bool ShouldShowTitle(const FURL& URL, bool bInteractiveGame);

    class FTitle
    {
    public:
        bool Start(UWorld& World);
        bool Draw(UWorld& World, UCanvas& Canvas, const UNativeWadTownData& Content);
        void Finish();

    private:
        double StartedAt = 0.;
        FString Version;
        TStrongObjectPtr<UTexture2D> Pictures[TitlePageCount];
        TWeakObjectPtr<UAudioComponent> Lightning;
    };
}
