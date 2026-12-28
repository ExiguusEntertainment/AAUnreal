#include "Misc/AutomationTest.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "NativeWadArt.h"
#include "../../AAOriginal/Private/NativeWadInterface.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalClassicInterface, "AAOriginal.WAD.Presentation.ClassicInterface",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAAOriginalClassicInterface::RunTest(const FString&)
{
    using namespace NativeWadInterface;
    const auto* Data = UNativeWadInterfaceData::LoadCatalog();
    if (!TestNotNull(TEXT("Independent cooked interface catalog"), Data)
        || !TestEqual(TEXT("Four full 320 by 200 index maps"), Data->TitleIndices.Num(), 4 * PagePixels)) { return false; }

    const auto Title = MakeArrayView(Data->TitleIndices);
    // Digests measured from the shipped RES directory entries, excluding just the four-byte picture headers.
    TestEqual(TEXT("COMPANY"), NativeWadArt::SHA1(Title.Slice(0, PagePixels)).ToLower(),
        FString(TEXT("bb4f4cfc575f8096d58539e4510b82fc6b59ddc4")));
    TestEqual(TEXT("PRESENTS"), NativeWadArt::SHA1(Title.Slice(PagePixels, PagePixels)).ToLower(),
        FString(TEXT("89fe1ed7fef5a0bb81e7fbb0a04fd84ce2fac85d")));
    TestEqual(TEXT("BEGIN1"), NativeWadArt::SHA1(Title.Slice(2 * PagePixels, PagePixels)).ToLower(),
        FString(TEXT("61acfb9a225bc5610b1fc451c3c3ce0d303c9c79")));
    TestEqual(TEXT("BEGIN2"), NativeWadArt::SHA1(Title.Slice(3 * PagePixels, PagePixels)).ToLower(),
        FString(TEXT("3d21e6aaa4ac9db5e2f2d2e4f1ce984566113e32")));
    TestEqual(TEXT("Lightning sample 3501"), NativeWadArt::SHA1(Data->Lightning.UnsignedSamples).ToLower(),
        FString(TEXT("ddff8082ff448500caa29de521088a849b8fb463")));
    TestEqual(TEXT("Button sample 6003"), NativeWadArt::SHA1(Data->Button.UnsignedSamples).ToLower(),
        FString(TEXT("bc44f252696446ec5d813cdfa3798ea79a06c14d")));

    TArray<FColor> Palette;
    TestTrue(TEXT("Title uses the original standard view palette"),
        NativeWadArt::LoadPalette(EWadArtPalette::WorldStandard, Palette) && Data->TitlePalette == Palette);
    if (!NativeWadArt::LoadPalette(EWadArtPalette::InterfaceGame, Palette)) { return false; }
    for (const bool bValid : {false, true})
    {
        // Cross-check compressed archive decoding against the independent, uncompressed ArtFinal pictures.
        const FString Path = FPaths::ProjectDir() / TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Resources/ArtFinal/UI/MOUSE")
            / (bValid ? TEXT("LOOK.PIC") : TEXT("NOLOOK.PIC"));
        TArray<uint8> Source;
        const auto& EyePixels = bValid ? Data->Look : Data->NoLook;
        if (!FFileHelper::LoadFileToArray(Source, *Path) || Source.Num() != 4 + EyeWidth * EyeHeight
            || !TestEqual(TEXT("Eye dimensions"), EyePixels.Num(), EyeWidth * EyeHeight)) { return false; }
        bool bMatch = true;
        for (int32 I = 0; I < EyePixels.Num(); ++I)
        {
            // The uncompressed sprite source is column major, the rendered texture row major.
            const uint8 Index = Source[4 + (I % EyeWidth) * EyeHeight + I / EyeWidth];
            if (EyePixels[I] != (Index ? Palette[Index] : FColor::Transparent)) { bMatch = false; break; }
        }
        TestTrue(*FPaths::GetCleanFilename(Path), bMatch);
        const UTexture2D* Image = Eye(bValid);
        TestTrue(TEXT("Inspection cursor can be rendered at source size"), Image && Image->GetSizeX() == EyeWidth
            && Image->GetSizeY() == EyeHeight && Image->Filter == TF_Nearest);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalTitleSequence, "AAOriginal.WAD.Presentation.TitleSequence",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAAOriginalTitleSequence::RunTest(const FString&)
{
    using namespace NativeWadInterface;
    const FURL Fresh(nullptr, TEXT("/Game/Maps/WadTown"), TRAVEL_Absolute);
    TestTrue(TEXT("Interactive cold launch"), ShouldShowTitle(Fresh, true));
    TestFalse(TEXT("No delay in automation or PIE"), ShouldShowTitle(Fresh, false));
    for (const TCHAR* Option : {TEXT("WadLoad=Test"), TEXT("WadReview"), TEXT("WadCampaignVerification"),
        TEXT("WadSkipCharacterFrontend"), TEXT("WadSkipTitle")})
    {
        FURL URL = Fresh;
        URL.AddOption(Option);
        TestFalse(Option, ShouldShowTitle(URL, true));
    }
    TestEqual(TEXT("Company opens with lightning"), FrameAt(0).White, 1.f);
    TestEqual(TEXT("Flash decays at 70 Hz"), FrameAt(32. / 70.).White, 0.5f);
    TestEqual(TEXT("Company remains after flash"), FrameAt(399. / 70.).Page, 0);
    TestEqual(TEXT("Company fades"), FrameAt(400. / 70. + .031).Black, 0.5f);
    TestEqual(TEXT("Presents follows"), FrameAt(5.8).Page, 1);
    TestEqual(TEXT("Black pause directly before title"), FrameAt(9.6).Black, 1.f);
    TestEqual(TEXT("Title follows pause"), FrameAt(9.8).Page, 2);
    TestEqual(TEXT("Title holds for 1000 ticks"), FrameAt(24.).Page, 2);
    TestEqual(TEXT("Second title page shows the Exiguus story"), FrameAt(24.11).Page, 3);
    TestEqual(TEXT("Story holds for 350 ticks"), FrameAt(29.10).Page, 3);
    TestTrue(TEXT("Story fades before the roster"), FrameAt(29.14).Black > 0.f);
    TestEqual(TEXT("Roster after final fade"), FrameAt(29.17).Page, INDEX_NONE);
    return true;
}
