#include "NativeWadQuestReplayCommerceReview.h"
#include "NativeWadPlayer.h"
#include "NativeWadTown.h"
#include "NativeWadCheckpoint.h"
#include "NativeWadHudData.h"
#include "NativeWadPlayerEffects.h"
#include "NativeWadCarriedObjectState.h"
#include "NativeWadPreparationPolicy.h"
#include "NativeWadLevel.h"
#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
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

namespace WadQuestReplayCommerce
{
    constexpr const TCHAR* ArrivalSlot=TEXT("NativeWadCampaignTown1Review");
    constexpr const TCHAR* BaselineSlot=TEXT("NativeWadQuestReplayBaseline");
    constexpr const TCHAR* ShoppingSlot=TEXT("NativeWadQuestReplayShopping");
    constexpr const TCHAR* ReloadSlot=TEXT("NativeWadQuestReplayShoppingReload");
    constexpr const TCHAR* PreparationInitial=TEXT("NativeWadPreparationInitial");
    constexpr const TCHAR* PreparationPartial=TEXT("NativeWadPreparationPartial");
    constexpr const TCHAR* PreparationShopping=TEXT("NativeWadPreparationShopping");
    constexpr const TCHAR* PreparationReady=TEXT("NativeWadPreparationReadyL32");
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

