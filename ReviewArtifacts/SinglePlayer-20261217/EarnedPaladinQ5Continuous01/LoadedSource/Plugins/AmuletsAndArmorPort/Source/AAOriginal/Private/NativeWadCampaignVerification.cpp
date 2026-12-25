#include "NativeWadCampaignVerification.h"
#include "NativeWadShippingReview.h"
#include "NativeWadPlayer.h"
#include "NativeWadPlayerEffects.h"
#include "NativeWadCheckpoint.h"
#include "NativeWadTown.h"
#include "NativeWadTownLedger.h"
#include "NativeWadCampaignRetry.h"
#include "NativeWadPersistenceRetry.h"
#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "HAL/FileManager.h"
#include "InputCoreTypes.h"
#include "InputKeyEventArgs.h"
#include "Json.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/Base64.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/SecureHash.h"
#include "UObject/StrongObjectPtr.h"
#include "UnrealClient.h"
#if WITH_EDITOR
#include "AssetCompilingManager.h"
#include "ShaderCompiler.h"
#endif

namespace WadCampaignVerification
{
    constexpr int32 Maps[]={30,301,531,31,22,25,20,60,64,65,34,151,152,153,231,75,10,12,51,52,41,44,74,73,72,32,71,70,61,40};
    constexpr const TCHAR* FinalAlias=TEXT("NativeWadCampaignTown6Review");
    constexpr const TCHAR* ObservedAlias=TEXT("NativeWadLoop13ObservedFinal");
    constexpr const TCHAR* ReloadAlias=TEXT("NativeWadLoop13ReloadVerified");
    FString Hash(TConstArrayView<uint8> Bytes){FSHAHash Value;FSHA1::HashBuffer(Bytes.GetData(),Bytes.Num(),Value.Hash);return Value.ToString();}
    TMap<FString,FString> Tokens(const FString& Options)
    {
        TArray<FString> Rows;Options.ParseIntoArray(Rows,TEXT("?"),false);TMap<FString,FString> Result;
        for(const auto& Row:Rows){FString Key,Value;if(!Row.Split(TEXT("="),&Key,&Value)){Key=Row;}Result.Add(Key,Value);}return Result;
    }
    bool Timer(const FString& Key)
    {return Key==TEXT("WadFlight")||Key==TEXT("WadWaterWalk")||Key==TEXT("WadFeatherfall")||Key==TEXT("WadParalysis")
        ||Key.StartsWith(TEXT("WadShield"))||(Key.StartsWith(TEXT("WadEffect"))&&!Key.StartsWith(TEXT("WadEffectPower")));}
    template<class T> bool SameSet(const TSet<T>& A,const TSet<T>& B)
    {if(A.Num()!=B.Num()){return false;}for(const auto& Value:A){if(!B.Contains(Value)){return false;}}return true;}
    bool Effects(const FString& A,const FString& B,double Elapsed,FString& Error)
    {
        FWadPlayerEffects Before,After;if(!Before.Decode(A)||!After.Decode(B)){Error=TEXT("invalid owned-effect payload");return false;}
        for(const auto& E:After.GetEffects())
        {
            const auto* Old=Before.GetEffects().FindByPredicate([&](const auto& V){return V.Owner==E.Owner;});
            if(!Old||Old->Kind!=E.Kind||Old->Status!=E.Status||Old->Power!=E.Power||E.Seconds>Old->Seconds+0.05
                ||E.Seconds<FMath::Max(0.0,Old->Seconds-Elapsed-0.05)){Error=TEXT("owned effect identity/power or duration changed beyond elapsed time");return false;}
        }
        for(const auto& E:Before.GetEffects())
        {if(!After.GetEffects().ContainsByPredicate([&](const auto& V){return V.Owner==E.Owner;})&&E.Seconds>Elapsed+0.05){Error=TEXT("unexpired effect owner disappeared");return false;}}
        return true;
    }
    bool PlayerOptions(const FString& Before,const FString& After,double Elapsed,FString& Error)
    {
        const auto A=Tokens(Before),B=Tokens(After);TSet<FString> Keys;
        for(const auto& P:A){Keys.Add(P.Key);}for(const auto& P:B){Keys.Add(P.Key);}
        for(const auto& Key:Keys)
        {
            // A resave stamps the current death-timing schema on older saves.
            // Allow only the forward absent-to-literal-1 marker migration.
            if(Key==TEXT("WadDeathTiming")&&!A.Contains(Key)&&B.FindRef(Key)==TEXT("1")) { continue; }
            // Checkpoints predating corrosion have the documented zero default.
            // Only an absent-versus-literal-zero addition is compatible; every
            // nonzero count must match exactly, like all other stable tokens.
            if(Key==TEXT("WadAcidCount")&&A.Contains(Key)!=B.Contains(Key)
                &&(A.Contains(Key)?A.FindRef(Key):B.FindRef(Key))==TEXT("0")) { continue; }
            if(Key==TEXT("WadOwnedEffects")){if(!Effects(A.FindRef(Key),B.FindRef(Key),Elapsed,Error)){return false;}continue;}
            if(Timer(Key))
            {
                const double Old=FCString::Atod(*A.FindRef(Key)),Now=FCString::Atod(*B.FindRef(Key));
                if(Now>Old+0.05||Now<FMath::Max(0.0,Old-Elapsed-0.05)){Error=TEXT("duration changed beyond elapsed time: ")+Key;return false;}continue;
            }
            if(Key.StartsWith(TEXT("WadEffectPower"))&&!B.Contains(Key))
            {const FString Duration=TEXT("WadEffect")+Key.Mid(14);if(FCString::Atod(*A.FindRef(Duration))<=Elapsed+0.05){continue;}}
            if(A.Contains(Key)!=B.Contains(Key)||A.FindRef(Key)!=B.FindRef(Key)){Error=TEXT("stable player option changed: ")+Key;return false;}
        }
        return true;
    }
    bool WorldState(const UNativeWadCheckpoint& A,const UNativeWadCheckpoint& B,bool bDismissed,FString& Error)
    {
        auto Expected=A.Quest;if(bDismissed){Expected.bShowResult=false;}
        if(!FWadQuestProgress::StaticStruct()->CompareScriptStruct(&Expected,&B.Quest,0)){Error=TEXT("quest/stock/bank/wallet/result state changed");return false;}
        if(!SameSet(A.CompletedLevels,B.CompletedLevels)||!SameSet(A.IdentifiedItemTypes,B.IdentifiedItemTypes)
            ||A.bItemIdentificationRecorded!=B.bItemIdentificationRecorded||A.PlayerNotes!=B.PlayerNotes||A.JournalPages.Num()!=B.JournalPages.Num()
            ||A.VisitedLevels.Num()!=B.VisitedLevels.Num()){Error=TEXT("completed worlds, knowledge, notes or journal dimensions changed");return false;}
        for(const auto& Page:A.JournalPages){const auto* Other=B.JournalPages.Find(Page.Key);if(!Other||*Other!=Page.Value){Error=TEXT("journal page identity changed");return false;}}
        for(const auto& Level:A.VisitedLevels)
        {const auto* Other=B.VisitedLevels.Find(Level.Key);if(!Other||!FWadLevelCheckpoint::StaticStruct()->CompareScriptStruct(&Level.Value,Other,0)){Error=TEXT("archived world changed: ")+Level.Key;return false;}}
        for(int32 Map:Maps)
        {if(!B.VisitedLevels.Contains(NativeWadTown::MapPackage(Map))){Error=FString::Printf(TEXT("missing archived world L%d"),Map);return false;}}
        // CompletedLevels records actual return maps, including legitimate
        // earlier-map returns. Preserve it exactly; coverage is proved by runs.
        return true;
    }
    bool LivePlayer(const ANativeWadPlayer& P,const UNativeWadTravelState& T,const UNativeWadCheckpoint& Save,int32 ExpectedClass,FString& Error)
    {
        const auto Values=Tokens(Save.PlayerOptions);const auto Int=[&](const TCHAR* Key,int32 Default=0){const auto* Value=Values.Find(Key);return Value?FCString::Atoi(**Value):Default;};
        FString Hex;for(TCHAR Ch:P.GetCharacterName()){Hex+=FString::Printf(TEXT("%02X"),int32(Ch));}
        if(P.GetCharacterSlot()!=0||P.GetCharacterClass()!=ExpectedClass||P.GetCharacterClass()!=Int(TEXT("WadClass"),INDEX_NONE)
            ||Hex!=Values.FindRef(TEXT("WadNameHex"))||P.GetExperience()!=Int(TEXT("WadXP"))
            ||P.GetCharacterLevel()!=Int(TEXT("WadLevel"))||P.GetExperienceNeeded()!=Int(TEXT("WadNextXP"))||P.GetMaxHealth()!=Int(TEXT("WadMaxHealth"))
            ||P.GetMaxMana()!=Int(TEXT("WadMaxMana"))||P.GetReadySlot()!=Int(TEXT("WadReady"),INDEX_NONE)||P.GetMouseHandSlot()!=Int(TEXT("WadMouseHand"),INDEX_NONE)
            ||P.GetAcidDamageCount()!=Int(TEXT("WadAcidCount")))
        {Error=TEXT("live named identity, advancement or hand ownership differs from final save");return false;}
        const auto List=[&](const TCHAR* Key,int32 EmptySlots=0){TArray<FString> Rows;if(!Values.Contains(Key)){Rows.Init(TEXT("-1"),EmptySlots);}
            else{Values.FindRef(Key).ParseIntoArray(Rows,TEXT(","),false);}return Rows;};
        const auto Items=List(TEXT("WadItems")),Attrs=List(TEXT("WadAttributes")),Worn=List(TEXT("WadWorn"),NativeWadRules::EquipmentSlotCount),Jewelry=List(TEXT("WadJewelry"),NativeWadRules::JewelrySlotCount);
        if(Items.Num()!=P.GetCarriedItems().Num()||Attrs.Num()!=P.GetAttributes().Num()||Worn.Num()!=NativeWadRules::EquipmentSlotCount||Jewelry.Num()!=NativeWadRules::JewelrySlotCount)
        {Error=TEXT("live inventory/attribute/equipment dimensions changed");return false;}
        for(int32 I=0;I<Items.Num();++I){if(FCString::Atoi(*Items[I])!=P.GetCarriedItems()[I]){Error=TEXT("live inventory index identity changed");return false;}}
        for(int32 I=0;I<Attrs.Num();++I){if(FCString::Atoi(*Attrs[I])!=P.GetAttributes()[I]){Error=TEXT("live base attribute changed");return false;}}
        for(int32 I=0;I<Worn.Num();++I){if(FCString::Atoi(*Worn[I])!=P.GetWornSlot(I)){Error=TEXT("live armor location changed");return false;}}
        for(int32 I=0;I<Jewelry.Num();++I){if(FCString::Atoi(*Jewelry[I])!=P.GetJewelryInventorySlot(I)){Error=TEXT("live jewelry location changed");return false;}}
        UNativeWadCheckpoint* Current=NewObject<UNativeWadCheckpoint>();Current->Quest=T.Quest;Current->VisitedLevels=T.VisitedLevels;
        Current->CompletedLevels=T.CompletedLevels;Current->JournalPages=T.JournalPages;Current->PlayerNotes=T.PlayerNotes;
        Current->IdentifiedItemTypes=P.GetIdentifiedItemTypes();Current->bItemIdentificationRecorded=P.HasItemIdentificationState();
        return WorldState(Save,*Current,false,Error);
    }

