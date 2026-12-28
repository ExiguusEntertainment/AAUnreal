#include "NativeWadCampaignPreparation.h"
#include "NativeWadPlayer.h"
#include "NativeWadTown.h"
#include "NativeWadCheckpoint.h"
#include "NativeWadHudData.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "InputCoreTypes.h"
#include "InputKeyEventArgs.h"
#include "Json.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "UObject/StrongObjectPtr.h"

namespace NativeWadCampaignPreparation
{
    FBasket BuildBasket(int32 Quest,int32 Class,int32 Tier,bool LavaRunes,TConstArrayView<FItem> Items)
    {
        FBasket B;TMap<int32,const FItem*> ByType;
        if(Quest<1||Quest>6||Class<0||Class>=NativeWadRules::CharacterClassCount||Tier<0)
        {B.Reason=TEXT("invalid target quest, class or stock tier");return B;}
        for(const auto& I:Items)
        {
            if(I.Type<=0||I.Type>MAX_uint16||I.Count<0||I.Price<0||I.StockTier<INDEX_NONE||ByType.Contains(I.Type))
            {B.Reason=TEXT("invalid or duplicate source item projection");return B;}
            ByType.Add(I.Type,&I);
        }
        B.bValid=true;B.bStockAvailable=true;B.bPrerequisitesReady=true;
        const auto Count=[&](int32 Type){const auto* P=ByType.Find(Type);return P?(*P)->Count:0;};
        const auto Need=[&](int32 Type,int32 Quantity)
        {
            const int32 Missing=FMath::Max(0,Quantity-Count(Type));if(!Missing){return;}
            const auto* Found=ByType.Find(Type);
            if(!Found||!(*Found)->bPermitted){B.bPrerequisitesReady=false;B.Reason=FString::Printf(TEXT("required source item %d is missing or class-refused"),Type);return;}
            const auto& I=**Found;B.Missing.Add({Type,Missing,I.Price,I.StockTier});B.CostCopper+=int64(Missing)*I.Price;
            if(I.StockTier==INDEX_NONE||I.StockTier>Tier){B.bStockAvailable=false;B.Reason=FString::Printf(TEXT("required source item %d is locked at stock tier %d"),Type,I.StockTier);}
        };
        if(Quest==6&&(NativeWadRules::SchoolForClass(Class)!=NativeWadRules::ESpellSchool::Cleric||!LavaRunes))
        {B.bPrerequisitesReady=false;B.Reason=TEXT("Destruction controller requires an actual Cleric character with Lavawalk runes 2/1/5");return B;}
        bool OwnedMelee=false;
        for(const auto& I:Items){if(I.Count>0&&I.bPermitted&&I.bMelee&&I.WeaponDamage>0){OwnedMelee=true;break;}}
        if(!OwnedMelee)
        {
            int32 Melee=0;
            for(int32 Type:{201,204,202,200})
            {const auto* I=ByType.Find(Type);if(I&&(*I)->bPermitted&&(*I)->bMelee&&(*I)->WeaponDamage>0){Melee=Type;break;}}
            if(Melee){Need(Melee,1);}else{B.bPrerequisitesReady=false;B.Reason=TEXT("no supported class-permitted source melee weapon");}
        }
        if(Class==NativeWadRules::PaladinClass){Need(246,1);}
        if(Quest==1 && Class==NativeWadRules::PaladinClass && !LavaRunes)
        {
            // Before L20's original fifth rune, the Paladin cannot replace
            // these supplies with the Priest's Rejuvenate/Confuse tactics.
            Need(801,2);Need(358,1);
        }
        else if(Quest==1)
        {
            const int64 Healing=int64(Count(800))+Count(801)+Count(802);
            const int32 Missing=int32(FMath::Max<int64>(0,2-Healing));if(Missing){Need(800,Count(800)+Missing);}
        }
        else{Need(801,Quest==4?20:Quest==2||Quest==5?12:Quest==3?6:1);}
        if(Quest==1&&NativeWadRules::SchoolForClass(Class)==NativeWadRules::ESpellSchool::Cleric)
        {
            // Preserve one affordable dose until the Paladin finds Rune 5;
            // active Clerics carry two for healing and the L60 traversal.
            Need(362,Class==NativeWadRules::PaladinClass&&!LavaRunes?1:2);
        }
        // Elmore spans six maps and its Normal-immune namesake needs the
        // original electric attack counter. Buy only missing permitted stock.
        if(Quest==2||Quest==4||Quest==5)
        {
            // The Paladin's lower natural mana recovery needs a larger paid
            // Temple reserve for the restored wizard waves and timed lift.
            const int32 ManaScrollMinimum=Quest==2?7:Quest==5?6:Class==NativeWadRules::PaladinClass?8:4;
            Need(362,ManaScrollMinimum);
        }
        if(Quest==2){Need(370,1);Need(358,4);}
        // The two short Electric Attack effects can expire before the
        // lower L70 archer hall, whose guards resist ordinary melee.
        if(Quest==6)
        {
            Need(361,Class==NativeWadRules::PaladinClass?14:10);Need(370,6);
            if(Class==NativeWadRules::PaladinClass){Need(813,2);}
        }
        if(B.Reason.IsEmpty()){B.Reason=B.Missing.IsEmpty()?TEXT("source minimum basket already owned"):TEXT("missing source minimum supplies");}
        return B;
    }

