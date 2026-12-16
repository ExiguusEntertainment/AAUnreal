#include "NativeWadIntegratedPreparationReview.h"
#include "NativeWadPlayer.h"
#include "NativeWadTown.h"
#include "NativeWadCheckpoint.h"
#include "NativeWadHudData.h"
#include "NativeWadPlayerEffects.h"
#include "NativeWadCarriedObjectState.h"
#include "NativeWadPreparationPolicy.h"
#include "NativeWadTownLedger.h"
#include "NativeWadLevel.h"
#include "NativeWadEncounter.h"
#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Engine/Texture2D.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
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

namespace WadIntegratedPreparationReview
{
    FString Hash(TConstArrayView<uint8> Bytes)
    {FSHAHash Value;FSHA1::HashBuffer(Bytes.GetData(),Bytes.Num(),Value.Hash);return Value.ToString();}
    TMap<FString,FString> Tokens(const FString& Options)
    {
        TArray<FString> Rows;Options.ParseIntoArray(Rows,TEXT("?"),false);TMap<FString,FString> Result;
        for(const auto& Row:Rows){FString Key,Value;if(!Row.Split(TEXT("="),&Key,&Value)){Key=Row;}Result.Add(Key,Value);}return Result;
    }
    template<class T> bool SameSet(const TSet<T>& A,const TSet<T>& B)
    {if(A.Num()!=B.Num()){return false;}for(const auto& V:A){if(!B.Contains(V)){return false;}}return true;}
    bool SameWorlds(const UNativeWadCheckpoint& A,const UNativeWadCheckpoint& B,FString& Error)
    {
        if(!SameSet(A.CompletedLevels,B.CompletedLevels)||A.VisitedLevels.Num()!=B.VisitedLevels.Num()
            ||A.PlayerNotes!=B.PlayerNotes||A.JournalPages.Num()!=B.JournalPages.Num())
        {Error=TEXT("world, completion, notes or journal dimensions changed");return false;}
        for(const auto& Page:A.JournalPages){const auto* Other=B.JournalPages.Find(Page.Key);if(!Other||*Other!=Page.Value){Error=TEXT("journal identity changed");return false;}}
        for(const auto& Level:A.VisitedLevels)
        {const auto* Other=B.VisitedLevels.Find(Level.Key);if(!Other||!FWadLevelCheckpoint::StaticStruct()->CompareScriptStruct(&Level.Value,Other,0)){Error=TEXT("archived world changed: ")+Level.Key;return false;}}
        return true;
    }
    bool SameEffects(const FString& A,const FString& B,double Elapsed,FString& Error)
    {
        FWadPlayerEffects Old,Now;if(!Old.Decode(A)||!Now.Decode(B)){Error=TEXT("invalid timed ownership payload");return false;}
        for(const auto& E:Now.GetEffects())
        {
            const auto* Before=Old.GetEffects().FindByPredicate([&](const auto& V){return V.Owner==E.Owner;});
            if(!Before||Before->Kind!=E.Kind||Before->Status!=E.Status||Before->Power!=E.Power
                ||E.Seconds>Before->Seconds+0.05||E.Seconds<FMath::Max(0.0,Before->Seconds-Elapsed-0.05))
            {Error=TEXT("timed owner changed beyond elapsed time");return false;}
        }
        for(const auto& E:Old.GetEffects())
        {if(!Now.GetEffects().ContainsByPredicate([&](const auto& V){return V.Owner==E.Owner;})&&E.Seconds>Elapsed+0.05){Error=TEXT("unexpired owner disappeared");return false;}}
        return true;
    }
    bool SameExploration(const FString& Before,const FString& After,FString& Error)
    {
        FWadMagicMap A,B;if(!A.Decode(Before)||!B.Decode(After)){Error=TEXT("invalid exploration state");return false;}
        TArray<FString> Old,Now;Before.ParseIntoArray(Old,TEXT("~"),false);After.ParseIntoArray(Now,TEXT("~"),false);
        if(Old[0]!=Now[0]){Error=TEXT("map display/effect state changed");return false;}
        TMap<FString,FString> Rows;for(int32 I=1;I<Now.Num();++I){FString Key,Rest;Now[I].Split(TEXT(","),&Key,&Rest);Rows.Add(Key,Rest);}
        for(int32 I=1;I<Old.Num();++I)
        {
            FString Key,Rest;Old[I].Split(TEXT(","),&Key,&Rest);const FString* Found=Rows.Find(Key);
            if(!Found){Error=TEXT("saved exploration disappeared");return false;}
            if(Key!=TEXT("L32")){if(Rest!=*Found){Error=TEXT("unrelated exploration changed");return false;}}
            else
            {
                TArray<FString> O,N;Rest.ParseIntoArray(O,TEXT(","),false);Found->ParseIntoArray(N,TEXT(","),false);
                if(O.Num()<2||N.Num()<2||O[0]!=N[0]||O[1]!=N[1]){Error=TEXT("L32 exploration topology changed");return false;}
                for(int32 J=2;J<O.Num();++J){if(!N.Contains(O[J])){Error=TEXT("L32 saved seen line disappeared");return false;}}
            }
            Rows.Remove(Key);
        }
        for(const auto& Row:Rows){if(Row.Key!=TEXT("L32")){Error=TEXT("unexpected explored map appeared");return false;}}
        return true;
    }
    bool SameOptions(const FString& Before,const FString& After,double Elapsed,bool Shopping,FString& Error,bool LiveL32=false)
    {
        const auto A=Tokens(Before),B=Tokens(After);TSet<FString> Keys;
        for(const auto& V:A){Keys.Add(V.Key);}for(const auto& V:B){Keys.Add(V.Key);}
        for(const auto& K:Keys)
        {
            if(LiveL32&&K==TEXT("WadMagicMap")){if(!SameExploration(A.FindRef(K),B.FindRef(K),Error)){return false;}continue;}
            if(LiveL32&&K==TEXT("WadHour"))
            {
                const double Old=FCString::Atod(*A.FindRef(K)),Now=FCString::Atod(*B.FindRef(K));
                const double Advance=FMath::Fmod(Now-Old+24.0,24.0);
                if(!FMath::IsFinite(Old)||!FMath::IsFinite(Now)||Advance>Elapsed*(24.0*70.0/524288.0)+0.01)
                {Error=TEXT("source day clock changed beyond elapsed time");return false;}continue;
            }
            // Purchased entries and their real placements are checked separately.
            if(Shopping&&(K==TEXT("WadItems")||K==TEXT("WadObjectData")||K==TEXT("WadBagLayout")||K==TEXT("WadBagPage"))){continue;}
            if(K==TEXT("WadOwnedEffects")){if(!SameEffects(A.FindRef(K),B.FindRef(K),Elapsed,Error)){return false;}continue;}
            const bool Duration=K==TEXT("WadFlight")||K==TEXT("WadWaterWalk")||K==TEXT("WadFeatherfall")||K==TEXT("WadParalysis")
                ||K.StartsWith(TEXT("WadShield"))||(K.StartsWith(TEXT("WadEffect"))&&!K.StartsWith(TEXT("WadEffectPower")));
            if(Duration)
            {
                const double Old=FCString::Atod(*A.FindRef(K)),Now=FCString::Atod(*B.FindRef(K));
                if(!FMath::IsFinite(Old)||!FMath::IsFinite(Now)||Now>Old+0.05||Now<FMath::Max(0.0,Old-Elapsed-0.05))
                {Error=TEXT("duration changed beyond elapsed time: ")+K;return false;}continue;
            }
            if(K.StartsWith(TEXT("WadEffectPower"))&&!B.Contains(K)
                &&FCString::Atod(*A.FindRef(TEXT("WadEffect")+K.Mid(14)))<=Elapsed+0.05){continue;}
            // Older saves gain only this literal schema marker on resave.
            if(K==TEXT("WadDeathTiming")&&!A.Contains(K)&&B.FindRef(K)==TEXT("1")){continue;}
            if(A.Contains(K)!=B.Contains(K)||A.FindRef(K)!=B.FindRef(K)){Error=TEXT("stable player option changed: ")+K;return false;}
        }
        return true;
    }
    TArray<int32> List(const TMap<FString,FString>& Values,const TCHAR* Key,int32 AbsentSlots=0)
    {
        TArray<int32> Result;if(!Values.Contains(Key)){Result.Init(INDEX_NONE,AbsentSlots);return Result;}
        TArray<FString> Rows;Values.FindRef(Key).ParseIntoArray(Rows,TEXT(","),false);
        for(const auto& Row:Rows){int32 Value=0;if(!LexTryParseString(Value,*Row)){return {};}Result.Add(Value);}return Result;
    }
    bool LiveMatches(const ANativeWadPlayer& P,const UNativeWadTravelState& T,const UNativeWadCheckpoint& S,FString& Error)
    {
        const auto V=Tokens(S.PlayerOptions);const auto Int=[&](const TCHAR* K,int32 Fallback=0){const auto* Value=V.Find(K);return Value?FCString::Atoi(**Value):Fallback;};
        FString Name;for(TCHAR Ch:P.GetCharacterName()){Name+=FString::Printf(TEXT("%02X"),int32(Ch));}
        const auto Items=List(V,TEXT("WadItems")),Attrs=List(V,TEXT("WadAttributes"));
        if(Name.IsEmpty()||Name!=V.FindRef(TEXT("WadNameHex"))||P.GetCharacterSlot()!=Int(TEXT("WadCharacterSlot"),INDEX_NONE)
            ||P.GetCharacterClass()!=Int(TEXT("WadClass"))||P.GetExperience()!=Int(TEXT("WadXP"))
            ||P.GetCharacterLevel()!=Int(TEXT("WadLevel"))||P.GetExperienceNeeded()!=Int(TEXT("WadNextXP"))
            ||P.GetMaxHealth()!=Int(TEXT("WadMaxHealth"))||P.GetMaxMana()!=Int(TEXT("WadMaxMana"))
            ||P.GetReadySlot()!=Int(TEXT("WadReady"),INDEX_NONE)||P.GetMouseHandSlot()!=Int(TEXT("WadMouseHand"),INDEX_NONE)
            ||Items!=P.GetCarriedItems()||Attrs.Num()!=P.GetAttributes().Num())
        {Error=TEXT("live identity, advancement or ownership differs from checkpoint");return false;}
        for(int32 I=0;I<Attrs.Num();++I){if(Attrs[I]!=P.GetAttributes()[I]){Error=TEXT("base attributes changed");return false;}}
        const auto Worn=List(V,TEXT("WadWorn"),NativeWadRules::EquipmentSlotCount),Jewelry=List(V,TEXT("WadJewelry"),NativeWadRules::JewelrySlotCount);
        if(Worn.Num()!=NativeWadRules::EquipmentSlotCount||Jewelry.Num()!=NativeWadRules::JewelrySlotCount){Error=TEXT("invalid equipment dimensions");return false;}
        for(int32 I=0;I<Worn.Num();++I){if(Worn[I]!=P.GetWornSlot(I)){Error=TEXT("armor location changed");return false;}}
        for(int32 I=0;I<Jewelry.Num();++I){if(Jewelry[I]!=P.GetJewelryInventorySlot(I)){Error=TEXT("jewelry location changed");return false;}}
        FWadCarriedObjectState Data;
        if(!P.HasValidCarriedObjectData()||!Data.Decode(V.FindRef(TEXT("WadObjectData")),Items)
            ||!P.GetBagLayout().Validate(P.GetBagItems())||V.FindRef(TEXT("WadBagLayout"))!=P.GetBagLayout().Encode(P.GetBagItems()))
        {Error=TEXT("modern auxiliary data or bag layout did not restore exactly");return false;}
        for(int32 I=0;I<Items.Num();++I){const auto* Current=P.GetCarriedObjectData(I);if(!Current||!Data.Get(I)||!(*Current==*Data.Get(I))){Error=TEXT("per-object auxiliary identity changed");return false;}}
        if(!SameSet(P.GetIdentifiedItemTypes(),S.IdentifiedItemTypes)||P.HasItemIdentificationState()!=S.bItemIdentificationRecorded
            ||!FWadQuestProgress::StaticStruct()->CompareScriptStruct(&T.Quest,&S.Quest,0)||T.ArrivingFromMap!=0)
        {Error=TEXT("live quest, wallet, bank, stock or knowledge changed");return false;}
        auto* Live=NewObject<UNativeWadCheckpoint>();Live->VisitedLevels=T.VisitedLevels;Live->CompletedLevels=T.CompletedLevels;
        Live->JournalPages=T.JournalPages;Live->PlayerNotes=T.PlayerNotes;return SameWorlds(S,*Live,Error);
    }

