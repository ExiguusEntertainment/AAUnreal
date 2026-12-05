#include "NativeWadQuestReplayCommerceReview.h"
#include "NativeWadPlayer.h"
#include "NativeWadTown.h"
#include "NativeWadCheckpoint.h"
#include "NativeWadHudData.h"
#include "NativeWadPlayerEffects.h"
#include "NativeWadCarriedObjectState.h"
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

namespace WadQuestReplayCommerce
{
    constexpr const TCHAR* ArrivalSlot=TEXT("NativeWadCampaignTown1Review");
    constexpr const TCHAR* BaselineSlot=TEXT("NativeWadQuestReplayBaseline");
    constexpr const TCHAR* ShoppingSlot=TEXT("NativeWadQuestReplayShopping");
    constexpr const TCHAR* ReloadSlot=TEXT("NativeWadQuestReplayShoppingReload");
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
    bool SameOptions(const FString& Before,const FString& After,double Elapsed,bool Shopping,FString& Error)
    {
        const auto A=Tokens(Before),B=Tokens(After);TSet<FString> Keys;
        for(const auto& V:A){Keys.Add(V.Key);}for(const auto& V:B){Keys.Add(V.Key);}
        for(const auto& K:Keys)
        {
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

    struct FReview
    {
        FName Context;FString Output;bool bReload=false;
        int32 Step=0,Frames=0,StorePage=0,StoreCell=0;double Started=FPlatformTime::Seconds(),SimulationStarted=0;
        TArray<FKey> Held;TStrongObjectPtr<UNativeWadCheckpoint> Baseline,Arrival,Witness;
        TArray<int32> OriginalItems;TArray<FWadCarriedObjectData> OriginalData;
        int32 PotionCount=0,ScrollCount=0,OriginalXP=0;int64 Wallet=0;
        TSharedPtr<FJsonObject> Proof=MakeShared<FJsonObject>();
        FString Directory()const{return FPaths::GetPath(Output);}
        FString WitnessPath()const{return Directory()/TEXT("QuestReplay-shopping-witness.json");}
        UWorld* World()const{if(GEngine){for(const auto& W:GEngine->GetWorldContexts()){if(W.ContextHandle==Context){return W.World();}}}return nullptr;}
        void Key(APlayerController& PC,FKey K,EInputEvent E)
        {PC.InputKey(FInputKeyEventArgs(nullptr,IPlatformInputDeviceMapper::Get().GetDefaultInputDevice(),K,E,FPlatformTime::Cycles64()));}
        void Press(APlayerController& PC,FKey K){Key(PC,K,IE_Pressed);Held.Add(K);}
        bool Finish(const FString& Error=FString())
        {
            Proof->SetBoolField(TEXT("passed"),Error.IsEmpty());Proof->SetBoolField(TEXT("complete"),Error.IsEmpty());
            Proof->SetBoolField(TEXT("reload"),bReload);Proof->SetNumberField(TEXT("stage"),Step);Proof->SetStringField(TEXT("error"),Error);
            Proof->SetStringField(TEXT("scope"),TEXT("Earned Andrew quest replay branch: original Store pointer handlers and bag placement, then independent checkpoint reload; not a continuous seven-quest campaign."));
            FString Text;FJsonSerializer::Serialize(Proof.ToSharedRef(),TJsonWriterFactory<>::Create(&Text));
            IFileManager::Get().MakeDirectory(*Directory(),true);
            if(!FFileHelper::SaveStringToFile(Text,*FPaths::ChangeExtension(Output,TEXT("json")))){UE_LOG(LogTemp,Error,TEXT("Quest replay commerce result could not save."));}
            if(Error.IsEmpty()){UE_LOG(LogTemp,Display,TEXT("Quest replay commerce %s passed: actual earned purchases and exact stable ownership/state."),bReload?TEXT("reload"):TEXT("Store"));}
            else{UE_LOG(LogTemp,Error,TEXT("Quest replay commerce review failed at stage %d: %s"),Step,*Error);}
            UE_LOG(LogTemp,Display,TEXT("Native WAD port review finished"));return false;
        }
        bool Click(ANativeWadTownHUD& HUD,APlayerController& PC,FVector2D Point)
        {
            int32 W=0,H=0;PC.GetViewportSize(W,H);const double Scale=FMath::Min(W/320.0,H/200.0);
            if(Scale<=0){return false;}HUD.ClickAction((FVector2D(W,H)-FVector2D(320,200)*Scale)*0.5+Point*Scale);return true;
        }
        bool Stock(ANativeWadTownHUD& HUD,APlayerController& PC,int32 Type,bool& Clicked)
        {
            Clicked=false;const int32 Page=HUD.ServiceStockItemPage(Type);if(Page<0){return false;}
            if(HUD.GetServiceStockPage()<Page){return Click(HUD,PC,{78,129});}
            if(HUD.GetServiceStockPage()>Page){return Click(HUD,PC,{68,129});}
            const FVector2D Point=HUD.ServiceStockItemCenter(Type);if(Point.X<0){return false;}
            Clicked=Click(HUD,PC,Point);return Clicked;
        }
        bool Store(ANativeWadPlayer& P,ANativeWadTownHUD& HUD,APlayerController& PC)
        {
            if(!P.GetMouseHandItem()){return true;}
            if(StorePage>=5){return false;}
            if(P.GetBagPage()!=StorePage){Click(HUD,PC,P.GetBagPage()<StorePage?FVector2D(281,132):FVector2D(271,132));return false;}
            for(int32 Attempt=0;Attempt<8&&StoreCell<48;++Attempt,++StoreCell)
            {
                const FVector2D Point(213+(StoreCell%6)*17+8,16+(StoreCell/6)*14+7);
                if(P.BagItemAt(StorePage,Point)!=INDEX_NONE){continue;}
                Click(HUD,PC,Point);if(!P.GetMouseHandItem()){return true;}
            }
            if(StoreCell>=48){StoreCell=0;++StorePage;}return false;
        }
        bool Capture()
        {
            const bool Rendered=!FParse::Param(FCommandLine::Get(),TEXT("nullrhi"));Proof->SetBoolField(TEXT("rendered"),Rendered);
            if(!Rendered){return true;}
#if WITH_EDITOR
            if((GShaderCompilingManager&&GShaderCompilingManager->IsCompiling())||FAssetCompilingManager::Get().GetNumRemainingAssets()){Frames=0;return false;}
#endif
            if(Frames++==12){IFileManager::Get().Delete(*Output);FScreenshotRequest::RequestScreenshot(Output,true,false);}return Frames>=28&&IFileManager::Get().FileExists(*Output);
        }
        bool ReadJson(const FString& Path,TSharedPtr<FJsonObject>& Json)const
        {FString Text;return FFileHelper::LoadFileToString(Text,*Path)&&FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text),Json)&&Json.IsValid();}
        bool SaveWitness(ANativeWadPlayer& P)
        {
            if(!P.SaveWadCheckpoint(ShoppingSlot)){return false;}
            Witness.Reset(Cast<UNativeWadCheckpoint>(UGameplayStatics::LoadGameFromSlot(ShoppingSlot,0)));
            return Witness.IsValid();
        }
        bool WriteWitness()
        {
            TArray<uint8> Bytes;if(!Witness.IsValid()||!UGameplayStatics::SaveGameToMemory(Witness.Get(),Bytes)){return false;}
            auto Json=MakeShared<FJsonObject>();Json->SetNumberField(TEXT("schema"),1);Json->SetBoolField(TEXT("passed"),true);
            Json->SetStringField(TEXT("slot"),ShoppingSlot);Json->SetStringField(TEXT("snapshot_base64"),FBase64::Encode(Bytes));Json->SetStringField(TEXT("snapshot_sha1"),Hash(Bytes));
            FString Text;FJsonSerializer::Serialize(Json,TJsonWriterFactory<>::Create(&Text));return FFileHelper::SaveStringToFile(Text,*WitnessPath());
        }
        bool Shop(UWorld& W,ANativeWadPlayer& P,UNativeWadTravelState& T,APlayerController& PC,ANativeWadTownHUD& HUD)
        {
            FString Error;
            if(Step==0)
            {
                TSharedPtr<FJsonObject> Journey;bool Passed=false;
                Baseline.Reset(Cast<UNativeWadCheckpoint>(UGameplayStatics::LoadGameFromSlot(BaselineSlot,0)));
                Arrival.Reset(Cast<UNativeWadCheckpoint>(UGameplayStatics::LoadGameFromSlot(ArrivalSlot,0)));
                if(!ReadJson(Directory()/TEXT("QuestReplay-journey.json"),Journey)||!Journey->TryGetBoolField(TEXT("passed"),Passed)||!Passed
                    ||!Baseline.IsValid()||!Arrival.IsValid()||!Arrival->bTown||T.Quest.ResultQuest!=1||!T.Quest.bSucceeded||!T.Quest.bShowResult
                    ||T.Quest.Active!=INDEX_NONE||T.ArrivingFromMap!=0||!LiveMatches(P,T,*Arrival,Error))
                {return Finish(TEXT("actual replay success/baseline is unavailable: ")+Error);}
                const auto Before=Tokens(Baseline->PlayerOptions),Now=Tokens(Arrival->PlayerOptions);
                for(const TCHAR* KeyName:{TEXT("WadNameHex"),TEXT("WadCharacterSlot"),TEXT("WadClass")})
                {if(!Before.Contains(KeyName)||Before.FindRef(KeyName)!=Now.FindRef(KeyName)){return Finish(TEXT("replay changed baseline identity"));}}
                if(Baseline->Quest.BankCopper!=T.Quest.BankCopper||Baseline->Quest.ShopTier!=T.Quest.ShopTier||P.GetMouseHandItem()!=0)
                {return Finish(TEXT("replay changed bank/stock tier or left an owned object held"));}
                const auto* Catalog=UNativeWadHudData::LoadCatalog();const auto* Potion=Catalog?Catalog->ItemDetails.Find(800):nullptr;const auto* Scroll=Catalog?Catalog->ItemDetails.Find(362):nullptr;
                if(!Potion||!Scroll||Potion->ValueCopper!=150||Scroll->ValueCopper!=150||T.Quest.GetWalletCopper()<300)
                {return Finish(TEXT("source supplies or earned purchasing funds unavailable"));}
                OriginalItems=P.GetCarriedItems();for(int32 I=0;I<OriginalItems.Num();++I){OriginalData.Add(*P.GetCarriedObjectData(I));}
                OriginalXP=P.GetExperience();Wallet=T.Quest.GetWalletCopper();PotionCount=P.GetItemCount(800);ScrollCount=P.GetItemCount(362);SimulationStarted=W.GetTimeSeconds();
                Proof->SetBoolField(TEXT("earned_replay_journey_passed"),true);Proof->SetNumberField(TEXT("wallet_before"),Wallet);Proof->SetNumberField(TEXT("xp"),OriginalXP);
                Step=1;return true;
            }
            if(P.GetExperience()!=OriginalXP){return Finish(TEXT("Town dismissal/shopping changed experience"));}
            if(Step==1)
            {
                if(T.Quest.GetWalletCopper()!=Wallet){return Finish(TEXT("result dismissal repeated a gold reward"));}
                if(T.Quest.bShowResult){Press(PC,EKeys::Enter);return true;}
                Proof->SetBoolField(TEXT("result_dismissed_without_extra_reward"),true);Step=2;return true;
            }
            if(Step==2){if(!Click(HUD,PC,{122,24})){return Finish(TEXT("normal Store UI requires a nonzero viewport"));}Step=3;return true;}
            if(Step==3||Step==6)
            {bool Clicked=false;if(!Stock(HUD,PC,Step==3?800:362,Clicked)){return Finish(TEXT("original Store stock control unavailable"));}if(Clicked){++Step;}return true;}
            if(Step==4||Step==7)
            {
                const bool First=Step==4;
                if(P.GetItemCount(800)!=PotionCount+1||P.GetItemCount(362)!=ScrollCount+(First?0:1)
                    ||P.GetMouseHandItem()!=(First?800:362)||T.Quest.GetWalletCopper()!=Wallet-(First?150:300))
                {return Finish(TEXT("normal stock click failed exact price/count/mouse-hand ownership"));}
                StorePage=StoreCell=0;++Step;return true;
            }
            if(Step==5||Step==8)
            {if(Store(P,HUD,PC)){++Step;}else if(StorePage>=5){return Finish(TEXT("purchased object could not be placed in five real bags"));}return true;}
            if(Step==9)
            {
                if(!Capture()){return true;}
                if(!Click(HUD,PC,{200,9})){return Finish(TEXT("original Store close control unavailable"));}Step=10;return true;
            }
            if(Step==10)
            {
                if(P.GetMouseHandItem()!=0||P.GetCarriedItems().Num()!=OriginalItems.Num()+2||P.GetItemCount(800)!=PotionCount+1||P.GetItemCount(362)!=ScrollCount+1)
                {return Finish(TEXT("purchase/stow duplicated or lost an object"));}
                for(int32 I=0;I<OriginalItems.Num();++I)
                {if(P.GetCarriedItems()[I]!=OriginalItems[I]||!P.GetCarriedObjectData(I)||!(*P.GetCarriedObjectData(I)==OriginalData[I])){return Finish(TEXT("old object index/auxiliary data changed"));}}
                for(int32 I=OriginalItems.Num();I<P.GetCarriedItems().Num();++I)
                {const auto* Data=P.GetCarriedObjectData(I);if(!Data||Data->Type!=P.GetCarriedItems()[I]||Data->bAccessoryDataRecorded||Data->AccessoryData!=0){return Finish(TEXT("purchased object received unrelated auxiliary metadata"));}}
                if(P.GetCarriedItems()[OriginalItems.Num()]!=800||P.GetCarriedItems()[OriginalItems.Num()+1]!=362||!SaveWitness(P))
                {return Finish(TEXT("new ownership order or shopping witness save failed"));}
                auto Expected=Arrival->Quest;Expected.bShowResult=false;Expected.SetWalletCopper(Wallet-300);
                TSet<int32> Known=Arrival->IdentifiedItemTypes;Known.Add(800);Known.Add(362);
                if(!FWadQuestProgress::StaticStruct()->CompareScriptStruct(&Expected,&Witness->Quest,0)||!SameWorlds(*Arrival,*Witness,Error)
                    ||!SameOptions(Arrival->PlayerOptions,Witness->PlayerOptions,W.GetTimeSeconds()-SimulationStarted+W.GetDeltaSeconds(),true,Error)
                    ||!SameSet(Known,Witness->IdentifiedItemTypes)||!Witness->bItemIdentificationRecorded
                    ||Arrival->NeedsTime!=Witness->NeedsTime||!LiveMatches(P,T,*Witness,Error))
                {return Finish(TEXT("shopping changed stable state beyond the two purchases: ")+Error);}
                Proof->SetNumberField(TEXT("paid_copper"),300);Proof->SetNumberField(TEXT("wallet_after"),T.Quest.GetWalletCopper());
                Proof->SetBoolField(TEXT("original_store_pointer_and_bag_inputs"),true);Proof->SetBoolField(TEXT("old_auxiliary_equipment_and_worlds_preserved"),true);
                Proof->SetStringField(TEXT("shopping_slot"),ShoppingSlot);
                if(!WriteWitness()){return Finish(TEXT("validated shopping witness could not save"));}return Finish();
            }
            return Finish(TEXT("invalid Store review phase"));
        }
        bool Reload(UWorld& W,ANativeWadPlayer& P,UNativeWadTravelState& T,APlayerController& PC)
        {
            FString Error;
            if(Step==0)
            {
                TSharedPtr<FJsonObject> Json;bool Passed=false;FString Encoded,ExpectedHash;double Schema=0;
                if(!ReadJson(WitnessPath(),Json)||!Json->TryGetBoolField(TEXT("passed"),Passed)||!Passed||!Json->TryGetNumberField(TEXT("schema"),Schema)||Schema!=1
                    ||!Json->TryGetStringField(TEXT("snapshot_base64"),Encoded)||!Json->TryGetStringField(TEXT("snapshot_sha1"),ExpectedHash))
                {return Finish(TEXT("successful shopping witness unavailable"));}
                TArray<uint8> Bytes;if(!FBase64::Decode(Encoded,Bytes)||Hash(Bytes)!=ExpectedHash){return Finish(TEXT("shopping witness corrupted"));}
                Witness.Reset(Cast<UNativeWadCheckpoint>(UGameplayStatics::LoadGameFromMemory(Bytes)));
                Arrival.Reset(Cast<UNativeWadCheckpoint>(UGameplayStatics::LoadGameFromSlot(ShoppingSlot,0)));
                if(!Witness.IsValid()||!Arrival.IsValid()||!Arrival->bTown||Arrival->Quest.bShowResult||Arrival->Quest.ResultQuest!=1||!Arrival->Quest.bSucceeded
                    ||!FWadQuestProgress::StaticStruct()->CompareScriptStruct(&Witness->Quest,&Arrival->Quest,0)||!SameWorlds(*Witness,*Arrival,Error)
                    ||!SameSet(Witness->IdentifiedItemTypes,Arrival->IdentifiedItemTypes)||Witness->bItemIdentificationRecorded!=Arrival->bItemIdentificationRecorded
                    ||Witness->NeedsTime!=Arrival->NeedsTime||!SameOptions(Witness->PlayerOptions,Arrival->PlayerOptions,0,false,Error)||!LiveMatches(P,T,*Arrival,Error))
                {return Finish(TEXT("actual shopping alias/restart mismatch: ")+Error);}
                SimulationStarted=W.GetTimeSeconds();Press(PC,EKeys::Enter);Step=1;return true;
            }
            if(Step==1)
            {
                if(W.GetTimeSeconds()-SimulationStarted<0.25){return true;}
                if(!P.SaveWadCheckpoint(ReloadSlot)){return Finish(TEXT("independent reload could not save its verification alias"));}
                auto* Saved=Cast<UNativeWadCheckpoint>(UGameplayStatics::LoadGameFromSlot(ReloadSlot,0));
                if(!Saved||!FWadQuestProgress::StaticStruct()->CompareScriptStruct(&Arrival->Quest,&Saved->Quest,0)||!SameWorlds(*Arrival,*Saved,Error)
                    ||!SameSet(Arrival->IdentifiedItemTypes,Saved->IdentifiedItemTypes)||Arrival->bItemIdentificationRecorded!=Saved->bItemIdentificationRecorded
                    ||Arrival->NeedsTime!=Saved->NeedsTime||!SameOptions(Arrival->PlayerOptions,Saved->PlayerOptions,W.GetTimeSeconds()-SimulationStarted+W.GetDeltaSeconds(),false,Error)
                    ||!LiveMatches(P,T,*Saved,Error))
                {return Finish(TEXT("normal Enter/ticks repeated a reward or changed saved ownership: ")+Error);}
                Proof->SetBoolField(TEXT("exact_saved_ownership_auxiliary_bags_and_worlds"),true);Proof->SetBoolField(TEXT("no_repeated_reward"),true);Step=2;return true;
            }
            if(Step==2){if(!Capture()){return true;}return Finish();}return Finish(TEXT("invalid reload phase"));
        }
        bool Tick()
        {
            UWorld* W=World();auto* PC=W?W->GetFirstPlayerController():nullptr;auto* P=PC?Cast<ANativeWadPlayer>(PC->GetPawn()):nullptr;
            if(FPlatformTime::Seconds()-Started>300){return Finish(TEXT("bounded five-minute review timed out"));}
            if(!P||!P->HasRestoredWadCheckpoint()){return true;}for(FKey K:Held){Key(*PC,K,IE_Released);}Held.Reset();
            auto* T=W->GetGameInstance()?W->GetGameInstance()->GetSubsystem<UNativeWadTravelState>():nullptr;auto* HUD=PC->GetHUD<ANativeWadTownHUD>();
            if(!T||!HUD||!NativeWadTown::FindContent(*W)||P->IsDefeated()){return Finish(TEXT("actual living Town character unavailable"));}
            return bReload?Reload(*W,*P,*T,*PC):Shop(*W,*P,*T,*PC,*HUD);
        }
    };
}