    int32 WithdrawalRow(int64 Wallet,int64 Bank,int64 Cost)
    {
        if(Wallet<0||Bank<=0||Cost<=Wallet){return INDEX_NONE;}
        constexpr int64 Coins[]={1000,100,10,1};const int64 Needed=FMath::Min(Bank,Cost-Wallet);
        for(int32 I=0;I<UE_ARRAY_COUNT(Coins);++I){if(Coins[I]<=Needed){return I;}}return INDEX_NONE;
    }

    namespace
    {
        const TCHAR* DecisionName(NativeWadPreparationPolicy::EDecision D)
        {
            using E=NativeWadPreparationPolicy::EDecision;
            switch(D){case E::Ready:return TEXT("Ready");case E::WithdrawBank:return TEXT("WithdrawBank");case E::ReplayEarlierQuest:return TEXT("ReplayEarlierQuest");
                case E::StopStockLocked:return TEXT("StopStockLocked");case E::StopMissingPrerequisite:return TEXT("StopMissingPrerequisite");
                case E::StopNoProgress:return TEXT("StopNoProgress");case E::StopRepeatLimit:return TEXT("StopRepeatLimit");default:return TEXT("Invalid");}
        }
        bool EqualPlacement(const FWadBagPlacement& A,const FWadBagPlacement& B)
        {return A.Page==B.Page&&A.X==B.X&&A.Y==B.Y&&A.Leader==B.Leader&&A.Order==B.Order;}
        template<class T> bool EqualSet(const TSet<T>& A,const TSet<T>& B)
        {if(A.Num()!=B.Num()){return false;}for(const auto& V:A){if(!B.Contains(V)){return false;}}return true;}
    }

    struct FController::FState
    {
        enum class EPhase:uint8{Initialize,DismissResult,OpenStow,StowHeld,Assess,OpenBank,Withdraw,CloseBank,OpenStore,Buy,StowPurchase,CloseStore,Terminal};
        EPhase Phase=EPhase::Initialize;FResult Result;FBasket Basket;
        int32 Target=INDEX_NONE,Replays=0;TOptional<int64> PreviousDeficit;bool PreviousSucceeded=false;
        double Started=FPlatformTime::Seconds();TWeakObjectPtr<UWorld> BoundWorld;
        double NextProgressLog=0;
        TWeakObjectPtr<APlayerController> PulsedController;TOptional<FKey> Pulsed;
        TStrongObjectPtr<UNativeWadCheckpoint> Frozen;
        FString Name;int32 Class=0,Slot=INDEX_NONE,XP=0,Level=0,MaxHP=0,MaxMP=0,Ready=INDEX_NONE,Mouse=INDEX_NONE;
        TArray<int32> Attributes,Worn,Jewelry,Types;TArray<FWadCarriedObjectData> Data;
        TArray<FWadBagPlacement> Placements;TSet<int32> Known;bool bKnowledgeRecorded=false,bResultDismissed=false,bServiceOpen=false;
        int64 Wallet=0,Bank=0,Paid=0,Withdrawn=0;int32 Bought=0,StorePage=0,StoreCell=0,StowingSlot=INDEX_NONE;