    constexpr const TCHAR* SourceSlot=TEXT("NativeWadCampaignTown5Review");
    constexpr const TCHAR* ReadySlot=TEXT("NativeWadIntegratedPreparationReady");
    constexpr const TCHAR* ReloadSlot=TEXT("NativeWadIntegratedPreparationReloadVerified");
    bool ReplayMap(const FString& Package)
    {return Package==NativeWadTown::MapPackage(25)||Package==NativeWadTown::MapPackage(20)||Package==NativeWadTown::MapPackage(60);}
    bool SameSaved(const UNativeWadCheckpoint& A,const UNativeWadCheckpoint& B,FString& Error)
    {
        if(A.Version!=B.Version||A.bTown!=B.bTown||A.LevelPackage!=B.LevelPackage||!A.Position.Equals(B.Position,0.001)
            ||!A.View.Equals(B.View,0.001)||A.NeedsTime!=B.NeedsTime||A.bItemIdentificationRecorded!=B.bItemIdentificationRecorded
            ||!SameSet(A.IdentifiedItemTypes,B.IdentifiedItemTypes)||!FWadQuestProgress::StaticStruct()->CompareScriptStruct(&A.Quest,&B.Quest,0)
            ||!FWadLevelCheckpoint::StaticStruct()->CompareScriptStruct(&A.Level,&B.Level,0))
        {Error=TEXT("saved active world, transform, needs, quest or knowledge differs");return false;}
        return SameWorlds(A,B,Error)&&SameOptions(A.PlayerOptions,B.PlayerOptions,0,false,Error);
    }
    bool LiveActiveWorld(const FWadLevelCheckpoint& Before,const FWadLevelCheckpoint& After,double Elapsed,const UWorld& W,FString& Error)
    {
        auto Expected=Before;
        const auto Duration=[&](double Old,double Now){return FMath::IsFinite(Now)&&Now<=Old+0.0001&&Now>=FMath::Max(0.0,Old-Elapsed-0.0001);};
        const double Advance=FMath::Fmod(After.Hour-Before.Hour+24.0,24.0);
        if(!FMath::IsFinite(After.Hour)||Advance>Elapsed*(24.0*70.0/524288.0)+0.0001||Before.Encounters.Num()!=After.Encounters.Num())
        {Error=TEXT("active source clock or encounter identity changed beyond elapsed ticks");return false;}
        Expected.Hour=After.Hour;
        for(auto& Pair:Expected.Encounters)
        {
            const auto* Now=After.Encounters.Find(Pair.Key);if(!Now){Error=TEXT("active encounter disappeared");return false;}
            auto& Old=Pair.Value;
            if(!Duration(Old.SlowSeconds,Now->SlowSeconds)||!Duration(Old.EarthboundSeconds,Now->EarthboundSeconds)
                ||!Duration(Old.BerserkSeconds,Now->BerserkSeconds)||Old.Poison!=Now->Poison||Old.PoisonTime!=Now->PoisonTime)
            {Error=TEXT("active creature status changed beyond declared timer allowance");return false;}
            double Speed=0;for(TActorIterator<ANativeWadGuardian> Actor(&W);Actor;++Actor)
            {if(!Actor->Tags.IsEmpty()&&Actor->Tags[0]==Pair.Key){Speed=Actor->GetEncounterProfile().WalkSpeed;break;}}
            if(!Old.Transform.GetScale3D().Equals(Now->Transform.GetScale3D(),0.0001)
                ||FVector::Dist(Old.Transform.GetLocation(),Now->Transform.GetLocation())>FMath::Max(0.0,Speed)*Elapsed+0.5)
            {Error=TEXT("active creature moved beyond its authored walk-speed envelope");return false;}
            // AI may turn in place. Health, life, theft and target ownership remain exact.
            Old.Transform=Now->Transform;Old.SlowSeconds=Now->SlowSeconds;Old.EarthboundSeconds=Now->EarthboundSeconds;Old.BerserkSeconds=Now->BerserkSeconds;
        }
        if(Expected.Delays.Num()!=After.Delays.Num()){Error=TEXT("active script delay count changed during the short reload window");return false;}
        for(int32 I=0;I<Expected.Delays.Num();++I)
        {if(!Duration(Expected.Delays[I].SecondsRemaining,After.Delays[I].SecondsRemaining)){Error=TEXT("script timer exceeded elapsed ticks");return false;}Expected.Delays[I].SecondsRemaining=After.Delays[I].SecondsRemaining;}
        if(!FWadLevelCheckpoint::StaticStruct()->CompareScriptStruct(&Expected,&After,0))
        {Error=TEXT("active world stable fields changed outside clock/creature-motion/status/script-delay allowances");return false;}
        return true;
    }

