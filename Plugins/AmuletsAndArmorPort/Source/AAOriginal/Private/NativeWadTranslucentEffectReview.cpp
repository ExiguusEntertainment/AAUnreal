#include "NativeWadTranslucentEffectReview.h"
#include "NativeWadImport.h"
#include "NativeWadLevel.h"
#include "NativeWadScenery.h"
#include "NativeWadMapHazard.h"
#include "NativeWadCheckpoint.h"
#include "NativeWadShaderReadiness.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "Containers/Ticker.h"
#include "Dom/JsonObject.h"
#include "Engine/Engine.h"
#include "Engine/Level.h"
#include "Engine/SceneCapture2D.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformProcess.h"
#include "ImageUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/Material.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "RenderingThread.h"
#include "TextureResource.h"
#include "UObject/Package.h"
#include "Serialization/JsonSerializer.h"

namespace
{
constexpr const TCHAR* EffectSlot=TEXT("NativeWadTranslucentEffectFixture");
struct FEffectReview
{
    FName Context;FString Output;int32 Size=256,Phase=0,Index=0,Frames=0;bool Reload=false,HaveBefore=false;
    double Started=FPlatformTime::Seconds();FWadLevelCheckpoint Before;
    TWeakObjectPtr<ANativeWadLevel> Level;TWeakObjectPtr<ANativeWadScenery> Clone;
    TWeakObjectPtr<ASceneCapture2D> Camera;
    TArray<TPair<TWeakObjectPtr<AActor>,bool>> ActorTicks;
    TArray<TPair<TWeakObjectPtr<UCharacterMovementComponent>,bool>> MovementTicks;
    TArray<FLinearColor> Dark,Control;
    TArray<TSharedPtr<FJsonValue>> Effects;
    TSharedRef<FJsonObject> Report=MakeShared<FJsonObject>();
    UWorld* World() const {for(const auto& C:GEngine->GetWorldContexts()){if(C.ContextHandle==Context){return C.World();}}return nullptr;}
    bool Finish(const FString& Error=FString())
    {
        if(Clone.IsValid()){Clone->Destroy();}if(Camera.IsValid()){Camera->Destroy();}
        bool Restored=!HaveBefore||(Level.IsValid()&&Level->RestoreCheckpoint(Before));
        for(const auto& Pair:ActorTicks){if(Pair.Key.IsValid()){Pair.Key->SetActorTickEnabled(Pair.Value);}}
        for(const auto& Pair:MovementTicks){if(Pair.Key.IsValid()){Pair.Key->SetComponentTickEnabled(Pair.Value);}}
        Report->SetArrayField(TEXT("effects"),Effects);Report->SetBoolField(TEXT("original_level_checkpoint_restored"),Restored);
        const bool Passed=Error.IsEmpty()&&Restored&&Effects.Num()==3;
        Report->SetBoolField(TEXT("passed"),Passed);Report->SetBoolField(TEXT("complete"),Passed);Report->SetStringField(TEXT("error"),Error);
        Report->SetStringField(TEXT("scope"),TEXT("Declared isolated fixture using actual saved FIRE88/GAS89/ELMARK834 definitions and material identities. Raw GPU inverse-opacity verifies native half alpha; no-shading and normal frame advance are checked. Actual L30 hazard phase uses ordinary disk serialization and production level restoration in a separate process. No earned campaign progress or exact indexed TRANSLUC composition is claimed."));
        FString Text;const bool Serialized=FJsonSerializer::Serialize(Report,TJsonWriterFactory<>::Create(&Text));
        IFileManager::Get().MakeDirectory(*FPaths::GetPath(Output),true);
        if(!Serialized||!FFileHelper::SaveStringToFile(Text,*FPaths::ChangeExtension(Output,TEXT("json"))))
        {UE_LOG(LogTemp,Error,TEXT("Native effect review could not save its JSON evidence."));}
        if(!Passed){UE_LOG(LogTemp,Error,TEXT("Native translucent effect review failed: %s; restore %d; effects %d."),*Error,Restored,Effects.Num());}
        else{UE_LOG(LogTemp,Display,TEXT("Native translucent effect GPU alpha, NO_SHADING, animation and disk phase checks passed."));}
        UE_LOG(LogTemp,Display,TEXT("Native WAD port review finished"));return false;
    }
    UStaticMeshComponent* Sprite() const
    {
        if(!Clone.IsValid()){return nullptr;}TInlineComponentArray<UStaticMeshComponent*> Components(Clone.Get());
        for(auto* Component:Components){if(Component->GetName()==TEXT("Sprite")){return Component;}}return nullptr;
    }
    bool Read(TArray<FLinearColor>& Pixels,const TCHAR* Suffix)
    {
        auto* Capture=Camera->GetCaptureComponent2D();Capture->CaptureScene();FlushRenderingCommands();
        auto* Resource=Capture->TextureTarget->GameThread_GetRenderTargetResource();
        if(!Resource||!Resource->ReadLinearColorPixels(Pixels)||Pixels.Num()!=Size*Size){return false;}
        if(Suffix)
        {
            TArray<FColor> Display;for(const auto& Pixel:Pixels){Display.Add(Pixel.ToFColor(true));}
            TArray64<uint8> PNG;FImageUtils::PNGCompressImageArray(Size,Size,Display,PNG);
            const FString File=FPaths::GetPath(Output)/(FPaths::GetBaseFilename(Output)+FString::Printf(TEXT("-%d-%s.png"),Index,Suffix));
            if(!IFileManager::Get().MakeDirectory(*FPaths::GetPath(File),true)||PNG.IsEmpty()||!FFileHelper::SaveArrayToFile(PNG,*File)){return false;}
        }
        return true;
    }
    bool Tick()
    {
        if(FPlatformTime::Seconds()-Started>180){return Finish(TEXT("Bounded native effect review timeout"));}
        auto* W=World();if(!W){return Finish(TEXT("Fixture world unavailable"));}
        if(Phase==0)
        {
            for(TActorIterator<ANativeWadLevel> It(W);It;++It){Level=*It;break;}
            if(!Level.IsValid()||!W->GetPackage()->GetName().EndsWith(TEXT("/L30"))){return Finish(TEXT("Controlled effect phase proof requires canonical L30"));}
            if(!Level->WriteCheckpoint(Before,true)){return Finish(TEXT("Original level checkpoint unavailable"));}HaveBefore=true;
            for(TActorIterator<AActor> It(W);It;++It)
            {
                ActorTicks.Add({*It,It->IsActorTickEnabled()});It->SetActorTickEnabled(false);
                if(auto* Character=Cast<ACharacter>(*It))
                {auto* Movement=Character->GetCharacterMovement();MovementTicks.Add({Movement,Movement->IsComponentTickEnabled()});Movement->StopMovementImmediately();Movement->SetComponentTickEnabled(false);}
            }
            if(Reload)
            {
                auto* Saved=Cast<UNativeWadCheckpoint>(UGameplayStatics::LoadGameFromSlot(EffectSlot,0));
                const FString ThisProcess=FString::FromInt(int32(FPlatformProcess::GetCurrentProcessId()));
                if(!Saved||Saved->PlayerOptions.IsEmpty()||Saved->PlayerOptions==ThisProcess||Saved->LevelPackage!=W->GetPackage()->GetName()||!Level->RestoreCheckpoint(Saved->Level))
                {return Finish(TEXT("Actual separate-process source effect checkpoint restoration failed"));}
                FWadLevelCheckpoint Restored;if(!Level->WriteCheckpoint(Restored,true)||Restored.MapHazardPhases.OrderIndependentCompareEqual(Saved->Level.MapHazardPhases)==false)
                {return Finish(TEXT("Disk hazard phases did not restore exactly"));}
                Report->SetBoolField(TEXT("fresh_process_disk_phase_restored_exactly"),true);
                Report->SetStringField(TEXT("fixture_save_process_id"),Saved->PlayerOptions);
            }
            else
            {
                int32 Clouds=0;for(TActorIterator<ANativeWadMapHazard> It(W);It;++It)
                {if(It->GetSourceType()==88||It->GetSourceType()==89){It->RestoreSourcePhase(.057,false);++Clouds;}}
                auto* Saved=Cast<UNativeWadCheckpoint>(UGameplayStatics::CreateSaveGameObject(UNativeWadCheckpoint::StaticClass()));
                if(!Saved||Clouds==0){return Finish(TEXT("Actual authored cloud phase witness is missing"));}
                Saved->Version=UNativeWadCheckpoint::CurrentVersion;Saved->LevelPackage=W->GetPackage()->GetName();
                Saved->PlayerOptions=FString::FromInt(int32(FPlatformProcess::GetCurrentProcessId()));
                if(!Level->WriteCheckpoint(Saved->Level,true)||!UGameplayStatics::SaveGameToSlot(Saved,EffectSlot,0))
                {return Finish(TEXT("Actual source effect checkpoint disk save failed"));}
                auto* ReadBack=Cast<UNativeWadCheckpoint>(UGameplayStatics::LoadGameFromSlot(EffectSlot,0));
                if(!ReadBack||!ReadBack->Level.MapHazardPhases.OrderIndependentCompareEqual(Saved->Level.MapHazardPhases))
                {return Finish(TEXT("Source effect phase disk readback differs"));}
                Report->SetNumberField(TEXT("saved_actual_cloud_count"),Clouds);Report->SetBoolField(TEXT("actual_phase_disk_readback_equal"),true);
            }
            Phase=1;return true;
        }
        if(Phase==1)
        {
            const int32 Types[]={88,89,834};const TCHAR* Packages[]={TEXT("/Game/Maps/L30.L30"),TEXT("/Game/Maps/L12.L12"),TEXT("/Game/Maps/L151.L151")};
            auto* SavedWorld=LoadObject<UWorld>(nullptr,Packages[Index]);if(!SavedWorld||!SavedWorld->PersistentLevel){return Finish(TEXT("Actual saved source effect world missing"));}
            const ANativeWadScenery* Source=nullptr;
            for(const auto& Actor:SavedWorld->PersistentLevel->Actors)
            {const auto* Prop=Cast<ANativeWadScenery>(Actor.Get());if(Prop&&Prop->GetSourceType()==Types[Index]){Source=Prop;break;}}
            if(!Source){return Finish(TEXT("Actual saved source effect actor missing"));}
            const auto& Definition=Source->GetSceneryDefinition();
            if(Definition.SourceAttributes!=0x0141||!Definition.bPassable||Definition.Frames.Num()!=8||Definition.Frames[0].Views.IsEmpty())
            {return Finish(TEXT("Source no-shading, passability or frame identity differs"));}
            for(const auto& Frame:Definition.Frames)for(const auto& View:Frame.Views)
            {if(!View.Material||View.Material->GetBlendMode()!=BLEND_Translucent){return Finish(TEXT("Effect parent is still opaque or masked"));}}
            if(!NativeWadShaderReadiness::Prepare(*Definition.Frames[0].Views[0].Material)){return true;}
            auto* Plane=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane"));if(!Plane){return Finish(TEXT("Fixture plane unavailable"));}
            auto* Fixture=W->SpawnActor<ANativeWadScenery>();if(!Fixture){return Finish(TEXT("Fixture actor unavailable"));}Clone=Fixture;
            Fixture->Configure(*Level,Plane,Definition,0,INDEX_NONE,false,Types[Index]);Fixture->SetActorTickEnabled(false);Fixture->SetActorEnableCollision(false);
            Fixture->SetActorLocation(Level->GetActorLocation()+FVector(0,0,10000));
            auto* Mesh=Sprite();if(!Mesh){return Finish(TEXT("Actual cloned source sprite unavailable"));}Mesh->SetWorldRotation(FRotator(0,90,90));Mesh->UpdateBounds();
            const FVector Center=Mesh->Bounds.Origin,Normal=Mesh->GetComponentTransform().TransformVectorNoScale(FVector::UpVector).GetSafeNormal();
            auto* Actor=W->SpawnActor<ASceneCapture2D>(Center+Normal*FMath::Max(100.0,Mesh->Bounds.SphereRadius*3.2),(-Normal).Rotation());
            if(!Actor){return Finish(TEXT("Fixture capture actor unavailable"));}Camera=Actor;
            auto* Capture=Actor->GetCaptureComponent2D();auto* Target=NewObject<UTextureRenderTarget2D>(Actor);
            Target->RenderTargetFormat=RTF_RGBA16f;Target->ClearColor=FLinearColor::Black;Target->InitAutoFormat(Size,Size);Target->UpdateResourceImmediate(true);
            Capture->TextureTarget=Target;Capture->CaptureSource=ESceneCaptureSource::SCS_SceneColorHDR;
            Capture->FOVAngle=45;Capture->bCaptureEveryFrame=false;Capture->bCaptureOnMovement=false;Capture->bAlwaysPersistRenderingState=true;
            Capture->PrimitiveRenderMode=ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;Capture->ShowOnlyComponent(Mesh);
            Capture->ShowFlags.SetTemporalAA(false);Capture->ShowFlags.SetMotionBlur(false);Capture->ShowFlags.SetEyeAdaptation(false);
            Capture->ShowFlags.SetAtmosphere(false);Capture->ShowFlags.SetFog(false);Capture->ShowFlags.SetVolumetricFog(false);
            Capture->ShowFlags.SetSkyLighting(false);Capture->ShowFlags.SetGlobalIllumination(false);Capture->ShowFlags.SetReflectionEnvironment(false);
            ConfigureWadExposure(Capture->PostProcessSettings);Capture->PostProcessBlendWeight=1;
            auto Row=MakeShared<FJsonObject>();Row->SetNumberField(TEXT("source_type"),Types[Index]);Row->SetStringField(TEXT("actual_source_actor"),Source->GetPathName());
            Row->SetStringField(TEXT("actual_material"),Definition.Frames[0].Views[0].Material->GetPathName());Row->SetNumberField(TEXT("source_attributes"),Definition.SourceAttributes);
            Row->SetNumberField(TEXT("source_move_attributes"),Definition.SourceMoveAttributes);Row->SetNumberField(TEXT("frame_ticks"),Definition.FrameTicks);
            Effects.Add(MakeShared<FJsonValueObject>(Row));Level->SetSectorLightLevel(0,0);Frames=0;Phase=2;return true;
        }
        if(++Frames<12){return true;}Frames=0;
        if(Phase==2)
        {
            if(!Read(Dark,TEXT("dark"))){return Finish(TEXT("Native half-alpha dark capture failed"));}Phase=3;return true;
        }
        if(Phase==3)
        {
            if(!Read(Control,nullptr)){return Finish(TEXT("Repeated-frame native control read failed"));}
            Level->SetSectorLightLevel(0,255);Phase=4;return true;
        }
        if(Phase==4)
        {
            TArray<FLinearColor> Bright;if(!Read(Bright,TEXT("full"))){return Finish(TEXT("Native half-alpha full capture failed"));}
            int32 Pixels=0,OpaquePixels=0,CoveredPixels=0,SignalPixels=0;double AlphaError=0,ColorError=0,Noise=0;
            for(int32 I=0;I<Bright.Num();++I)
            {
                const auto& D=Dark[I];const auto& B=Bright[I];const auto& C=Control[I];
                if(!FMath::IsFinite(D.A)||!FMath::IsFinite(B.R)||!FMath::IsFinite(B.G)||!FMath::IsFinite(B.B)){return Finish(TEXT("Nonfinite native effect GPU pixel"));}
                CoveredPixels+=D.A<.999f;OpaquePixels+=D.A<.45f;
                if(D.A<.45f||D.A>.55f){continue;}++Pixels;AlphaError=FMath::Max(AlphaError,FMath::Abs(double(D.A)-.5));
                SignalPixels+=FMath::Max3(D.R,D.G,D.B)>1.e-4f;
                ColorError=FMath::Max(ColorError,double(FMath::Max3(FMath::Abs(B.R-D.R),FMath::Abs(B.G-D.G),FMath::Abs(B.B-D.B))));
                Noise=FMath::Max(Noise,double(FMath::Max3(FMath::Abs(C.R-D.R),FMath::Abs(C.G-D.G),FMath::Abs(C.B-D.B))));
            }
            auto Row=Effects.Last()->AsObject();Row->SetNumberField(TEXT("actual_half_alpha_pixels"),Pixels);Row->SetNumberField(TEXT("max_inverse_opacity_half_error"),AlphaError);
            Row->SetNumberField(TEXT("unexpected_opaque_geometry_pixels"),OpaquePixels);Row->SetNumberField(TEXT("covered_geometry_pixels"),CoveredPixels);
            Row->SetNumberField(TEXT("actual_colored_half_alpha_pixels"),SignalPixels);
            Row->SetNumberField(TEXT("dark_full_no_shading_max_rgb_error"),ColorError);Row->SetNumberField(TEXT("repeated_frame_max_rgb_noise"),Noise);
            if(Pixels<16||SignalPixels<16||OpaquePixels!=0||Pixels<CoveredPixels*.8||AlphaError>.003||ColorError>FMath::Max(.001,Noise*3))
            {return Finish(TEXT("Native GPU half-alpha or no-shading differs from declared source presentation"));}
            const int32 BeforeFrame=Clone->GetAnimationFrame();const auto& Definition=Clone->GetSceneryDefinition();
            Clone->Tick(Definition.FrameTicks/70.0f+.0001f);
            const int32 AfterFrame=Clone->GetAnimationFrame();
            if(AfterFrame!=(BeforeFrame+1)%Definition.Frames.Num()){return Finish(TEXT("Original source frame cadence did not advance normally"));}
            Row->SetNumberField(TEXT("before_animation_frame"),BeforeFrame);Row->SetNumberField(TEXT("after_animation_frame"),AfterFrame);
            Clone->Destroy();Clone.Reset();Camera->Destroy();Camera.Reset();++Index;
            if(Index==3){return Finish();}Phase=1;return true;
        }
        return Finish(TEXT("Unexpected bounded effect fixture phase"));
    }
};
}
bool StartNativeWadTranslucentEffectReview(UWorld* World,const FString& Output,int32 Size,bool Reload)
{
    if(!World||!GEngine||!World->IsGameWorld()||FParse::Param(FCommandLine::Get(),TEXT("nullrhi"))||Size<128||Size>1024){return false;}
    const auto* Context=GEngine->GetWorldContextFromWorld(World);if(!Context){return false;}
    auto Review=MakeShared<FEffectReview>();Review->Context=Context->ContextHandle;Review->Output=Output;Review->Size=Size;Review->Reload=Reload;
    Review->Report->SetNumberField(TEXT("process_id"),FPlatformProcess::GetCurrentProcessId());
    Review->Report->SetStringField(TEXT("isolated_fixture_slot"),EffectSlot);
    Review->Report->SetBoolField(TEXT("reload_mode"),Reload);
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Review](float){return Review->Tick();}));return true;
}
