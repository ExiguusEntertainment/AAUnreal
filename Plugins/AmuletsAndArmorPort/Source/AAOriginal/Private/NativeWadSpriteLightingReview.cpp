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
    TWeakObjectPtr<ASceneCapture2D> Camera;
    bool OriginalLevelTick=false,OriginalSceneryTick=false,HaveState=false;
    FWadSourceLightState OriginalState;
    TArray<float> OriginalPrimitiveData;
    TOptional<int32> OriginalSectorOverride;
    TArray<FLinearColor> Dark,Full,Control,Unshaded;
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
            Sprite->ResetCustomPrimitiveData();
            if(!OriginalPrimitiveData.IsEmpty()){Sprite->SetCustomPrimitiveDataFloatArray(0,OriginalPrimitiveData);}
            Sprite->MarkRenderStateDirty();
            const auto& Restored=Sprite->GetCustomPrimitiveData().Data;
            const bool Exact=Restored.Num()==OriginalPrimitiveData.Num()
                &&(Restored.IsEmpty()||FMemory::Memcmp(Restored.GetData(),OriginalPrimitiveData.GetData(),Restored.Num()*sizeof(float))==0);
            Proof->SetBoolField(TEXT("primitive_runtime_bytes_restored_exactly"),Exact);
            if(!Exact){Proof->SetStringField(TEXT("restore_error"),TEXT("Primitive data differs after restoration"));}
        }
        if(HaveState&&Scenery.IsValid()){Scenery->SetActorTickEnabled(OriginalSceneryTick);}
        if(Camera.IsValid()){Camera->Destroy();}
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
    bool Read(TArray<FLinearColor>& Pixels,const TCHAR* Suffix=nullptr)
    {
        auto* Actor=Camera.Get();if(!Actor){return false;}
        auto* Capture=Actor->GetCaptureComponent2D();Capture->CaptureScene();FlushRenderingCommands();
        auto* Resource=Capture->TextureTarget->GameThread_GetRenderTargetResource();
        if(!Resource||!Resource->ReadLinearColorPixels(Pixels)||Pixels.Num()!=Size*Size){return false;}
        if(Suffix)
        {
            TArray<FColor> Display;Display.Reserve(Pixels.Num());
            for(const auto& Color:Pixels){Display.Add(Color.ToFColorSRGB());}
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
        if(FPlatformTime::Seconds()-Started>60){return Finish(TEXT("Bounded sprite capture timeout"));}
        UWorld* W=nullptr;for(const auto& C:GEngine->GetWorldContexts()){if(C.ContextHandle==Context){W=C.World();}}
        if(!W){return Finish(TEXT("Candidate world was lost"));}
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
            FWadLevelCheckpoint Before;
            if(!L->WriteCheckpoint(Before,true)){return Finish(TEXT("Candidate lighting snapshot could not be preserved"));}
            if(const int32* Override=Before.LightLevels.Find(Sector)){OriginalSectorOverride=*Override;}
            if(M->GetCustomPrimitiveData().Data.Num()<M->GetDefaultCustomPrimitiveData().Data.Num())
            {return Finish(TEXT("Runtime primitive data is shorter than defaults; exact public-API restoration is unsupported"));}
            OriginalState=L->GetSourceLightState();OriginalLevelTick=L->IsActorTickEnabled();OriginalSceneryTick=S->IsActorTickEnabled();
            OriginalPrimitiveData=M->GetCustomPrimitiveData().Data;HaveState=true;
            L->SetActorTickEnabled(false);S->SetActorTickEnabled(false);
            const FVector Center=M->Bounds.Origin;
            const FVector Normal=M->GetComponentTransform().TransformVectorNoScale(FVector::UpVector).GetSafeNormal();
            const double Distance=FMath::Max(100.0,M->Bounds.SphereRadius*3.2);
            const FVector Position=Center+Normal*Distance;
            auto* Actor=W->SpawnActor<ASceneCapture2D>(Position,(Center-Position).Rotation());
            if(!Actor){return Finish(TEXT("Capture actor could not be created"));}Camera=Actor;
            auto* Capture=Actor->GetCaptureComponent2D();auto* Target=NewObject<UTextureRenderTarget2D>(Actor);
            Target->RenderTargetFormat=RTF_RGBA16f;Target->ClearColor=FLinearColor::Black;Target->InitAutoFormat(Size,Size);Target->UpdateResourceImmediate(true);
            Capture->TextureTarget=Target;Capture->CaptureSource=ESceneCaptureSource::SCS_SceneColorHDR;
            Capture->FOVAngle=45;Capture->bCaptureEveryFrame=false;Capture->bCaptureOnMovement=false;
            Capture->PrimitiveRenderMode=ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;Capture->ShowOnlyComponent(M);
            Capture->ShowFlags.SetTemporalAA(false);Capture->ShowFlags.SetMotionBlur(false);Capture->ShowFlags.SetEyeAdaptation(false);
            Capture->ShowFlags.SetAtmosphere(false);Capture->ShowFlags.SetFog(false);Capture->ShowFlags.SetVolumetricFog(false);
            Capture->ShowFlags.SetSkyLighting(false);Capture->ShowFlags.SetGlobalIllumination(false);Capture->ShowFlags.SetReflectionEnvironment(false);
            Proof->SetStringField(TEXT("actual_sprite"),M->GetPathName());Proof->SetStringField(TEXT("actual_material"),M->GetMaterial(0)->GetPathName());
            Proof->SetNumberField(TEXT("source_type"),S->GetSourceType());Proof->SetNumberField(TEXT("source_thing"),S->GetSourceThingId());
            Proof->SetNumberField(TEXT("authored_attributes"),S->GetSceneryDefinition().SourceAttributes);Proof->SetNumberField(TEXT("sector"),Sector);
            Proof->SetNumberField(TEXT("capture_size"),Size);Proof->SetBoolField(TEXT("show_only_actual_sprite"),true);
            Proof->SetStringField(TEXT("camera_plane_normal"),Normal.ToString());
            if(!Apply(0,0)){return Finish(TEXT("Could not set ordinary dark sector"));}
            Frames=0;Phase=1;return true;
        }
        if(++Frames<6){return true;}
        if(Phase==1)
        {
            if(!Read(Dark,TEXT("-dark"))||!Apply(255,0)){return Finish(TEXT("Ordinary dark capture or full-light apply failed"));}
            Frames=0;Phase=2;return true;
        }
        if(Phase==2)
        {
            if(!Read(Full,TEXT("-full"))||!Read(Control)||!Apply(0,NativeWadSpriteLighting::NoShading))
            {return Finish(TEXT("Full-light capture or unshaded apply failed"));}
            Frames=0;Phase=3;return true;
        }
        if(Phase==3)
        {
            if(!Read(Unshaded,TEXT("-unshaded"))){return Finish(TEXT("NO_SHADING capture failed"));}
            int32 Count=0;double DarkMean=0,FullMean=0,UnshadedMean=0,Noise=0,MaxUnshadedDifference=0;
            for(int32 I=0;I<Full.Num();++I)
            {
                const auto& F=Full[I];const auto& D=Dark[I];const auto& U=Unshaded[I];const auto& C=Control[I];
                if(!FMath::IsFinite(F.R)||!FMath::IsFinite(F.G)||!FMath::IsFinite(F.B)){return Finish(TEXT("GPU returned nonfinite sprite pixels"));}
                if(F.R+F.G+F.B<0.003f){continue;}
                ++Count;FullMean+=(F.R+F.G+F.B)/3.0;DarkMean+=(D.R+D.G+D.B)/3.0;UnshadedMean+=(U.R+U.G+U.B)/3.0;
                Noise=FMath::Max(Noise,double(FMath::Max3(FMath::Abs(F.R-C.R),FMath::Abs(F.G-C.G),FMath::Abs(F.B-C.B))));
                MaxUnshadedDifference=FMath::Max(MaxUnshadedDifference,double(FMath::Max3(FMath::Abs(F.R-U.R),FMath::Abs(F.G-U.G),FMath::Abs(F.B-U.B))));
            }
            if(Count<16){return Finish(TEXT("Actual sprite material produced no measurable pixels; check migration and camera"));}
            DarkMean/=Count;FullMean/=Count;UnshadedMean/=Count;
            const double Tolerance=FMath::Max(0.001,3.0*Noise);
            Proof->SetNumberField(TEXT("measured_sprite_pixels"),Count);Proof->SetNumberField(TEXT("dark_mean_linear_rgb"),DarkMean);
            Proof->SetNumberField(TEXT("full_mean_linear_rgb"),FullMean);Proof->SetNumberField(TEXT("unshaded_mean_linear_rgb"),UnshadedMean);
            Proof->SetNumberField(TEXT("repeated_full_max_noise"),Noise);Proof->SetNumberField(TEXT("unshaded_vs_full_max_difference"),MaxUnshadedDifference);
            Proof->SetNumberField(TEXT("comparison_tolerance"),Tolerance);
            if(FullMean-DarkMean<=FMath::Max(0.005,5.0*Noise)){return Finish(TEXT("Ordinary source sector dark/full change was not measurably rendered"));}
            if(MaxUnshadedDifference>Tolerance){return Finish(TEXT("NO_SHADING at dark did not match full-light sprite above measured noise"));}
            return Finish();
        }
        return true;
    }
};
}
bool StartNativeWadSpriteLightingReview(UWorld* World,const FString& Output,int32 Size)
{
    if(!World||!GEngine||!World->IsGameWorld()||!World->GetPackage()->GetName().Contains(TEXT("/SourceLightingCandidates/"))
        ||!World->URL.HasOption(TEXT("WadSourceLightingFixture"))||FParse::Param(FCommandLine::Get(),TEXT("nullrhi"))||Size<128||Size>2048){return false;}
    const auto* Context=GEngine->GetWorldContextFromWorld(World);if(!Context){return false;}
    auto Review=MakeShared<FSpriteLightingReview>();Review->Context=Context->ContextHandle;Review->Output=Output;Review->Size=Size;
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Review](float){return Review->Tick();}));return true;
}
