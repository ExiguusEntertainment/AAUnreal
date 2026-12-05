#include "NativeWadQuestReplayReview.h"
#include "NativeWadReview.h"
#include "NativeWadCheckpoint.h"
#include "NativeWadLevel.h"
#include "NativeWadPlayer.h"
#include "NativeWadTown.h"
#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "Json.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "UObject/StrongObjectPtr.h"

namespace
{
    constexpr int32 ReplayMaps[]={25,20,60};
    FString ReplayPackage(int32 Map){return NativeWadTown::MapPackage(Map);}
    bool ReplayMap(const FString& Package)
    {for(int32 Map:ReplayMaps){if(Package==ReplayPackage(Map)){return true;}}return false;}
    TMap<FString,FString> ReplayTokens(const FString& Text)
    {
        TMap<FString,FString> Result;TArray<FString> Rows;Text.ParseIntoArray(Rows,TEXT("?"),false);
        for(const auto& Row:Rows){FString Key,Value;if(Row.Split(TEXT("="),&Key,&Value)){Result.Add(Key,Value);}}return Result;
    }
    bool SameReplayOwner(const UNativeWadCheckpoint& A,const UNativeWadCheckpoint& B)
    {
        const auto Before=ReplayTokens(A.PlayerOptions),After=ReplayTokens(B.PlayerOptions);
        for(const TCHAR* Key:{TEXT("WadClass"),TEXT("WadNameHex"),TEXT("WadCharacterSlot"),TEXT("WadXP"),TEXT("WadLevel"),TEXT("WadNextXP"),
            TEXT("WadMaxHealth"),TEXT("WadMaxMana"),TEXT("WadAttributes"),TEXT("WadItems"),TEXT("WadObjectData"),TEXT("WadBagLayout"),
            TEXT("WadReady"),TEXT("WadMouseHand"),TEXT("WadWorn"),TEXT("WadJewelry")})
        {if(Before.FindRef(Key)!=After.FindRef(Key)){return false;}}
        if(A.Quest.GetWalletCopper()!=B.Quest.GetWalletCopper()||A.Quest.BankCopper!=B.Quest.BankCopper||A.Quest.ShopTier!=B.Quest.ShopTier
            ||A.PlayerNotes!=B.PlayerNotes||A.JournalPages.Num()!=B.JournalPages.Num()||A.IdentifiedItemTypes.Num()!=B.IdentifiedItemTypes.Num()) {return false;}
        for(const auto& Page:A.JournalPages){const auto* Other=B.JournalPages.Find(Page.Key);if(!Other||*Other!=Page.Value){return false;}}
        for(int32 Type:A.IdentifiedItemTypes){if(!B.IdentifiedItemTypes.Contains(Type)){return false;}}
        return true;
    }
    struct FReplayJourney
    {
        FName Context;FString Output;double Started=FPlatformTime::Seconds();int32 Phase=0,LastMap=0,PreReturnXP=0;
        int64 PreReturnWallet=0;bool NecklaceObserved=false;
        TStrongObjectPtr<UNativeWadCheckpoint> Baseline;
        TWeakObjectPtr<UWorld> CheckedWorld;
        TArray<int32> Entries;TSharedRef<FJsonObject> Proof=MakeShared<FJsonObject>();
        bool Write(bool Passed,const FString& Error=FString())
        {
            Proof->SetBoolField(TEXT("passed"),Passed);Proof->SetBoolField(TEXT("complete"),Passed);Proof->SetStringField(TEXT("error"),Error);
            Proof->SetStringField(TEXT("scope"),TEXT("Actual earned character returns from completed Undead to replay Andrew through normal Town controls; separate from fresh campaign proof."));
            TArray<TSharedPtr<FJsonValue>> Maps;for(int32 Map:Entries){Maps.Add(MakeShared<FJsonValueNumber>(Map));}Proof->SetArrayField(TEXT("maps"),Maps);
            FString Text;FJsonSerializer::Serialize(Proof,TJsonWriterFactory<>::Create(&Text));
            IFileManager::Get().MakeDirectory(*FPaths::GetPath(Output),true);
            return FFileHelper::SaveStringToFile(Text,*(FPaths::GetPath(Output)/TEXT("QuestReplay-journey.json")));
        }
        bool Fail(const FString& Error)
        {Write(false,Error);UE_LOG(LogTemp,Error,TEXT("Quest replay journey failed: %s"),*Error);UE_LOG(LogTemp,Display,TEXT("Native WAD port review finished"));return false;}
        bool UnrelatedWorlds(const UNativeWadCheckpoint& Base,const UNativeWadTravelState& T)
        {
            for(const auto& Pair:Base.VisitedLevels)
            {
                if(ReplayMap(Pair.Key)){continue;}
                const auto* Other=T.VisitedLevels.Find(Pair.Key);
                if(!Other||!FWadLevelCheckpoint::StaticStruct()->CompareScriptStruct(&Pair.Value,Other,0)){return false;}
            }
            return true;
        }
        bool Tick()
        {
            const auto* Ctx=GEngine->GetWorldContextFromHandle(Context);UWorld* W=Ctx?Ctx->World():nullptr;
            auto* PC=W?W->GetFirstPlayerController():nullptr;auto* P=PC?Cast<ANativeWadPlayer>(PC->GetPawn()):nullptr;
            auto* T=P?P->GetGameInstance()->GetSubsystem<UNativeWadTravelState>():nullptr;
            if(FPlatformTime::Seconds()-Started>600){return Fail(TEXT("ten-minute focused replay limit exceeded"));}
            if(!P||!T){return true;}if(P->IsDefeated()){return Fail(TEXT("earned replay character was defeated"));}
            if(Phase==0)
            {
                if(!P->HasRestoredWadCheckpoint()||!W->GetAuthGameMode<ANativeWadTownGameMode>()){return true;}
                if(T->Quest.ResultQuest!=3||!T->Quest.bSucceeded||T->Quest.Active!=INDEX_NONE||T->Quest.ResumeMaps.Contains(1))
                {return Fail(TEXT("requires actual successful Undead return with previously finished Andrew"));}
                for(int32 Map:ReplayMaps){if(!T->VisitedLevels.Contains(ReplayPackage(Map)))
                    {return Fail(TEXT("baseline does not contain the already played Andrew maps"));}}
                if(!P->HasCompletedWadLevel(TEXT("L60"))){return Fail(TEXT("baseline does not contain Andrew's completed return"));}
                if(!P->SaveWadCheckpoint(TEXT("NativeWadQuestReplayBaseline"))){return Fail(TEXT("could not save actual replay baseline"));}
                Baseline.Reset(Cast<UNativeWadCheckpoint>(UGameplayStatics::LoadGameFromSlot(TEXT("NativeWadQuestReplayBaseline"),0)));
                if(!Baseline.IsValid()){return Fail(TEXT("could not read actual baseline"));}
                Proof->SetStringField(TEXT("name"),P->GetCharacterName());Proof->SetNumberField(TEXT("baseline_xp"),P->GetExperience());
                Proof->SetNumberField(TEXT("baseline_wallet"),double(T->Quest.GetWalletCopper()));Proof->SetNumberField(TEXT("baseline_bank"),double(T->Quest.BankCopper));
                Proof->SetNumberField(TEXT("baseline_tier"),T->Quest.ShopTier);Proof->SetNumberField(TEXT("previous_result_quest"),T->Quest.ResultQuest);
                Write(false);Phase=1;
                // Register after this observer so reset/reward witnesses run
                // before the delegated route's completion marker each frame.
                if(!StartNativeWadExtensionReview(W,Output,512,TEXT("campaigntown1chain"))){return Fail(TEXT("could not start normal earlier-quest controller"));}
                return true;
            }
            const auto* Base=Baseline.Get();
            if(!Base){return Fail(TEXT("missing actual saved baseline"));}
            if(CheckedWorld.Get()!=W)
            {if(!UnrelatedWorlds(*Base,*T)){return Fail(TEXT("earlier-quest replay changed an unrelated archived world"));}CheckedWorld=W;}
            if(Phase==1&&W->GetMapName().EndsWith(TEXT("L25")))
            {
                if(T->Quest.Active!=1){return Fail(TEXT("normal Town selection did not launch Andrew"));}
                for(int32 Map:ReplayMaps){if(T->VisitedLevels.Contains(ReplayPackage(Map))){return Fail(TEXT("new quest retained stale Andrew map snapshots"));}}
                if(!P->SaveWadCheckpoint(TEXT("NativeWadQuestReplayArrival"))){return Fail(TEXT("could not witness actual fresh L25 arrival"));}
                const auto* Arrival=Cast<UNativeWadCheckpoint>(UGameplayStatics::LoadGameFromSlot(TEXT("NativeWadQuestReplayArrival"),0));
                if(!Arrival||!SameReplayOwner(*Base,*Arrival)){return Fail(TEXT("relaunch changed advancement, gear, item metadata, bank, knowledge or Store tier"));}
                const TActorIterator<ANativeWadLevel> Level(W);FWadLevelCheckpoint Fresh;
                if(!Level||!Level->WriteCheckpoint(Fresh)){return Fail(TEXT("could not inspect new L25 world"));}
                const auto* Old=Base->VisitedLevels.Find(ReplayPackage(25));int32 ResetPickups=0,ResetEnemies=0;
                for(FName Pickup:Fresh.RemainingPickups){if(!Old->RemainingPickups.Contains(Pickup)){++ResetPickups;}}
                for(const auto& Pair:Fresh.Encounters){const auto* Before=Old->Encounters.Find(Pair.Key);if(Before&&Before->Health<=0&&Pair.Value.Health>0){++ResetEnemies;}}
                if(ResetPickups==0||ResetEnemies==0){return Fail(TEXT("no actual pickup/enemy reset observed against the prior completed L25"));}
                Proof->SetNumberField(TEXT("restored_consumed_pickups"),ResetPickups);Proof->SetNumberField(TEXT("revived_previous_enemies"),ResetEnemies);
                Proof->SetBoolField(TEXT("only_replayed_quest_archives_reset"),true);Proof->SetBoolField(TEXT("launch_preserved_character_and_belongings"),true);
                UE_LOG(LogTemp,Display,TEXT("Quest replay verified fresh L25: %d consumed pickups restored, %d defeated enemies alive; character, bank, Store tier and unrelated worlds preserved."),ResetPickups,ResetEnemies);
                Phase=2;
            }
            if(Phase==2)
            {
                if(!W->GetAuthGameMode<ANativeWadTownGameMode>())
                {
                    int32 Map=0;for(int32 Candidate:ReplayMaps){if(W->GetMapName().EndsWith(FString::Printf(TEXT("L%d"),Candidate))){Map=Candidate;break;}}
                    if(Map&&Map!=LastMap){if(Entries.Num()>=3||Map!=ReplayMaps[Entries.Num()]){return Fail(TEXT("unexpected map order during actual quest replay"));}Entries.Add(Map);LastMap=Map;}
                    PreReturnXP=P->GetExperience();PreReturnWallet=T->Quest.GetWalletCopper();
                    if(Map==60&&P->GetItemCount(NativeWadRules::AndrewNecklace)>0){NecklaceObserved=true;}
                }
                else if(T->ArrivingFromMap==0&&T->Quest.Active==INDEX_NONE&&T->Quest.bShowResult)
                {
                    if(Entries.Num()!=3||!NecklaceObserved||T->Quest.ResultQuest!=1||!T->Quest.bSucceeded
                        ||T->Quest.GetWalletCopper()!=PreReturnWallet+2000||P->GetExperience()!=PreReturnXP
                        ||P->GetItemCount(NativeWadRules::AndrewNecklace)!=0||T->Quest.BankCopper!=Base->Quest.BankCopper||T->Quest.ShopTier!=Base->Quest.ShopTier)
                    {return Fail(TEXT("repeat turn-in did not consume the new necklace and pay exactly 20 gold without extra quest XP or lost Store tier"));}
                    if(!P->SaveWadCheckpoint(TEXT("NativeWadQuestReplayReturned"))){return Fail(TEXT("could not save actual repeated quest result"));}
                    Proof->SetBoolField(TEXT("new_necklace_earned_and_consumed"),true);Proof->SetNumberField(TEXT("reward_copper"),2000);
                    Proof->SetNumberField(TEXT("quest_reward_xp"),0);Proof->SetNumberField(TEXT("xp_before_turnin"),PreReturnXP);
                    Proof->SetNumberField(TEXT("xp_after_turnin"),P->GetExperience());Proof->SetNumberField(TEXT("wallet_before_turnin"),double(PreReturnWallet));
                    Proof->SetNumberField(TEXT("wallet_after_turnin"),double(T->Quest.GetWalletCopper()));
                    Proof->SetBoolField(TEXT("unrelated_worlds_preserved"),true);
                    if(!Write(true)){return Fail(TEXT("could not write repeated quest proof"));}
                    UE_LOG(LogTemp,Display,TEXT("Quest replay journey passed: Andrew replayed after Undead through L25/L20/L60, new necklace consumed, 20 gold paid exactly once."));
                    return false; // The route controller owns the completion marker.
                }
            }
            return true;
        }
    };
}
bool StartNativeWadQuestReplayJourney(UWorld* World,const FString& Output)
{
    FString UserDir;FParse::Value(FCommandLine::Get(),TEXT("UserDir="),UserDir);FPaths::NormalizeDirectoryName(UserDir);
    const auto* Context=World?GEngine->GetWorldContextFromWorld(World):nullptr;
    if(!Context||!FPaths::GetCleanFilename(UserDir).StartsWith(TEXT("Loop13"))||FString(World->URL.GetOption(TEXT("WadLoad="),TEXT(""))).IsEmpty()){return false;}
    auto Review=MakeShared<FReplayJourney>();Review->Context=Context->ContextHandle;Review->Output=Output;
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Review](float){return Review->Tick();}));return true;
}