    struct FReview
    {
        FName Context;FString Output,Mode;bool bReload=false;
        int32 Step=0,Frames=0,StorePage=0,StoreCell=0;double Started=FPlatformTime::Seconds(),SimulationStarted=0;
        TArray<FKey> Held;TStrongObjectPtr<UNativeWadCheckpoint> Baseline,Arrival,Witness;
        TArray<int32> OriginalItems;TArray<FWadCarriedObjectData> OriginalData;
        int32 PotionCount=0,ScrollCount=0,OriginalXP=0;int64 Wallet=0;
        int32 PreparedInvisibility=0,PreparedElectric=0,CompletedReplays=0;
        TStrongObjectPtr<UNativeWadCheckpoint> PreparedTown;
        TStrongObjectPtr<UNativeWadCheckpoint> OriginalReturn;
        TArray<FWadBagPlacement> IncomingPlacements;
        int32 IncomingHeldSlot=INDEX_NONE;
        TSet<int32> RefusedKnowledge;FString RefusedBag,RefusedObjects;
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
            Proof->SetStringField(TEXT("mode"),Mode);
            Proof->SetStringField(TEXT("scope"),Mode.StartsWith(TEXT("preparation"))
                ?TEXT("One earned Lost City Priest branch: actual Town affordability/refusal, bounded earlier Andrew replay, original Store purchases and normal Destruction launch. No field abort or full Destruction completion claimed.")
                :TEXT("Earned Andrew quest replay branch: original Store pointer handlers and bag placement, then independent checkpoint reload; not a continuous seven-quest campaign."));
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
        bool Snapshot(ANativeWadPlayer& P,const TCHAR* Slot,TStrongObjectPtr<UNativeWadCheckpoint>& Target)
        {if(!P.SaveWadCheckpoint(Slot)){return false;}Target.Reset(Cast<UNativeWadCheckpoint>(UGameplayStatics::LoadGameFromSlot(Slot,0)));return Target.IsValid();}
        bool WritePreparationWitness(const TCHAR* File,const TCHAR* Slot,const UNativeWadCheckpoint& Save)
        {
            TArray<uint8> Bytes;if(!UGameplayStatics::SaveGameToMemory(const_cast<UNativeWadCheckpoint*>(&Save),Bytes)){return false;}
            auto Json=MakeShared<FJsonObject>();Json->SetBoolField(TEXT("passed"),true);Json->SetNumberField(TEXT("schema"),1);
            Json->SetStringField(TEXT("slot"),Slot);Json->SetStringField(TEXT("snapshot_base64"),FBase64::Encode(Bytes));Json->SetStringField(TEXT("snapshot_sha1"),Hash(Bytes));
            FString Text;FJsonSerializer::Serialize(Json,TJsonWriterFactory<>::Create(&Text));return FFileHelper::SaveStringToFile(Text,*(Directory()/File));
        }
        bool LoadPreparationWitness(const TCHAR* File,TStrongObjectPtr<UNativeWadCheckpoint>& Target)
        {
            TSharedPtr<FJsonObject> Json;bool Passed=false;FString Encoded,SHA;double Schema=0;
            if(!ReadJson(Directory()/File,Json)||!Json->TryGetBoolField(TEXT("passed"),Passed)||!Passed||!Json->TryGetNumberField(TEXT("schema"),Schema)||Schema!=1
                ||!Json->TryGetStringField(TEXT("snapshot_base64"),Encoded)||!Json->TryGetStringField(TEXT("snapshot_sha1"),SHA)){return false;}
            TArray<uint8> Bytes;if(!FBase64::Decode(Encoded,Bytes)||Hash(Bytes)!=SHA){return false;}
            Target.Reset(Cast<UNativeWadCheckpoint>(UGameplayStatics::LoadGameFromMemory(Bytes)));return Target.IsValid();
        }
        void CapturePreparationOwners(const ANativeWadPlayer& P)
        {
            OriginalItems=P.GetCarriedItems();OriginalData.Reset();for(int32 I=0;I<OriginalItems.Num();++I){OriginalData.Add(*P.GetCarriedObjectData(I));}
            OriginalXP=P.GetExperience();
        }
        bool AppendedOwners(const ANativeWadPlayer& P,TConstArrayView<int32> Added,FString& Error)const
        {
            if(P.GetMouseHandItem()!=0||P.GetCarriedItems().Num()!=OriginalItems.Num()+Added.Num()){Error=TEXT("prepared item count/hand ownership changed");return false;}
            for(int32 I=0;I<OriginalItems.Num();++I)
            {const auto* D=P.GetCarriedObjectData(I);if(P.GetCarriedItems()[I]!=OriginalItems[I]||!D||!(*D==OriginalData[I])){Error=TEXT("original prepared owner/auxiliary data changed");return false;}}
            for(int32 I=0;I<Added.Num();++I)
            {const int32 At=OriginalItems.Num()+I;const auto* D=P.GetCarriedObjectData(At);if(P.GetCarriedItems()[At]!=Added[I]||!D||D->Type!=Added[I]||D->bAccessoryDataRecorded||D->AccessoryData!=0){Error=TEXT("new prepared purchase identity changed");return false;}}
            return true;
        }
        NativeWadPreparationPolicy::FResult PreparationAssessment(const ANativeWadPlayer& P,const UNativeWadTravelState& T,int32 Replays=0)const
        {
            const auto* C=UNativeWadHudData::LoadCatalog();const auto* D=NativeWadTown::FindContent(*P.GetWorld());
            const auto* I=C?C->ItemDetails.Find(361):nullptr;const auto* E=C?C->ItemDetails.Find(370):nullptr;
            bool Melee=false;if(C){for(int32 Type:P.GetCarriedItems()){const auto* R=C->ItemDetails.Find(Type);if(R&&R->HitFrame>0&&R->WeaponDamage>0&&P.CanUseWadItem(Type)){Melee=true;break;}}}
            NativeWadPreparationPolicy::FAssessment A;A.WalletCopper=T.Quest.GetWalletCopper();A.BankCopper=T.Quest.BankCopper;
            A.MissingItemCostCopper=I&&E?int64(FMath::Max(0,9-P.GetItemCount(361)))*I->ValueCopper+int64(FMath::Max(0,2-P.GetItemCount(370)))*E->ValueCopper:0;
            const int32* IT=D?D->StoreStock.Find(361):nullptr;const int32* ET=D?D->StoreStock.Find(370):nullptr;
            A.bRequiredStockAvailable=IT&&ET&&T.Quest.ShopTier>=*IT&&T.Quest.ShopTier>=*ET;
            bool Runes=true;for(int32 Rune=1;Rune<=9;++Rune){Runes&=P.HasRune(Rune);}
            A.bPrerequisitesReady=I&&E&&I->ValueCopper==800&&E->ValueCopper==450&&Melee&&P.GetItemCount(801)>=1
                &&P.GetCharacterClass()==NativeWadRules::PriestClass&&Runes;
            A.CompletedReplays=Replays;A.bPreviousReplaySucceeded=Replays>0;
            return NativeWadPreparationPolicy::Evaluate(A);
        }
        bool PreparationPurchaseState(ANativeWadPlayer& P,UNativeWadTravelState& T,const UNativeWadCheckpoint& Before,const UNativeWadCheckpoint& After,
            int64 Paid,TConstArrayView<int32> Added,UWorld& W,FString& Error)
        {
            auto Expected=Before.Quest;Expected.bShowResult=false;Expected.SetWalletCopper(Before.Quest.GetWalletCopper()-Paid);
            TSet<int32> Known=Before.IdentifiedItemTypes;for(int32 Type:Added){Known.Add(Type);}
            return AppendedOwners(P,Added,Error)&&P.GetExperience()==OriginalXP
                &&FWadQuestProgress::StaticStruct()->CompareScriptStruct(&Expected,&After.Quest,0)&&SameWorlds(Before,After,Error)
                &&SameOptions(Before.PlayerOptions,After.PlayerOptions,W.GetTimeSeconds()-SimulationStarted+W.GetDeltaSeconds(),true,Error)
                &&SameSet(Known,After.IdentifiedItemTypes)&&After.bItemIdentificationRecorded&&Before.NeedsTime==After.NeedsTime&&LiveMatches(P,T,After,Error);
        }
        bool PreparationProbe(UWorld& W,ANativeWadPlayer& P,UNativeWadTravelState& T,APlayerController& PC,ANativeWadTownHUD& HUD)
        {
            using namespace NativeWadPreparationPolicy;FString Error;
            if(Step==0)
            {
                const auto Budget=PreparationAssessment(P,T);
                if(T.Quest.ResultQuest!=5||!T.Quest.bSucceeded||T.Quest.ShopTier!=6||T.Quest.Active!=INDEX_NONE||T.ArrivingFromMap!=0
                    ||P.GetItemCount(361)!=0||P.GetItemCount(370)!=0||P.GetMouseHandItem()!=0||Budget.Decision!=EDecision::ReplayEarlierQuest
                    ||T.Quest.BankCopper!=0||T.Quest.GetWalletCopper()<7650||T.Quest.GetWalletCopper()>=8100||!P.HasValidCarriedObjectData()
                    ||!Snapshot(P,PreparationInitial,Arrival)||!LiveMatches(P,T,*Arrival,Error))
                {return Finish(TEXT("actual earned Lost City baseline cannot support this bounded affordability probe: ")+Error);}
                Wallet=T.Quest.GetWalletCopper();SimulationStarted=W.GetTimeSeconds();CapturePreparationOwners(P);
                Proof->SetNumberField(TEXT("original_cash"),Wallet);Proof->SetNumberField(TEXT("deficit_copper"),Budget.DeficitCopper);
                Proof->SetStringField(TEXT("decision"),TEXT("ReplayEarlierQuest"));Proof->SetStringField(TEXT("initial_slot"),PreparationInitial);Step=1;return true;
            }
            if(P.GetExperience()!=OriginalXP){return Finish(TEXT("Town preparation changed earned experience"));}
            if(Step==1)
            {if(T.Quest.GetWalletCopper()!=Wallet){return Finish(TEXT("Lost City result dismissal repeated its reward"));}if(T.Quest.bShowResult){Press(PC,EKeys::Enter);return true;}Step=2;return true;}
            if(Step==2){if(!Click(HUD,PC,{122,24})){return Finish(TEXT("preparation probe needs normal Store viewport input"));}Step=3;return true;}
            if(Step==3||Step==6)
            {
                const int32 Type=Step==3?361:370;const int64 Price=Type==361?800:450;
                const int32 Before=P.GetItemCount(Type);const int64 Cash=T.Quest.GetWalletCopper();bool Clicked=false;
                if(!Stock(HUD,PC,Type,Clicked)){return Finish(TEXT("required source stock unavailable through Store UI"));}
                if(Clicked)
                {
                    if(P.GetItemCount(Type)!=Before+1||P.GetMouseHandItem()!=Type||T.Quest.GetWalletCopper()!=Cash-Price){return Finish(TEXT("prepared purchase did not charge original price and produce one held object"));}
                    StorePage=StoreCell=0;++Step;
                }
                return true;
            }
            if(Step==4||Step==7)
            {
                if(Store(P,HUD,PC))
                {
                    if(Step==4){++PreparedInvisibility;Step=PreparedInvisibility<9?3:6;}
                    else{PreparedElectric=1;RefusedKnowledge=P.GetIdentifiedItemTypes();RefusedBag=P.GetBagLayout().Encode(P.GetBagItems());Step=8;}
                }
                else if(StorePage>=5){return Finish(TEXT("preparation purchases do not fit the original five bags"));}return true;
            }
            if(Step==8)
            {
                const int32 Count=P.GetCarriedItems().Num();const int64 Cash=T.Quest.GetWalletCopper();bool Clicked=false;
                if(!Stock(HUD,PC,370,Clicked)){return Finish(TEXT("second Electric Attack refusal input unavailable"));}
                if(!Clicked){return true;}
                if(P.GetCarriedItems().Num()!=Count||P.GetItemCount(361)!=9||P.GetItemCount(370)!=1||P.GetMouseHandItem()!=0
                    ||T.Quest.GetWalletCopper()!=Cash||!SameSet(RefusedKnowledge,P.GetIdentifiedItemTypes())||RefusedBag!=P.GetBagLayout().Encode(P.GetBagItems()))
                {return Finish(TEXT("unaffordable Electric Attack purchase changed cash/items/knowledge/bag state"));}
                TArray<int32> Added;Added.Init(361,9);Added.Add(370);
                if(!Snapshot(P,PreparationPartial,Witness)||!PreparationPurchaseState(P,T,*Arrival,*Witness,7650,Added,W,Error))
                {return Finish(TEXT("partial preparation changed unrelated earned state: ")+Error);}
                const auto Budget=PreparationAssessment(P,T);
                if(Budget.Decision!=EDecision::ReplayEarlierQuest||Budget.DeficitCopper!=450-Cash||Cash!=Wallet-7650
                    ||!WritePreparationWitness(TEXT("Preparation-partial-witness.json"),PreparationPartial,*Witness))
                {return Finish(TEXT("actual partial basket does not yield the bounded replay decision"));}
                Proof->SetBoolField(TEXT("atomic_unaffordable_purchase_refused"),true);Proof->SetNumberField(TEXT("partial_cash"),Cash);
                Proof->SetNumberField(TEXT("remaining_cost"),450);Proof->SetNumberField(TEXT("deficit_copper"),Budget.DeficitCopper);
                Proof->SetStringField(TEXT("partial_slot"),PreparationPartial);Step=9;return true;
            }
            if(Step==9){if(!Capture()){return true;}return Finish();}return Finish(TEXT("invalid preparation probe phase"));
        }
        bool PreparationComplete(UWorld& W,ANativeWadPlayer& P,UNativeWadTravelState& T,APlayerController& PC,ANativeWadTownHUD* HUD)
        {
            using namespace NativeWadPreparationPolicy;FString Error;
            if(Step!=23&&!HUD){return Finish(TEXT("preparation completion lost original Town controls"));}
            if(Step==0)
            {
                TSharedPtr<FJsonObject> Journey,Probe;bool Passed=false,ProbePassed=false;double Replays=0;FString Decision;
                Arrival.Reset(Cast<UNativeWadCheckpoint>(UGameplayStatics::LoadGameFromSlot(ArrivalSlot,0)));
                if(!ReadJson(Directory()/TEXT("QuestReplay-journey.json"),Journey)||!Journey->TryGetBoolField(TEXT("passed"),Passed)||!Passed
                    ||!Journey->TryGetNumberField(TEXT("completed_replays"),Replays)||Replays<1||Replays>MaxEarlierQuestReplays||FMath::FloorToInt32(Replays)!=Replays
                    ||!Journey->TryGetStringField(TEXT("preparation_decision"),Decision)||Decision!=TEXT("Ready")
                    ||!ReadJson(Directory()/TEXT("Preparation-probe.json"),Probe)||!Probe->TryGetBoolField(TEXT("passed"),ProbePassed)||!ProbePassed)
                {return Finish(TEXT("successful bounded Andrew funding journey/probe proof unavailable"));}
                if(!LoadPreparationWitness(TEXT("Preparation-partial-witness.json"),Baseline))
                {return Finish(TEXT("partial preparation witness could not be decoded and verified"));}
                if(!Arrival.IsValid()||!Arrival->bTown)
                {return Finish(TEXT("actual Andrew Town return checkpoint unavailable"));}
                if(T.Quest.ResultQuest!=1||!T.Quest.bSucceeded||T.Quest.Active!=INDEX_NONE||T.ArrivingFromMap!=0||P.GetItemCount(361)!=9||P.GetItemCount(370)!=1)
                {return Finish(FString::Printf(TEXT("funding return state differs: result=%d success=%d active=%d arriving=%d invis=%d electric=%d hand=%d"),
                    T.Quest.ResultQuest,T.Quest.bSucceeded,T.Quest.Active,T.ArrivingFromMap,P.GetItemCount(361),P.GetItemCount(370),P.GetMouseHandItem()));}
                if(!LiveMatches(P,T,*Arrival,Error)){return Finish(TEXT("funding return live checkpoint mismatch: ")+Error);}
                const auto B=Tokens(Baseline->PlayerOptions),A=Tokens(Arrival->PlayerOptions);
                for(const TCHAR* K:{TEXT("WadNameHex"),TEXT("WadCharacterSlot"),TEXT("WadClass")})
                {if(!B.Contains(K)||B.FindRef(K)!=A.FindRef(K)){return Finish(TEXT("funding replay switched the earned character"));}}
                CompletedReplays=int32(Replays);const auto Budget=PreparationAssessment(P,T,CompletedReplays);
                if(Budget.Decision!=EDecision::Ready||Baseline->Quest.BankCopper!=T.Quest.BankCopper||Baseline->Quest.ShopTier!=T.Quest.ShopTier)
                {return Finish(TEXT("earned replay funds are not actually Ready under source stock/prerequisites"));}
                Wallet=T.Quest.GetWalletCopper();SimulationStarted=W.GetTimeSeconds();CapturePreparationOwners(P);
                OriginalReturn.Reset(Arrival.Get());IncomingHeldSlot=P.GetMouseHandSlot();IncomingPlacements=P.GetBagLayout().GetPlacements();
                if(IncomingHeldSlot!=INDEX_NONE)
                {
                    const auto* Catalog=UNativeWadHudData::LoadCatalog();
                    const auto* Rules=Catalog?Catalog->ItemDetails.Find(P.GetMouseHandItem()):nullptr;
                    if(!OriginalItems.IsValidIndex(IncomingHeldSlot)||!IncomingPlacements.IsValidIndex(IncomingHeldSlot)
                        ||!Rules||Rules->HitFrame<=0||Rules->WeaponDamage<=0||!P.CanUseWadItem(P.GetMouseHandItem())
                        ||IncomingPlacements[IncomingHeldSlot].Leader!=INDEX_NONE)
                    {return Finish(TEXT("funding return held object is not the saved independent combat weapon"));}
                }
                if(!WritePreparationWitness(TEXT("Preparation-return-before-stow-witness.json"),ArrivalSlot,*OriginalReturn))
                {return Finish(TEXT("raw incoming combat ownership witness could not save"));}
                Proof->SetNumberField(TEXT("incoming_held_slot"),IncomingHeldSlot);Proof->SetNumberField(TEXT("incoming_held_type"),P.GetMouseHandItem());
                Proof->SetStringField(TEXT("decision"),TEXT("Ready"));Proof->SetNumberField(TEXT("completed_replays"),CompletedReplays);
                Proof->SetNumberField(TEXT("cash_after_replay"),Wallet);Step=1;return true;
            }
            if(Step==1)
            {if(P.GetExperience()!=OriginalXP||T.Quest.GetWalletCopper()!=Wallet){return Finish(TEXT("replay result dismissal repeated a reward"));}if(T.Quest.bShowResult){Press(PC,EKeys::Enter);return true;}Step=2;return true;}
            if(Step==2)
            {if(!Click(*HUD,PC,{122,24})){return Finish(TEXT("completion needs normal original Store input"));}StorePage=StoreCell=0;Step=30;return true;}
            if(Step==30)
            {
                if(!Store(P,*HUD,PC))
                {if(StorePage>=5){return Finish(TEXT("returned combat weapon could not be placed through the original Store bag controls"));}return true;}
                if(!AppendedOwners(P,TConstArrayView<int32>(),Error))
                {return Finish(TEXT("combat weapon stow changed owned item identity/auxiliary data: ")+Error);}
                const auto& Placed=P.GetBagLayout().GetPlacements();
                if(Placed.Num()!=IncomingPlacements.Num()){return Finish(TEXT("combat weapon stow changed bag sidecar dimensions"));}
                for(int32 I=0;I<Placed.Num();++I)
                {
                    const auto& Before=IncomingPlacements[I];const auto& Now=Placed[I];
                    if(I==IncomingHeldSlot)
                    {
                        if(Now.Page<0||Now.Page>=FWadBagLayout::SourcePages||Now.X<0||Now.Y<0||Now.Leader!=I||Now.Order!=Before.Order)
                        {return Finish(TEXT("returned combat weapon did not retain its independent source stack order in a real bag"));}
                    }
                    else if(Now.Page!=Before.Page||Now.X!=Before.X||Now.Y!=Before.Y||Now.Leader!=Before.Leader||Now.Order!=Before.Order)
                    {return Finish(TEXT("stowing the returned combat weapon moved another owned bag record"));}
                }
                if(!Snapshot(P,TEXT("NativeWadPreparationPostStow"),Arrival))
                {return Finish(TEXT("post-stow preparation checkpoint could not save"));}
                auto Expected=OriginalReturn->Quest;Expected.bShowResult=false;
                FString ExpectedOptions=OriginalReturn->PlayerOptions;
                if(IncomingHeldSlot!=INDEX_NONE)
                {
                    const FString OldHand=FString::Printf(TEXT("?WadMouseHand=%d"),IncomingHeldSlot);
                    if(ExpectedOptions.ReplaceInline(*OldHand,TEXT("?WadMouseHand=-1"),ESearchCase::CaseSensitive)!=1)
                    {return Finish(TEXT("saved incoming mouse-hand token could not be normalized for the measured stow"));}
                }
                if(!FWadQuestProgress::StaticStruct()->CompareScriptStruct(&Expected,&Arrival->Quest,0)||!SameWorlds(*OriginalReturn,*Arrival,Error)
                    ||!SameSet(OriginalReturn->IdentifiedItemTypes,Arrival->IdentifiedItemTypes)
                    ||OriginalReturn->bItemIdentificationRecorded!=Arrival->bItemIdentificationRecorded||OriginalReturn->NeedsTime!=Arrival->NeedsTime
                    ||!SameOptions(ExpectedOptions,Arrival->PlayerOptions,W.GetTimeSeconds()-SimulationStarted+W.GetDeltaSeconds(),true,Error)
                    ||!LiveMatches(P,T,*Arrival,Error))
                {return Finish(TEXT("combat weapon stow changed equipment, cash, experience or unrelated saved state: ")+Error);}
                Proof->SetBoolField(TEXT("incoming_combat_weapon_stowed_by_normal_bag_clicks"),true);
                Proof->SetBoolField(TEXT("stow_preserved_other_bag_records_and_equipment"),true);
                CapturePreparationOwners(P);SimulationStarted=W.GetTimeSeconds();Step=3;return true;
            }
            if(Step==3)
            {
                bool Clicked=false;if(!Stock(*HUD,PC,370,Clicked)){return Finish(TEXT("remaining Electric Attack stock unavailable"));}
                if(Clicked)
                {if(P.GetItemCount(370)!=2||P.GetItemCount(361)!=9||P.GetMouseHandItem()!=370||T.Quest.GetWalletCopper()!=Wallet-450){return Finish(TEXT("remaining actual purchase cost/ownership wrong"));}StorePage=StoreCell=0;Step=4;}return true;
            }
            if(Step==4)
            {if(Store(P,*HUD,PC)){Step=5;}else if(StorePage>=5){return Finish(TEXT("remaining prepared item cannot fit the five real bags"));}return true;}
            if(Step==5)
            {
                if(!Capture()){return true;}Click(*HUD,PC,{200,9});Step=6;return true;
            }
            if(Step==6)
            {
                const int32 Added[]={370};
                if(!Snapshot(P,PreparationShopping,PreparedTown)||!PreparationPurchaseState(P,T,*Arrival,*PreparedTown,450,Added,W,Error)
                    ||!WritePreparationWitness(TEXT("Preparation-shopping-witness.json"),PreparationShopping,*PreparedTown))
                {return Finish(TEXT("funded Store completion changed earned state: ")+Error);}
                Proof->SetNumberField(TEXT("remaining_purchase_paid"),450);Proof->SetNumberField(TEXT("cash_after_shopping"),T.Quest.GetWalletCopper());
                Frames=0;Step=20;return true;
            }
            if(Step==20)
            {if(T.Quest.Selected!=6){if(++Frames>7){return Finish(TEXT("normal quest selection did not reach Destruction"));}Press(PC,EKeys::Right);return true;}Step=21;return true;}
            if(Step==21){Press(PC,EKeys::LeftAlt);Press(PC,EKeys::Q);Step=22;return true;}
            if(Step==22){Press(PC,EKeys::Enter);Step=23;return true;}
            if(Step==23)
            {
                if(HUD)
                {if(T.Quest.Active==6){Proof->SetBoolField(TEXT("normal_destruction_launch_requested"),true);}return true;}
                if(W.GetMapName().EndsWith(TEXT("L32"))&&T.Quest.Active==6&&P.GetCharacterMovement()->IsMovingOnGround())
                {
                    if(FVector2D::Distance(FVector2D(P.GetActorLocation()),{124,3154})>5.0||P.GetItemCount(361)!=9||P.GetItemCount(370)!=2||P.GetMouseHandItem()!=0
                        ||!Snapshot(P,PreparationReady,Witness))
                    {return Finish(TEXT("normal prepared Destruction arrival lost source spawn or owned supplies"));}
                    auto Expected=PreparedTown->Quest;Expected.Selected=6;Expected.Active=6;Expected.ResumeMaps.Add(6,32);
                    // S32 activity 0 starts with source opcode 65, AddJournalPage 603.
                    // Compare against that exact authored addition, never the observed journal wholesale.
                    auto* ExpectedWorld=NewObject<UNativeWadCheckpoint>();
                    ExpectedWorld->VisitedLevels=PreparedTown->VisitedLevels;ExpectedWorld->CompletedLevels=PreparedTown->CompletedLevels;
                    ExpectedWorld->PlayerNotes=PreparedTown->PlayerNotes;ExpectedWorld->JournalPages=PreparedTown->JournalPages;
                    ExpectedWorld->JournalPages.Add(603,TSoftObjectPtr<UTexture2D>(FSoftObjectPath(TEXT("/Game/Maps/L32_Assets/Journal/T_NOTE0603.T_NOTE0603"))));
                    if(!FWadQuestProgress::StaticStruct()->CompareScriptStruct(&Expected,&Witness->Quest,0)||!SameWorlds(*ExpectedWorld,*Witness,Error)
                        ||!SameSet(PreparedTown->IdentifiedItemTypes,Witness->IdentifiedItemTypes)
                        ||PreparedTown->bItemIdentificationRecorded!=Witness->bItemIdentificationRecorded
                        ||!SameOptions(PreparedTown->PlayerOptions,Witness->PlayerOptions,W.GetTimeSeconds()+W.GetDeltaSeconds(),false,Error,true)
                        ||!LiveMatches(P,T,*Witness,Error)||Witness->bTown||Witness->LevelPackage!=TEXT("/Game/Maps/L32")
                        ||!WritePreparationWitness(TEXT("Preparation-ready-witness.json"),PreparationReady,*Witness))
                    {return Finish(TEXT("actual source arrival changed prepared stable state: ")+Error);}
                    Proof->SetBoolField(TEXT("normal_source_L32_arrival"),true);Proof->SetBoolField(TEXT("authored_arrival_journal_603_verified"),true);Proof->SetBoolField(TEXT("full_destruction_completed"),false);
                    Proof->SetBoolField(TEXT("field_abort_used"),false);Proof->SetStringField(TEXT("ready_slot"),PreparationReady);return Finish();
                }
                return true;
            }
            return Finish(TEXT("invalid preparation completion phase"));
        }
        bool PreparationReload(UWorld& W,ANativeWadPlayer& P,UNativeWadTravelState& T,APlayerController& PC)
        {
            FString Error;
            if(Step==0)
            {
                Arrival.Reset(Cast<UNativeWadCheckpoint>(UGameplayStatics::LoadGameFromSlot(PreparationReady,0)));
                if(!LoadPreparationWitness(TEXT("Preparation-ready-witness.json"),Witness)||!Arrival.IsValid()||Arrival->bTown||Arrival->LevelPackage!=TEXT("/Game/Maps/L32")
                    ||T.Quest.Active!=6||T.Quest.bShowResult||P.GetItemCount(361)!=9||P.GetItemCount(370)!=2
                    ||FVector2D::Distance(FVector2D(P.GetActorLocation()),{124,3154})>5.0
                    ||!FWadQuestProgress::StaticStruct()->CompareScriptStruct(&Witness->Quest,&Arrival->Quest,0)||!SameWorlds(*Witness,*Arrival,Error)
                    ||!FWadLevelCheckpoint::StaticStruct()->CompareScriptStruct(&Witness->Level,&Arrival->Level,0)
                    ||!SameSet(Witness->IdentifiedItemTypes,Arrival->IdentifiedItemTypes)||Witness->bItemIdentificationRecorded!=Arrival->bItemIdentificationRecorded
                    ||Witness->NeedsTime!=Arrival->NeedsTime||!SameOptions(Witness->PlayerOptions,Arrival->PlayerOptions,0,false,Error)||!LiveMatches(P,T,*Arrival,Error))
                {return Finish(TEXT("prepared L32 independent reload differs from validated source arrival: ")+Error);}
                SimulationStarted=W.GetTimeSeconds();Step=1;return true;
            }
            if(Step==1)
            {
                if(!P.GetCharacterMovement()->IsMovingOnGround()){return true;}
                if(!Snapshot(P,TEXT("NativeWadPreparationReloadVerified"),PreparedTown)
                    ||!FWadQuestProgress::StaticStruct()->CompareScriptStruct(&Arrival->Quest,&PreparedTown->Quest,0)||!SameWorlds(*Arrival,*PreparedTown,Error)
                    ||!SameSet(Arrival->IdentifiedItemTypes,PreparedTown->IdentifiedItemTypes)||Arrival->bItemIdentificationRecorded!=PreparedTown->bItemIdentificationRecorded
                    ||!SameOptions(Arrival->PlayerOptions,PreparedTown->PlayerOptions,W.GetTimeSeconds()-SimulationStarted+2*W.GetDeltaSeconds(),false,Error,true)
                    ||!LiveMatches(P,T,*PreparedTown,Error))
                {return Finish(TEXT("ordinary prepared reload ticks changed stable ownership/reward state: ")+Error);}
                Proof->SetBoolField(TEXT("prepared_ownership_and_archived_worlds_restored"),true);Proof->SetBoolField(TEXT("active_snapshot_matches_saved_witness"),true);
                Proof->SetBoolField(TEXT("no_repeated_reward"),true);Frames=0;Step=2;return true;
            }
            if(Step==2){if(!Capture()){return true;}return Finish();}return Finish(TEXT("invalid preparation reload phase"));
        }
        bool Tick()
        {
            UWorld* W=World();auto* PC=W?W->GetFirstPlayerController():nullptr;auto* P=PC?Cast<ANativeWadPlayer>(PC->GetPawn()):nullptr;
            if(FPlatformTime::Seconds()-Started>300){return Finish(TEXT("bounded five-minute review timed out"));}
            if(!P||(!P->HasRestoredWadCheckpoint()&&!(Mode==TEXT("preparationcomplete")&&Step>=23))){return true;}for(FKey K:Held){Key(*PC,K,IE_Released);}Held.Reset();
            auto* T=W->GetGameInstance()?W->GetGameInstance()->GetSubsystem<UNativeWadTravelState>():nullptr;auto* HUD=PC->GetHUD<ANativeWadTownHUD>();
            if(Mode.StartsWith(TEXT("preparation")))
            {
                if(!T||P->IsDefeated()){return Finish(TEXT("preparation lost its living earned owner"));}
                if(Mode==TEXT("preparationreload")){return PreparationReload(*W,*P,*T,*PC);}
                if(Mode==TEXT("preparationcomplete")){return PreparationComplete(*W,*P,*T,*PC,HUD);}
                return HUD&&NativeWadTown::FindContent(*W)?PreparationProbe(*W,*P,*T,*PC,*HUD):Finish(TEXT("preparation probe lost original Town UI"));
            }
            if(!T||!HUD||!NativeWadTown::FindContent(*W)||P->IsDefeated()){return Finish(TEXT("actual living Town character unavailable"));}
            return bReload?Reload(*W,*P,*T,*PC):Shop(*W,*P,*T,*PC,*HUD);
        }
    };
}