    struct FVerification
    {
        FName Context;FString Output;bool bReload=false,bNamed=false,bEnterDown=false,bEntryPending=false;
        int32 Stage=0,BootstrapLoads=0,Frames=0;double Started=FPlatformTime::Seconds(),ActionAt=0,ReloadSimulationStarted=0;
        int32 ExpectedClass = NativeWadRules::PriestClass;
        TWeakObjectPtr<UWorld> LastWorld;FString Name;
        TArray<int32> Seen,RunMaps;TArray<TSharedPtr<FJsonValue>> Entries,Returns;
        TArray<FWadTownQuest> QuestRules;TMap<int32,int32> ExpectedStarts;
        TSet<int32> CoveredMaps,SuccessfulQuests;
        int32 RunQuest=INDEX_NONE;bool bRunOpen=false;
        int32 LastXP=0,LastObjectiveCount=0;int64 LastWallet=0;bool bHaveLedger=false;
        TSharedPtr<FJsonObject> Report=MakeShared<FJsonObject>();
        TStrongObjectPtr<UNativeWadCheckpoint> Witness,Final;
        int32 TownLedgerRevision=INDEX_NONE;
        int64 TownNetWallet=0,TownNetBank=0,TownWallet=0,TownBank=0;
        bool bTownMoneyObserved=false;
        TArray<TSharedPtr<FJsonValue>> Liveness;
        TWeakObjectPtr<UWorld> DefeatWorld;
        TWeakObjectPtr<ANativeWadPlayer> DefeatPawn;
        bool bDefeatPending=false;
        int32 DefeatQuest=INDEX_NONE;
        FString StatePath()const{return FPaths::GetPath(Output)/TEXT("Loop13-campaign-state.json");}
        UWorld* World()const{if(GEngine){for(const auto& C:GEngine->GetWorldContexts()){if(C.ContextHandle==Context){return C.World();}}}return nullptr;}
        bool Write(bool Complete,const FString& Error=FString())
        {
            Report->SetNumberField(TEXT("schema"),3);Report->SetBoolField(TEXT("passed"),Complete&&Error.IsEmpty());Report->SetBoolField(TEXT("complete"),Complete);
            if(!bReload&&World()){Report->SetObjectField(TEXT("town_transactions"),NativeWadTownLedger::CaptureJson(*World()));}
            if(!bReload&&World())
            {const auto Retry=NativeWadCampaignRetry::CaptureJson(*World());if(Retry.IsValid()){Report->SetObjectField(TEXT("retries"),Retry.ToSharedRef());}}
            Report->SetArrayField(TEXT("observed_defeats"),Liveness);
            Report->SetStringField(TEXT("error"),Error);Report->SetNumberField(TEXT("bootstrap_named_begin_loads"),BootstrapLoads);
            TArray<TSharedPtr<FJsonValue>> MapValues;for(int32 Map:Seen){MapValues.Add(MakeShared<FJsonValueNumber>(Map));}
            Report->SetArrayField(TEXT("maps"),MapValues);Report->SetArrayField(TEXT("entries"),Entries);Report->SetArrayField(TEXT("returns"),Returns);
            FString Text;if(!FJsonSerializer::Serialize(Report.ToSharedRef(),TJsonWriterFactory<>::Create(&Text)))
            {UE_LOG(LogTemp,Error,TEXT("Campaign provenance JSON serialization failed before any file write."));return false;}
            IFileManager::Get().MakeDirectory(*FPaths::GetPath(Output),true);
            const FString Path = bReload ? FPaths::ChangeExtension(Output,TEXT("json")) : StatePath();
            return NativeWadPersistenceRetry::SaveText(Text, Path);
        }
        bool Finish(const FString& Error)
        {Write(false,Error);NativeWadShippingReview::Complete(nullptr,*Error);UE_LOG(LogTemp,Error,TEXT("Loop 13 campaign verification failed: %s"),*Error);UE_LOG(LogTemp,Display,TEXT("Native WAD port review finished"));return false;}
        void Key(APlayerController& PC,EInputEvent E)
        {PC.InputKey(FInputKeyEventArgs(nullptr,IPlatformInputDeviceMapper::Get().GetDefaultInputDevice(),EKeys::Enter,E,FPlatformTime::Cycles64()));}
        bool Observe(UWorld& W,ANativeWadPlayer& P,UNativeWadTravelState& T)
        {
            const bool Changed=LastWorld.Get()!=&W;const int32 Map=NativeWadTown::MapNumber(W.RemovePIEPrefix(W.GetMapName()));
            const bool Town=NativeWadTown::FindContent(W)!=nullptr;
            const int32 Revision=NativeWadTownLedger::Revision(W);
            int64 NetWallet=TownNetWallet,NetBank=TownNetBank;
            if(Revision!=TownLedgerRevision)
            {
                const auto Ledger=NativeWadTownLedger::CaptureJson(W);FString Error;
                if(!NativeWadTownLedger::ValidateJson(*Ledger,Error)){return Finish(TEXT("Town transaction ledger: ")+Error);}
                NetWallet=int64(Ledger->GetNumberField(TEXT("net_wallet_delta")));
                NetBank=int64(Ledger->GetNumberField(TEXT("net_bank_delta")));
            }
            if(Town&&!Changed&&bTownMoneyObserved&&T.ArrivingFromMap==0)
            {
                if(T.Quest.GetWalletCopper()!=TownWallet+NetWallet-TownNetWallet||T.Quest.BankCopper!=TownBank+NetBank-TownNetBank)
                {return Finish(TEXT("Town money changed outside the recorded transaction ledger"));}
            }
            bTownMoneyObserved=bNamed&&Town&&T.ArrivingFromMap==0;
            TownWallet=T.Quest.GetWalletCopper();TownBank=T.Quest.BankCopper;
            const bool LedgerChanged=Revision!=TownLedgerRevision;
            TownLedgerRevision=Revision;TownNetWallet=NetWallet;TownNetBank=NetBank;
            if(LedgerChanged&&!Write(false)){return Finish(TEXT("could not persist Town transaction ledger"));}
            if(Changed)
            {
                LastWorld=&W;bEntryPending=true;
                if(W.URL.HasOption(TEXT("WadLoad")))
                {
                    if(!Seen.IsEmpty()||!Town||BootstrapLoads!=0||FString(W.URL.GetOption(TEXT("WadLoad="),TEXT("")))!=TEXT("NativeWadCharacter0"))
                    {return Finish(TEXT("unexpected checkpoint continuation during continuous campaign"));}
                    ++BootstrapLoads;
                }
            }
            if(W.URL.HasOption(TEXT("WadLoad"))&&!P.HasRestoredWadCheckpoint()){return true;}
            if(P.GetCharacterName().IsEmpty()){return Seen.IsEmpty()?true:Finish(TEXT("named identity disappeared"));}
            if(!bNamed)
            {
                if(!Town||P.GetCharacterSlot()!=0||P.GetCharacterClass()!=ExpectedClass||P.GetExperience()!=0||P.GetCharacterLevel()!=1)
                {return Finish(TEXT("initial hero is not a fresh slot 0 level 1 character of the expected class"));}
                Name=P.GetCharacterName();bNamed=true;Report->SetStringField(TEXT("character_name"),Name);
                Report->SetNumberField(TEXT("character_class"),ExpectedClass);
                Report->SetNumberField(TEXT("initial_xp"),0);Report->SetNumberField(TEXT("initial_level"),1);Write(false);
            }
            if(P.GetCharacterName()!=Name||P.GetCharacterSlot()!=0||P.GetCharacterClass()!=ExpectedClass){return Finish(TEXT("campaign character identity changed"));}
            if(Town)
            {
                const auto* Data=NativeWadTown::FindContent(W);
                if(!Data){return Finish(TEXT("Town quest definitions are unavailable"));}
                QuestRules=Data->Quests;
                for(int32 Q=0;Q<QuestRules.Num();++Q)
                {
                    if(QuestRules[Q].Maps.IsEmpty()){return Finish(TEXT("source quest has no maps"));}
                    const int32 Resume=T.Quest.ResumeMaps.FindRef(Q);
                    ExpectedStarts.Add(Q,QuestRules[Q].Maps.Contains(Resume)?Resume:QuestRules[Q].Maps[0]);
                }
            }
            if(bEntryPending&&!Town)
            {
                const int32 Quest=T.Quest.Active;
                if(!QuestRules.IsValidIndex(Quest)){return Finish(TEXT("map entry has no valid active source quest"));}
                if(!bRunOpen)
                {
                    if(Map!=ExpectedStarts.FindRef(Quest)){return Finish(TEXT("quest did not begin at its source first/resume map"));}
                    RunQuest=Quest;RunMaps.Reset();LastObjectiveCount=0;bRunOpen=true;
                }
                if(Quest!=RunQuest||!WadCampaignVerification::AppendRunMap(QuestRules[Quest].Maps,RunMaps,Map))
                {return Finish(FString::Printf(TEXT("invalid source map sequence L%d for quest %d run %d"),Map,Quest,Returns.Num()));}
                Seen.Add(Map);CoveredMaps.Add(Map);auto Entry=MakeShared<FJsonObject>();Entry->SetNumberField(TEXT("map"),Map);Entry->SetNumberField(TEXT("xp"),P.GetExperience());
                Entry->SetNumberField(TEXT("run"),Returns.Num());
                Entry->SetNumberField(TEXT("wallet"),T.Quest.GetWalletCopper());Entry->SetNumberField(TEXT("active_quest"),T.Quest.Active);
                Entries.Add(MakeShared<FJsonValueObject>(Entry));if(!Write(false)){return Finish(TEXT("could not persist map provenance"));}
            }
            bEntryPending=false;
            if(!Town)
            {
                LastXP=P.GetExperience();LastWallet=T.Quest.GetWalletCopper();bHaveLedger=true;
                if(bRunOpen&&QuestRules.IsValidIndex(RunQuest))
                {LastObjectiveCount=QuestRules[RunQuest].QuestItem==0?0:P.GetItemCount(QuestRules[RunQuest].QuestItem);}
                return true;
            }
            if(T.ArrivingFromMap!=0){LastXP=P.GetExperience();LastWallet=T.Quest.GetWalletCopper();bHaveLedger=true;return true;}
            if(T.Quest.bShowResult&&bRunOpen)
            {
                const int32 Quest=RunQuest;const auto* Data=NativeWadTown::FindContent(W);
                if(!Data||!Data->Quests.IsValidIndex(Quest)||!bHaveLedger||RunMaps.IsEmpty()
                    ||T.Quest.ResultQuest!=Quest||T.Quest.Active!=INDEX_NONE)
                {return Finish(TEXT("source Town result does not match its active run"));}
                const auto& Rule=Data->Quests[Quest];const bool Success=T.Quest.bSucceeded;
                const bool OwnedObjective=Rule.QuestItem==0||LastObjectiveCount>0;
                const int32 ObjectiveAfter=Rule.QuestItem==0?0:P.GetItemCount(Rule.QuestItem);
                const int32 ExpectedObjectiveAfter=LastObjectiveCount-((Success&&!Rule.bKeepItem&&Rule.QuestItem!=0)?1:0);
                if(Success!=OwnedObjective||ObjectiveAfter!=ExpectedObjectiveAfter
                    ||P.GetExperience()!=LastXP+(Success?Rule.Experience:0)
                    ||T.Quest.GetWalletCopper()!=LastWallet+(Success?int64(Rule.Gold)*100:0))
                {return Finish(TEXT("source Town return or reward delta does not match the continuous ledger"));}
                auto Row=MakeShared<FJsonObject>();Row->SetNumberField(TEXT("quest"),Quest);Row->SetNumberField(TEXT("run"),Returns.Num());
                Row->SetNumberField(TEXT("last_map"),RunMaps.Last());Row->SetBoolField(TEXT("succeeded"),Success);
                Row->SetBoolField(TEXT("objective_owned_before_return"),OwnedObjective);
                Row->SetNumberField(TEXT("objective_count_before"),LastObjectiveCount);Row->SetNumberField(TEXT("objective_count_after"),ObjectiveAfter);
                TArray<TSharedPtr<FJsonValue>> Visits;for(int32 Visit:RunMaps){Visits.Add(MakeShared<FJsonValueNumber>(Visit));}
                Row->SetArrayField(TEXT("maps"),Visits);
                Row->SetNumberField(TEXT("gold_reward"),Success?Rule.Gold:0);Row->SetNumberField(TEXT("xp_reward"),Success?Rule.Experience:0);
                Row->SetNumberField(TEXT("xp_before"),LastXP);Row->SetNumberField(TEXT("wallet_before"),LastWallet);
                Row->SetNumberField(TEXT("xp_after"),P.GetExperience());Row->SetNumberField(TEXT("wallet_after"),T.Quest.GetWalletCopper());Returns.Add(MakeShared<FJsonValueObject>(Row));
                bHaveLedger=false;bRunOpen=false;if(Success){SuccessfulQuests.Add(Quest);}
                bool AllMaps=true;for(int32 Required:Maps){AllMaps&=CoveredMaps.Contains(Required);}
                if(Success&&Quest==6&&AllMaps&&SuccessfulQuests.Num()==QuestRules.Num())
                {
                    if(BootstrapLoads!=1||T.Quest.ShopTier!=7){return Finish(TEXT("final result lacks original Begin or source stock tier 7"));}
                    const auto Retry=NativeWadCampaignRetry::CaptureJson(W);FString RetryError;
                    if(!Retry.IsValid()||!NativeWadCampaignRetry::ValidateJson(*Retry,RetryError,true)
                        ||Retry->GetArrayField(TEXT("events")).Num()!=Liveness.Num()||bDefeatPending)
                    {return Finish(TEXT("bounded retry audit does not match actual observed defeats: ")+RetryError);}
                    for(int32 I=0;I<Liveness.Num();++I)
                    {
                        const auto Actual=Liveness[I]->AsObject(),Declared=Retry->GetArrayField(TEXT("events"))[I]->AsObject();
                        for(const TCHAR* Key:{TEXT("map"),TEXT("quest"),TEXT("run")})
                        {if(Actual->GetNumberField(Key)!=Declared->GetNumberField(Key)){return Finish(TEXT("declared retry differs from the actual defeated quest/map/run"));}}
                        if(!Actual->GetBoolField(TEXT("revived"))){return Finish(TEXT("actual defeat never reached normal revival"));}
                    }
                    // Explicitly authorized final checkpoint witness. This also
                    // updates the isolated character's canonical file normally.
                    if(!P.SaveWadCheckpoint(ObservedAlias)){return Finish(TEXT("could not write observed final checkpoint witness"));}
                    Witness.Reset(Cast<UNativeWadCheckpoint>(UGameplayStatics::LoadGameFromSlot(ObservedAlias,0)));
                    TArray<uint8> Bytes;if(!Witness.IsValid()||!UGameplayStatics::SaveGameToMemory(Witness.Get(),Bytes)){return Finish(TEXT("could not serialize final witness"));}
                    Report->SetNumberField(TEXT("witness_frame_seconds"),W.GetDeltaSeconds());
                    Report->SetStringField(TEXT("witness_base64"),FBase64::Encode(Bytes));Report->SetStringField(TEXT("witness_sha1"),Hash(Bytes));
                    Report->SetStringField(TEXT("observed_final_slot"),ObservedAlias);Report->SetBoolField(TEXT("observer_performed_one_checkpoint_witness"),true);
                    FString Error;if(!WorldState(*Witness,*Witness,false,Error)){return Finish(Error);}
                    if(!Write(true)){return Finish(TEXT("could not persist final provenance"));}
                    UE_LOG(LogTemp,Display,TEXT("Loop 13 campaign observation complete: same named character, all 30 maps covered with source-valid quest runs and exact earned returns, final checkpoint witness."));return false;
                }
                if(!Write(false)){return Finish(TEXT("could not persist Town return provenance"));}
            }
            return true;
        }
        bool Reload(UWorld& W,ANativeWadPlayer& P,UNativeWadTravelState& T,APlayerController& PC)
        {
            if(!P.HasRestoredWadCheckpoint()){return true;}
            if(Stage==0)
            {
                FString Text;TSharedPtr<FJsonObject> Source;
                if(!FFileHelper::LoadFileToString(Text,*StatePath())||!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text),Source)||!Source){return Finish(TEXT("campaign provenance file is unavailable"));}
                bool Passed=false,Complete=false;FString Encoded,ExpectedHash;double Schema=0,InitialXP=-1,InitialLevel=0,Bootstrap=0,WitnessFrame=0;
                const TArray<TSharedPtr<FJsonValue>>* RecordedMaps=nullptr;const TArray<TSharedPtr<FJsonValue>>* RecordedReturns=nullptr;
                if(!Source->TryGetBoolField(TEXT("passed"),Passed)||!Passed||!Source->TryGetBoolField(TEXT("complete"),Complete)||!Complete
                    ||!Source->TryGetNumberField(TEXT("schema"),Schema)||Schema!=3||!Source->TryGetNumberField(TEXT("initial_xp"),InitialXP)||InitialXP!=0
                    ||!Source->TryGetNumberField(TEXT("initial_level"),InitialLevel)||InitialLevel!=1
                    ||!Source->TryGetNumberField(TEXT("bootstrap_named_begin_loads"),Bootstrap)||Bootstrap!=1
                    ||!Source->TryGetNumberField(TEXT("witness_frame_seconds"),WitnessFrame)||!FMath::IsFinite(WitnessFrame)||WitnessFrame<=0||WitnessFrame>1.0
                    ||!Source->TryGetStringField(TEXT("witness_base64"),Encoded)||!Source->TryGetStringField(TEXT("witness_sha1"),ExpectedHash)
                    ||!Source->TryGetArrayField(TEXT("maps"),RecordedMaps)
                    ||!Source->TryGetArrayField(TEXT("returns"),RecordedReturns)){return Finish(TEXT("campaign provenance is incomplete"));}
                const auto* Data=NativeWadTown::FindContent(W);FString ProvenanceError;
                if(!Data||!ValidateNativeWadCampaignRuns(*Source,*Data,ProvenanceError)){return Finish(ProvenanceError);}
                const TSharedPtr<FJsonObject>* Ledger=nullptr;
                if(!Source->TryGetObjectField(TEXT("town_transactions"),Ledger)||!Ledger||!NativeWadTownLedger::ValidateJson(**Ledger,ProvenanceError))
                {return Finish(TEXT("final Town transaction ledger is invalid: ")+ProvenanceError);}
                Report->SetObjectField(TEXT("town_transactions"),(*Ledger).ToSharedRef());
                Report->SetBoolField(TEXT("recorded_town_transactions_validated"),true);
                const TSharedPtr<FJsonObject>* Retry=nullptr;
                if(!Source->TryGetObjectField(TEXT("retries"),Retry)||!Retry||!NativeWadCampaignRetry::ValidateJson(**Retry,ProvenanceError,true))
                {return Finish(TEXT("final bounded retry audit is invalid: ")+ProvenanceError);}
                const TArray<TSharedPtr<FJsonValue>>* ActualDefeats=nullptr;
                const auto& RetryEvents=(*Retry)->GetArrayField(TEXT("events"));
                if(!Source->TryGetArrayField(TEXT("observed_defeats"),ActualDefeats)||ActualDefeats->Num()!=RetryEvents.Num())
                {return Finish(TEXT("saved retry audit differs from independent actual defeat edges"));}
                for(int32 I=0;I<ActualDefeats->Num();++I)
                {
                    const TSharedPtr<FJsonObject>* Edge=nullptr;bool Revived=false;
                    if(!(*ActualDefeats)[I].IsValid()||!(*ActualDefeats)[I]->TryGetObject(Edge)||!Edge
                        ||!(*Edge)->TryGetBoolField(TEXT("revived"),Revived)||!Revived)
                    {return Finish(TEXT("saved actual defeat edge lacks normal revival"));}
                    const auto Declared=RetryEvents[I]->AsObject();
                    for(const TCHAR* Field:{TEXT("map"),TEXT("quest"),TEXT("run")})
                    {double Actual=-1,Expected=-2;if(!(*Edge)->TryGetNumberField(Field,Actual)||!Declared->TryGetNumberField(Field,Expected)||Actual!=Expected)
                        {return Finish(TEXT("saved retry identity differs from independent observed defeat"));}}
                }
                Liveness=*ActualDefeats;
                Report->SetObjectField(TEXT("retries"),(*Retry).ToSharedRef());
                Report->SetBoolField(TEXT("recorded_retries_validated"),true);
                TArray<uint8> Bytes;if(!FBase64::Decode(Encoded,Bytes)||Hash(Bytes)!=ExpectedHash){return Finish(TEXT("campaign witness is corrupt"));}
                Witness.Reset(Cast<UNativeWadCheckpoint>(UGameplayStatics::LoadGameFromMemory(Bytes)));
                Final.Reset(Cast<UNativeWadCheckpoint>(UGameplayStatics::LoadGameFromSlot(FinalAlias,0)));
                FString Error;
                if(!Witness.IsValid()||!Final.IsValid()||!Final->bTown||!WorldState(*Witness,*Final,false,Error)
                    ||!PlayerOptions(Witness->PlayerOptions,Final->PlayerOptions,WitnessFrame,Error)||!LivePlayer(P,T,*Final,ExpectedClass,Error))
                {return Finish(TEXT("final alias/restart mismatch: ")+Error);}
                Report->SetStringField(TEXT("scope"),TEXT("Actual final alias and live named player compared to continuous observer checkpoint: all stable player-option tokens, inventory/auxiliary/bag/equipment/effects, ledger, journal/notes/knowledge and every field of all archived worlds; only bounded elapsed durations may differ."));
                Report->SetBoolField(TEXT("final_alias_matches_continuous_witness"),true);Report->SetBoolField(TEXT("all_30_worlds_deep_equal"),true);
                ReloadSimulationStarted=W.GetTimeSeconds();Stage=1;return true;
            }
            if(bEnterDown){Key(PC,IE_Released);bEnterDown=false;}
            if(Stage==1)
            {
                if(T.Quest.bShowResult){Key(PC,IE_Pressed);bEnterDown=true;return true;}
                ActionAt=FPlatformTime::Seconds();Stage=2;return true;
            }
            if(Stage==2)
            {
                if(FPlatformTime::Seconds()-ActionAt<0.5){return true;}
                if(NativeWadTownLedger::Revision(W)!=0){return Finish(TEXT("final reload performed an unexpected commerce/bank transaction"));}
                if(!P.SaveWadCheckpoint(ReloadAlias)){return Finish(TEXT("verified reload could not save to its new alias"));}
                auto* Saved=Cast<UNativeWadCheckpoint>(UGameplayStatics::LoadGameFromSlot(ReloadAlias,0));FString Error;
                if(!Saved||!WorldState(*Final,*Saved,true,Error)||!PlayerOptions(Final->PlayerOptions,Saved->PlayerOptions,W.GetTimeSeconds()-ReloadSimulationStarted+W.GetDeltaSeconds(),Error))
                {return Finish(TEXT("normal result dismissal or resave changed stable state: ")+Error);}
                Report->SetBoolField(TEXT("normal_result_dismissal_no_extra_reward"),true);Stage=3;return true;
            }
            if(Stage==3)
            {
                if(!FParse::Param(FCommandLine::Get(),TEXT("nullrhi")))
                {
#if WITH_EDITOR
                    if((GShaderCompilingManager&&GShaderCompilingManager->IsCompiling())||FAssetCompilingManager::Get().GetNumRemainingAssets()){Frames=0;return true;}
#endif
                    if(Frames++==16){IFileManager::Get().Delete(*Output);FScreenshotRequest::RequestScreenshot(Output,true,false);}if(Frames<32){return true;}
                    if(!IFileManager::Get().FileExists(*Output)){return Finish(TEXT("final Town screenshot did not save"));}
                }
                Report->SetBoolField(TEXT("rendered"),!FParse::Param(FCommandLine::Get(),TEXT("nullrhi")));
                if(!Write(true)){return Finish(TEXT("reload result report could not save"));}
                NativeWadShippingReview::Complete(&P,nullptr);
                UE_LOG(LogTemp,Display,TEXT("Loop 13 final restart verified exact named advancement, ownership, all 30 archived worlds and no duplicate rewards."));
                UE_LOG(LogTemp,Display,TEXT("Native WAD port review finished"));return false;
            }
            return true;
        }
        bool Tick()
        {
            UWorld* W=World();auto* PC=W?W->GetFirstPlayerController():nullptr;auto* P=PC?Cast<ANativeWadPlayer>(PC->GetPawn()):nullptr;
            if(bReload&&FPlatformTime::Seconds()-Started>180){return Finish(TEXT("bounded final reload verification timed out"));}
            if(!P||!W->GetGameInstance()){return true;}auto* T=W->GetGameInstance()->GetSubsystem<UNativeWadTravelState>();if(!T){return Finish(TEXT("missing character travel state"));}
            if(P->IsDefeated())
            {
                if(bReload||!bNamed||!bRunOpen||NativeWadTown::FindContent(*W))
                {return Finish(TEXT("defeat occurred outside a declared active campaign run"));}
                if(!bDefeatPending)
                {
                    if(Liveness.Num()>=3){return Finish(TEXT("campaign exceeded three declared defeats"));}
                    auto Edge=MakeShared<FJsonObject>();Edge->SetNumberField(TEXT("quest"),T->Quest.Active);
                    Edge->SetNumberField(TEXT("run"),Returns.Num());Edge->SetNumberField(TEXT("map"),NativeWadTown::MapNumber(W->RemovePIEPrefix(W->GetMapName())));
                    Edge->SetBoolField(TEXT("revived"),false);Edge->SetNumberField(TEXT("xp"),P->GetExperience());
                    Edge->SetNumberField(TEXT("wallet_after_defeat"),double(T->Quest.GetWalletCopper()));Edge->SetNumberField(TEXT("bank"),double(T->Quest.BankCopper));
                    Liveness.Add(MakeShared<FJsonValueObject>(Edge));DefeatWorld=W;DefeatPawn=P;DefeatQuest=T->Quest.Active;bDefeatPending=true;
                    if(!Write(false)){return Finish(TEXT("could not persist actual defeat edge"));}
                }
                return true;
            }
            if(bDefeatPending)
            {
                if(DefeatWorld.Get()!=W||DefeatPawn.Get()!=P||T->Quest.Active!=DefeatQuest)
                {return Finish(TEXT("normal same-world revival changed the pawn, world or quest"));}
                const auto Edge=Liveness.Last()->AsObject();Edge->SetBoolField(TEXT("revived"),true);
                Edge->SetNumberField(TEXT("wallet_after_revival"),double(T->Quest.GetWalletCopper()));
                bDefeatPending=false;if(!Write(false)){return Finish(TEXT("could not persist actual revival edge"));}
            }
            return bReload?Reload(*W,*P,*T,*PC):Observe(*W,*P,*T);
        }
    };
}

