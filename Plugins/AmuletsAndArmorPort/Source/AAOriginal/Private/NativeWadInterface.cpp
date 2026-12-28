#include "NativeWadInterface.h"

#include "AudioDeviceHandle.h"
#include "CanvasItem.h"
#include "Components/AudioComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/ConfigCacheIni.h"
#include "NativeWadOptions.h"
#include "NativeWadSourceAudio.h"
#include "NativeWadTown.h"
#include "Sound/SoundWaveProcedural.h"
#include "TextureResource.h"
#include "TimerManager.h"

const UNativeWadInterfaceData* UNativeWadInterfaceData::LoadCatalog()
{
    static TStrongObjectPtr<UNativeWadInterfaceData> Data(LoadObject<UNativeWadInterfaceData>(nullptr, ObjectPath));
    return Data.Get();
}

namespace NativeWadInterface
{
    static UTexture2D* MakePicture(int32 Width, int32 Height, TConstArrayView<FColor> Pixels)
    {
        if (Pixels.Num() != Width * Height) { return nullptr; }
        const TConstArrayView64<uint8> Bytes(reinterpret_cast<const uint8*>(Pixels.GetData()), Pixels.Num() * sizeof(FColor));
        UTexture2D* Texture = UTexture2D::CreateTransient(Width, Height, PF_B8G8R8A8, NAME_None, Bytes);
        if (Texture)
        {
            Texture->Filter = TF_Nearest;
            Texture->NeverStream = true;
            Texture->SRGB = true;
            Texture->UpdateResource();
        }
        return Texture;
    }

    UTexture2D* Eye(bool bValid)
    {
        static TStrongObjectPtr<UTexture2D> Look, NoLook;
        auto& Cached = bValid ? Look : NoLook;
        if (!Cached.IsValid())
        {
            if (const auto* Data = UNativeWadInterfaceData::LoadCatalog())
            {
                Cached.Reset(MakePicture(EyeWidth, EyeHeight, bValid ? Data->Look : Data->NoLook));
            }
        }
        return Cached.Get();
    }

    static UAudioComponent* PlayEffect(UWorld& World, const FWadSoundSample& Sample)
    {
        using namespace NativeWadOptions;
        if (!World.AllowAudioPlayback() || !World.GetAudioDevice().IsValid()) { return nullptr; }
        const float Gain = EffectiveVolume(EAudioChannel::Effects, 1.f);
        if (Gain <= 0.f) { return nullptr; }
        auto* Wave = NativeWadSourceAudio::Make(Sample, false, 32768);
        if (!Wave) { return nullptr; }
        auto* Audio = UGameplayStatics::SpawnSound2D(&World, Wave, Gain);
        if (Audio)
        {
            TrackAudio(Audio, EAudioChannel::Effects, 1.f);
            // A procedural wave returns silence on underflow until explicitly stopped.
            FTimerHandle Timeout;
            World.GetTimerManager().SetTimer(Timeout, Audio, &UAudioComponent::Stop, Wave->Duration + 0.05f, false);
        }
        return Audio;
    }

    UTexture2D* BannerPicture(FName Name)
    {
        static TMap<FName, TStrongObjectPtr<UTexture2D>> Cache;
        if (const auto* Entry = Cache.Find(Name)) { return Entry->Get(); }
        const auto* Data = UNativeWadInterfaceData::LoadCatalog();
        const auto* Bitmap = Data ? Data->BannerPictures.Find(Name) : nullptr;
        if (!Bitmap) { return nullptr; }
        auto* Texture = MakePicture(Bitmap->Size.X, Bitmap->Size.Y, Bitmap->Pixels);
        if (Texture) { Cache.FindOrAdd(Name).Reset(Texture); }
        return Texture;
    }

    void PlaySaying(UWorld& World, int32 Number)
    {
        const auto* Data = UNativeWadInterfaceData::LoadCatalog();
        if (const auto* Clip = Data ? Data->Sayings.Find(Number) : nullptr) { PlayEffect(World, *Clip); }
    }

    void PlayButton(UWorld& World)
    {
        if (const auto* Data = UNativeWadInterfaceData::LoadCatalog()) { PlayEffect(World, Data->Button); }
    }