bool StartNativeWadQuestReplayCommerceReview(UWorld* World,const FString& Output,const FString& Mode)
{
    const bool Reload=Mode==TEXT("questreplayreload"),Shop=Mode==TEXT("questreplayshop");
    FString UserDir;FParse::Value(FCommandLine::Get(),TEXT("UserDir="),UserDir);FPaths::NormalizeDirectoryName(UserDir);
    const FString Slot=World?World->URL.GetOption(TEXT("WadLoad="),TEXT("")):TEXT("");
    if((!Reload&&!Shop)||!World||!World->IsGameWorld()||!NativeWadTown::FindContent(*World)
        ||!FPaths::GetCleanFilename(UserDir).StartsWith(TEXT("Loop13"))||Slot!=(Reload?WadQuestReplayCommerce::ShoppingSlot:WadQuestReplayCommerce::ArrivalSlot))
    {UE_LOG(LogTemp,Error,TEXT("Quest replay commerce needs the declared actual checkpoint in an isolated Loop 13 Town profile."));return false;}
    const auto* Context=GEngine?GEngine->GetWorldContextFromWorld(World):nullptr;if(!Context){return false;}
    auto Review=MakeShared<WadQuestReplayCommerce::FReview>();Review->Context=Context->ContextHandle;Review->Output=Output;Review->bReload=Reload;
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Review](float){return Review->Tick();}));return true;
}