        void Release()
        {
            if(Pulsed){if(auto* PC=PulsedController.Get()){PC->InputKey(FInputKeyEventArgs(nullptr,IPlatformInputDeviceMapper::Get().GetDefaultInputDevice(),Pulsed.GetValue(),IE_Released,FPlatformTime::Cycles64()));}}
            Pulsed.Reset();PulsedController.Reset();
        }
        FResult Stop(const FString& Reason)
        {Release();Result.State=EState::Stopped;Result.Reason=Reason;Phase=EPhase::Terminal;return Result;}
        bool Click(ANativeWadTownHUD& HUD,APlayerController& PC,FVector2D Point)
        {
            int32 W=0,H=0;PC.GetViewportSize(W,H);
            if(W<=0||H<=0)
            {
                FString UserDir;FParse::Value(FCommandLine::Get(),TEXT("UserDir="),UserDir);FPaths::NormalizeDirectoryName(UserDir);
                if(!FParse::Param(FCommandLine::Get(),TEXT("nullrhi"))||!FParse::Param(FCommandLine::Get(),TEXT("WadReviewLogicalTownViewport"))
                    ||!FPaths::GetCleanFilename(UserDir).StartsWith(TEXT("Loop13"),ESearchCase::CaseSensitive)){return false;}
                W=640;H=400;
            }
            const double S=FMath::Min(W/320.0,H/200.0);HUD.ClickAction((FVector2D(W,H)-FVector2D(320,200)*S)*0.5+Point*S);return true;
        }
        // Town Hall shares the service close button's coordinates. Clicking
        // there with no service open leaves the character or the whole party.
        bool SelectService(ANativeWadTownHUD& HUD,APlayerController& PC,FVector2D Button)
        {
            if (bServiceOpen && !Click(HUD,PC,{200,9})) { return false; }
            bServiceOpen=Click(HUD,PC,Button);
            return bServiceOpen;
        }
        void Enter(APlayerController& PC)
        {PC.InputKey(FInputKeyEventArgs(nullptr,IPlatformInputDeviceMapper::Get().GetDefaultInputDevice(),EKeys::Enter,IE_Pressed,FPlatformTime::Cycles64()));Pulsed=EKeys::Enter;PulsedController=&PC;}
        bool Invariant(const ANativeWadPlayer& P,const UNativeWadTravelState& T,FString& Error)
        {
            if(P.GetCharacterName()!=Name||P.GetCharacterClass()!=Class||P.GetCharacterSlot()!=Slot||P.GetExperience()!=XP||P.GetCharacterLevel()!=Level
                ||P.GetMaxHealth()!=MaxHP||P.GetMaxMana()!=MaxMP||P.GetReadySlot()!=Ready||P.GetMouseHandSlot()!=Mouse
                ||P.GetCarriedItems()!=Types||P.GetAttributes().Num()!=Attributes.Num()||!P.HasValidCarriedObjectData())
            {Error=TEXT("Town preparation changed character identity, progression or ordered ownership");return false;}
            for(int32 I=0;I<Attributes.Num();++I){if(P.GetAttributes()[I]!=Attributes[I]){Error=TEXT("base attribute changed");return false;}}
            for(int32 I=0;I<Worn.Num();++I){if(P.GetWornSlot(I)!=Worn[I]){Error=TEXT("worn armor changed");return false;}}
            for(int32 I=0;I<Jewelry.Num();++I){if(P.GetJewelryInventorySlot(I)!=Jewelry[I]){Error=TEXT("worn jewelry changed");return false;}}
            for(int32 I=0;I<Data.Num();++I){const auto* D=P.GetCarriedObjectData(I);if(!D||!(*D==Data[I])){Error=TEXT("existing per-object auxiliary metadata changed");return false;}}
            const auto& Current=P.GetBagLayout().GetPlacements();
            if(Current.Num()!=Placements.Num()||!P.GetBagLayout().Validate(P.GetBagItems())){Error=TEXT("source bag state invalid");return false;}
            for(int32 I=0;I<Current.Num();++I){if(!EqualPlacement(Current[I],Placements[I])){Error=TEXT("unexpected bag record movement");return false;}}
            if(!EqualSet(Known,P.GetIdentifiedItemTypes())||P.HasItemIdentificationState()!=bKnowledgeRecorded){Error=TEXT("item knowledge changed outside successful purchases");return false;}
            if(!T.Quest.bShowResult){bResultDismissed=true;}else if(bResultDismissed){Error=TEXT("Town reward bulletin reactivated");return false;}
            auto Expected=Frozen->Quest;Expected.bShowResult=T.Quest.bShowResult;Expected.SetWalletCopper(Wallet);Expected.BankCopper=Bank;
            if(T.ArrivingFromMap!=0||!FWadQuestProgress::StaticStruct()->CompareScriptStruct(&Expected,&T.Quest,0)
                ||!EqualSet(Frozen->CompletedLevels,T.CompletedLevels)||Frozen->VisitedLevels.Num()!=T.VisitedLevels.Num()
                ||Frozen->JournalPages.Num()!=T.JournalPages.Num()||Frozen->PlayerNotes!=T.PlayerNotes)
            {Error=TEXT("quest, bank, stock, completion or journal state changed beyond the measured transaction");return false;}
            for(const auto& Page:Frozen->JournalPages){const auto* Other=T.JournalPages.Find(Page.Key);if(!Other||*Other!=Page.Value){Error=TEXT("journal identity changed");return false;}}
            for(const auto& Map:Frozen->VisitedLevels)
            {const auto* Other=T.VisitedLevels.Find(Map.Key);if(!Other||!FWadLevelCheckpoint::StaticStruct()->CompareScriptStruct(&Map.Value,Other,0)){Error=TEXT("archived world changed during Town preparation");return false;}}
            return true;
        }
        void Project(const ANativeWadPlayer& P,const UNativeWadTravelState& T,const UNativeWadTownData& Town)
        {
            TArray<FItem> Items;if(const auto* C=UNativeWadHudData::LoadCatalog())
            {for(const auto& Row:C->ItemDetails){const auto* Tier=Town.StoreStock.Find(Row.Key);const auto& D=Row.Value;
                Items.Add({Row.Key,P.GetItemCount(Row.Key),D.ValueCopper,Tier?*Tier:INDEX_NONE,D.WeaponDamage,P.CanUseWadItem(Row.Key),D.HitFrame>0&&D.WeaponDamage>0});}}
            Basket=BuildBasket(Target,P.GetCharacterClass(),T.Quest.ShopTier,P.HasRune(2)&&P.HasRune(1)&&P.HasRune(5),Items);
            NativeWadPreparationPolicy::FAssessment A;A.WalletCopper=Wallet;A.BankCopper=Bank;A.MissingItemCostCopper=Basket.CostCopper;
            A.bRequiredStockAvailable=Basket.bStockAvailable;A.bPrerequisitesReady=Basket.bValid&&Basket.bPrerequisitesReady;
            A.CompletedReplays=Replays;A.bPreviousReplaySucceeded=PreviousSucceeded;A.PreviousDeficitCopper=PreviousDeficit;
            const auto D=NativeWadPreparationPolicy::Evaluate(A);Result.Decision=D.Decision;Result.DeficitCopper=D.DeficitCopper;Result.MissingCostCopper=Basket.CostCopper;Result.Reason=Basket.Reason;
        }
        bool Stow(ANativeWadPlayer& P,ANativeWadTownHUD& HUD,APlayerController& PC,FString& Error)
        {
            if(Mouse==INDEX_NONE){return true;}
            if(StowingSlot==INDEX_NONE){StowingSlot=Mouse;StorePage=StoreCell=0;}
            if(StorePage>=FWadBagLayout::SourcePages){Error=TEXT("held object does not fit the five original bags");return false;}
            if(P.GetBagPage()!=StorePage)
            {if(!Click(HUD,PC,P.GetBagPage()<StorePage?FVector2D(281,132):FVector2D(271,132))){Error=TEXT("normal bag page control unavailable");}return false;}
            // The held bitmap can extend into another occupied cell even
            // when the point under the cursor is empty. Check the real
            // placement rule on a copy, then use the normal HUD click.
            auto Items=P.GetBagItems();
            if (!Items.IsValidIndex(StowingSlot)) { Error=TEXT("missing held item"); return false; }
            Items[StowingSlot].bOffPage=false;
            for(int32 N=0;N<8&&StoreCell<48;++N,++StoreCell)
            {
                const FVector2D Point(213+(StoreCell%6)*17+8,16+(StoreCell/6)*14+7);
                const FIntPoint Anchor=FWadBagLayout::Anchor(Point,{213,16},Items[StowingSlot].Bitmap);
                auto Preview=P.GetBagLayout();
                int32 Displaced=INDEX_NONE;
                if (!Preview.Place(StowingSlot,StorePage,Anchor,Items,&Displaced) || Displaced!=INDEX_NONE) { continue; }
                if(!Click(HUD,PC,Point)){Error=TEXT("normal Store bag placement input unavailable");return false;}
                if(P.GetMouseHandSlot()==INDEX_NONE)
                {
                    const auto& Current=P.GetBagLayout().GetPlacements();
                    if(Current.Num()!=Placements.Num()||!Current.IsValidIndex(StowingSlot)||Current[StowingSlot].Leader==INDEX_NONE)
                    {Error=TEXT("stowed object lost its real bag membership");return false;}
                    for(int32 I=0;I<Current.Num();++I)
                    {if(I!=StowingSlot&&!EqualPlacement(Current[I],Placements[I])){Error=TEXT("stowing moved another existing source bag record");return false;}}
                    Placements=Current;Mouse=INDEX_NONE;StowingSlot=INDEX_NONE;return true;
                }
                if(P.GetMouseHandSlot()!=Mouse){Error=TEXT("bag placement swapped an unrelated held owner");return false;}
            }
            if(StoreCell>=48){StoreCell=0;++StorePage;}return false;
        }
        FResult Tick(UWorld& W,ANativeWadPlayer& P)
        {
            Release();if(Phase==EPhase::Terminal){return Result;}
            if(FPlatformTime::Seconds()-Started>300){return Stop(TEXT("bounded Town preparation timed out after five minutes"));}
            auto* PC=P.GetController<APlayerController>();auto* HUD=PC?PC->GetHUD<ANativeWadTownHUD>():nullptr;
            auto* T=W.GetGameInstance()?W.GetGameInstance()->GetSubsystem<UNativeWadTravelState>():nullptr;const auto* Town=NativeWadTown::FindContent(W);
            if(P.GetWorld()!=&W||!Town||!PC||!HUD||!T||P.IsDefeated()){return Stop(TEXT("preparation requires its actual living Town owner"));}
            if(FPlatformTime::Seconds()>=NextProgressLog)
            {
                const int32 Type=Basket.Missing.IsEmpty()?0:Basket.Missing[0].Type;
                UE_LOG(LogTemp,Display,TEXT("Town preparation: quest %d phase %d, wallet %lld, held %d, stock page %d, required type %d page %d."),
                    Target,int32(Phase),T->Quest.GetWalletCopper(),P.GetMouseHandSlot(),HUD->GetServiceStockPage(),Type,
                    Type?HUD->ServiceStockItemPage(Type):INDEX_NONE);
                NextProgressLog=FPlatformTime::Seconds()+10.0;
                const UTexture2D* StorePicture=Town->Pictures.FindRef(TEXT("STORE"));
                const UTexture2D* ArrowPicture=Town->Pictures.FindRef(TEXT("RTARROW"));
                UE_LOG(LogTemp,Display,TEXT("Town input geometry: frontend %s, Store %d x %d, arrow %d x %d, medium widths %d."),
                    *HUD->GetCharacterFrontendPage(),StorePicture?StorePicture->GetSizeX():0,StorePicture?StorePicture->GetSizeY():0,
                    ArrowPicture?ArrowPicture->GetSizeX():0,ArrowPicture?ArrowPicture->GetSizeY():0,Town->Medium.Widths.Num());
            }
            if(Phase==EPhase::Initialize)
            {
                if(T->ArrivingFromMap!=0){Result.Reason=TEXT("waiting for the real Town result");return Result;}
                if(T->Quest.Active!=INDEX_NONE||!P.HasValidCarriedObjectData()||!P.GetBagLayout().Validate(P.GetBagItems())){return Stop(TEXT("preparation initial ownership/quest state is invalid"));}
                BoundWorld=&W;Frozen.Reset(NewObject<UNativeWadCheckpoint>());Frozen->Quest=T->Quest;Frozen->VisitedLevels=T->VisitedLevels;
                Frozen->CompletedLevels=T->CompletedLevels;Frozen->JournalPages=T->JournalPages;Frozen->PlayerNotes=T->PlayerNotes;
                Name=P.GetCharacterName();Class=P.GetCharacterClass();Slot=P.GetCharacterSlot();XP=P.GetExperience();Level=P.GetCharacterLevel();MaxHP=P.GetMaxHealth();MaxMP=P.GetMaxMana();
                Attributes.Append(P.GetAttributes().GetData(),P.GetAttributes().Num());Types=P.GetCarriedItems();Ready=P.GetReadySlot();Mouse=P.GetMouseHandSlot();Placements=P.GetBagLayout().GetPlacements();
                for(int32 I=0;I<Types.Num();++I){const auto* D=P.GetCarriedObjectData(I);if(!D){return Stop(TEXT("source auxiliary entry missing"));}Data.Add(*D);}
                for(int32 I=0;I<NativeWadRules::EquipmentSlotCount;++I){Worn.Add(P.GetWornSlot(I));}for(int32 I=0;I<NativeWadRules::JewelrySlotCount;++I){Jewelry.Add(P.GetJewelryInventorySlot(I));}
                Known=P.GetIdentifiedItemTypes();bKnowledgeRecorded=P.HasItemIdentificationState();Wallet=T->Quest.GetWalletCopper();Bank=T->Quest.BankCopper;bResultDismissed=!T->Quest.bShowResult;
                Phase=EPhase::DismissResult;return Result;
            }
            if(BoundWorld.Get()!=&W){return Stop(TEXT("Town world changed without resetting the preparation controller"));}
            FString Error;if(!Invariant(P,*T,Error)){return Stop(Error);}
            switch(Phase)
            {
            case EPhase::DismissResult:
                if(T->Quest.bShowResult){Enter(*PC);return Result;}
                Phase=Mouse==INDEX_NONE?EPhase::Assess:EPhase::OpenStow;return Result;
            case EPhase::OpenStow:
                if(!SelectService(*HUD,*PC,{122,24})){return Stop(TEXT("original Store input unavailable"));}Phase=EPhase::StowHeld;return Result;
            case EPhase::StowHeld:
            case EPhase::StowPurchase:
                if(Stow(P,*HUD,*PC,Error)){Phase=EPhase::Assess;}else if(!Error.IsEmpty()){return Stop(Error);}return Result;
            case EPhase::Assess:
            {
                Project(P,*T,*Town);using D=NativeWadPreparationPolicy::EDecision;
                if(Result.Decision!=D::Ready&&Result.Decision!=D::WithdrawBank&&Result.Decision!=D::ReplayEarlierQuest)
                {return Stop(FString(DecisionName(Result.Decision))+TEXT(": ")+Basket.Reason);}
                if(Wallet<Basket.CostCopper&&Bank>0){Phase=EPhase::OpenBank;return Result;}
                if(Result.Decision==D::ReplayEarlierQuest)
                {
                    if(bServiceOpen){if(!Click(*HUD,*PC,{200,9})){return Stop(TEXT("original service close unavailable"));}bServiceOpen=false;}
                    Result.State=EState::ReplayEarlierQuest;Result.Reason=TEXT("real source minimum basket exceeds earned purse and bank; no supplies sold");Phase=EPhase::Terminal;return Result;
                }
                if(Basket.Missing.IsEmpty())
                {
                    if(bServiceOpen){if(!Click(*HUD,*PC,{200,9})){return Stop(TEXT("original service close unavailable"));}bServiceOpen=false;}
                    Result.State=EState::Ready;Result.Reason=TEXT("source minimum supplies owned with empty mouse hand and preserved equipment");Phase=EPhase::Terminal;return Result;
                }
                Phase=EPhase::OpenStore;return Result;
            }
            case EPhase::OpenBank:
                if(!SelectService(*HUD,*PC,{168,24})){return Stop(TEXT("original Bank input unavailable"));}Phase=EPhase::Withdraw;return Result;
            case EPhase::Withdraw:
            {
                constexpr int64 Coins[]={1000,100,10,1};const int32 Row=WithdrawalRow(Wallet,Bank,Basket.CostCopper);
                if(Row==INDEX_NONE){Phase=EPhase::CloseBank;return Result;}
                if(!Click(*HUD,*PC,{135.0,36.0+Row*11})){return Stop(TEXT("original Bank withdrawal arrow unavailable"));}
                if(T->Quest.GetWalletCopper()!=Wallet+Coins[Row]||T->Quest.BankCopper!=Bank-Coins[Row]){return Stop(TEXT("Bank withdrawal did not transfer exactly one real source coin denomination"));}
                Wallet+=Coins[Row];Bank-=Coins[Row];Withdrawn+=Coins[Row];return Result;
            }
            case EPhase::CloseBank:
                if(!Click(*HUD,*PC,{200,9})){return Stop(TEXT("original Bank close unavailable"));}bServiceOpen=false;Phase=EPhase::Assess;return Result;
            case EPhase::OpenStore:
                if(!SelectService(*HUD,*PC,{122,24})){return Stop(TEXT("original Store input unavailable"));}Phase=EPhase::Buy;return Result;
            case EPhase::Buy:
            {
                if(Basket.Missing.IsEmpty()){Phase=EPhase::Assess;return Result;}const auto Need=Basket.Missing[0];const int32 Page=HUD->ServiceStockItemPage(Need.Type);
                if(Page==INDEX_NONE){return Stop(TEXT("source-priced required stock has no original Store page"));}
                if(HUD->GetServiceStockPage()!=Page)
                {if(!Click(*HUD,*PC,HUD->GetServiceStockPage()<Page?FVector2D(78,129):FVector2D(68,129))){return Stop(TEXT("original stock page arrow unavailable"));}return Result;}
                const FVector2D Point=HUD->ServiceStockItemCenter(Need.Type);if(Point.X<0||Mouse!=INDEX_NONE||Wallet<Need.Price||!Click(*HUD,*PC,Point)){return Stop(TEXT("original Store purchase input unavailable or insufficient actual cash"));}
                const int32 NewSlot=Types.Num();
                if(P.GetCarriedItems().Num()!=NewSlot+1||P.GetCarriedItems()[NewSlot]!=Need.Type||P.GetMouseHandSlot()!=NewSlot||T->Quest.GetWalletCopper()!=Wallet-Need.Price)
                {return Stop(TEXT("Store purchase did not append exactly one source-priced held owner"));}
                const auto& Current=P.GetBagLayout().GetPlacements();if(Current.Num()!=Placements.Num()+1){return Stop(TEXT("purchase bag sidecar dimensions changed unexpectedly"));}
                for(int32 I=0;I<Placements.Num();++I){if(!EqualPlacement(Current[I],Placements[I])){return Stop(TEXT("purchase moved an existing bag record"));}}
                const auto* NewData=P.GetCarriedObjectData(NewSlot);
                if(!NewData||NewData->Type!=Need.Type||NewData->bAccessoryDataRecorded||NewData->AccessoryData!=0){return Stop(TEXT("purchased owner received unrelated auxiliary data"));}
                Types.Add(Need.Type);Data.Add(*NewData);Placements=Current;Mouse=NewSlot;Wallet-=Need.Price;Paid+=Need.Price;++Bought;Known.Add(Need.Type);bKnowledgeRecorded=true;
                Phase=EPhase::StowPurchase;return Result;
            }
            default:return Stop(TEXT("invalid Town preparation phase"));
            }
        }
    };

