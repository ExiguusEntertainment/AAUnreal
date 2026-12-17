#include "NativeWadImpactReview.h"
#include "NativeWadShippingReview.h"
#include "NativeWadImpact.h"
#include "NativeWadEncounter.h"
#include "NativeWadHudData.h"
#include "NativeWadImport.h"
#include "NativeWadShaderReadiness.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Containers/Ticker.h"
#include "Dom/JsonObject.h"
#include "Engine/Engine.h"
#include "Engine/SceneCapture2D.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "ImageUtils.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "RenderingThread.h"
#include "Serialization/JsonSerializer.h"
#include "TextureResource.h"
namespace
{
struct FImpactReview
{
    FName Context;FString Output;int32 Size=256,Index=0,Wait=0,Phase=0;double Started=FPlatformTime::Seconds();
    TWeakObjectPtr<AActor> Wall;TWeakObjectPtr<ASceneCapture2D> Camera;TWeakObjectPtr<ANativeWadImpact> Explosion;
    TArray<TWeakObjectPtr<ANativeWadImpact>> Impacts;TArray<TSharedPtr<FJsonValue>> Rows;
    TSharedPtr<FJsonObject> Row;
    constexpr static int32 Types[]={4002,4015,4004,4006,4000,4003};
    UWorld* World()const{for(const auto& C:GEngine->GetWorldContexts()){if(C.ContextHandle==Context){return C.World();}}return nullptr;}
    void Clear(){for(auto I:Impacts){if(I.IsValid()){I->Destroy();}}Impacts.Reset();Explosion.Reset();if(Wall.IsValid()){Wall->Destroy();}if(Camera.IsValid()){Camera->Destroy();}Wall.Reset();Camera.Reset();}
    bool Finish(const FString& Error=FString())
    {
        Clear();auto Report=MakeShared<FJsonObject>();Report->SetBoolField(TEXT("passed"),Error.IsEmpty()&&Rows.Num()==6);Report->SetBoolField(TEXT("complete"),Error.IsEmpty()&&Rows.Num()==6);Report->SetStringField(TEXT("error"),Error);Report->SetArrayField(TEXT("impacts"),Rows);
        Report->SetStringField(TEXT("scope"),TEXT("Declared isolated physical wall collisions using six actual saved original effect families. Original source offsets, native animation cadence, fire flame count and native lifetimes are checked. GPU captures use actual collision-created actors and materials. No earned campaign progress, persisted transient impacts, or exact source shrapnel physics is claimed."));
        FString JSON;const bool Saved=FJsonSerializer::Serialize(Report,TJsonWriterFactory<>::Create(&JSON))&&IFileManager::Get().MakeDirectory(*FPaths::GetPath(Output),true)&&FFileHelper::SaveStringToFile(JSON,*FPaths::ChangeExtension(Output,TEXT("json")));
        if(!Saved){UE_LOG(LogTemp,Error,TEXT("Native impact review could not save JSON evidence."));}
        if(!Error.IsEmpty()){UE_LOG(LogTemp,Error,TEXT("Native projectile impact review failed: %s"),*Error);}
        else if(Saved){UE_LOG(LogTemp,Display,TEXT("Native projectile impact collision, GPU, animation and lifetime checks passed."));}
        NativeWadShippingReview::Complete(nullptr,!Saved?TEXT("Impact evidence write failed"):Error.IsEmpty()?nullptr:*Error);
        UE_LOG(LogTemp,Display,TEXT("Native WAD port review finished"));return false;
    }
    bool Capture(const TCHAR* Suffix)
    {
        auto* C=Camera->GetCaptureComponent2D();C->CaptureScene();FlushRenderingCommands();TArray<FLinearColor> Pixels;
        auto* Resource=C->TextureTarget->GameThread_GetRenderTargetResource();if(!Resource||!Resource->ReadLinearColorPixels(Pixels)||Pixels.Num()!=Size*Size){return false;}
        int32 Signal=0;TArray<FColor> Display;for(const auto& P:Pixels){if(!FMath::IsFinite(P.R)||!FMath::IsFinite(P.G)||!FMath::IsFinite(P.B)){return false;}Signal+=FMath::Max3(P.R,P.G,P.B)>.001f;Display.Add(P.ToFColor(true));}
        Row->SetNumberField(FString(Suffix)+TEXT("_colored_pixels"),Signal);if(Signal<16){return false;}
        TArray64<uint8> PNG;FImageUtils::PNGCompressImageArray(Size,Size,Display,PNG);
        const FString File=FPaths::GetPath(Output)/(FPaths::GetBaseFilename(Output)+FString::Printf(TEXT("-%d-%s.png"),Types[Index],Suffix));
        Row->SetStringField(FString(Suffix)+TEXT("_image"),File);return IFileManager::Get().MakeDirectory(*FPaths::GetPath(File),true)&&!PNG.IsEmpty()&&FFileHelper::SaveArrayToFile(PNG,*File);
    }
    bool Tick()
    {
        if(FPlatformTime::Seconds()-Started>180){return Finish(TEXT("Bounded native impact review timeout"));}auto* W=World();if(!W){return Finish(TEXT("Fixture world unavailable"));}
        const auto* Catalog=UNativeWadHudData::LoadCatalog();if(!Catalog){return Finish(TEXT("Saved impact catalog unavailable"));}
        const auto Mapping=GetWadProjectileImpact(Types[Index]);const auto* Art=Catalog->ProjectileImpactArt.Find(Mapping.ObjectType);
        if(!Art||Art->Frames.Num()<2||Art->Frames[0].Views.IsEmpty()){return Finish(TEXT("Saved original impact frames unavailable"));}
        if(Phase==0)
        {
            for(const auto& Frame:Art->Frames){for(const auto& View:Frame.Views){if(!View.Material||!NativeWadShaderReadiness::Prepare(*View.Material)){return Finish(TEXT("Actual saved impact shader unavailable; fallback rejected"));}}}
            if(Mapping.ObjectType==98){const auto* Flame=Catalog->ProjectileImpactArt.Find(85);if(!Flame){return Finish(TEXT("Saved fire shrapnel art unavailable"));}for(const auto& Frame:Flame->Frames){for(const auto& View:Frame.Views){if(!View.Material||!NativeWadShaderReadiness::Prepare(*View.Material)){return Finish(TEXT("Actual flame shader unavailable; fallback rejected"));}}}}
            Clear();auto* Plane=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane"));if(!Plane){return Finish(TEXT("Native sprite plane unavailable"));}
            const FVector Origin(0,0,20000);auto* A=W->SpawnActor<AActor>();Wall=A;auto* Box=NewObject<UBoxComponent>(A);A->SetRootComponent(Box);Box->SetBoxExtent(FVector(1,100,100));Box->SetCollisionProfileName(TEXT("BlockAll"));Box->RegisterComponent();A->SetActorLocation(Origin+FVector(50,0,0));
            TSet<ANativeWadImpact*> Existing;for(TActorIterator<ANativeWadImpact> I(W);I;++I){Existing.Add(*I);}
            auto* Bolt=W->SpawnActor<ANativeWadBolt>(Origin,FRotator::ZeroRotator);Bolt->Launch(Plane,Art->Frames[0].Views[0].Material,FVector(1000,0,0),0);Bolt->SetSourceProjectileType(Types[Index]);Bolt->Tick(.1f);
            if(!Bolt->IsActorBeingDestroyed()){Bolt->Destroy();return Finish(TEXT("Declared native projectile did not collide with real wall"));}
            UStaticMeshComponent* Main=nullptr;Row=MakeShared<FJsonObject>();Row->SetNumberField(TEXT("source_projectile_type"),Types[Index]);Row->SetNumberField(TEXT("source_effect_type"),Mapping.ObjectType);Row->SetNumberField(TEXT("source_pcm"),Mapping.Sound);Row->SetNumberField(TEXT("source_z_offset"),Mapping.ZOffset);
            for(TActorIterator<ANativeWadImpact> I(W);I;++I)
            {
                if(Existing.Contains(*I)||I->IsActorBeingDestroyed()){continue;}Impacts.Add(*I);I->SetActorTickEnabled(false);auto* Sprite=I->FindComponentByClass<UStaticMeshComponent>();
                if(Sprite&&Sprite->GetMaterial(0)==Art->Frames[0].Views[0].Material){Main=Sprite;Explosion=*I;if(FMath::Abs(I->GetActorLocation().Z-Origin.Z-Mapping.ZOffset)>.001){return Finish(TEXT("Actual collision Z offset differs from source"));}}
            }
            if(!Main||Impacts.Num()!=(Mapping.ObjectType==98?4:1)){return Finish(TEXT("Actual collision effect/flame count differs from source"));}
            Main->SetWorldRotation(FRotator(0,90,90));Main->UpdateBounds();const FVector Center=Main->Bounds.Origin,Normal=Main->GetComponentTransform().TransformVectorNoScale(FVector::UpVector).GetSafeNormal();
            auto* Cam=W->SpawnActor<ASceneCapture2D>(Center+Normal*FMath::Max(100.0,Main->Bounds.SphereRadius*3.2),(-Normal).Rotation());Camera=Cam;if(!Cam){return Finish(TEXT("Impact capture actor unavailable"));}
            auto* C=Cam->GetCaptureComponent2D();auto* RT=NewObject<UTextureRenderTarget2D>(Cam);RT->RenderTargetFormat=RTF_RGBA16f;RT->ClearColor=FLinearColor::Black;RT->InitAutoFormat(Size,Size);RT->UpdateResourceImmediate(true);C->TextureTarget=RT;C->CaptureSource=SCS_SceneColorHDR;C->bCaptureEveryFrame=false;C->bCaptureOnMovement=false;C->FOVAngle=45;
            C->PrimitiveRenderMode=ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
            for(auto I:Impacts){if(auto* S=I->FindComponentByClass<UStaticMeshComponent>()){S->SetWorldRotation(FRotator(0,90,90));C->ShowOnlyComponent(S);}}
            C->ShowFlags.SetTemporalAA(false);C->ShowFlags.SetMotionBlur(false);C->ShowFlags.SetEyeAdaptation(false);C->ShowFlags.SetAtmosphere(false);C->ShowFlags.SetFog(false);C->ShowFlags.SetVolumetricFog(false);ConfigureWadExposure(C->PostProcessSettings);C->PostProcessBlendWeight=1;
            Row->SetStringField(TEXT("actual_first_material"),Main->GetMaterial(0)->GetPathName());Row->SetNumberField(TEXT("actual_impact_count"),Impacts.Num());Row->SetNumberField(TEXT("frame_ticks"),Art->FrameTicks);Row->SetNumberField(TEXT("frame_count"),Art->Frames.Num());Wait=0;Phase=1;return true;
        }
        if(++Wait<12){return true;}Wait=0;
        if(Phase==1)
        {
            if(!Capture(TEXT("first"))){return Finish(TEXT("Actual collision first frame GPU capture failed"));}
            for(auto I:Impacts){auto* S=I->FindComponentByClass<UStaticMeshComponent>();const bool IsExplosion=S&&S->GetMaterial(0)==Art->Frames[0].Views[0].Material;I->Tick(Art->FrameTicks/70.f+.0001f);if(S){S->SetWorldRotation(FRotator(0,90,90));}if(IsExplosion&&I->GetFrame()!=1){return Finish(TEXT("Actual native impact frame cadence differs"));}}
            Phase=2;return true;
        }
        if(Phase==2)
        {
            if(!Capture(TEXT("next"))){return Finish(TEXT("Actual collision next frame GPU capture failed"));}
            const double AlreadyAdvanced=Art->FrameTicks/70.f+.0001f;
            int32 SurvivingFlames=0;
            for(auto I:Impacts)
            {
                auto* Actor=I.Get();if(!Actor){return Finish(TEXT("Impact disappeared before lifetime check"));}
                const bool IsExplosion=Actor==Explosion.Get();
                const double Lifetime=IsExplosion?Art->Frames.Num()*FMath::Max(1,Art->FrameTicks)/70.0:80.0/70.0;
                Actor->Tick(float(FMath::Max(0.0,Lifetime-AlreadyAdvanced-.001)));
                if(Actor->IsActorBeingDestroyed()){return Finish(TEXT("Actual impact or fire flame expired before its complete native lifetime"));}
                if(IsExplosion)
                {
                    if(Actor->GetFrame()!=Art->Frames.Num()-1){return Finish(TEXT("Actual saved explosion did not reach its original final frame"));}
                    Row->SetNumberField(TEXT("actual_last_frame"),Actor->GetFrame());
                    Row->SetNumberField(TEXT("explosion_lifetime_seconds"),Lifetime);
                }
                else{++SurvivingFlames;}
                Actor->Tick(.002f);
                if(!Actor->IsActorBeingDestroyed()){return Finish(TEXT("Actual impact or fire flame exceeded native lifetime"));}
            }
            if(SurvivingFlames!=(Mapping.ObjectType==98?3:0)){return Finish(TEXT("Fire flames did not independently retain their full native lifetime"));}
            Row->SetNumberField(TEXT("flames_surviving_until_tick_80"),SurvivingFlames);
            Row->SetBoolField(TEXT("actual_collision"),true);Row->SetBoolField(TEXT("animation_and_lifetime_passed"),true);Rows.Add(MakeShared<FJsonValueObject>(Row));Clear();if(++Index==6){return Finish();}Phase=0;return true;
        }
        return Finish(TEXT("Unexpected impact fixture phase"));
    }
};
}
bool StartNativeWadImpactReview(UWorld* World,const FString& Output,int32 Size)
{
    if(!World||!GEngine||!World->IsGameWorld()||FParse::Param(FCommandLine::Get(),TEXT("nullrhi"))||Size<128||Size>1024){return false;}const auto* Context=GEngine->GetWorldContextFromWorld(World);if(!Context){return false;}
    auto Review=MakeShared<FImpactReview>();Review->Context=Context->ContextHandle;Review->Output=Output;Review->Size=Size;FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Review](float){return Review->Tick();}));return true;
}