bool StartNativeWadQuestReplayCommerceReview(UWorld* World,const FString& Output,const FString& Mode)
{
    const bool Reload=Mode==TEXT("questreplayreload"),Shop=Mode==TEXT("questreplayshop");
    const bool Probe=Mode==TEXT("preparationprobe"),Complete=Mode==TEXT("preparationcomplete"),PreparedReload=Mode==TEXT("preparationreload");
    FString UserDir;FParse::Value(FCommandLine::Get(),TEXT("UserDir="),UserDir);FPaths::NormalizeDirectoryName(UserDir);
    const FString Slot=World?World->URL.GetOption(TEXT("WadLoad="),TEXT("")):TEXT("");
    const TCHAR* ExpectedSlot=Probe?TEXT("NativeWadCampaignTown5Review"):PreparedReload?WadQuestReplayCommerce::PreparationReady:
        Reload?WadQuestReplayCommerce::ShoppingSlot:WadQuestReplayCommerce::ArrivalSlot;
    if((!Reload&&!Shop&&!Probe&&!Complete&&!PreparedReload)||!World||!World->IsGameWorld()
        ||(!PreparedReload&&!NativeWadTown::FindContent(*World))||(PreparedReload&&!World->GetMapName().EndsWith(TEXT("L32")))
        ||!FPaths::GetCleanFilename(UserDir).StartsWith(TEXT("Loop13"))||Slot!=ExpectedSlot)
    {UE_LOG(LogTemp,Error,TEXT("Quest replay/preparation review needs its declared actual checkpoint in an isolated Loop 13 profile."));return false;}
    const auto* Context=GEngine?GEngine->GetWorldContextFromWorld(World):nullptr;if(!Context){return false;}
    auto Review=MakeShared<WadQuestReplayCommerce::FReview>();Review->Context=Context->ContextHandle;Review->Output=Output;Review->Mode=Mode;Review->bReload=Reload||PreparedReload;
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Review](float){return Review->Tick();}));return true;
}