bool ValidateNativeWadCampaignRuns(const FJsonObject& Proof,const UNativeWadTownData& Data,FString& Error)
{
    const auto Fail=[&](const TCHAR* Reason){Error=Reason;return false;};
    const TArray<TSharedPtr<FJsonValue>>* Runs=nullptr;const TArray<TSharedPtr<FJsonValue>>* Maps=nullptr;
    const TArray<TSharedPtr<FJsonValue>>* Entries=nullptr;
    if(!Proof.TryGetArrayField(TEXT("returns"),Runs)||!Proof.TryGetArrayField(TEXT("maps"),Maps)
        ||!Proof.TryGetArrayField(TEXT("entries"),Entries)||Runs->Num()<Data.Quests.Num()||Maps->Num()!=Entries->Num())
    {return Fail(TEXT("missing per-run return or map-entry provenance"));}
    const auto Integer=[](const FJsonObject& Row,const TCHAR* Key,int64& Value)
    {
        double Number=0;
        if(!Row.TryGetNumberField(Key,Number)||!FMath::IsFinite(Number)||Number<0||Number>9007199254740991.0
            ||Number!=FMath::FloorToDouble(Number)){return false;}
        Value=int64(Number);return true;
    };
    TSet<int32> Covered,Successes;int32 VisitIndex=0;
    for(int32 RunIndex=0;RunIndex<Runs->Num();++RunIndex)
    {
        const TSharedPtr<FJsonObject>* Row=nullptr;
        if(!(*Runs)[RunIndex].IsValid()||!(*Runs)[RunIndex]->TryGetObject(Row)||!Row){return Fail(TEXT("invalid run row"));}
        int64 QuestId=0,Ordinal=0,Last=0,XPBefore=0,XPAfter=0,WalletBefore=0,WalletAfter=0,XPReward=0,GoldReward=0;
        bool Success=false,OwnedObjective=false;int64 ObjectiveBefore=0,ObjectiveAfter=0;
        const TArray<TSharedPtr<FJsonValue>>* Visits=nullptr;
        if(!Integer(**Row,TEXT("quest"),QuestId)||QuestId>=Data.Quests.Num()||!Integer(**Row,TEXT("run"),Ordinal)||Ordinal!=RunIndex
            ||!Integer(**Row,TEXT("last_map"),Last)||!(*Row)->TryGetBoolField(TEXT("succeeded"),Success)
            ||!(*Row)->TryGetBoolField(TEXT("objective_owned_before_return"),OwnedObjective)
            ||!Integer(**Row,TEXT("objective_count_before"),ObjectiveBefore)||!Integer(**Row,TEXT("objective_count_after"),ObjectiveAfter)
            ||!(*Row)->TryGetArrayField(TEXT("maps"),Visits)||Visits->IsEmpty()
            ||!Integer(**Row,TEXT("xp_before"),XPBefore)||!Integer(**Row,TEXT("xp_after"),XPAfter)
            ||!Integer(**Row,TEXT("wallet_before"),WalletBefore)||!Integer(**Row,TEXT("wallet_after"),WalletAfter)
            ||!Integer(**Row,TEXT("xp_reward"),XPReward)||!Integer(**Row,TEXT("gold_reward"),GoldReward))
        {return Fail(TEXT("incomplete run identity, result or ledger"));}
        const auto& Rule=Data.Quests[int32(QuestId)];TArray<int32> Chain;
        if(OwnedObjective!=(Rule.QuestItem==0||ObjectiveBefore>0)||Success!=OwnedObjective
            ||(Rule.QuestItem==0&&(ObjectiveBefore!=0||ObjectiveAfter!=0))
            ||ObjectiveAfter!=ObjectiveBefore-((Success&&!Rule.bKeepItem&&Rule.QuestItem!=0)?1:0))
        {return Fail(TEXT("quest success or source item consumption lacks its observed pre-return objective"));}
        if(XPReward!=(Success?Rule.Experience:0)||GoldReward!=(Success?Rule.Gold:0)
            ||XPAfter!=XPBefore+XPReward||WalletAfter!=WalletBefore+GoldReward*100)
        {return Fail(TEXT("run reward does not match its source quest and exact ledger delta"));}
        for(const auto& Value:*Visits)
        {
            double MapNumber=0;
            if(!Value.IsValid()||!Value->TryGetNumber(MapNumber)||!FMath::IsFinite(MapNumber)
                ||MapNumber<1||MapNumber>MAX_int32||MapNumber!=FMath::FloorToDouble(MapNumber)
                ||!WadCampaignVerification::AppendRunMap(Rule.Maps,Chain,int32(MapNumber)))
            {return Fail(TEXT("run skipped or reordered its authored source map chain"));}
            if(!Maps->IsValidIndex(VisitIndex)||!(*Maps)[VisitIndex].IsValid()
                ||(*Maps)[VisitIndex]->Type!=EJson::Number||(*Maps)[VisitIndex]->AsNumber()!=MapNumber)
            {return Fail(TEXT("flat map visits differ from the per-run map chain"));}
            const TSharedPtr<FJsonObject>* Entry=nullptr;int64 EntryQuest=0,EntryRun=0,EntryMap=0;
            if(!(*Entries)[VisitIndex].IsValid()||!(*Entries)[VisitIndex]->TryGetObject(Entry)||!Entry
                ||!Integer(**Entry,TEXT("run"),EntryRun)||EntryRun!=RunIndex
                ||!Integer(**Entry,TEXT("active_quest"),EntryQuest)||EntryQuest!=QuestId
                ||!Integer(**Entry,TEXT("map"),EntryMap)||EntryMap!=int64(MapNumber))
            {return Fail(TEXT("observed map entry differs from its run identity"));}
            Covered.Add(int32(MapNumber));++VisitIndex;
        }
        if(Chain.Last()!=Last){return Fail(TEXT("run return map differs from its last observed source map"));}
        if(Success){Successes.Add(int32(QuestId));}
        if(RunIndex==Runs->Num()-1&&(!Success||QuestId!=6)){return Fail(TEXT("final witness is not the successful final quest return"));}
    }
    if(VisitIndex!=Maps->Num()||Successes.Num()!=Data.Quests.Num())
    {return Fail(TEXT("unassigned map visits or missing successful quest coverage"));}
    for(int32 Required:WadCampaignVerification::Maps)
    {if(!Covered.Contains(Required)){return Fail(TEXT("campaign is missing an original map visit"));}}
    return true;
}