    FController::FController():State(MakeUnique<FState>()){}
    FController::~FController(){State->Release();}
    void FController::Reset(int32 Target,int32 Replays,TOptional<int64> Deficit,bool Succeeded)
    {State->Release();State=MakeUnique<FState>();State->Target=Target;State->Replays=Replays;State->PreviousDeficit=Deficit;State->PreviousSucceeded=Succeeded;}
    FResult FController::Tick(UWorld& W,ANativeWadPlayer& P){return State->Tick(W,P);}
    FString FController::Describe()const
    {
        const auto& S=*State;auto J=MakeShared<FJsonObject>();J->SetNumberField(TEXT("target_quest"),S.Target);J->SetNumberField(TEXT("completed_replays"),S.Replays);
        J->SetStringField(TEXT("decision"),DecisionName(S.Result.Decision));J->SetStringField(TEXT("reason"),S.Result.Reason);J->SetNumberField(TEXT("state"),int32(S.Result.State));
        J->SetNumberField(TEXT("wallet_copper"),S.Wallet);J->SetNumberField(TEXT("bank_copper"),S.Bank);J->SetNumberField(TEXT("missing_cost_copper"),S.Result.MissingCostCopper);
        J->SetNumberField(TEXT("deficit_copper"),S.Result.DeficitCopper);J->SetNumberField(TEXT("paid_copper"),S.Paid);J->SetNumberField(TEXT("withdrawn_copper"),S.Withdrawn);J->SetNumberField(TEXT("items_bought"),S.Bought);
        J->SetStringField(TEXT("healing_minima"),TEXT("quest 1: 2 basic-or-better; quest 2: 12 Greater, 7 mana scrolls, 1 electric attack scroll and 4 Armor scrolls; quest 3: 6 Greater; quest 4: 20 Greater and 8 mana scrolls for Paladin, 4 for other classes; quest 5: 12 Greater and 6 mana scrolls; quest 6: 1 Greater, 14 invisibility scrolls and 2 Lava Walking potions for Paladin, 10 invisibility scrolls for other classes, and 6 electric attack scrolls"));
        TArray<TSharedPtr<FJsonValue>> Rows;for(const auto& N:S.Basket.Missing){auto R=MakeShared<FJsonObject>();R->SetNumberField(TEXT("type"),N.Type);R->SetNumberField(TEXT("missing"),N.Count);R->SetNumberField(TEXT("unit_price"),N.Price);R->SetNumberField(TEXT("stock_tier"),N.StockTier);Rows.Add(MakeShared<FJsonValueObject>(R));}
        J->SetArrayField(TEXT("missing_items"),Rows);FString Text;FJsonSerializer::Serialize(J,TJsonWriterFactory<>::Create(&Text));return Text;
    }
}