    FTitleFrame FrameAt(double Elapsed)
    {
        // TESTME.C IShowScreen uses 70 Hz. COLOR.C fades over 31 two-ms steps.
        // Include the original shareware BEGIN2 story card in the normal port intro.
        constexpr double Holds[] = {400. / 70., 250. / 70., 1000. / 70., 350. / 70.};
        static_assert(UE_ARRAY_COUNT(Holds) == TitlePageCount);
        constexpr double Fade = 0.062, BlackBeforeTitle = 0.350;
        Elapsed = FMath::Max(0., Elapsed);
        for (int32 Page = 0; Page < UE_ARRAY_COUNT(Holds); ++Page)
        {
            const double End = Holds[Page] + Fade + (Page == 1 ? BlackBeforeTitle : 0.);
            if (Elapsed < End)
            {
                const float Flash = Page == 0 ? float(FMath::Max(0., 1. - Elapsed * 70. / 64.)) : 0.f;
                return {Page, Flash, float(FMath::Clamp((Elapsed - Holds[Page]) / Fade, 0., 1.))};
            }
            Elapsed -= End;
        }
        return {};
    }

    bool ShouldShowTitle(const FURL& URL, bool bInteractiveGame)
    {
        return (bInteractiveGame || URL.HasOption(TEXT("WadTitlePreview")))
            && !URL.HasOption(TEXT("WadLoad")) && !URL.HasOption(TEXT("WadReview"))
            && !URL.HasOption(TEXT("WadCampaignVerification")) && !URL.HasOption(TEXT("WadSkipCharacterFrontend"))
            && !URL.HasOption(TEXT("WadSkipTitle"));
    }

    bool FTitle::Start(UWorld& World)
    {
        const auto* Data = UNativeWadInterfaceData::LoadCatalog();
        if (!Data || Data->TitlePalette.Num() != 256 || Data->TitleIndices.Num() != TitlePageCount * PagePixels) { return false; }
        TArray<FColor> Pixels;
        Pixels.SetNumUninitialized(PagePixels);
        for (int32 Page = 0; Page < UE_ARRAY_COUNT(Pictures); ++Page)
        {
            for (int32 I = 0; I < PagePixels; ++I) { Pixels[I] = Data->TitlePalette[Data->TitleIndices[Page * PagePixels + I]]; }
            Pictures[Page].Reset(MakePicture(TitleWidth, TitleHeight, Pixels));
            if (!Pictures[Page].IsValid()) { Finish(); return false; }
        }
        FString ProjectVersion;
        if (GConfig && GConfig->GetString(TEXT("/Script/EngineSettings.GeneralProjectSettings"), TEXT("ProjectVersion"), ProjectVersion, GGameIni))
        {
            Version = TEXT("V") + ProjectVersion;
        }
        // BeginPlay already started TITLE through the travel subsystem. Keep the same
        // music voice across all pages, a skip, and the roster transition.
        StartedAt = World.GetRealTimeSeconds();
        Lightning = PlayEffect(World, Data->Lightning);
        return true;
    }

    bool FTitle::Draw(UWorld& World, UCanvas& Canvas, const UNativeWadTownData& Content)
    {
        const FTitleFrame Frame = FrameAt(World.GetRealTimeSeconds() - StartedAt);
        if (Frame.Page == INDEX_NONE) { return false; }
        const UTexture2D* Picture = Pictures[Frame.Page].Get();
        if (!Picture || !Picture->GetResource()) { return true; }
        const double Scale = FMath::Min(Canvas.ClipX / TitleWidth, Canvas.ClipY / TitleHeight);
        const FVector2D Size = FVector2D(TitleWidth, TitleHeight) * Scale;
        const FVector2D Origin = (FVector2D(Canvas.ClipX, Canvas.ClipY) - Size) * 0.5;
        FCanvasTileItem Page(Origin, Picture->GetResource(), Size, FLinearColor::White);
        Canvas.DrawItem(Page);
        if (!Version.IsEmpty())
        {
            DrawWadBitmapText(Canvas, Content.Medium, Content.Palette, Version, Origin + FVector2D(5, 188) * Scale,
                Scale, 310, 1, 0, false, 210, true);
        }
        if (Frame.White > 0.f || Frame.Black > 0.f)
        {
            const float Light = Frame.White > 0.f ? 1.f : 0.f;
            FCanvasTileItem Overlay(Origin, Size, FLinearColor(Light, Light, Light, FMath::Max(Frame.White, Frame.Black)));
            Overlay.BlendMode = SE_BLEND_Translucent;
            Canvas.DrawItem(Overlay);
        }
        return true;
    }

    void FTitle::Finish()
    {
        if (auto* Audio = Lightning.Get()) { Audio->Stop(); }
        Lightning.Reset();
        for (auto& Picture : Pictures) { Picture.Reset(); }
    }
}