    struct FReview
    {
        FName Context;FString Output,Name;bool bReload=false,bInitialized=false,bReturned=false,bReplayDecision=false;
        double Started=FPlatformTime::Seconds(),ReloadSimulation=0;int32 Stage=0,LastMap=0,LastXP=0,LastNecklace=0;
        int64 LastWallet=0,ReturnWallet=0,ReturnLedger=0,PreviousTownWallet=0,PreviousTownLedger=0;
        bool bTownLedger=false;TArray<int32> Maps;TArray<TSharedPtr<FJsonValue>> Entries;
        TStrongObjectPtr<UNativeWadCheckpoint> Source,Witness;TSharedRef<FJsonObject> Proof=MakeShared<FJsonObject>();
        TMap<int32,int32> Needed;int64 ExpectedSpend=0;
        UWorld* World()const{if(GEngine){for(const auto& C:GEngine->GetWorldContexts()){if(C.ContextHandle==Context){return C.World();}}}return nullptr;}
        FString Path(bool Reload)const{return FPaths::GetPath(Output)/(Reload?TEXT("IntegratedPreparation-reload.json"):TEXT("IntegratedPreparation-journey.json"));}
        bool ReadJson(const FString& File,TSharedPtr<FJsonObject>& Json)
        {FString Text;return FFileHelper::LoadFileToString(Text,*File)&&FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text),Json)&&Json.IsValid();}
        bool Write(bool Complete,const FString& Error=FString())
        {
            Proof->SetNumberField(TEXT("schema"),1);Proof->SetBoolField(TEXT("passed"),Complete&&Error.IsEmpty());Proof->SetBoolField(TEXT("complete"),Complete);
            Proof->SetBoolField(TEXT("reload"),bReload);Proof->SetStringField(TEXT("error"),Error);Proof->SetNumberField(TEXT("stage"),Stage);
            Proof->SetStringField(TEXT("scope"),TEXT("One-process earned Lost City continuation: automatic target 6 shortage requests one real Andrew replay, original necklace reward and automatic missing-only Store preparation, then normal L32 arrival. Separate-process exact checkpoint reload; no fresh or full campaign claim."));
            Proof->SetArrayField(TEXT("entries"),Entries);FString Text;IFileManager::Get().MakeDirectory(*FPaths::GetPath(Output),true);
            return FJsonSerializer::Serialize(Proof,TJsonWriterFactory<>::Create(&Text))&&FFileHelper::SaveStringToFile(Text,*Path(bReload));
        }
        bool Fail(const FString& Error)
        {Write(false,Error);UE_LOG(LogTemp,Error,TEXT("Integrated preparation %s failed at stage %d: %s"),bReload?TEXT("reload"):TEXT("journey"),Stage,*Error);UE_LOG(LogTemp,Display,TEXT("Native WAD port review finished"));return false;}
        bool Snapshot(ANativeWadPlayer& P,const TCHAR* Slot,TStrongObjectPtr<UNativeWadCheckpoint>& Save)
        {if(!P.SaveWadCheckpoint(Slot)){return false;}Save.Reset(Cast<UNativeWadCheckpoint>(UGameplayStatics::LoadGameFromSlot(Slot,0)));return Save.IsValid();}
        bool Embed(const UNativeWadCheckpoint& Save)
        {TArray<uint8> Bytes;if(!UGameplayStatics::SaveGameToMemory(const_cast<UNativeWadCheckpoint*>(&Save),Bytes)){return false;}Proof->SetStringField(TEXT("snapshot_base64"),FBase64::Encode(Bytes));Proof->SetStringField(TEXT("snapshot_sha1"),Hash(Bytes));return true;}
        bool Decisions(bool Ready)
        {
            TSharedPtr<FJsonObject> J;const TArray<TSharedPtr<FJsonValue>>* Rows=nullptr;
            if(!ReadJson(FPaths::GetPath(Output)/TEXT("Campaign-preparation.json"),J)||!J->TryGetArrayField(TEXT("decisions"),Rows)||Rows->Num()<1||Rows->Num()>2){return false;}
            const auto First=(*Rows)[0]->AsObject();const auto Detail=First->GetObjectField(TEXT("preparation"));
            if(First->GetNumberField(TEXT("target_quest"))!=6||First->GetNumberField(TEXT("completed_replays"))!=0
                ||First->GetNumberField(TEXT("deficit_copper"))!=384||Detail->GetStringField(TEXT("decision"))!=TEXT("ReplayEarlierQuest")){return false;}
            bReplayDecision=true;
            if(Ready)
            {
                if(Rows->Num()!=2){return false;}const auto Last=(*Rows)[1]->AsObject();const auto Prepared=Last->GetObjectField(TEXT("preparation"));
                if(Last->GetNumberField(TEXT("target_quest"))!=6||Last->GetNumberField(TEXT("completed_replays"))!=1
                    ||Last->GetNumberField(TEXT("deficit_copper"))!=0||Prepared->GetStringField(TEXT("decision"))!=TEXT("Ready")
                    ||!Prepared->GetArrayField(TEXT("missing_items")).IsEmpty()||Prepared->GetNumberField(TEXT("paid_copper"))!=ExpectedSpend){return false;}
            }
            Proof->SetObjectField(TEXT("native_preparation"),J.ToSharedRef());return true;
        }
        bool Unrelated(const UNativeWadTravelState& T)
        {
            for(const auto& Map:Source->VisitedLevels)
            {if(ReplayMap(Map.Key)){continue;}const auto* Other=T.VisitedLevels.Find(Map.Key);if(!Other||!FWadLevelCheckpoint::StaticStruct()->CompareScriptStruct(&Map.Value,Other,0)){return false;}}
            for(const auto& Map:T.VisitedLevels){if(!Source->VisitedLevels.Contains(Map.Key)&&!ReplayMap(Map.Key)){return false;}}
            return true;
        }
        bool Observe(UWorld& W,ANativeWadPlayer& P,UNativeWadTravelState& T)
        {
            const bool Town=NativeWadTown::FindContent(W)!=nullptr;FString Error;
            if(!bInitialized)
            {
                if(!P.HasRestoredWadCheckpoint()){return true;}
                Source.Reset(Cast<UNativeWadCheckpoint>(UGameplayStatics::LoadGameFromSlot(SourceSlot,0)));
                if(!Source.IsValid()||!Town||T.Quest.GetWalletCopper()!=7716||T.Quest.BankCopper!=0||T.Quest.ShopTier!=6
                    ||T.Quest.ResultQuest!=5||!T.Quest.bSucceeded||T.Quest.Active!=INDEX_NONE||P.GetCharacterClass()!=4||P.GetCharacterSlot()!=0
                    ||P.GetCharacterName().IsEmpty()||P.GetItemCount(361)!=0||P.GetItemCount(370)!=0||P.GetItemCount(801)<1
                    ||!LiveMatches(P,T,*Source,Error)){return Fail(TEXT("actual earned Lost City source baseline differs: ")+Error);}
                Name=P.GetCharacterName();bInitialized=true;Proof->SetStringField(TEXT("source_alias"),SourceSlot);Proof->SetStringField(TEXT("character_name"),Name);
                Proof->SetNumberField(TEXT("initial_wallet"),7716);if(!Write(false)){return Fail(TEXT("cannot persist initial observer provenance"));}
            }
            if(P.GetCharacterName()!=Name||P.GetCharacterClass()!=4||P.GetCharacterSlot()!=0||T.Quest.BankCopper!=Source->Quest.BankCopper
                ||T.Quest.ShopTier!=Source->Quest.ShopTier||!Unrelated(T)){return Fail(TEXT("earned identity, bank, stock tier or unrelated archived world changed"));}
            const auto Ledger=NativeWadTownLedger::CaptureJson(W);if(!NativeWadTownLedger::ValidateJson(*Ledger,Error)){return Fail(Error);}
            const int64 Net=int64(Ledger->GetNumberField(TEXT("net_wallet_delta")));
            if(Town)
            {
                if(T.ArrivingFromMap!=0){return true;}
                if(!Maps.IsEmpty()&&!bReturned)
                {
                    if(Maps.Num()!=3||Maps[2]!=60||LastNecklace!=1||T.Quest.Active!=INDEX_NONE||T.Quest.ResultQuest!=1||!T.Quest.bSucceeded||!T.Quest.bShowResult
                        ||P.GetItemCount(NativeWadRules::AndrewNecklace)!=0||P.GetExperience()!=LastXP||T.Quest.GetWalletCopper()!=LastWallet+2000)
                    {return Fail(TEXT("normal Andrew return failed exact necklace consumption, 2000-copper reward or zero quest XP"));}
                    const auto* Rules=UNativeWadHudData::LoadCatalog();if(!Rules){return Fail(TEXT("source item catalog is missing"));}
                    for(int32 Type:{361,370,801})
                    {
                        const auto* Item=Rules->ItemDetails.Find(Type);const int32 Goal=Type==361?9:Type==370?2:1;
                        if(!Item||Item->ValueCopper<0){return Fail(TEXT("required source item price is missing"));}
                        const int32 Missing=FMath::Max(0,Goal-P.GetItemCount(Type));Needed.Add(Type,Missing);ExpectedSpend+=int64(Missing)*Item->ValueCopper;
                    }
                    bReturned=true;ReturnWallet=T.Quest.GetWalletCopper();ReturnLedger=Net;
                    Proof->SetNumberField(TEXT("reward_copper"),2000);Proof->SetNumberField(TEXT("quest_reward_xp"),0);Proof->SetNumberField(TEXT("wallet_before_turnin"),LastWallet);
                    Proof->SetNumberField(TEXT("wallet_after_turnin"),ReturnWallet);Proof->SetNumberField(TEXT("xp_before_turnin"),LastXP);Proof->SetNumberField(TEXT("xp_after_turnin"),P.GetExperience());
                    Proof->SetNumberField(TEXT("actual_missing_supply_cost"),ExpectedSpend);Stage=2;bTownLedger=false;
                }
                if(bTownLedger&&T.Quest.GetWalletCopper()!=PreviousTownWallet+Net-PreviousTownLedger){return Fail(TEXT("Town wallet changed outside original recorded transactions"));}
                PreviousTownWallet=T.Quest.GetWalletCopper();PreviousTownLedger=Net;bTownLedger=true;return true;
            }
            bTownLedger=false;const int32 Map=NativeWadTown::MapNumber(W.RemovePIEPrefix(W.GetMapName()));
            if(Map!=LastMap)
            {
                if(W.URL.HasOption(TEXT("WadLoad"))){return Fail(TEXT("unexpected mid-process checkpoint load"));}
                if(Map!=32)
                {constexpr int32 Chain[]={25,20,60};if(Maps.Num()>=3||Map!=Chain[Maps.Num()]||T.Quest.Active!=1||!Decisions(false)){return Fail(TEXT("automatic earlier-quest request did not lead to ordered original Andrew maps"));}Maps.Add(Map);Stage=1;}
                else if(!bReturned||Maps.Num()!=3||T.Quest.Active!=6){return Fail(TEXT("target L32 resumed before a real earlier-quest completion"));}
                LastMap=Map;auto Row=MakeShared<FJsonObject>();Row->SetNumberField(TEXT("map"),Map);Row->SetNumberField(TEXT("active_quest"),T.Quest.Active);Row->SetNumberField(TEXT("wallet"),T.Quest.GetWalletCopper());Entries.Add(MakeShared<FJsonValueObject>(Row));
            }
            if(Map!=32){LastXP=P.GetExperience();LastWallet=T.Quest.GetWalletCopper();LastNecklace=P.GetItemCount(NativeWadRules::AndrewNecklace);return true;}
            if(!P.GetCharacterMovement()->IsMovingOnGround()){return true;}
            if(!Decisions(true)||!bReplayDecision||P.GetItemCount(361)!=9||P.GetItemCount(370)!=2||P.GetItemCount(801)<1
                ||P.GetMouseHandItem()!=0||T.Quest.bShowResult||FVector2D::Distance(FVector2D(P.GetActorLocation()),{124,3154})>5.0
                ||T.Quest.GetWalletCopper()!=ReturnWallet-ExpectedSpend||Net-ReturnLedger!=-ExpectedSpend||!T.JournalPages.Contains(603))
            {return Fail(TEXT("actual L32 source spawn, target basket, native replay/Ready decisions, purchase ledger or journal 603 differ"));}
            // S32 activity 0 opcode 65 uses that level's ActivityJournalPages.
            // ImportActivities saves NOTE0603 in the map importer's asset root;
            // the later shared catalog imports the same source under WadInterface.
            // They are distinct asset identities. The normal script grants this
            // exact map-local page, as the earlier preparation commerce proof checks.
            const FSoftObjectPath ExpectedPage(TEXT("/Game/Maps/L32_Assets/Journal/T_NOTE0603.T_NOTE0603"));
            const FSoftObjectPath ActualPage=T.JournalPages.FindRef(603).ToSoftObjectPath();
            Proof->SetStringField(TEXT("journal_603_expected_asset"),ExpectedPage.ToString());
            Proof->SetStringField(TEXT("journal_603_actual_asset"),ActualPage.ToString());
            if(ActualPage!=ExpectedPage){return Fail(TEXT("L32 briefing page is not the exact original map-imported NOTE0603 asset"));}
            TMap<int32,int32> Bought;
            for(const auto& V:Ledger->GetArrayField(TEXT("rows")))
            {
                const auto Row=V->AsObject();if(!Row->GetBoolField(TEXT("accepted"))){continue;}
                const FString Action=Row->GetStringField(TEXT("action"));const int32 Type=int32(Row->GetNumberField(TEXT("selection")));
                if(Action!=TEXT("purchase")||!Needed.Contains(Type)||Row->GetBoolField(TEXT("bank_shop"))){return Fail(TEXT("unexpected sale, banking action or surplus item purchase"));}++Bought.FindOrAdd(Type);
            }
            for(const auto& Pair:Needed){if(Bought.FindRef(Pair.Key)!=Pair.Value){return Fail(TEXT("source Store did not buy exactly the missing target quantities"));}}
            if(!SameSet(Source->CompletedLevels,T.CompletedLevels)||!Snapshot(P,ReadySlot,Witness)||!Embed(*Witness)){return Fail(TEXT("actual settled L32 checkpoint or full witness could not save"));}
            Proof->SetObjectField(TEXT("town_transactions"),Ledger);Proof->SetStringField(TEXT("ready_alias"),ReadySlot);Proof->SetNumberField(TEXT("completed_replays"),1);
            Proof->SetNumberField(TEXT("final_wallet"),T.Quest.GetWalletCopper());Proof->SetBoolField(TEXT("unrelated_worlds_preserved"),true);
            Proof->SetBoolField(TEXT("original_journal_603"),true);Proof->SetBoolField(TEXT("normal_source_L32_arrival"),true);Proof->SetNumberField(TEXT("witness_frame_seconds"),W.GetDeltaSeconds());Stage=3;
            if(!Write(true)){return Fail(TEXT("cannot persist independent integrated preparation witness"));}
            UE_LOG(LogTemp,Display,TEXT("Integrated preparation observer passed: native shortage -> earned Andrew replay -> exact source reward -> automatic Store basket -> original L32 arrival in one process."));return false;
        }
        bool Reload(UWorld& W,ANativeWadPlayer& P,UNativeWadTravelState& T)
        {
            if(!P.HasRestoredWadCheckpoint()){return true;}FString Error;
            if(Stage==0)
            {
                TSharedPtr<FJsonObject> J;bool Passed=false,Complete=false;FString Encoded,SHA,Slot;TArray<uint8> Bytes;
                if(!ReadJson(Path(false),J)||!J->TryGetBoolField(TEXT("passed"),Passed)||!Passed||!J->TryGetBoolField(TEXT("complete"),Complete)||!Complete
                    ||!J->TryGetStringField(TEXT("ready_alias"),Slot)||Slot!=ReadySlot||!J->TryGetStringField(TEXT("snapshot_base64"),Encoded)
                    ||!J->TryGetStringField(TEXT("snapshot_sha1"),SHA)||!FBase64::Decode(Encoded,Bytes)||Hash(Bytes)!=SHA){return Fail(TEXT("one-process journey witness is missing or corrupt"));}
                Source.Reset(Cast<UNativeWadCheckpoint>(UGameplayStatics::LoadGameFromMemory(Bytes)));
                Witness.Reset(Cast<UNativeWadCheckpoint>(UGameplayStatics::LoadGameFromSlot(ReadySlot,0)));
                if(!Source.IsValid()||!Witness.IsValid()||Witness->bTown||Witness->LevelPackage!=TEXT("/Game/Maps/L32")||T.Quest.Active!=6||T.Quest.bShowResult
                    ||P.GetCharacterSlot()!=0||P.GetCharacterClass()!=4||P.GetItemCount(361)!=9||P.GetItemCount(370)!=2||P.GetItemCount(801)<1
                    ||!SameSaved(*Source,*Witness,Error)||!LiveMatches(P,T,*Witness,Error))
                {return Fail(TEXT("saved full alias or independently restored live ownership/worlds differ: ")+Error);}
                Proof->SetStringField(TEXT("journey_snapshot_sha1"),SHA);Proof->SetBoolField(TEXT("saved_active_world_deep_equal"),true);ReloadSimulation=W.GetTimeSeconds();Stage=1;return true;
            }
            if(!P.GetCharacterMovement()->IsMovingOnGround()){return true;}
            TStrongObjectPtr<UNativeWadCheckpoint> Live;
            const double Elapsed=W.GetTimeSeconds()-ReloadSimulation+3*W.GetDeltaSeconds();
            if(Elapsed>1.0||!Snapshot(P,ReloadSlot,Live)||!SameWorlds(*Witness,*Live,Error)
                ||Live->Version!=Witness->Version||Live->bTown||Live->LevelPackage!=Witness->LevelPackage
                ||!Live->Position.Equals(Witness->Position,0.1)||!Live->View.Equals(Witness->View,0.001)
                ||Live->NeedsTime<Witness->NeedsTime-0.0001||Live->NeedsTime>Witness->NeedsTime+Elapsed+0.0001
                ||!FWadQuestProgress::StaticStruct()->CompareScriptStruct(&Witness->Quest,&Live->Quest,0)
                ||!SameSet(Witness->IdentifiedItemTypes,Live->IdentifiedItemTypes)||Witness->bItemIdentificationRecorded!=Live->bItemIdentificationRecorded
                ||!SameOptions(Witness->PlayerOptions,Live->PlayerOptions,Elapsed,false,Error,true)||!LiveMatches(P,T,*Live,Error)
                ||!LiveActiveWorld(Witness->Level,Live->Level,Elapsed,W,Error))
            {return Fail(TEXT("ordinary short reload ticks changed stable state beyond declared source clock/timer/motion bounds: ")+Error);}
            Proof->SetStringField(TEXT("verified_alias"),ReloadSlot);Proof->SetNumberField(TEXT("elapsed_simulation_allowance"),Elapsed);
            Proof->SetBoolField(TEXT("all_stable_options_and_archived_worlds_equal"),true);Proof->SetBoolField(TEXT("no_repeated_reward"),true);
            Proof->SetBoolField(TEXT("rendered"),false);Stage=2;if(!Write(true)){return Fail(TEXT("independent reload JSON could not save"));}
            UE_LOG(LogTemp,Display,TEXT("Integrated preparation independent reload passed: stable player/quest/ownership and archived worlds exact; active source clock, AI movement and timers bounded to normal ticks."));
            UE_LOG(LogTemp,Display,TEXT("Native WAD port review finished"));return false;
        }
        bool Tick()
        {
            if(FPlatformTime::Seconds()-Started>(bReload?180:480)){return Fail(TEXT("bounded integrated preparation review timed out"));}
            UWorld* W=World();auto* PC=W?W->GetFirstPlayerController():nullptr;auto* P=PC?Cast<ANativeWadPlayer>(PC->GetPawn()):nullptr;
            if(!P||!W->GetGameInstance()){return true;}if(P->IsDefeated()){return Fail(TEXT("earned owner was defeated during the declared preparation branch"));}
            auto* T=W->GetGameInstance()->GetSubsystem<UNativeWadTravelState>();if(!T){return Fail(TEXT("actual travel state missing"));}
            return bReload?Reload(*W,*P,*T):Observe(*W,*P,*T);
        }
    };
}

bool StartNativeWadIntegratedPreparationReview(UWorld* World,const FString& Output,bool Reload)
{
    FString UserDir;FParse::Value(FCommandLine::Get(),TEXT("UserDir="),UserDir);FPaths::NormalizeDirectoryName(UserDir);
    const FString Slot=World?World->URL.GetOption(TEXT("WadLoad="),TEXT("")):TEXT("");
    const auto* Context=World&&GEngine?GEngine->GetWorldContextFromWorld(World):nullptr;
    if(!Context||!FPaths::GetCleanFilename(UserDir).StartsWith(TEXT("Loop13-"),ESearchCase::CaseSensitive)
        ||Slot!=(Reload?WadIntegratedPreparationReview::ReadySlot:WadIntegratedPreparationReview::SourceSlot)
        ||(Reload?NativeWadTown::MapNumber(World->RemovePIEPrefix(World->GetMapName()))!=32:!NativeWadTown::FindContent(*World))){return false;}
    auto Review=MakeShared<WadIntegratedPreparationReview::FReview>();Review->Context=Context->ContextHandle;Review->Output=Output;Review->bReload=Reload;
    NativeWadTownLedger::Begin(*World);
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Review](float){return Review->Tick();}));return true;
}