bool StartNativeWadCampaignVerification(UWorld* World,const FString& Output,const FString& Mode)
{
    FString UserDir;FParse::Value(FCommandLine::Get(),TEXT("UserDir="),UserDir);FPaths::NormalizeDirectoryName(UserDir);
    const bool Reload=Mode.Equals(TEXT("reload"),ESearchCase::IgnoreCase);
    if(!World||!World->IsGameWorld()||!World->URL.HasOption(TEXT("WadCampaignVerification"))||!FPaths::GetCleanFilename(UserDir).StartsWith(TEXT("Loop13"))
        ||(Reload?FString(World->URL.GetOption(TEXT("WadLoad="),TEXT("")))!=WadCampaignVerification::FinalAlias:World->URL.HasOption(TEXT("WadLoad"))))
    {UE_LOG(LogTemp,Error,TEXT("Loop 13 verification needs explicit isolated Loop 13 UserDir and the declared fresh/final checkpoint startup."));return false;}
    const auto* Context=GEngine?GEngine->GetWorldContextFromWorld(World):nullptr;if(!Context){return false;}
    auto Review=MakeShared<WadCampaignVerification::FVerification>();Review->Context=Context->ContextHandle;Review->Output=Output;Review->bReload=Reload;
    if (FParse::Param(FCommandLine::Get(), TEXT("WadReviewPaladin"))) { Review->ExpectedClass=NativeWadRules::PaladinClass; }
    NativeWadTownLedger::Begin(*World);
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Review](float){return Review->Tick();}));return true;
}
