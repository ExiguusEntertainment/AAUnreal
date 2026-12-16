#include "NativeWadImport.h"
#include "NativeWadNightVision.h"
#include "NativeWadHudData.h"
#include "NativeWadShaderReadiness.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "HAL/IConsoleManager.h"
#include "NativeWadSpriteLightingReview.h"
#include "NativeWadSpriteLighting.h"
#include "NativeWadScenery.h"
#include "NativeWadLevel.h"
#include "Materials/MaterialInterface.h"
#include "UObject/UnrealType.h"
#include "NativeWadCheckpoint.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "Containers/Ticker.h"
#include "Dom/JsonObject.h"
#include "Engine/Engine.h"
#include "Engine/SceneCapture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/FileManager.h"
#include "ImageUtils.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "RenderingThread.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "TextureResource.h"
#include "UObject/Package.h"

namespace
{
struct FSpriteLightingReview
{
    FName Context;FString Output;int32 Size=512,Phase=0,Frames=0,Sector=INDEX_NONE;
    double Started=FPlatformTime::Seconds();
    TWeakObjectPtr<ANativeWadLevel> Level;
    TWeakObjectPtr<ANativeWadScenery> Scenery;
    TWeakObjectPtr<UStaticMeshComponent> Sprite;
    TWeakObjectPtr<ASceneCapture2D> Camera,NightCamera;
    TWeakObjectPtr<UMaterialInstanceDynamic> NormalMID,NightMID;
    bool OriginalDepth=false;int32 OriginalStencil=0;ERendererStencilMask OriginalMask=ERendererStencilMask::ERSM_Default;
    TOptional<int32> OriginalDepthMode,OriginalTemporal,OriginalGrain;
    bool OriginalLevelTick=false,OriginalSceneryTick=false,HaveState=false;
    FWadSourceLightState OriginalState;
    TArray<float> OriginalPrimitiveData;
    TOptional<int32> OriginalSectorOverride;
    TArray<FLinearColor> Dark,Full,FirstFull,Control,Unshaded,Night,OtherNormal,Mid,OccludedOn,OccludedOff,GeometryRaw;
    TWeakObjectPtr<AActor> Occluder;
    TSharedPtr<FJsonObject> Proof=MakeShared<FJsonObject>();
    FString File(const TCHAR* Suffix) const
    {return FPaths::GetPath(Output)/(FPaths::GetBaseFilename(Output)+Suffix+TEXT(".png"));}
    bool Finish(const FString& Error=FString())
    {
        if(HaveState&&Level.IsValid())
        {
            Level->ClearSectorLightOverride(Sector);
            if(OriginalSectorOverride.IsSet()){Level->SetSectorLightLevel(Sector,OriginalSectorOverride.GetValue());}
            FString RestoreError;
            if(!Level->RestoreSourceLightState(OriginalState,RestoreError))
            {Proof->SetStringField(TEXT("restore_error"),RestoreError);}
            const auto RestoredState=Level->GetSourceLightState();
            const bool ExactSource=FWadSourceLightState::StaticStruct()->CompareScriptStruct(&RestoredState,&OriginalState,0);
            Proof->SetBoolField(TEXT("source_state_restored_exactly"),ExactSource);
            if(!ExactSource){Proof->SetStringField(TEXT("restore_error"),TEXT("Source state differs after restoration"));}
            FWadLevelCheckpoint After;
            if(!Level->WriteCheckpoint(After,true)){Proof->SetStringField(TEXT("restore_error"),TEXT("Restored sector override could not be checked"));}
            else
            {
                const int32* Value=After.LightLevels.Find(Sector);
                const bool ExactOverride=OriginalSectorOverride.IsSet()?Value&&*Value==OriginalSectorOverride.GetValue():Value==nullptr;
                Proof->SetBoolField(TEXT("sector_override_restored_exactly"),ExactOverride);
                if(!ExactOverride){Proof->SetStringField(TEXT("restore_error"),TEXT("Selected sector override differs after restoration"));}
            }
            Level->SetActorTickEnabled(OriginalLevelTick);
        }
        if(HaveState&&Sprite.IsValid())
        {
            // Reconcile the helper's transient ownership before restoring exact
            // bytes; the next normal actor tick must not mistake cleanup for an
            // artist taking over the stencil.
            if(Level.IsValid()&&Scenery.IsValid())
            {NativeWadSpriteLighting::Apply(*Sprite,*Level,Scenery->GetActorLocation(),Scenery->GetSceneryDefinition().SourceAttributes,Sector);}
            Sprite->ResetCustomPrimitiveData();
            if(!OriginalPrimitiveData.IsEmpty()){Sprite->SetCustomPrimitiveDataFloatArray(0,OriginalPrimitiveData);}
            Sprite->SetRenderCustomDepth(OriginalDepth);Sprite->SetCustomDepthStencilValue(OriginalStencil);Sprite->SetCustomDepthStencilWriteMask(OriginalMask);
            const bool DepthExact=Sprite->bRenderCustomDepth==OriginalDepth&&Sprite->CustomDepthStencilValue==OriginalStencil&&Sprite->CustomDepthStencilWriteMask==OriginalMask;
            Proof->SetBoolField(TEXT("primitive_depth_stencil_restored_exactly"),DepthExact);if(!DepthExact){Proof->SetStringField(TEXT("restore_error"),TEXT("Custom depth/stencil state differs after restoration"));}
            Sprite->MarkRenderStateDirty();
            const auto& Restored=Sprite->GetCustomPrimitiveData().Data;
            const bool Exact=Restored.Num()==OriginalPrimitiveData.Num()
                &&(Restored.IsEmpty()||FMemory::Memcmp(Restored.GetData(),OriginalPrimitiveData.GetData(),Restored.Num()*sizeof(float))==0);
            Proof->SetBoolField(TEXT("primitive_runtime_bytes_restored_exactly"),Exact);
            if(!Exact){Proof->SetStringField(TEXT("restore_error"),TEXT("Primitive data differs after restoration"));}
        }
        if(HaveState&&Scenery.IsValid()){Scenery->SetActorTickEnabled(OriginalSceneryTick);}
        if(Occluder.IsValid()){Occluder->Destroy();}
        if(Camera.IsValid()){Camera->Destroy();}if(NightCamera.IsValid()){NightCamera->Destroy();}
        if(OriginalDepthMode.IsSet()) { if(auto* CV=IConsoleManager::Get().FindConsoleVariable(TEXT("r.CustomDepth"))) { CV->Set(OriginalDepthMode.GetValue(),ECVF_SetByCode); } }
        for(const auto& Pair:TArray<TPair<const TCHAR*,TOptional<int32>>>{{TEXT("r.Test.FreezeTemporalSequences"),OriginalTemporal},{TEXT("r.Tonemapper.GrainQuantization"),OriginalGrain}})
        {if(Pair.Value.IsSet()){if(auto* CV=IConsoleManager::Get().FindConsoleVariable(Pair.Key)){CV->Set(Pair.Value.GetValue(),ECVF_SetByCode);if(CV->GetInt()!=Pair.Value.GetValue()){Proof->SetStringField(TEXT("restore_error"),TEXT("Capture noise cvar did not restore"));}}}}
        Proof->SetBoolField(TEXT("passed"),Error.IsEmpty()&&!Proof->HasField(TEXT("restore_error")));
        Proof->SetBoolField(TEXT("complete"),Error.IsEmpty()&&!Proof->HasField(TEXT("restore_error")));
        Proof->SetStringField(TEXT("error"),Error);
        Proof->SetStringField(TEXT("scope"),TEXT("Candidate-only GPU proof using one actual migrated scenery sprite material and texture. Native RGB emission is an approximation of original indexed shading; no campaign, actor-position, or saved-map modification."));
        FString Text;FJsonSerializer::Serialize(Proof.ToSharedRef(),TJsonWriterFactory<>::Create(&Text));
        IFileManager::Get().MakeDirectory(*FPaths::GetPath(Output),true);
        if(!FFileHelper::SaveStringToFile(Text,*FPaths::ChangeExtension(Output,TEXT("json"))))
        {UE_LOG(LogTemp,Error,TEXT("Sprite lighting review JSON write failed."));}
        if(!Error.IsEmpty()){UE_LOG(LogTemp,Error,TEXT("Sprite lighting GPU review failed: %s"),*Error);}
        else{UE_LOG(LogTemp,Display,TEXT("Sprite lighting GPU dark/full/NO_SHADING comparison finished."));}
        UE_LOG(LogTemp,Display,TEXT("Native WAD port review finished"));return false;
    }
    bool Read(TArray<FLinearColor>& Pixels,const TCHAR* Suffix=nullptr,bool Vision=false)
    {
        auto* Actor=Vision?NightCamera.Get():Camera.Get();if(!Actor){return false;}
        auto* Capture=Actor->GetCaptureComponent2D();
        const auto* M=Sprite.Get();auto* MID=Vision?NightMID.Get():NormalMID.Get();float Power=-1,Mode=-1;
        if(MID){MID->GetScalarParameterValue(FMaterialParameterInfo(NativeWadNightVision::PowerParameter),Power);MID->GetScalarParameterValue(FMaterialParameterInfo(NativeWadNightVision::SourceSpriteModeParameter),Mode);}
        const auto& CPD=M->GetCustomPrimitiveData().Data;
        UE_LOG(LogTemp,Display,TEXT("Sprite final read %s view %s phase %d light %d stencil %d CPD5 %.6f CPD6 %.6f power %.1f mode %.1f source %d exposureMethod %d physical %d bias %.3f persist %d blendables %d."),
            Suffix?Suffix:TEXT("control"),Vision?TEXT("NightVision"):TEXT("normal"),Phase,Level->GetSectorLightLevel(Sector),M->CustomDepthStencilValue,
            CPD.IsValidIndex(5)?CPD[5]:-1.f,CPD.IsValidIndex(6)?CPD[6]:-1.f,Power,Mode,int32(Capture->CaptureSource),int32(Capture->PostProcessSettings.AutoExposureMethod),
            Capture->PostProcessSettings.AutoExposureApplyPhysicalCameraExposure,Capture->PostProcessSettings.AutoExposureBias,Capture->bAlwaysPersistRenderingState,Capture->PostProcessSettings.WeightedBlendables.Array.Num());
        Capture->CaptureScene();FlushRenderingCommands();
        auto* Resource=Capture->TextureTarget->GameThread_GetRenderTargetResource();
        TArray<FColor> Encoded;
        if(!Resource||!Resource->ReadPixels(Encoded)||Encoded.Num()!=Size*Size){return false;}
        // After-tonemapping PP multiplies encoded SDR channel values. Preserve
        // those numerical values rather than applying an extra sRGB decode.
        Pixels.Reset(Encoded.Num());for(const auto& Color:Encoded){Pixels.Add(FLinearColor(Color.R/255.0f,Color.G/255.0f,Color.B/255.0f,Color.A/255.0f));}
        if(Suffix)
        {
            TArray<FColor> Display;Display.Reserve(Pixels.Num());
            for(const auto& Color:Pixels){Display.Add(Color.ToFColor(false));}
            TArray64<uint8> PNG;FImageUtils::PNGCompressImageArray(Size,Size,Display,PNG);
            IFileManager::Get().MakeDirectory(*FPaths::GetPath(Output),true);
            if(PNG.IsEmpty()||!FFileHelper::SaveArrayToFile(PNG,*File(Suffix))){return false;}
        }
        return true;
    }
    bool Apply(int32 Light,uint16 Flags)
    {
        auto* L=Level.Get();auto* S=Scenery.Get();auto* M=Sprite.Get();
        return L&&S&&M&&L->SetSectorLightLevel(Sector,Light)
            &&NativeWadSpriteLighting::Apply(*M,*L,S->GetActorLocation(),Flags,Sector);
    }
    bool Tick()
    {
        if(FPlatformTime::Seconds()-Started>180){return Finish(TEXT("Bounded sprite capture timeout"));}
        UWorld* W=nullptr;for(const auto& C:GEngine->GetWorldContexts()){if(C.ContextHandle==Context){W=C.World();}}
        if(!W){return Finish(TEXT("Candidate world was lost"));}
        const auto* Catalog=UNativeWadHudData::LoadCatalog();auto* Parent=Catalog?Catalog->NightVisionPostProcess.Get():nullptr;
        if(!Parent) { return Finish(TEXT("Missing original view-local post-process parent")); }
        NativeWadNightVision::PrimeRendering(*Parent);if(!NativeWadNightVision::IsRenderingReady(*Parent)) { return true; }
        if(Phase==0)
        {
            for(TActorIterator<ANativeWadLevel> It(W);It;++It){Level=*It;break;}
            auto* L=Level.Get();if(!L||!L->IsSourceLightFeedbackEnabled()){return Finish(TEXT("Candidate requires enabled source lighting"));}
            for(TActorIterator<ANativeWadScenery> It(W);It;++It)
            {
                const auto& Definition=It->GetSceneryDefinition();
                if(It->IsHidden()||(Definition.SourceAttributes&(NativeWadSpriteLighting::NoShading|0x0004))
                    ||L->GetSectorLightLevel(It->GetSourceMountSector())==INDEX_NONE
                    ||L->FindWadSector(FVector2D(It->GetActorLocation()))!=It->GetSourceMountSector()){continue;}
                TInlineComponentArray<UStaticMeshComponent*> Meshes;It->GetComponents(Meshes);
                for(auto* Mesh:Meshes)
                {
                    if(Mesh&&Mesh->GetName()==TEXT("Sprite")&&Mesh->GetStaticMesh()&&Mesh->GetMaterial(0)&&Mesh->IsVisible()
                        &&Mesh->Bounds.SphereRadius>1)
                    {Scenery=*It;Sprite=Mesh;Sector=It->GetSourceMountSector();break;}
                }
                if(Sprite.IsValid()){break;}
            }
            auto* S=Scenery.Get();auto* M=Sprite.Get();if(!S||!M){return Finish(TEXT("No ordinary actual world sprite was available"));}
            if(!NativeWadShaderReadiness::Prepare(*M->GetMaterial(0))) { return true; }
            FWadLevelCheckpoint Before;
            if(!L->WriteCheckpoint(Before,true)){return Finish(TEXT("Candidate lighting snapshot could not be preserved"));}
            if(const int32* Override=Before.LightLevels.Find(Sector)){OriginalSectorOverride=*Override;}
            if(M->GetCustomPrimitiveData().Data.Num()<M->GetDefaultCustomPrimitiveData().Data.Num())
            {return Finish(TEXT("Runtime primitive data is shorter than defaults; exact public-API restoration is unsupported"));}
            OriginalState=L->GetSourceLightState();OriginalLevelTick=L->IsActorTickEnabled();OriginalSceneryTick=S->IsActorTickEnabled();
            OriginalPrimitiveData=M->GetCustomPrimitiveData().Data;OriginalDepth=M->bRenderCustomDepth;OriginalStencil=M->CustomDepthStencilValue;OriginalMask=M->CustomDepthStencilWriteMask;HaveState=true;
            if(auto* CV=IConsoleManager::Get().FindConsoleVariable(TEXT("r.CustomDepth"))) { OriginalDepthMode=CV->GetInt();CV->Set(3,ECVF_SetByCode); }
            if(auto* CV=IConsoleManager::Get().FindConsoleVariable(TEXT("r.Test.FreezeTemporalSequences"))){OriginalTemporal=CV->GetInt();CV->Set(1,ECVF_SetByCode);}
            if(auto* CV=IConsoleManager::Get().FindConsoleVariable(TEXT("r.Tonemapper.GrainQuantization"))){OriginalGrain=CV->GetInt();CV->Set(0,ECVF_SetByCode);}
            L->SetActorTickEnabled(false);S->SetActorTickEnabled(false);
            const FVector Center=M->Bounds.Origin;
            const FVector Normal=M->GetComponentTransform().TransformVectorNoScale(FVector::UpVector).GetSafeNormal();
            const double Distance=FMath::Max(100.0,M->Bounds.SphereRadius*3.2);
            const FVector Position=Center+Normal*Distance;
            auto* Actor=W->SpawnActor<ASceneCapture2D>(Position,(Center-Position).Rotation());
            if(!Actor){return Finish(TEXT("Capture actor could not be created"));}Camera=Actor;
            auto* Capture=Actor->GetCaptureComponent2D();auto* Target=NewObject<UTextureRenderTarget2D>(Actor);
            Target->RenderTargetFormat=RTF_RGBA8;Target->ClearColor=FLinearColor::Black;Target->InitAutoFormat(Size,Size);Target->UpdateResourceImmediate(true);
            Capture->TextureTarget=Target;Capture->CaptureSource=ESceneCaptureSource::SCS_FinalColorLDR;
            Capture->FOVAngle=45;Capture->bCaptureEveryFrame=false;Capture->bCaptureOnMovement=false;Capture->bAlwaysPersistRenderingState=true;
            Capture->PrimitiveRenderMode=ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;Capture->ShowOnlyComponent(M);
            Capture->ShowFlags.SetTemporalAA(false);Capture->ShowFlags.SetMotionBlur(false);Capture->ShowFlags.SetEyeAdaptation(false);
            Capture->ShowFlags.SetAtmosphere(false);Capture->ShowFlags.SetFog(false);Capture->ShowFlags.SetVolumetricFog(false);
            Capture->ShowFlags.SetSkyLighting(false);Capture->ShowFlags.SetGlobalIllumination(false);Capture->ShowFlags.SetReflectionEnvironment(false);
            Capture->PostProcessBlendWeight=1;ConfigureWadExposure(Capture->PostProcessSettings);
            NormalMID=NativeWadNightVision::ConfigureView(Capture->PostProcessSettings,*Capture,nullptr,0,true);
            auto* Other=W->SpawnActor<ASceneCapture2D>(Position,(Center-Position).Rotation());if(!Other) { return Finish(TEXT("Independent NightVision camera missing")); }NightCamera=Other;
            auto* OtherCapture=Other->GetCaptureComponent2D();auto* OtherTarget=NewObject<UTextureRenderTarget2D>(Other);
            OtherTarget->RenderTargetFormat=RTF_RGBA8;OtherTarget->ClearColor=FLinearColor::Black;OtherTarget->InitAutoFormat(Size,Size);OtherTarget->UpdateResourceImmediate(true);
            OtherCapture->TextureTarget=OtherTarget;OtherCapture->CaptureSource=ESceneCaptureSource::SCS_FinalColorLDR;OtherCapture->FOVAngle=Capture->FOVAngle;
            OtherCapture->bCaptureEveryFrame=false;OtherCapture->bCaptureOnMovement=false;OtherCapture->bAlwaysPersistRenderingState=true;OtherCapture->PrimitiveRenderMode=ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;OtherCapture->ShowOnlyComponent(M);
            OtherCapture->ShowFlags=Capture->ShowFlags;OtherCapture->PostProcessBlendWeight=1;ConfigureWadExposure(OtherCapture->PostProcessSettings);
            NightMID=NativeWadNightVision::ConfigureView(OtherCapture->PostProcessSettings,*OtherCapture,nullptr,127,true);
            if(!NormalMID.IsValid()||!NightMID.IsValid()||NormalMID==NightMID||Capture->PostProcessSettings.WeightedBlendables.Array.IsEmpty()||OtherCapture->PostProcessSettings.WeightedBlendables.Array.IsEmpty()) { return Finish(TEXT("Independent prepared view post-process instances were not attached")); }
            Proof->SetStringField(TEXT("actual_sprite"),M->GetPathName());Proof->SetStringField(TEXT("actual_material"),M->GetMaterial(0)->GetPathName());
            Proof->SetNumberField(TEXT("source_type"),S->GetSourceType());Proof->SetNumberField(TEXT("source_thing"),S->GetSourceThingId());
            Proof->SetNumberField(TEXT("authored_attributes"),S->GetSceneryDefinition().SourceAttributes);Proof->SetNumberField(TEXT("sector"),Sector);
            Proof->SetNumberField(TEXT("capture_size"),Size);Proof->SetBoolField(TEXT("show_only_actual_sprite"),true);
            Proof->SetStringField(TEXT("camera_plane_normal"),Normal.ToString());
            if(!Apply(0,0)){return Finish(TEXT("Could not set ordinary dark sector"));}
            Frames=0;Phase=1;return true;
        }
        // Real captures, not just game frames, must advance persistent view
        // state after changing primitive uniforms or post-process parameters.
        if(Camera.IsValid()){Camera->GetCaptureComponent2D()->CaptureScene();}
        if(NightCamera.IsValid()){NightCamera->GetCaptureComponent2D()->CaptureScene();}
        if(++Frames<12){return true;}
        if(Phase==1)
        {
            if(!Read(Dark,TEXT("-dark"))||!Apply(255,0)){return Finish(TEXT("Ordinary dark capture or full-light apply failed"));}
            Frames=0;Phase=2;return true;
        }
        if(Phase==2)
        {
            if(!Read(Full,TEXT("-full"))||!Read(Control)) { return Finish(TEXT("Full final-color reads failed")); }
            FirstFull=Full;
            if(!Apply(0,NativeWadSpriteLighting::NoShading))
            {return Finish(TEXT("Full-light capture or unshaded apply failed"));}
            Frames=0;Phase=3;return true;
        }
        if(Phase==3)
        {
            if(!Read(Unshaded,TEXT("-unshaded"))){return Finish(TEXT("NO_SHADING capture failed"));}
            if(!Apply(0,0)) { return Finish(TEXT("Dark ordinary sprite could not be restored for view isolation")); }
            Frames=0;Phase=4;return true;
        }
        if(Phase==4)
        {
            const auto BeforeCPD=Sprite->GetCustomPrimitiveData().Data;const int32 BeforeStencil=Sprite->CustomDepthStencilValue;
            if(!Read(Night,TEXT("-nightvision"),true)||!Read(OtherNormal,TEXT("-other-normal"))) { return Finish(TEXT("Independent final-color camera read failed")); }
            Proof->SetBoolField(TEXT("shared_zero_light_byte_preserved"),Level->GetSectorLightLevel(Sector)==0);
            Proof->SetBoolField(TEXT("view_capture_did_not_mutate_shared_primitive"),BeforeCPD==Sprite->GetCustomPrimitiveData().Data&&BeforeStencil==Sprite->CustomDepthStencilValue);
            if(!Proof->GetBoolField(TEXT("view_capture_did_not_mutate_shared_primitive"))||!Proof->GetBoolField(TEXT("shared_zero_light_byte_preserved"))) { return Finish(TEXT("View-local effect mutated shared primitive shading")); }
            if(!Apply(128,0)) { return Finish(TEXT("Mid-light source sprite setup failed")); }Frames=0;Phase=5;return true;
        }
        if(Phase==5)
        {
            if(!Read(Mid,TEXT("-mid"))) { return Finish(TEXT("Mid-light final composition capture failed")); }
            auto* Swatch=LoadObject<UMaterialInterface>(nullptr,NativeWadNightVision::SwatchMaterialPath);
            if(!Swatch||!NativeWadShaderReadiness::Prepare(*Swatch)) { return true; }
            auto* M=Sprite.Get();auto* A=W->SpawnActor<AActor>();if(!A) { return Finish(TEXT("Opaque foreground fixture failed")); }Occluder=A;
            auto* Mesh=NewObject<UStaticMeshComponent>(A);A->SetRootComponent(Mesh);Mesh->SetStaticMesh(M->GetStaticMesh());
            auto* Material=UMaterialInstanceDynamic::Create(Swatch,Mesh);Material->SetVectorParameterValue(TEXT("SwatchColor"),FLinearColor(.15,.2,.25));Mesh->SetMaterial(0,Material);
            Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);Mesh->SetCastShadow(false);Mesh->SetRenderCustomDepth(false);Mesh->RegisterComponent();
            FTransform Transform=M->GetComponentTransform();Transform.SetScale3D(Transform.GetScale3D()*3.0);
            const FVector TowardCamera=(Camera->GetActorLocation()-M->Bounds.Origin).GetSafeNormal();Transform.AddToTranslation(TowardCamera*.1);Mesh->SetWorldTransform(Transform);
            Camera->GetCaptureComponent2D()->ShowOnlyComponent(Mesh);
            if(!Apply(0,0)) { return Finish(TEXT("Occlusion dark-source setup failed")); }Frames=0;Phase=6;return true;
        }
        if(Phase==6)
        {
            if(!Read(OccludedOn,TEXT("-opaque-front-source-on"))) { return Finish(TEXT("Foreground source-on capture failed")); }
            NormalMID->SetScalarParameterValue(NativeWadNightVision::SourceSpriteModeParameter,0);Frames=0;Phase=7;return true;
        }
        if(Phase==7)
        {
            if(!Read(OccludedOff,TEXT("-opaque-front-source-off"))) { return Finish(TEXT("Foreground source-off capture failed")); }
            if(Occluder.IsValid()){Occluder->Destroy();Occluder.Reset();}
            NormalMID->SetScalarParameterValue(NativeWadNightVision::SourceSpriteModeParameter,1);
            if(!Apply(255,0)) { return Finish(TEXT("Repeated full-light setup failed")); }
            Frames=0;Phase=8;return true;
        }
        if(Phase==8)
        {
            if(!Read(Full,TEXT("-full-repeated"))||!Read(Control,TEXT("-full-repeated-control"))) { return Finish(TEXT("Stable repeated full controls failed")); }
            auto* Capture=Camera->GetCaptureComponent2D();const auto Blendables=Capture->PostProcessSettings.WeightedBlendables;
            Capture->PostProcessSettings.WeightedBlendables.Array.Reset();
            TArray<FLinearColor> NoPP,Raw;
            if(!Read(NoPP,TEXT("-full-pp-disabled"))) { Capture->PostProcessSettings.WeightedBlendables=Blendables;return Finish(TEXT("Final-color PP-disabled diagnostic failed")); }
            Capture->CaptureSource=ESceneCaptureSource::SCS_SceneColorHDR;
            const bool RawRead=Read(Raw,TEXT("-full-raw-scene"));Capture->CaptureSource=ESceneCaptureSource::SCS_FinalColorLDR;Capture->PostProcessSettings.WeightedBlendables=Blendables;
            if(!RawRead) { return Finish(TEXT("Raw scene diagnostic failed")); }
            GeometryRaw=Raw;
            const auto Peak=[](const auto& Image){double Max=0;for(const auto& C:Image){Max=FMath::Max(Max,double(FMath::Max3(C.R,C.G,C.B)));}return Max;};
            Proof->SetNumberField(TEXT("full_final_peak"),Peak(Full));Proof->SetNumberField(TEXT("full_pp_disabled_peak"),Peak(NoPP));Proof->SetNumberField(TEXT("full_raw_scene_peak"),Peak(Raw));
            Frames=0;Phase=9;return true;
        }
        if(Phase==9)
        {
            int32 Count=0,Changed=0;
            double WeightSum=0,WeightedFull=0,WeightedMid=0,WeightedNoise=0,WeightedNightError=0,WeightedUnshadedError=0;
            double FullStability=0;double MidError=0,OcclusionError=0;double NightDifference=0,NormalDifference=0;double DarkMean=0,FullMean=0,UnshadedMean=0,Noise=0,MaxUnshadedDifference=0;
            for(int32 I=0;I<Full.Num();++I)
            {
                const auto& F=Full[I];const auto& D=Dark[I];const auto& U=Unshaded[I];const auto& C=Control[I];
                if(!FMath::IsFinite(F.R)||!FMath::IsFinite(F.G)||!FMath::IsFinite(F.B)){return Finish(TEXT("GPU returned nonfinite sprite pixels"));}
                // Inverse-opacity from a raw HDR capture supplies geometry
                // independently of lit color or one-LSB tone-map dither.
                if(GeometryRaw.Num()!=Full.Num()||GeometryRaw[I].A>.1f){continue;}
                const double LocalNoise=FMath::Max3(FMath::Abs(F.R-C.R),FMath::Abs(F.G-C.G),FMath::Abs(F.B-C.B));
                const double Signal=FMath::Max3(FMath::Abs(F.R-D.R),FMath::Abs(F.G-D.G),FMath::Abs(F.B-D.B));
                Changed+=Signal>FMath::Max(2.0/255.0,3.0*LocalNoise);
                const auto& Raw=GeometryRaw[I];
                const double Weights[]={Raw.R,Raw.G,Raw.B},FValues[]={F.R,F.G,F.B},MValues[]={Mid[I].R,Mid[I].G,Mid[I].B},CValues[]={C.R,C.G,C.B},NValues[]={Night[I].R,Night[I].G,Night[I].B},UValues[]={U.R,U.G,U.B};
                for(int32 Channel=0;Channel<3;++Channel)
                {
                    const double Weight=Weights[Channel];WeightSum+=Weight;
                    WeightedFull+=Weight*FValues[Channel];WeightedMid+=Weight*MValues[Channel];
                    WeightedNoise+=Weight*FMath::Abs(FValues[Channel]-CValues[Channel]);
                    WeightedNightError+=Weight*FMath::Abs(FValues[Channel]-NValues[Channel]);
                    WeightedUnshadedError+=Weight*FMath::Abs(FValues[Channel]-UValues[Channel]);
                }
                FullStability=FMath::Max(FullStability,double(FMath::Max3(FMath::Abs(FirstFull[I].R-F.R),FMath::Abs(FirstFull[I].G-F.G),FMath::Abs(FirstFull[I].B-F.B))));
                MidError=FMath::Max(MidError,double(FMath::Max3(FMath::Abs(Mid[I].R-F.R*(32.0/63.0)),FMath::Abs(Mid[I].G-F.G*(32.0/63.0)),FMath::Abs(Mid[I].B-F.B*(32.0/63.0)))));
                OcclusionError=FMath::Max(OcclusionError,double(FMath::Max3(FMath::Abs(OccludedOn[I].R-OccludedOff[I].R),FMath::Abs(OccludedOn[I].G-OccludedOff[I].G),FMath::Abs(OccludedOn[I].B-OccludedOff[I].B))));
                NightDifference=FMath::Max(NightDifference,double(FMath::Max3(FMath::Abs(F.R-Night[I].R),FMath::Abs(F.G-Night[I].G),FMath::Abs(F.B-Night[I].B))));
                NormalDifference=FMath::Max(NormalDifference,double(FMath::Max3(FMath::Abs(D.R-OtherNormal[I].R),FMath::Abs(D.G-OtherNormal[I].G),FMath::Abs(D.B-OtherNormal[I].B))));
                ++Count;FullMean+=(F.R+F.G+F.B)/3.0;DarkMean+=(D.R+D.G+D.B)/3.0;UnshadedMean+=(U.R+U.G+U.B)/3.0;
                Noise=FMath::Max(Noise,double(FMath::Max3(FMath::Abs(F.R-C.R),FMath::Abs(F.G-C.G),FMath::Abs(F.B-C.B))));
                MaxUnshadedDifference=FMath::Max(MaxUnshadedDifference,double(FMath::Max3(FMath::Abs(F.R-U.R),FMath::Abs(F.G-U.G),FMath::Abs(F.B-U.B))));
            }
            if(Count<16){return Finish(TEXT("Actual sprite material produced no measurable pixels; check migration and camera"));}
            DarkMean/=Count;FullMean/=Count;UnshadedMean/=Count;
            const double Tolerance=FMath::Max(2.0/255.0,3.0*Noise);
            Proof->SetNumberField(TEXT("measured_sprite_pixels"),Count);Proof->SetNumberField(TEXT("dark_mean_final_sdr_rgb"),DarkMean);
            Proof->SetNumberField(TEXT("full_mean_final_sdr_rgb"),FullMean);Proof->SetNumberField(TEXT("unshaded_mean_final_sdr_rgb"),UnshadedMean);
            Proof->SetNumberField(TEXT("repeated_full_max_noise"),Noise);Proof->SetNumberField(TEXT("unshaded_vs_full_max_difference"),MaxUnshadedDifference);
            Proof->SetNumberField(TEXT("comparison_tolerance"),Tolerance);
            Proof->SetNumberField(TEXT("full_before_after_max_difference"),FullStability);
            if(FullStability>Tolerance) { return Finish(TEXT("Identical full-light inputs were not stable across capture phases")); }
            Proof->SetNumberField(TEXT("changed_geometry_pixels_above_3x_local_control_noise"),Changed);
            Proof->SetStringField(TEXT("geometry_mask"),TEXT("Raw SceneColorHDR inverse-opacity alpha below0.1; independent of lit-color selection"));
            if(WeightSum<=0) { return Finish(TEXT("Actual geometry has no independent texture color signal")); }
            const double MeanTolerance=FMath::Max(.5/255.0,3.0*WeightedNoise/WeightSum);
            const double MidMeanError=FMath::Abs(WeightedMid/WeightSum-(32.0/63.0)*WeightedFull/WeightSum);
            Proof->SetNumberField(TEXT("raw_color_weighted_mid_mean_error"),MidMeanError);
            Proof->SetNumberField(TEXT("raw_color_weighted_mean_tolerance"),MeanTolerance);
            Proof->SetNumberField(TEXT("raw_color_weighted_night_mean_error"),WeightedNightError/WeightSum);
            Proof->SetNumberField(TEXT("raw_color_weighted_unshaded_mean_error"),WeightedUnshadedError/WeightSum);
            if(Changed<16){return Finish(TEXT("Fewer than16 actual geometry pixels change above matched local control noise"));}
            if(MidMeanError>MeanTolerance||WeightedNightError/WeightSum>MeanTolerance||WeightedUnshadedError/WeightSum>MeanTolerance) { return Finish(TEXT("Matched texture-weighted shading comparison exceeds measured mean noise")); }
            Proof->SetNumberField(TEXT("nightvision_vs_full_max_difference"),NightDifference);Proof->SetNumberField(TEXT("other_normal_vs_dark_max_difference"),NormalDifference);
            Proof->SetBoolField(TEXT("independent_per_view_instances"),true);Proof->SetBoolField(TEXT("final_post_processed_color"),true);
            Proof->SetNumberField(TEXT("mid_shade32_vs_full_max_error"),MidError);Proof->SetNumberField(TEXT("opaque_point1_front_max_difference"),OcclusionError);
            if(MidError>Tolerance) { return Finish(TEXT("Mid-light source shade differs from32/63 or was applied twice")); }
            if(OcclusionError>Tolerance) { return Finish(TEXT("Source sprite stencil incorrectly shades opaque surface0.1 units in front")); }
            if(NightDifference>Tolerance) { return Finish(TEXT("Maximum NightVision in zero sector did not recover original full-light sprite colors")); }
            if(NormalDifference>Tolerance) { return Finish(TEXT("Other normal camera changed while NightVision camera was active")); }
            if(MaxUnshadedDifference>Tolerance){return Finish(TEXT("NO_SHADING at dark did not match full-light sprite above measured noise"));}
            return Finish();
        }
        return true;
    }
};
}
bool StartNativeWadSpriteLightingReview(UWorld* World,const FString& Output,int32 Size)
{
    const bool IsolatedCanonical=FParse::Param(FCommandLine::Get(),TEXT("WadReviewSourceLighting"))
        &&FPaths::ProjectSavedDir().Contains(TEXT("Loop13-ParityNext-"));
    if(!World||!GEngine||!World->IsGameWorld()||(!World->GetPackage()->GetName().Contains(TEXT("/SourceLightingCandidates/"))&&!IsolatedCanonical)
        ||!World->URL.HasOption(TEXT("WadSourceLightingFixture"))||FParse::Param(FCommandLine::Get(),TEXT("nullrhi"))||Size<128||Size>2048){return false;}
    const auto* Context=GEngine->GetWorldContextFromWorld(World);if(!Context){return false;}
    auto Review=MakeShared<FSpriteLightingReview>();Review->Context=Context->ContextHandle;Review->Output=Output;Review->Size=Size;
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Review](float){return Review->Tick();}));return true;
}
