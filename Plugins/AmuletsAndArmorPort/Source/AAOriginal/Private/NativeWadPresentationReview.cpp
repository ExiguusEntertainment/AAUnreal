#include "NativeWadReview.h"
#include "NativeWadPlayer.h"
#include "NativeWadEncounter.h"
#include "EngineUtils.h"
#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "HAL/FileManager.h"
#include "InputKeyEventArgs.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Kismet/GameplayStatics.h"
#include "UnrealClient.h"
#if WITH_EDITOR
#include "AssetCompilingManager.h"
#include "ShaderCompiler.h"
#endif

namespace
{
    struct FPresentationReview : TSharedFromThis<FPresentationReview>
    {
        FName Context;
        FString Output;
        int32 Step=0,Frames=0;
        int32 BeforeHealth=0;
        bool bPaused=false;
        double Started=FPlatformTime::Seconds(),RetainUntil=0;
        TOptional<FKey> Held;
        TMap<TWeakObjectPtr<ANativeWadGuardian>,bool> EncounterTicks;
        bool Ready() const
        {
#if WITH_EDITOR
            return (!GShaderCompilingManager||!GShaderCompilingManager->IsCompiling())
                &&FAssetCompilingManager::Get().GetNumRemainingAssets()==0;
#else
            return true;
#endif
        }
        UWorld* World() const
        {
            if(GEngine){for(const auto& C:GEngine->GetWorldContexts()){if(C.ContextHandle==Context){return C.World();}}}
            return nullptr;
        }
        void Key(ANativeWadPlayer& P,FKey K,EInputEvent E)
        {
            P.GetController<APlayerController>()->InputKey(FInputKeyEventArgs(nullptr,
                IPlatformInputDeviceMapper::Get().GetDefaultInputDevice(),K,E,FPlatformTime::Cycles64()));
        }
        void Press(ANativeWadPlayer& P,FKey K){Key(P,K,IE_Pressed);Held=K;}
        bool Finish(const TCHAR* Error=nullptr)
        {
            if(bPaused&&World()){UGameplayStatics::SetGamePaused(World(),false);bPaused=false;}
            for(const auto& Entry:EncounterTicks){if(Entry.Key.IsValid()){Entry.Key->SetActorTickEnabled(Entry.Value);}}
            if(Error){UE_LOG(LogTemp,Error,TEXT("Loop11 presentation review failed at step%d: %s"),Step,Error);}
            else{UE_LOG(LogTemp,Display,TEXT("Verified Loop11 CONTROLLED transient message presentation: four retained original-font/color/shadow rows, actual PageUp/PageDown input, no four-second expiry, and normal Ctrl use of fixture potion800 with source canned/intrinsic messages, healing, consumption and private flash. No campaign progress claimed."));}
            UE_LOG(LogTemp,Display,TEXT("Native WAD port review finished"));return false;
        }
        bool Capture(const TCHAR* Name)
        {
            if(!Ready()){return false;}
            const FString Path=FPaths::GetPath(Output)/(FPaths::GetBaseFilename(Output)+TEXT("-")+Name+TEXT(".png"));
            if(Frames++==0){FScreenshotRequest::RequestScreenshot(Path,true,false);}
            if(Frames<20){return false;}
            Frames=0;
            return IFileManager::Get().FileExists(*Path);
        }
        bool Tick()
        {
            auto* W=World();auto* PC=W?W->GetFirstPlayerController():nullptr;
            auto* P=PC?Cast<ANativeWadPlayer>(PC->GetPawn()):nullptr;
            if(FPlatformTime::Seconds()-Started>120){return Finish(TEXT("timed out"));}
            if(!P||!PC->GetHUD<ANativeWadHUD>()){return true;}
            if(Held){Key(*P,Held.GetValue(),IE_Released);Held.Reset();}
            if(Step==0)
            {
                if(!Ready()){return true;}
                if(P->GetReadyItem()!=800||P->GetItemCount(800)!=1||P->GetHealth()>=P->GetMaxHealth())
                {return Finish(TEXT("requires declared fixture: one readied healing potion800 and injured player"));}
                // Explicit presentation fixture: freeze encounters while observing
                // text/one supplied potion; this does not count as campaign progress.
                for(TActorIterator<ANativeWadGuardian> Enemy(W);Enemy;++Enemy)
                {EncounterTicks.Add(*Enemy,Enemy->IsActorTickEnabled());Enemy->SetActorTickEnabled(false);}
                P->ShowInteractionMessage(TEXT("^007Earlier route message"));
                P->ShowInteractionMessage(TEXT("^009You feel healthier!"));
                P->ShowInteractionMessage(TEXT("^014The feeling of lightheadedness passes."));
                P->ShowInteractionMessage(TEXT("^036You feel more experienced!!!"));
                P->ShowInteractionMessage(TEXT("^007PageUp recalls earlier messages."));
                P->ShowInteractionMessage(TEXT("^007PageDown returns to the latest messages."));
                const auto Rows=P->GetMessageHistory();
                if(Rows.Num()!=4||Rows[0]!=TEXT("^014The feeling of lightheadedness passes."))
                {return Finish(TEXT("initial four-row window differs"));}
                RetainUntil=W->GetTimeSeconds()+5.0;Step=1;
            }
            else if(Step==1)
            {
                if(W->GetTimeSeconds()<RetainUntil){return true;}
                if(P->GetMessageHistory().Num()!=4){return Finish(TEXT("messages expired"));}
                if(Capture(TEXT("retained"))){Press(*P,EKeys::PageUp);Step=2;}
            }
            else if(Step==2)
            {
                if(P->GetMessageHistory()[0]!=TEXT("^009You feel healthier!")){return Finish(TEXT("PageUp did not scroll history"));}
                if(Capture(TEXT("scrolled-up"))){Press(*P,EKeys::PageDown);Step=3;}
            }
            else if(Step==3)
            {
                if(P->GetMessageHistory()[0]!=TEXT("^014The feeling of lightheadedness passes.")){return Finish(TEXT("PageDown did not restore history"));}
                if(Capture(TEXT("scrolled-down"))){BeforeHealth=P->GetHealth();Press(*P,EKeys::LeftControl);Step=4;}
            }
            else if(Step==4)
            {
                if(P->GetItemCount(800)!=0||P->GetHealth()<=BeforeHealth)
                {return Finish(TEXT("normal Ctrl did not heal and consume the real readied potion"));}
                const FString Message=P->GetInteractionMessage();
                if(!Message.Contains(TEXT("The potion tastes sweet."))||!Message.Contains(TEXT("^009You feel healthier!")))
                {return Finish(TEXT("source potion canned/intrinsic messages missing"));}
                if(P->GetWadColorFlash().GetOffsets().GetMax()<=0)
                {return Finish(TEXT("actual item use did not publish source flash"));}
                UGameplayStatics::SetGamePaused(W,true);bPaused=true;Step=5;
            }
            else if(Step==5)
            {
                if(Capture(TEXT("potion-feedback"))){return Finish();}
            }
            return true;
        }
    };
}

bool StartNativeWadPresentationReview(UWorld* W,const FString& Output)
{
    if(!W||!W->IsGameWorld()||!GEngine||!W->URL.HasOption(TEXT("WadPresentationReview"))
        ||FParse::Param(FCommandLine::Get(),TEXT("nullrhi"))){return false;}
    auto R=MakeShared<FPresentationReview>();R->Output=Output;
    for(const auto& C:GEngine->GetWorldContexts()){if(C.World()==W){R->Context=C.ContextHandle;break;}}
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Output),true);
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([R](float){return R->Tick();}));return true;
}
