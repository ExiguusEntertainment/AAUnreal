#include "NativeWadL22FinishReview.h"
#include "NativeWadPlayer.h"
#include "NativeWadPlayerEffects.h"
#include "NativeWadLevel.h"
#include "NativeWadCheckpoint.h"
#include "NativeWadTown.h"
#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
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

namespace WadL22FinishReview
{
    constexpr const TCHAR* SourceAlias=TEXT("NativeWadL22CrossingVerified");
    constexpr const TCHAR* TownAlias=TEXT("NativeWadL22FinishTown");
    constexpr const TCHAR* ReloadBeforeAlias=TEXT("NativeWadL22FinishReloadBefore");
    constexpr const TCHAR* ReloadAlias=TEXT("NativeWadL22FinishReloadVerified");
    constexpr const TCHAR* L22=TEXT("/Game/Maps/L22");
    FString Hash(TConstArrayView<uint8> Bytes)
    {FSHAHash H;FSHA1::HashBuffer(Bytes.GetData(),Bytes.Num(),H.Hash);return H.ToString();}
    TMap<FString,FString> Tokens(const FString& Options)
    {
        TArray<FString> Rows;Options.ParseIntoArray(Rows,TEXT("?"),false);TMap<FString,FString> Values;
        for(const auto& Row:Rows){FString Key,Value;if(!Row.Split(TEXT("="),&Key,&Value)){Key=Row;}Values.Add(Key,Value);}return Values;
    }
    template<class T> bool SameSet(const TSet<T>& A,const TSet<T>& B)
    {if(A.Num()!=B.Num()){return false;}for(const auto& V:A){if(!B.Contains(V)){return false;}}return true;}
    bool Effects(const FString& Before,const FString& After,double Elapsed)
    {
        FWadPlayerEffects A,B;if(!A.Decode(Before)||!B.Decode(After)){return false;}
        for(const auto& E:B.GetEffects())
        {
            const auto* Old=A.GetEffects().FindByPredicate([&](const auto& V){return V.Owner==E.Owner;});
            if(!Old||Old->Kind!=E.Kind||Old->Status!=E.Status||Old->Power!=E.Power
                ||E.Seconds>Old->Seconds+0.00001||E.Seconds<FMath::Max(0.0,Old->Seconds-Elapsed-0.00001)){return false;}
        }
        for(const auto& E:A.GetEffects())
        {if(E.Seconds>Elapsed+0.00001&&!B.GetEffects().ContainsByPredicate([&](const auto& V){return V.Owner==E.Owner;})){return false;}}
        return true;
    }
    bool SameOptions(const FString& Before,const FString& After,double Elapsed,FString& Error)
    {
        const auto A=Tokens(Before),B=Tokens(After);TSet<FString> Keys;
        for(const auto& V:A){Keys.Add(V.Key);}for(const auto& V:B){Keys.Add(V.Key);}
        for(const auto& K:Keys)
        {
            if(K==TEXT("WadOwnedEffects"))
            {if(!Effects(A.FindRef(K),B.FindRef(K),Elapsed)){Error=TEXT("owned effect identity/power/duration changed");return false;}continue;}
            const bool Timer=K==TEXT("WadFlight")||K==TEXT("WadWaterWalk")||K==TEXT("WadFeatherfall")||K==TEXT("WadParalysis")
                ||K.StartsWith(TEXT("WadShield"))||(K.StartsWith(TEXT("WadEffect"))&&!K.StartsWith(TEXT("WadEffectPower")));
            if(Timer)
            {
                const double Old=FCString::Atod(*A.FindRef(K)),Now=FCString::Atod(*B.FindRef(K));
                if(!FMath::IsFinite(Old)||!FMath::IsFinite(Now)||Now>Old+0.00001||Now<FMath::Max(0.0,Old-Elapsed-0.00001))
                {Error=TEXT("timer changed beyond elapsed simulation time: ")+K;return false;}continue;
            }
            if(K.StartsWith(TEXT("WadEffectPower"))&&!B.Contains(K))
            {if(FCString::Atod(*A.FindRef(TEXT("WadEffect")+K.Mid(14)))<=Elapsed+0.00001){continue;}}
            // Older saves gain only this literal schema marker on resave.
            if(K==TEXT("WadDeathTiming")&&!A.Contains(K)&&B.FindRef(K)==TEXT("1")){continue;}
            if(A.Contains(K)!=B.Contains(K)||A.FindRef(K)!=B.FindRef(K)){Error=TEXT("stable player option changed: ")+K;return false;}
        }
        return true;
    }
    bool SameSave(const UNativeWadCheckpoint& A,const UNativeWadCheckpoint& B,bool Dismissed,double Elapsed,FString& Error)
    {
        auto Expected=A.Quest;if(Dismissed){Expected.bShowResult=false;}
        if(A.Version!=B.Version||!A.bTown||!B.bTown||A.LevelPackage!=B.LevelPackage
            ||!A.Position.Equals(B.Position,0.001)||!A.View.Equals(B.View,0.001)||A.NeedsTime!=B.NeedsTime
            ||!FWadQuestProgress::StaticStruct()->CompareScriptStruct(&Expected,&B.Quest,0)
            ||!FWadLevelCheckpoint::StaticStruct()->CompareScriptStruct(&A.Level,&B.Level,0)
            ||!SameSet(A.CompletedLevels,B.CompletedLevels)||!SameSet(A.IdentifiedItemTypes,B.IdentifiedItemTypes)
            ||A.bItemIdentificationRecorded!=B.bItemIdentificationRecorded||A.PlayerNotes!=B.PlayerNotes
            ||A.JournalPages.Num()!=B.JournalPages.Num()||A.VisitedLevels.Num()!=B.VisitedLevels.Num())
        {Error=TEXT("checkpoint identity, transform, needs, quest/reward, knowledge, journal or world dimensions changed");return false;}
        for(const auto& Page:A.JournalPages)
        {const auto* Other=B.JournalPages.Find(Page.Key);if(!Other||*Other!=Page.Value){Error=TEXT("journal page changed");return false;}}
        for(const auto& Map:A.VisitedLevels)
        {const auto* Other=B.VisitedLevels.Find(Map.Key);if(!Other||!FWadLevelCheckpoint::StaticStruct()->CompareScriptStruct(&Map.Value,Other,0)){Error=TEXT("archived world changed: ")+Map.Key;return false;}}
        return SameOptions(A.PlayerOptions,B.PlayerOptions,Elapsed,Error);
    }
    struct FOwnership
    {
        FString Name;int32 Class=0,Slot=INDEX_NONE,XP=0,Level=0,NextXP=0,MaxHP=0,MaxMP=0,Ready=INDEX_NONE,Mouse=INDEX_NONE,Page=0;
        TArray<int32> Types,Attributes,Worn,Jewelry;TArray<FWadCarriedObjectData> Data;FWadBagLayout Bag;TArray<FWadBagItem> BagItems;
        TSet<int32> Known;bool bKnown=false;
        bool Capture(const ANativeWadPlayer& P)
        {
            if(!P.HasValidCarriedObjectData()||!P.GetBagLayout().Validate(P.GetBagItems())){return false;}
            Name=P.GetCharacterName();Class=P.GetCharacterClass();Slot=P.GetCharacterSlot();XP=P.GetExperience();Level=P.GetCharacterLevel();NextXP=P.GetExperienceNeeded();
            MaxHP=P.GetMaxHealth();MaxMP=P.GetMaxMana();Ready=P.GetReadySlot();Mouse=P.GetMouseHandSlot();Page=P.GetBagPage();Types=P.GetCarriedItems();
            Attributes.Reset();Attributes.Append(P.GetAttributes().GetData(),P.GetAttributes().Num());Worn.Reset();Jewelry.Reset();Data.Reset();
            for(int32 I=0;I<NativeWadRules::EquipmentSlotCount;++I){Worn.Add(P.GetWornSlot(I));}
            for(int32 I=0;I<NativeWadRules::JewelrySlotCount;++I){Jewelry.Add(P.GetJewelryInventorySlot(I));}
            for(int32 I=0;I<Types.Num();++I){const auto* D=P.GetCarriedObjectData(I);if(!D){return false;}Data.Add(*D);}
            Bag=P.GetBagLayout();BagItems=P.GetBagItems();Known=P.GetIdentifiedItemTypes();bKnown=P.HasItemIdentificationState();return true;
        }
        bool CompareTurnIn(const ANativeWadPlayer& P,FString& Error)const
        {
            FOwnership A=*this,B;if(!B.Capture(P)){Error=TEXT("Town ownership is invalid");return false;}
            const int32 Removed=A.Types.Find(NativeWadRules::JugurthaJournal);
            int32 Journals=0;for(int32 Type:A.Types){Journals+=Type==NativeWadRules::JugurthaJournal?1:0;}
            if(Removed==INDEX_NONE||Journals!=1){Error=TEXT("pre-return journal was not unique");return false;}
            A.Types.RemoveAt(Removed);A.Data.RemoveAt(Removed);A.Bag.RemoveAt(Removed);A.BagItems.RemoveAt(Removed);
            const auto Remap=[&](int32& V){if(V==Removed){V=INDEX_NONE;}else if(V>Removed){--V;}};
            Remap(A.Ready);Remap(A.Mouse);for(auto& V:A.Worn){Remap(V);}for(auto& V:A.Jewelry){Remap(V);}
            if(A.Name!=B.Name||A.Class!=B.Class||A.Slot!=B.Slot||A.XP!=B.XP||A.Level!=B.Level||A.NextXP!=B.NextXP
                ||A.MaxHP!=B.MaxHP||A.MaxMP!=B.MaxMP||A.Types!=B.Types||A.Attributes!=B.Attributes||A.Ready!=B.Ready||A.Mouse!=B.Mouse
                ||A.Worn!=B.Worn||A.Jewelry!=B.Jewelry||A.Data!=B.Data||A.Page!=B.Page||!SameSet(A.Known,B.Known)||A.bKnown!=B.bKnown
                ||A.Bag.Encode(A.BagItems)!=B.Bag.Encode(B.BagItems))
            {Error=TEXT("turn-in changed earned identity, XP, gear, auxiliary data, bag records or knowledge beyond removing journal 957");return false;}
            return true;
        }
        TSharedRef<FJsonObject> Json()const
        {
            auto J=MakeShared<FJsonObject>();J->SetStringField(TEXT("name"),Name);J->SetNumberField(TEXT("class"),Class);J->SetNumberField(TEXT("slot"),Slot);
            J->SetNumberField(TEXT("xp"),XP);J->SetNumberField(TEXT("level"),Level);J->SetNumberField(TEXT("ready_slot"),Ready);J->SetNumberField(TEXT("mouse_slot"),Mouse);
            J->SetStringField(TEXT("bag_layout"),Bag.Encode(BagItems));J->SetNumberField(TEXT("bag_page"),Page);
            const auto Array=[](const TArray<int32>& Values){TArray<TSharedPtr<FJsonValue>> Out;for(int32 V:Values){Out.Add(MakeShared<FJsonValueNumber>(V));}return Out;};
            J->SetArrayField(TEXT("items"),Array(Types));J->SetArrayField(TEXT("attributes"),Array(Attributes));J->SetArrayField(TEXT("worn"),Array(Worn));J->SetArrayField(TEXT("jewelry"),Array(Jewelry));
            TArray<TSharedPtr<FJsonValue>> Entries;for(const auto& D:Data){auto Row=MakeShared<FJsonObject>();Row->SetNumberField(TEXT("type"),D.Type);Row->SetBoolField(TEXT("recorded"),D.bAccessoryDataRecorded);Row->SetNumberField(TEXT("accessory_data"),D.AccessoryData);Entries.Add(MakeShared<FJsonValueObject>(Row));}
            J->SetArrayField(TEXT("object_data"),Entries);TArray<int32> Knowledge=Known.Array();Knowledge.Sort();J->SetArrayField(TEXT("known_types"),Array(Knowledge));J->SetBoolField(TEXT("knowledge_recorded"),bKnown);return J;
        }
    };
    struct FReview
    {
        FName Context;FString Output;bool bReload=false,bInitialized=false,bEnter=false,bObservedGate=false,bObservedBook=false;
        int32 Stage=0,Frames=0;double Started=FPlatformTime::Seconds(),TownSimulation=0,ActionAt=0;
        TSharedRef<FJsonObject> Proof=MakeShared<FJsonObject>();TStrongObjectPtr<UNativeWadCheckpoint> Source,Pre,Final;
        TWeakObjectPtr<UWorld> SourceWorld;FOwnership Last;int32 Blocks=0;
        UWorld* World()const{if(GEngine){for(const auto& C:GEngine->GetWorldContexts()){if(C.ContextHandle==Context){return C.World();}}}return nullptr;}
        FString Path(bool Reload)const{return FPaths::GetPath(Output)/(Reload?TEXT("L22Finish-reload.json"):TEXT("L22Finish-journey.json"));}
        bool Write(bool Complete,const FString& Error=FString())
        {
            Proof->SetNumberField(TEXT("schema"),1);Proof->SetBoolField(TEXT("passed"),Complete&&Error.IsEmpty());Proof->SetBoolField(TEXT("complete"),Complete);
            Proof->SetStringField(TEXT("error"),Error);Proof->SetBoolField(TEXT("reload"),bReload);Proof->SetNumberField(TEXT("stage"),Stage);
            Proof->SetStringField(TEXT("scope"),TEXT("Earned named Priest continuation from the archived L22 crossing checkpoint; original remaining route, journal 957 turn-in and ten-gold reward, then an independent exact Town checkpoint reload. Not a fresh campaign or replay of the earlier maps."));
            FString Text;IFileManager::Get().MakeDirectory(*FPaths::GetPath(Output),true);
            return FJsonSerializer::Serialize(Proof,TJsonWriterFactory<>::Create(&Text))&&FFileHelper::SaveStringToFile(Text,*Path(bReload));
        }
        void Key(APlayerController& PC,EInputEvent Event)
        {PC.InputKey(FInputKeyEventArgs(nullptr,IPlatformInputDeviceMapper::Get().GetDefaultInputDevice(),EKeys::Enter,Event,FPlatformTime::Cycles64()));}
        bool Fail(const FString& Error)
        {
            if(bEnter){if(auto* W=World()){if(auto* PC=W->GetFirstPlayerController()){Key(*PC,IE_Released);}}bEnter=false;}
            Write(false,Error);UE_LOG(LogTemp,Error,TEXT("L22 finish %s failed at stage %d: %s"),bReload?TEXT("reload"):TEXT("journey"),Stage,*Error);
            UE_LOG(LogTemp,Display,TEXT("Native WAD port review finished"));return false;
        }
        bool Snapshot(ANativeWadPlayer& P,const TCHAR* Alias,TStrongObjectPtr<UNativeWadCheckpoint>& Save)
        {if(!P.SaveWadCheckpoint(Alias)){return false;}Save.Reset(Cast<UNativeWadCheckpoint>(UGameplayStatics::LoadGameFromSlot(Alias,0)));return Save.IsValid();}
        bool Embed(const TCHAR* Prefix,const UNativeWadCheckpoint& Save)
        {
            TArray<uint8> Bytes;if(!UGameplayStatics::SaveGameToMemory(const_cast<UNativeWadCheckpoint*>(&Save),Bytes)){return false;}
            Proof->SetStringField(FString(Prefix)+TEXT("base64"),FBase64::Encode(Bytes));Proof->SetStringField(FString(Prefix)+TEXT("sha1"),Hash(Bytes));return true;
        }
        bool Gate(const FWadLevelCheckpoint& S)const
        {
            const auto* A=S.SectorHeights.Find(193);const auto* B=S.SectorHeights.Find(15);
            return A&&B&&A->Equals({280,380},0.001)&&FMath::IsNearlyEqual(B->Y,100.0,0.001)
                &&S.Switches.FindRef(1132)&&S.Variables.IsValidIndex(6)&&S.Variables[1]==1&&S.Variables[6]==1
                &&!S.RemainingPickups.Contains(FName(TEXT("L22 Jugurtha Journal")));
        }
        bool Observe(UWorld& W,ANativeWadPlayer& P,UNativeWadTravelState& T)
        {
            if(!bInitialized)
            {
                if(!P.HasRestoredWadCheckpoint()){return true;}
                Source.Reset(Cast<UNativeWadCheckpoint>(UGameplayStatics::LoadGameFromSlot(SourceAlias,0)));
                if(!Source.IsValid()){return Fail(TEXT("earned crossing source alias is missing"));}
                const auto V=Tokens(Source->PlayerOptions);
                if(Source->bTown||Source->LevelPackage!=L22||FCString::Atoi(*V.FindRef(TEXT("WadXP")))!=32179
                    ||FCString::Atoi(*V.FindRef(TEXT("WadHealth")))!=2056||P.GetExperience()!=32179||P.GetHealth()!=2056
                    ||P.GetCharacterSlot()!=0||P.GetCharacterClass()!=4||P.GetCharacterName().IsEmpty()||T.Quest.Active!=0
                    ||P.GetItemCount(NativeWadRules::JugurthaJournal)!=0)
                {return Fail(TEXT("startup is not the actual earned slot 0 Priest crossing with XP 32179, HP 2056 and no journal yet"));}
                const auto* InitialGate=Source->Level.SectorHeights.Find(193);const auto* InitialPassage=Source->Level.SectorHeights.Find(15);
                if(!InitialGate||!InitialPassage||!InitialGate->Equals(FVector2D(280,280),0.001)||!FMath::IsNearlyZero(InitialPassage->Y,0.001)
                    ||Source->VisitedLevels.Num()!=4||FVector2D::Distance(FVector2D(P.GetActorLocation()),FVector2D(-1632.661,2443.621))>3.0)
                {return Fail(TEXT("earned crossing location, original closed exit/passage or four archived worlds differ from the declared source checkpoint"));}
                FString Hex;for(TCHAR C:P.GetCharacterName()){Hex+=FString::Printf(TEXT("%02X"),int32(C));}
                if(Hex!=V.FindRef(TEXT("WadNameHex"))){return Fail(TEXT("loaded character name differs from earned source alias"));}
                bInitialized=true;SourceWorld=&W;Proof->SetStringField(TEXT("source_alias"),SourceAlias);Proof->SetNumberField(TEXT("initial_xp"),P.GetExperience());
                Proof->SetNumberField(TEXT("initial_health"),P.GetHealth());if(!Embed(TEXT("source_snapshot_"),*Source)){return Fail(TEXT("source witness serialization failed"));}
            }
            if(!NativeWadTown::FindContent(W))
            {
                if(SourceWorld.Get()!=&W||NativeWadTown::MapNumber(W.RemovePIEPrefix(W.GetMapName()))!=22||T.Quest.Active!=0||(P.GetCharacterName()!=Last.Name&&!Last.Name.IsEmpty())
                    ||P.GetCharacterClass()!=4||P.GetCharacterSlot()!=0||P.GetItemCount(NativeWadRules::JugurthaJournal)>1)
                {return Fail(TEXT("earned continuation changed owner, quest, map or journal before returning"));}
                ANativeWadLevel* Level=nullptr;for(TActorIterator<ANativeWadLevel> It(&W);It;++It){Level=*It;break;}
                if(!Level||!Last.Capture(P)){return Fail(TEXT("cannot observe actual L22 ownership"));}
                if(!Pre.IsValid()){Pre.Reset(NewObject<UNativeWadCheckpoint>());}
                Pre->Version=UNativeWadCheckpoint::CurrentVersion;Pre->LevelPackage=L22;Pre->Quest=T.Quest;Pre->VisitedLevels=T.VisitedLevels;
                Pre->CompletedLevels=T.CompletedLevels;Pre->JournalPages=T.JournalPages;Pre->PlayerNotes=T.PlayerNotes;
                Pre->IdentifiedItemTypes=P.GetIdentifiedItemTypes();Pre->bItemIdentificationRecorded=P.HasItemIdentificationState();
                if(!Level->WriteCheckpoint(Pre->Level,true)){return Fail(TEXT("cannot capture read-only L22 world witness"));}
                Pre->Position=P.GetActorLocation();Pre->View=P.GetControlRotation();Blocks=FMath::Max(Blocks,Level->GetWadScriptBlockCount(1));
                bObservedBook|=P.GetItemCount(NativeWadRules::JugurthaJournal)==1;bObservedGate|=Gate(Pre->Level);return true;
            }
            if(W.URL.HasOption(TEXT("WadLoad"))){return Fail(TEXT("journey unexpectedly loaded a Town checkpoint instead of using the authored exit"));}
            if(T.ArrivingFromMap!=0){return true;}
            FString Error;
            if(Stage==0)
            {
                const auto* Data=NativeWadTown::FindContent(W);const auto* Archived=T.VisitedLevels.Find(L22);
                if(!Pre.IsValid()||!Data||!Data->Quests.IsValidIndex(0)||Data->Quests[0].QuestItem!=NativeWadRules::JugurthaJournal
                    ||Data->Quests[0].Gold!=10||Data->Quests[0].Experience!=0||Data->Quests[0].bKeepItem
                    ||!bObservedBook||!bObservedGate||!Archived||!Gate(*Archived)||!Last.CompareTurnIn(P,Error))
                {return Fail(TEXT("source exit/gate/turn-in ownership proof failed: ")+Error);}
                auto Expected=Pre->Quest;Expected.Active=INDEX_NONE;Expected.Selected=0;Expected.ResumeMaps.Remove(0);Expected.ResultQuest=0;
                Expected.bSucceeded=true;Expected.bShowResult=true;Expected.SetWalletCopper(Pre->Quest.GetWalletCopper()+1000);Expected.ShopTier=FMath::Max(Expected.ShopTier,1);
                if(!FWadQuestProgress::StaticStruct()->CompareScriptStruct(&Expected,&T.Quest,0)||P.GetExperience()!=Last.XP
                    ||!T.CompletedLevels.Contains(TEXT("L22"))||T.PlayerNotes!=Pre->PlayerNotes||T.JournalPages.Num()!=Pre->JournalPages.Num()
                    ||T.VisitedLevels.Num()!=Source->VisitedLevels.Num()+(Source->VisitedLevels.Contains(L22)?0:1))
                {return Fail(TEXT("Town failed exact source reward/result, zero quest XP or archived-state dimensions"));}
                for(const auto& Page:Pre->JournalPages){const auto* Other=T.JournalPages.Find(Page.Key);if(!Other||*Other!=Page.Value){return Fail(TEXT("journal pages changed on turn-in"));}}
                auto Completed=Source->CompletedLevels;Completed.Add(TEXT("L22"));if(!SameSet(Completed,T.CompletedLevels)){return Fail(TEXT("unrelated completion flags changed"));}
                for(const auto& Map:Source->VisitedLevels)
                {if(Map.Key==L22){continue;}const auto* Other=T.VisitedLevels.Find(Map.Key);if(!Other||!FWadLevelCheckpoint::StaticStruct()->CompareScriptStruct(&Map.Value,Other,0)){return Fail(TEXT("unrelated archived world changed: ")+Map.Key);}}
                if(!Snapshot(P,TownAlias,Final)||!Embed(TEXT("snapshot_"),*Final)||!Embed(TEXT("pre_return_world_"),*Pre))
                {return Fail(TEXT("independent pre-dismissal Town checkpoint/witness could not save"));}
                Proof->SetObjectField(TEXT("pre_return_ownership"),Last.Json());Proof->SetNumberField(TEXT("wallet_before"),Pre->Quest.GetWalletCopper());
                Proof->SetNumberField(TEXT("wallet_after"),T.Quest.GetWalletCopper());Proof->SetNumberField(TEXT("reward_copper"),1000);Proof->SetNumberField(TEXT("quest_xp"),0);
                Proof->SetNumberField(TEXT("xp_before_return"),Last.XP);Proof->SetNumberField(TEXT("xp_after_return"),P.GetExperience());
                Proof->SetNumberField(TEXT("activity_1_runtime_block_attempts"),Blocks);Proof->SetBoolField(TEXT("saved_once_flags_and_gate_verified"),true);
                Proof->SetBoolField(TEXT("normal_journal_acquisition_observed"),true);
                Proof->SetBoolField(TEXT("unrelated_worlds_unchanged"),true);Proof->SetBoolField(TEXT("exact_journal_removal_verified"),true);Proof->SetStringField(TEXT("town_alias"),TownAlias);
                TownSimulation=W.GetTimeSeconds();Stage=1;if(!Write(false)){return Fail(TEXT("Town witness JSON could not save"));}return true;
            }
            if(T.Quest.bShowResult){return true;}
            TStrongObjectPtr<UNativeWadCheckpoint> Dismissed;
            if(!Snapshot(P,TEXT("NativeWadL22FinishDismissed"),Dismissed)||!SameSave(*Final,*Dismissed,true,W.GetTimeSeconds()-TownSimulation+W.GetDeltaSeconds(),Error))
            {return Fail(TEXT("controller's normal dismissal changed stable state/reward: ")+Error);}
            Proof->SetBoolField(TEXT("normal_result_dismissal_no_extra_reward"),true);Stage=2;
            if(!Write(true)){return Fail(TEXT("journey result JSON could not save"));}
            UE_LOG(LogTemp,Display,TEXT("L22 finish journey observer passed: earned journal 957 removed, exact 1000-copper reward, unchanged XP and unrelated worlds; independent Town alias saved."));
            return false; // The normal journey controller owns completion/capture.
        }
        bool Reload(UWorld& W,ANativeWadPlayer& P,UNativeWadTravelState& T,APlayerController& PC)
        {
            if(!P.HasRestoredWadCheckpoint()){return true;}FString Error;
            if(Stage==0)
            {
                FString Text;TSharedPtr<FJsonObject> Journey;bool Passed=false,Complete=false;FString Encoded,ExpectedHash,Alias;TArray<uint8> Bytes;
                if(!FFileHelper::LoadFileToString(Text,*Path(false))||!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text),Journey)||!Journey.IsValid()
                    ||!Journey->TryGetBoolField(TEXT("passed"),Passed)||!Passed||!Journey->TryGetBoolField(TEXT("complete"),Complete)||!Complete
                    ||!Journey->TryGetStringField(TEXT("town_alias"),Alias)||Alias!=TownAlias||!Journey->TryGetStringField(TEXT("snapshot_base64"),Encoded)
                    ||!Journey->TryGetStringField(TEXT("snapshot_sha1"),ExpectedHash)||!FBase64::Decode(Encoded,Bytes)||Hash(Bytes)!=ExpectedHash)
                {return Fail(TEXT("earned journey proof/full Town witness is missing, incomplete or corrupt"));}
                Final.Reset(Cast<UNativeWadCheckpoint>(UGameplayStatics::LoadGameFromMemory(Bytes)));
                Source.Reset(Cast<UNativeWadCheckpoint>(UGameplayStatics::LoadGameFromSlot(TownAlias,0)));
                TStrongObjectPtr<UNativeWadCheckpoint> Live;
                if(!Final.IsValid()||!Source.IsValid()||!Final->Quest.bShowResult||!Final->Quest.bSucceeded||Final->Quest.ResultQuest!=0
                    ||!NativeWadTown::FindContent(W)||P.GetCharacterSlot()!=0||P.GetCharacterClass()!=4||P.GetItemCount(NativeWadRules::JugurthaJournal)!=0
                    ||!SameSave(*Final,*Source,false,0,Error)||!Snapshot(P,ReloadBeforeAlias,Live)||!SameSave(*Source,*Live,false,W.GetDeltaSeconds(),Error))
                {return Fail(TEXT("actual Town alias or independently restored live state differs from full journey witness: ")+Error);}
                Proof->SetStringField(TEXT("journey_snapshot_sha1"),ExpectedHash);Proof->SetBoolField(TEXT("full_alias_and_live_state_match"),true);
                Proof->SetNumberField(TEXT("wallet_before"),T.Quest.GetWalletCopper());Proof->SetNumberField(TEXT("xp_before"),P.GetExperience());
                Proof->SetNumberField(TEXT("archived_worlds_deep_compared"),Source->VisitedLevels.Num());TownSimulation=W.GetTimeSeconds();Stage=1;return true;
            }
            if(bEnter){Key(PC,IE_Released);bEnter=false;}
            if(Stage==1)
            {
                if(T.Quest.bShowResult){Key(PC,IE_Pressed);bEnter=true;return true;}
                ActionAt=W.GetTimeSeconds();Stage=2;return true;
            }
            if(Stage==2)
            {
                if(W.GetTimeSeconds()-ActionAt<0.25){return true;}
                TStrongObjectPtr<UNativeWadCheckpoint> Saved;
                if(!Snapshot(P,ReloadAlias,Saved)||!SameSave(*Source,*Saved,true,W.GetTimeSeconds()-TownSimulation+W.GetDeltaSeconds(),Error))
                {return Fail(TEXT("normal Enter dismissal or independent resave changed stable state/reward: ")+Error);}
                Proof->SetBoolField(TEXT("normal_result_dismissal_no_extra_reward"),true);Proof->SetNumberField(TEXT("wallet_after"),T.Quest.GetWalletCopper());
                Proof->SetNumberField(TEXT("xp_after"),P.GetExperience());Proof->SetStringField(TEXT("verified_alias"),ReloadAlias);Stage=3;
            }
            const bool Rendered=!FParse::Param(FCommandLine::Get(),TEXT("nullrhi"));
            if(Rendered)
            {
#if WITH_EDITOR
                if((GShaderCompilingManager&&GShaderCompilingManager->IsCompiling())||FAssetCompilingManager::Get().GetNumRemainingAssets()){Frames=0;return true;}
#endif
                if(Frames++==16){IFileManager::Get().Delete(*Output);FScreenshotRequest::RequestScreenshot(Output,true,false);}
                if(Frames<32){return true;}if(!IFileManager::Get().FileExists(*Output)){return Fail(TEXT("independent Town reload screenshot did not save"));}
            }
            Proof->SetBoolField(TEXT("rendered"),Rendered);Proof->SetStringField(TEXT("render_scope"),Rendered?TEXT("Original Town interface after normal Enter dismissal in the independent reload process."):TEXT("State-only independent reload."));Stage=4;
            if(!Write(true)){return Fail(TEXT("reload proof JSON could not save"));}
            UE_LOG(LogTemp,Display,TEXT("L22 finish independent reload passed: full stable options, ownership, journal/notes/knowledge and every archived-world field preserved; Enter awards nothing extra."));
            UE_LOG(LogTemp,Display,TEXT("Native WAD port review finished"));return false;
        }
        bool Tick()
        {
            if(FPlatformTime::Seconds()-Started>(bReload?180:480)){return Fail(TEXT("bounded L22 finish verification timed out"));}
            UWorld* W=World();auto* PC=W?W->GetFirstPlayerController():nullptr;auto* P=PC?Cast<ANativeWadPlayer>(PC->GetPawn()):nullptr;
            if(!P||!W->GetGameInstance()){return true;}if(P->IsDefeated()){return Fail(TEXT("earned owner was defeated during the declared continuation/reload"));}
            auto* T=W->GetGameInstance()->GetSubsystem<UNativeWadTravelState>();if(!T){return Fail(TEXT("missing actual travel state"));}
            return bReload?Reload(*W,*P,*T,*PC):Observe(*W,*P,*T);
        }
    };
}

