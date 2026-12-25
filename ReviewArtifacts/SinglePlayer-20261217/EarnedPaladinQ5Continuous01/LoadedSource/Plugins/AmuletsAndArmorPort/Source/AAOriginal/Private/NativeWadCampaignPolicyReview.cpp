#include "NativeWadCampaignPreparation.h"
#include "NativeWadTownLedger.h"
#include "NativeWadTown.h"
#include "NativeWadCheckpoint.h"
#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "InputKeyEventArgs.h"
#include "Json.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace
{
    struct FPolicyReview
    {
        FName Context;FString Output;bool Bank=false,EnterDown=false;int32 Step=0;
        double Started=FPlatformTime::Seconds();int64 InitialWallet=0;
        NativeWadCampaignPreparation::FController Preparation;
        bool Finish(UWorld* W,const FString& Error=FString())
        {
            auto Proof=MakeShared<FJsonObject>();Proof->SetBoolField(TEXT("passed"),Error.IsEmpty());Proof->SetBoolField(TEXT("complete"),Error.IsEmpty());
            Proof->SetStringField(TEXT("error"),Error);Proof->SetStringField(TEXT("scope"),Bank
                ?TEXT("Actual earned Lost City Town: original Bank deposit, automatic original-UI withdrawals and measured funding refusal; no quest replay launched.")
                :TEXT("Actual earned Andrew funding return: automatic target6 Store purchase despite ResultQuest1; no quest launched or supplies granted."));
            TSharedPtr<FJsonObject> Description;FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Preparation.Describe()),Description);
            if(Description.IsValid()){Proof->SetObjectField(TEXT("preparation"),Description.ToSharedRef());}
            if(W){Proof->SetObjectField(TEXT("town_transactions"),NativeWadTownLedger::CaptureJson(*W));}
            FString Text;FJsonSerializer::Serialize(Proof,TJsonWriterFactory<>::Create(&Text));
            FFileHelper::SaveStringToFile(Text,*FPaths::ChangeExtension(Output,TEXT("json")));
            if(!Error.IsEmpty()){UE_LOG(LogTemp,Error,TEXT("Campaign policy review failed: %s"),*Error);}
            else{UE_LOG(LogTemp,Display,TEXT("Campaign policy original UI %s passed."),Bank?TEXT("Bank deficit"):TEXT("funded Store"));}
            UE_LOG(LogTemp,Display,TEXT("Native WAD port review finished"));return false;
        }
        bool Tick()
        {
            const auto* C=GEngine->GetWorldContextFromHandle(Context);UWorld* W=C?C->World():nullptr;
            auto* PC=W?W->GetFirstPlayerController():nullptr;auto* P=PC?Cast<ANativeWadPlayer>(PC->GetPawn()):nullptr;
            if(FPlatformTime::Seconds()-Started>90){return Finish(W,TEXT("ninety-second original UI policy limit exceeded"));}
            if(!P||!P->HasRestoredWadCheckpoint()){return true;}
            auto* T=P->GetGameInstance()->GetSubsystem<UNativeWadTravelState>();auto* HUD=PC->GetHUD<ANativeWadTownHUD>();
            if(!T||!HUD||P->IsDefeated()){return Finish(W,TEXT("actual living Town owner unavailable"));}
            const auto Enter=[&](EInputEvent E){PC->InputKey(FInputKeyEventArgs(nullptr,IPlatformInputDeviceMapper::Get().GetDefaultInputDevice(),EKeys::Enter,E,FPlatformTime::Cycles64()));};
            if(EnterDown){Enter(IE_Released);EnterDown=false;}
            const auto Click=[&](FVector2D Point)
            {
                int32 Width=0,Height=0;PC->GetViewportSize(Width,Height);
                if(Width<=0||Height<=0){Width=640;Height=400;}
                const double Scale=FMath::Min(Width/320.0,Height/200.0);
                HUD->ClickAction((FVector2D(Width,Height)-FVector2D(320,200)*Scale)*0.5+Point*Scale);
            };
            if(Step==0)
            {
                if(T->Quest.Active!=INDEX_NONE||T->Quest.BankCopper!=0||T->Quest.ResultQuest!=(Bank?5:1)
                    ||T->Quest.GetWalletCopper()!=(Bank?7716:2066)||P->GetCharacterClass()!=4)
                {return Finish(W,TEXT("declared actual earned source baseline differs"));}
                InitialWallet=T->Quest.GetWalletCopper();Step=1;return true;
            }
            if(Step==1)
            {
                if(T->Quest.GetWalletCopper()!=InitialWallet){return Finish(W,TEXT("result dismissal repeated a reward"));}
                if(T->Quest.bShowResult){Enter(IE_Pressed);EnterDown=true;return true;}
                if(Bank)
                {
                    Click({168,24});Click({123,36});
                    if(T->Quest.GetWalletCopper()!=716||T->Quest.BankCopper!=7000)
                    {return Finish(W,TEXT("original Bank deposit did not transfer the actual seven platinum coins"));}
                    Click({200,9});
                }
                Preparation.Reset(6);Step=2;return true;
            }
            const auto Result=Preparation.Tick(*W,*P);
            if(Result.State==NativeWadCampaignPreparation::EState::Busy){return true;}
            FString Error;const auto Ledger=NativeWadTownLedger::CaptureJson(*W);
            if(!NativeWadTownLedger::ValidateJson(*Ledger,Error)){return Finish(W,Error);}
            if(Bank)
            {
                if(Result.State!=NativeWadCampaignPreparation::EState::ReplayEarlierQuest||Result.DeficitCopper!=384
                    ||T->Quest.GetWalletCopper()!=7716||T->Quest.BankCopper!=0||Ledger->GetNumberField(TEXT("row_count"))!=8)
                {return Finish(W,TEXT("automatic Bank withdrawal/real remaining shortage differs from source funds"));}
            }
            else if(Result.State!=NativeWadCampaignPreparation::EState::Ready||T->Quest.GetWalletCopper()!=1616
                ||T->Quest.BankCopper!=0||P->GetItemCount(361)!=9||P->GetItemCount(370)!=2)
            {return Finish(W,TEXT("automatic destination preparation did not buy exactly the missing Electric Attack scroll"));}
            return Finish(W);
        }
    };
}
bool StartNativeWadCampaignPolicyReview(UWorld* World,const FString& Output,bool Bank)
{
    FString UserDir;FParse::Value(FCommandLine::Get(),TEXT("UserDir="),UserDir);FPaths::NormalizeDirectoryName(UserDir);
    const FString Slot=World?World->URL.GetOption(TEXT("WadLoad="),TEXT("")):TEXT("");
    const auto* Context=World?GEngine->GetWorldContextFromWorld(World):nullptr;
    if(!Context||!NativeWadTown::FindContent(*World)||!FPaths::GetCleanFilename(UserDir).StartsWith(TEXT("Loop13"))
        ||Slot!=(Bank?TEXT("NativeWadCampaignTown5Review"):TEXT("NativeWadCampaignTown1Review"))){return false;}
    auto Review=MakeShared<FPolicyReview>();Review->Context=Context->ContextHandle;Review->Output=Output;Review->Bank=Bank;
    NativeWadTownLedger::Begin(*World);
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Review](float){return Review->Tick();}));return true;
}
