#include "NativeWadImport.h"
#include "SceneViewExtension.h"
#include "SceneView.h"

namespace
{
    class FWadFixedExposureViewExtension final : public FSceneViewExtensionBase
    {
    public:
        explicit FWadFixedExposureViewExtension(const FAutoRegister& AutoRegister)
            : FSceneViewExtensionBase(AutoRegister) {}
        virtual void SetupViewFamily(FSceneViewFamily& Family) override
        {
            // Covers loaded maps, Editor viewports and independent captures.
            // ShowFlag CVars are cheats and cannot be set from project Engine.ini.
            Family.EngineShowFlags.SetEyeAdaptation(false);
            Family.EngineShowFlags.SetLocalExposure(false);
        }
        virtual void SetupView(FSceneViewFamily&, FSceneView&) override {}
        virtual void BeginRenderViewFamily(FSceneViewFamily&) override {}
    };
}

TSharedRef<ISceneViewExtension, ESPMode::ThreadSafe> CreateWadExposureViewExtension()
{
    return FSceneViewExtensions::NewExtension<FWadFixedExposureViewExtension>();
}
