#include "NativeWadCampaignVerification.h"
#include "NativeWadPlayer.h"
#include "NativeWadPlayerEffects.h"
#include "NativeWadCheckpoint.h"
#include "NativeWadTown.h"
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
    constexpr int32 LastMaps[]={22,60,153,12,44,72,40};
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
        // Production marks CompletedLevels only when taking a Town return.
        // Ordered observation plus all 30 archives proves traversal; require the
        // seven actual return flags and preserve the complete set exactly above.
        for(int32 Map:LastMaps)
        {if(!B.CompletedLevels.Contains(FString::Printf(TEXT("L%d"),Map))){Error=FString::Printf(TEXT("missing completed return L%d"),Map);return false;}}
        return true;
    }
    bool LivePlayer(const ANativeWadPlayer& P,const UNativeWadTravelState& T,const UNativeWadCheckpoint& Save,FString& Error)
    {
        const auto Values=Tokens(Save.PlayerOptions);const auto Int=[&](const TCHAR* Key,int32 Default=0){const auto* Value=Values.Find(Key);return Value?FCString::Atoi(**Value):Default;};
        FString Hex;for(TCHAR Ch:P.GetCharacterName()){Hex+=FString::Printf(TEXT("%02X"),int32(Ch));}
        if(P.GetCharacterSlot()!=0||P.GetCharacterClass()!=4||Hex!=Values.FindRef(TEXT("WadNameHex"))||P.GetExperience()!=Int(TEXT("WadXP"))
            ||P.GetCharacterLevel()!=Int(TEXT("WadLevel"))||P.GetExperienceNeeded()!=Int(TEXT("WadNextXP"))||P.GetMaxHealth()!=Int(TEXT("WadMaxHealth"))
            ||P.GetMaxMana()!=Int(TEXT("WadMaxMana"))||P.GetReadySlot()!=Int(TEXT("WadReady"),INDEX_NONE)||P.GetMouseHandSlot()!=Int(TEXT("WadMouseHand"),INDEX_NONE))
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
        TWeakObjectPtr<UWorld> LastWorld;FString Name;
        TArray<int32> Seen;TArray<TSharedPtr<FJsonValue>> Entries,Returns;
        int32 LastXP=0;int64 LastWallet=0;bool bHaveLedger=false;
        TSharedPtr<FJsonObject> Report=MakeShared<FJsonObject>();
        TStrongObjectPtr<UNativeWadCheckpoint> Witness,Final;
        FString StatePath()const{return FPaths::GetPath(Output)/TEXT("Loop13-campaign-state.json");}
        UWorld* World()const{if(GEngine){for(const auto& C:GEngine->GetWorldContexts()){if(C.ContextHandle==Context){return C.World();}}}return nullptr;}
        bool Write(bool Complete,const FString& Error=FString())
        {
            Report->SetNumberField(TEXT("schema"),1);Report->SetBoolField(TEXT("passed"),Complete&&Error.IsEmpty());Report->SetBoolField(TEXT("complete"),Complete);
            Report->SetStringField(TEXT("error"),Error);Report->SetNumberField(TEXT("bootstrap_named_begin_loads"),BootstrapLoads);
            TArray<TSharedPtr<FJsonValue>> MapValues;for(int32 Map:Seen){MapValues.Add(MakeShared<FJsonValueNumber>(Map));}
            Report->SetArrayField(TEXT("maps"),MapValues);Report->SetArrayField(TEXT("entries"),Entries);Report->SetArrayField(TEXT("returns"),Returns);
            FString Text;if(!FJsonSerializer::Serialize(Report.ToSharedRef(),TJsonWriterFactory<>::Create(&Text))){return false;}
            IFileManager::Get().MakeDirectory(*FPaths::GetPath(Output),true);
            return FFileHelper::SaveStringToFile(Text,*(bReload?FPaths::ChangeExtension(Output,TEXT("json")):StatePath()));
        }
        bool Finish(const FString& Error)
        {Write(false,Error);UE_LOG(LogTemp,Error,TEXT("Loop 13 campaign verification failed: %s"),*Error);UE_LOG(LogTemp,Display,TEXT("Native WAD port review finished"));return false;}
        void Key(APlayerController& PC,EInputEvent E)
        {PC.InputKey(FInputKeyEventArgs(nullptr,IPlatformInputDeviceMapper::Get().GetDefaultInputDevice(),EKeys::Enter,E,FPlatformTime::Cycles64()));}
        bool Observe(UWorld& W,ANativeWadPlayer& P,UNativeWadTravelState& T)
        {
            const bool Changed=LastWorld.Get()!=&W;const int32 Map=NativeWadTown::MapNumber(W.RemovePIEPrefix(W.GetMapName()));
            const bool Town=NativeWadTown::FindContent(W)!=nullptr;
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
                if(!Town||P.GetCharacterSlot()!=0||P.GetCharacterClass()!=4||P.GetExperience()!=0||P.GetCharacterLevel()!=1)
                {return Finish(TEXT("initial created hero is not a fresh slot0 level1 Priest"));}
                Name=P.GetCharacterName();bNamed=true;Report->SetStringField(TEXT("character_name"),Name);
                Report->SetNumberField(TEXT("initial_xp"),0);Report->SetNumberField(TEXT("initial_level"),1);Write(false);
            }
            if(P.GetCharacterName()!=Name||P.GetCharacterSlot()!=0||P.GetCharacterClass()!=4){return Finish(TEXT("campaign character identity changed"));}
            if(bEntryPending&&!Town)
            {
                if(Seen.Num()>=UE_ARRAY_COUNT(Maps)||Map!=Maps[Seen.Num()]||T.Quest.Active!=Returns.Num())
                {return Finish(FString::Printf(TEXT("unexpected campaign map L%d or active quest at entry %d"),Map,Seen.Num()));}
                Seen.Add(Map);auto Entry=MakeShared<FJsonObject>();Entry->SetNumberField(TEXT("map"),Map);Entry->SetNumberField(TEXT("xp"),P.GetExperience());
                Entry->SetNumberField(TEXT("wallet"),T.Quest.GetWalletCopper());Entry->SetNumberField(TEXT("active_quest"),T.Quest.Active);
                Entries.Add(MakeShared<FJsonValueObject>(Entry));if(!Write(false)){return Finish(TEXT("could not persist map provenance"));}
            }
            bEntryPending=false;
            if(!Town){LastXP=P.GetExperience();LastWallet=T.Quest.GetWalletCopper();bHaveLedger=true;return true;}
            if(T.ArrivingFromMap!=0){LastXP=P.GetExperience();LastWallet=T.Quest.GetWalletCopper();bHaveLedger=true;return true;}
            if(T.Quest.bShowResult&&T.Quest.bSucceeded&&T.Quest.ResultQuest==Returns.Num())
            {
                const int32 Quest=Returns.Num();const auto* Data=NativeWadTown::FindContent(W);
                if(!Data||!Data->Quests.IsValidIndex(Quest)||!bHaveLedger||Seen.IsEmpty()||Seen.Last()!=LastMaps[Quest]||T.Quest.Active!=INDEX_NONE
                    ||P.GetItemCount(Data->Quests[Quest].QuestItem)!=0||P.GetExperience()!=LastXP+Data->Quests[Quest].Experience
                    ||T.Quest.GetWalletCopper()!=LastWallet+int64(Data->Quests[Quest].Gold)*100)
                {return Finish(TEXT("source Town return or reward delta does not match the continuous ledger"));}
                auto Row=MakeShared<FJsonObject>();Row->SetNumberField(TEXT("quest"),Quest);Row->SetNumberField(TEXT("last_map"),LastMaps[Quest]);
                Row->SetNumberField(TEXT("gold_reward"),Data->Quests[Quest].Gold);Row->SetNumberField(TEXT("xp_reward"),Data->Quests[Quest].Experience);
                Row->SetNumberField(TEXT("xp_after"),P.GetExperience());Row->SetNumberField(TEXT("wallet_after"),T.Quest.GetWalletCopper());Returns.Add(MakeShared<FJsonValueObject>(Row));
                bHaveLedger=false;
                if(Quest==6)
                {
                    if(Seen.Num()!=UE_ARRAY_COUNT(Maps)||BootstrapLoads!=1||T.Quest.ShopTier!=7){return Finish(TEXT("final result lacks all 30 ordered maps, original Begin or stock tier 7"));}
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
                    UE_LOG(LogTemp,Display,TEXT("Loop 13 campaign observation complete: same named Priest, 30 ordered maps, 7 successful returns, final checkpoint witness."));return false;
                }
                if(!Write(false)){return Finish(TEXT("could not persist Town return provenance"));}
            }
            else if(T.Quest.bShowResult&&!T.Quest.bSucceeded){return Finish(TEXT("continuous campaign returned empty-handed"));}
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
                    ||!Source->TryGetNumberField(TEXT("schema"),Schema)||Schema!=1||!Source->TryGetNumberField(TEXT("initial_xp"),InitialXP)||InitialXP!=0
                    ||!Source->TryGetNumberField(TEXT("initial_level"),InitialLevel)||InitialLevel!=1
                    ||!Source->TryGetNumberField(TEXT("bootstrap_named_begin_loads"),Bootstrap)||Bootstrap!=1
                    ||!Source->TryGetNumberField(TEXT("witness_frame_seconds"),WitnessFrame)||!FMath::IsFinite(WitnessFrame)||WitnessFrame<=0||WitnessFrame>1.0
                    ||!Source->TryGetStringField(TEXT("witness_base64"),Encoded)||!Source->TryGetStringField(TEXT("witness_sha1"),ExpectedHash)
                    ||!Source->TryGetArrayField(TEXT("maps"),RecordedMaps)||RecordedMaps->Num()!=UE_ARRAY_COUNT(Maps)
                    ||!Source->TryGetArrayField(TEXT("returns"),RecordedReturns)||RecordedReturns->Num()!=7){return Finish(TEXT("campaign provenance is incomplete"));}
                for(int32 I=0;I<RecordedMaps->Num();++I){if(!(*RecordedMaps)[I].IsValid()||(*RecordedMaps)[I]->Type!=EJson::Number||(*RecordedMaps)[I]->AsNumber()!=Maps[I]){return Finish(TEXT("recorded campaign order changed"));}}
                for(int32 I=0;I<RecordedReturns->Num();++I)
                {
                    const TSharedPtr<FJsonObject>* Row=nullptr;double Quest=-1,Last=-1;
                    if(!(*RecordedReturns)[I].IsValid()||!(*RecordedReturns)[I]->TryGetObject(Row)||!Row||!(*Row)->TryGetNumberField(TEXT("quest"),Quest)
                        ||Quest!=I||!(*Row)->TryGetNumberField(TEXT("last_map"),Last)||Last!=LastMaps[I]){return Finish(TEXT("recorded Town return order changed"));}
                }
                TArray<uint8> Bytes;if(!FBase64::Decode(Encoded,Bytes)||Hash(Bytes)!=ExpectedHash){return Finish(TEXT("campaign witness is corrupt"));}
                Witness.Reset(Cast<UNativeWadCheckpoint>(UGameplayStatics::LoadGameFromMemory(Bytes)));
                Final.Reset(Cast<UNativeWadCheckpoint>(UGameplayStatics::LoadGameFromSlot(FinalAlias,0)));
                FString Error;
                if(!Witness.IsValid()||!Final.IsValid()||!Final->bTown||!WorldState(*Witness,*Final,false,Error)
                    ||!PlayerOptions(Witness->PlayerOptions,Final->PlayerOptions,WitnessFrame,Error)||!LivePlayer(P,T,*Final,Error))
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
            if(P->IsDefeated()){return Finish(TEXT("continuous campaign character was defeated"));}
            return bReload?Reload(*W,*P,*T,*PC):Observe(*W,*P,*T);
        }
    };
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
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Review](float){return Review->Tick();}));return true;
}