bool StartNativeWadL22FinishReview(UWorld* World,const FString& Output,bool Reload)
{
    FString UserDir;FParse::Value(FCommandLine::Get(),TEXT("UserDir="),UserDir);FPaths::NormalizeDirectoryName(UserDir);
    const FString Load=World?World->URL.GetOption(TEXT("WadLoad="),TEXT("")):TEXT("");
    if(!World||!World->IsGameWorld()||!FPaths::GetCleanFilename(UserDir).StartsWith(TEXT("Loop13-"),ESearchCase::CaseSensitive)
        ||Load!=(Reload?WadL22FinishReview::TownAlias:WadL22FinishReview::SourceAlias)
        ||(!Reload&&NativeWadTown::MapNumber(World->RemovePIEPrefix(World->GetMapName()))!=22))
    {UE_LOG(LogTemp,Error,TEXT("L22 finish proof requires an isolated Loop13- UserDir and the exact earned crossing/Town startup alias."));return false;}
    const auto* Context=GEngine?GEngine->GetWorldContextFromWorld(World):nullptr;if(!Context){return false;}
    auto Review=MakeShared<WadL22FinishReview::FReview>();Review->Context=Context->ContextHandle;Review->Output=Output;Review->bReload=Reload;
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Review](float){return Review->Tick();}));return true;
}
