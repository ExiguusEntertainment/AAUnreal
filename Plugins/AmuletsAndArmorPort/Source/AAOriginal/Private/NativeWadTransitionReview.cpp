#include "NativeWadTransitionReview.h"
#include "NativeWadShippingReview.h"
#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "HAL/FileManager.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/Parse.h"
#include "RenderingThread.h"
#include "DynamicRHI.h"
#include "RHIStats.h"
#include "Serialization/JsonSerializer.h"
#include "UObject/GarbageCollection.h"
#if WITH_EDITOR
#include "AssetCompilingManager.h"
#include "ShaderCompiler.h"
#endif
namespace
{
struct FTransitionMemoryReview
{
    FName Context;FString Output;int32 Index=0,Frames=0;
    double Began=FPlatformTime::Seconds(),Arrived=0;
    TWeakObjectPtr<UWorld> Last;
    TArray<TSharedPtr<FJsonValue>> Rows;
    static constexpr int32 Maps[]={30,44,73,40,30,44,73,40,30};
    UWorld* World()const{if(GEngine){for(const auto& C:GEngine->GetWorldContexts()){if(C.ContextHandle==Context){return C.World();}}}return nullptr;}
    bool Write(const FString& Error,bool Complete)
    {
        auto R=MakeShared<FJsonObject>();R->SetBoolField(TEXT("passed"),Complete&&Error.IsEmpty());R->SetBoolField(TEXT("complete"),Complete);
        R->SetStringField(TEXT("error"),Error);R->SetArrayField(TEXT("samples"),Rows);
        R->SetStringField(TEXT("scope"),TEXT("Controlled real-RHI map-load measurement. Fresh isolated preview profile, no save writes; worlds paused after arrival. Streaming/nonstreaming texture allocations are this RHI's counters, not total GPU process memory. Host per-PID GPU counters and external-load baseline must accompany conclusions. Not a normal traversal FPS test."));
        if(Rows.Num()==9)
        {
            const auto Bytes=[](const TSharedPtr<FJsonValue>& V){return V->AsObject()->GetNumberField(TEXT("rhi_texture_bytes"));};
            R->SetNumberField(TEXT("first_return_texture_bytes"),Bytes(Rows[4]));R->SetNumberField(TEXT("second_return_texture_bytes"),Bytes(Rows[8]));
            R->SetNumberField(TEXT("repeat_cycle_texture_growth_bytes"),Bytes(Rows[8])-Bytes(Rows[4]));
        }
        FString Json;FJsonSerializer::Serialize(R,TJsonWriterFactory<>::Create(&Json));
        IFileManager::Get().MakeDirectory(*FPaths::GetPath(Output),true);
        return FFileHelper::SaveStringToFile(Json,*FPaths::ChangeExtension(Output,TEXT("json")));
    }
    bool Finish(FString Error=FString())
    {
        if(auto* W=World()){UGameplayStatics::SetGamePaused(W,false);}
        if(!Write(Error,true)&&Error.IsEmpty()){Error=TEXT("Could not write transition-memory report");}
        NativeWadShippingReview::Complete(nullptr,Error.IsEmpty()?nullptr:*Error);
        UE_LOG(LogTemp,Display,TEXT("Transition memory review %s: %s"),Error.IsEmpty()?TEXT("passed"):TEXT("failed"),*Error);
        UE_LOG(LogTemp,Display,TEXT("Native WAD port review finished"));return false;
    }
    bool Tick()
    {
        if(FPlatformTime::Seconds()-Began>600){return Finish(TEXT("Bounded transition measurement timed out"));}
        auto* W=World();if(!W||!W->HasBegunPlay()){return true;}
        const FString Expected=FString::Printf(TEXT("L%d"),Maps[Index]);
        if(!W->GetMapName().EndsWith(Expected)){return true;}
        if(Last.Get()!=W)
        {Last=W;Frames=0;Arrived=FPlatformTime::Seconds();UGameplayStatics::SetGamePaused(W,true);CollectGarbage(GARBAGE_COLLECTION_KEEPFLAGS);return true;}
#if WITH_EDITOR
        if((GShaderCompilingManager&&GShaderCompilingManager->IsCompiling())||FAssetCompilingManager::Get().GetNumRemainingAssets()){Frames=0;return true;}
#endif
        if(++Frames<120||FPlatformTime::Seconds()-Arrived<3){return true;}
        FTextureMemoryStats Stats;
        ENQUEUE_RENDER_COMMAND(WadTransitionMemory)([&Stats](FRHICommandListImmediate&){RHIGetTextureMemoryStats(Stats);});FlushRenderingCommands();
        if(Stats.DedicatedVideoMemory<=0||Stats.StreamingMemorySize+Stats.NonStreamingMemorySize==0)
        {return Finish(TEXT("Hardware texture memory counters are unavailable; no measurement claimed"));}
        auto Row=MakeShared<FJsonObject>();Row->SetNumberField(TEXT("index"),Index);Row->SetStringField(TEXT("map"),Expected);
        Row->SetNumberField(TEXT("settled_real_seconds"),FPlatformTime::Seconds()-Arrived);
        Row->SetNumberField(TEXT("dedicated_capacity_bytes"),double(Stats.DedicatedVideoMemory));Row->SetNumberField(TEXT("texture_pool_bytes"),double(Stats.TexturePoolSize));
        Row->SetNumberField(TEXT("rhi_streaming_texture_bytes"),double(Stats.StreamingMemorySize));Row->SetNumberField(TEXT("rhi_nonstreaming_texture_bytes"),double(Stats.NonStreamingMemorySize));
        Row->SetNumberField(TEXT("rhi_texture_bytes"),double(Stats.StreamingMemorySize+Stats.NonStreamingMemorySize));Rows.Add(MakeShared<FJsonValueObject>(Row));
        if(!Write(FString(),false)){return Finish(TEXT("Could not persist memory sample"));}
        if(++Index==UE_ARRAY_COUNT(Maps)){return Finish();}
        UGameplayStatics::SetGamePaused(W,false);UGameplayStatics::OpenLevel(W,*FString::Printf(TEXT("/Game/Maps/L%d"),Maps[Index]),true,TEXT("WadTransitionMemoryReview?WadShippingRouted"));
        return true;
    }
};
}
bool StartNativeWadTransitionMemoryReview(UWorld* World,const FString& Output)
{
    if(!World||!World->URL.HasOption(TEXT("WadTransitionMemoryReview"))||FParse::Param(FCommandLine::Get(),TEXT("nullrhi"))){return false;}
    const auto* C=GEngine?GEngine->GetWorldContextFromWorld(World):nullptr;if(!C){return false;}
    auto R=MakeShared<FTransitionMemoryReview>();R->Context=C->ContextHandle;R->Output=Output;
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([R](float){return R->Tick();}));return true;
}
