#include "Misc/AutomationTest.h"
#include "HAL/IConsoleManager.h"
#include "Engine/Scene.h"
#include "SceneView.h"
#include "SceneViewExtension.h"
#include "GameTime.h"
#include "../../AAOriginal/Private/NativeWadImport.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalFixedExposure, "AAOriginal.WAD.Rendering.FixedExposure",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAAOriginalFixedExposure::RunTest(const FString& Parameters)
{
    FPostProcessSettings Settings;
    Settings.AutoExposureBias = 3.0f;
    Settings.AutoExposureMinBrightness = -10.0f;
    Settings.AutoExposureMaxBrightness = 20.0f;
    ConfigureWadExposure(Settings);
    TestTrue(TEXT("Native views override the exposure method"), Settings.bOverride_AutoExposureMethod != 0);
    TestEqual(TEXT("Native views use manual exposure"), Settings.AutoExposureMethod.GetValue(), AEM_Manual);
    TestTrue(TEXT("Physical camera exposure is explicitly disabled"),
        Settings.bOverride_AutoExposureApplyPhysicalCameraExposure && !Settings.AutoExposureApplyPhysicalCameraExposure);
    TestTrue(TEXT("Exposure compensation is explicitly neutral"), Settings.bOverride_AutoExposureBias && Settings.AutoExposureBias == 0.0f);
    TestTrue(TEXT("No luminance curve changes exposure"), Settings.bOverride_AutoExposureBiasCurve && !Settings.AutoExposureBiasCurve);
    TestEqual(TEXT("Exposure bounds are fixed"), Settings.AutoExposureMinBrightness, Settings.AutoExposureMaxBrightness);
    TestEqual(TEXT("Local highlight contrast is neutral"), Settings.LocalExposureHighlightContrastScale, 1.0f);
    TestEqual(TEXT("Local shadow contrast is neutral"), Settings.LocalExposureShadowContrastScale, 1.0f);
    const auto RequireDisabled = [this](const TCHAR* Name)
    {
        const IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(Name);
        if (TestNotNull(Name, Variable)) { TestEqual(Name, Variable->GetInt(), 0); }
    };
    RequireDisabled(TEXT("r.DefaultFeature.AutoExposure"));
    RequireDisabled(TEXT("r.EyeAdaptationQuality"));
    RequireDisabled(TEXT("r.LocalExposure"));
    // A view extension covers existing saved volumes and Editor viewports.
    // These ShowFlag CVars are cheats, so they must not be forced from Engine.ini.
    auto Extension = CreateWadExposureViewExtension();
    FSceneViewFamilyContext Family(FSceneViewFamily::ConstructionValues(nullptr, nullptr, FEngineShowFlags(ESFIM_Game))
        .SetTime(FGameTime::CreateUndilated(0.0, 0.0f)));
    Family.EngineShowFlags.SetEyeAdaptation(true);
    Family.EngineShowFlags.SetLocalExposure(true);
    Extension->SetupViewFamily(Family);
    TestFalse(TEXT("Every view disables eye adaptation"), Family.EngineShowFlags.EyeAdaptation != 0);
    TestFalse(TEXT("Every view disables local exposure"), Family.EngineShowFlags.LocalExposure != 0);
    return true;
}
