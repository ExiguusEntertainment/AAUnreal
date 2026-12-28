#include "NativeWadTownLedger.h"
#include "NativeWadTown.h"
#include "NativeWadCheckpoint.h"
#include "NativeWadHudData.h"
#include "NativeWadPlayer.h"
#include "NativeWadCoop.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Json.h"
#include "Misc/Guid.h"

namespace NativeWadTownLedger
{
namespace
{
    constexpr int32 MaxRows=100000;
    struct FLedger
    {
        FString Session;TArray<TSharedPtr<FJsonValue>> Rows;
        int64 WalletDelta=0,BankDelta=0;bool bOverflow=false;
    };
    TMap<TWeakObjectPtr<UGameInstance>,FLedger> Sessions;
    FLedger* Find(const UWorld& World){return Sessions.Find(TWeakObjectPtr<UGameInstance>(World.GetGameInstance()));}
    int64 SalePrice(const FWadInventoryDetails& Item,int32 Type,bool bBank)
    {
        // Native ResaleValue follows original STORE.C merchant permissions.
        if((bBank&&!Item.bBankBuys)||(!bBank&&!Item.bStoreBuys)||(Type>=300&&Type<=317)){return 0;}
        if(Type==60||Type==117){return 1000;}
        const bool Treasure=(Type>=110&&Type<=113)||Type==56||Type==412||Type==413||Type==414||Type==425||Type==433;
        return Treasure?Item.ValueCopper:Item.ValueCopper/3;
    }
    FString Encode(const TSharedRef<FJsonObject>& Value)
    {FString Text;FJsonSerializer::Serialize(Value,TJsonWriterFactory<>::Create(&Text));return Text;}
    TSharedRef<FJsonObject> Clone(const TSharedRef<FJsonObject>& Value)
    {
        TSharedPtr<FJsonObject> Copy;FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Encode(Value)),Copy);
        return Copy.IsValid()?Copy.ToSharedRef():MakeShared<FJsonObject>();
    }
    TSharedRef<FJsonObject> Snapshot(const ANativeWadPlayer& Player)
    {
        auto State=MakeShared<FJsonObject>();
        const auto* Travel=NativeWadCoop::State(Player);
        State->SetNumberField(TEXT("wallet"),Travel?Travel->Quest.GetWalletCopper():-1);
        State->SetNumberField(TEXT("bank"),Travel?Travel->Quest.BankCopper:-1);
        State->SetNumberField(TEXT("tier"),Travel?Travel->Quest.ShopTier:-1);
        State->SetNumberField(TEXT("ready"),Player.GetReadySlot());State->SetNumberField(TEXT("hand"),Player.GetMouseHandSlot());
        State->SetBoolField(TEXT("metadata_valid"),Player.HasValidCarriedObjectData());
        State->SetBoolField(TEXT("identification_recorded"),Player.HasItemIdentificationState());
        TArray<TSharedPtr<FJsonValue>> Objects,Worn,Jewelry,Known;
        for(int32 Slot=0;Slot<Player.GetCarriedItems().Num();++Slot)
        {
            auto Object=MakeShared<FJsonObject>();const auto* Aux=Player.GetCarriedObjectData(Slot);
            Object->SetNumberField(TEXT("type"),Player.GetCarriedItems()[Slot]);
            Object->SetNumberField(TEXT("accessory"),Aux?Aux->AccessoryData:0);
            Object->SetBoolField(TEXT("recorded"),Aux&&Aux->bAccessoryDataRecorded);
            Objects.Add(MakeShared<FJsonValueObject>(Object));
        }
        for(int32 I=0;I<NativeWadRules::EquipmentSlotCount;++I){Worn.Add(MakeShared<FJsonValueNumber>(Player.GetWornSlot(I)));}
        for(int32 I=0;I<NativeWadRules::JewelrySlotCount;++I){Jewelry.Add(MakeShared<FJsonValueNumber>(Player.GetJewelryInventorySlot(I)));}
        TArray<int32> Identified=Player.GetIdentifiedItemTypes().Array();Identified.Sort();
        for(int32 Type:Identified){Known.Add(MakeShared<FJsonValueNumber>(Type));}
        State->SetArrayField(TEXT("objects"),Objects);State->SetArrayField(TEXT("worn"),Worn);
        State->SetArrayField(TEXT("jewelry"),Jewelry);State->SetArrayField(TEXT("identified"),Known);
        return State;
    }
    bool Number(const FJsonObject& Object,const TCHAR* Key,int64& Value,int64 Minimum=0,int64 Maximum=9007199254740991LL)
    {
        double Parsed=0;
        if(!Object.TryGetNumberField(Key,Parsed)||!FMath::IsFinite(Parsed)||Parsed<double(Minimum)||Parsed>double(Maximum)
            ||Parsed!=FMath::FloorToDouble(Parsed)){return false;}
        Value=int64(Parsed);return true;
    }
    bool Same(const TSharedPtr<FJsonValue>& A,const TSharedPtr<FJsonValue>& B)
    {return A.IsValid()&&B.IsValid()&&FJsonValue::CompareEqual(*A,*B);}
    bool StateValid(const FJsonObject& State)
    {
        int64 Wallet=0,Bank=0,Tier=0,Ready=0,Hand=0;bool Valid=false,IdentificationRecorded=false;
        const TArray<TSharedPtr<FJsonValue>>* Objects=nullptr;const TArray<TSharedPtr<FJsonValue>>* Worn=nullptr;
        const TArray<TSharedPtr<FJsonValue>>* Jewelry=nullptr;const TArray<TSharedPtr<FJsonValue>>* Known=nullptr;
        if(!Number(State,TEXT("wallet"),Wallet,0,FWadQuestProgress::WalletLimit)||!Number(State,TEXT("bank"),Bank,0,FWadQuestProgress::WalletLimit)
            ||!Number(State,TEXT("tier"),Tier,0,7)||!State.TryGetBoolField(TEXT("metadata_valid"),Valid)||!Valid
            ||!State.TryGetBoolField(TEXT("identification_recorded"),IdentificationRecorded)
            ||!State.TryGetArrayField(TEXT("objects"),Objects)||Objects->Num()>65536
            ||!Number(State,TEXT("ready"),Ready,-1,Objects->Num()-1)||!Number(State,TEXT("hand"),Hand,-1,Objects->Num()-1)
            ||!State.TryGetArrayField(TEXT("worn"),Worn)||Worn->Num()!=NativeWadRules::EquipmentSlotCount
            ||!State.TryGetArrayField(TEXT("jewelry"),Jewelry)||Jewelry->Num()!=NativeWadRules::JewelrySlotCount
            ||!State.TryGetArrayField(TEXT("identified"),Known)){return false;}
        for(const auto& Value:*Objects)
        {
            const TSharedPtr<FJsonObject>* Object=nullptr;int64 Type=0,Aux=0;bool Recorded=false;
            if(!Value.IsValid()||!Value->TryGetObject(Object)||!Object||!Number(**Object,TEXT("type"),Type,1,MAX_uint16)
                ||!Number(**Object,TEXT("accessory"),Aux,0,MAX_uint16)||!(*Object)->TryGetBoolField(TEXT("recorded"),Recorded)){return false;}
        }
        for(const auto* Slots:{Worn,Jewelry}){for(const auto& Value:*Slots)
        {if(!Value.IsValid()||Value->Type!=EJson::Number||Value->AsNumber()<-1||Value->AsNumber()>=Objects->Num()
            ||Value->AsNumber()!=FMath::FloorToDouble(Value->AsNumber())){return false;}}}
        int32 Previous=-1;for(const auto& Value:*Known)
        {if(!Value.IsValid()||Value->Type!=EJson::Number||Value->AsNumber()<0||Value->AsNumber()>MAX_uint16
            ||Value->AsNumber()!=FMath::FloorToDouble(Value->AsNumber())||Value->AsNumber()<=Previous){return false;}Previous=int32(Value->AsNumber());}
        return true;
    }
}
void Begin(UGameInstance& Instance)
{
    for(auto It=Sessions.CreateIterator();It;++It){if(!It.Key().IsValid()){It.RemoveCurrent();}}
    FLedger Fresh;Fresh.Session=FGuid::NewGuid().ToString(EGuidFormats::DigitsWithHyphens);
    Sessions.Add(TWeakObjectPtr<UGameInstance>(&Instance),MoveTemp(Fresh));
}
void Begin(UWorld& World){if(auto* GI=World.GetGameInstance()){Begin(*GI);}}
bool IsEnabled(const UWorld& World){return Find(World)!=nullptr;}
int32 Revision(const UWorld& World){const auto* Ledger=Find(World);return Ledger?Ledger->Rows.Num():0;}
TSharedRef<FJsonObject> CaptureJson(const UWorld& World)
{
    auto Result=MakeShared<FJsonObject>();const auto* Ledger=Find(World);
    Result->SetNumberField(TEXT("schema"),1);Result->SetBoolField(TEXT("enabled"),Ledger!=nullptr);
    Result->SetStringField(TEXT("session"),Ledger?Ledger->Session:FString());Result->SetBoolField(TEXT("overflowed"),Ledger&&Ledger->bOverflow);
    Result->SetNumberField(TEXT("row_count"),Ledger?Ledger->Rows.Num():0);
    Result->SetNumberField(TEXT("net_wallet_delta"),Ledger?Ledger->WalletDelta:0);Result->SetNumberField(TEXT("net_bank_delta"),Ledger?Ledger->BankDelta:0);
    Result->SetArrayField(TEXT("rows"),Ledger?Ledger->Rows:TArray<TSharedPtr<FJsonValue>>{});
    return Clone(Result);
}
FTransaction::FTransaction(ANativeWadPlayer& InPlayer,const TCHAR* Action,bool bBank,int32 Selection,int64 CoinValue)
{
    if(!InPlayer.GetWorld()){return;}auto* Ledger=Find(*InPlayer.GetWorld());if(!Ledger){return;}
    Player=&InPlayer;Instance=InPlayer.GetWorld()->GetGameInstance();Session=Ledger->Session;Row=MakeShared<FJsonObject>();
    if(Player->GetNetMode()!=NM_Standalone){Row->SetStringField(TEXT("player"),Player->GetCharacterName());}
    const bool Selling=FCString::Strcmp(Action,TEXT("sale"))==0;
    const bool Trade=Selling||FCString::Strcmp(Action,TEXT("purchase"))==0;
    const int32 Type=Trade?(Selling?(Player->GetCarriedItems().IsValidIndex(Selection)?Player->GetCarriedItems()[Selection]:0):FMath::Max(0,Selection)):0;
    const auto* Catalog=Trade?UNativeWadHudData::LoadCatalog():nullptr;
    const auto* Rules=Catalog?Catalog->ItemDetails.Find(Type):nullptr;
    const int64 Price=Rules?(Selling?SalePrice(*Rules,Type,bBank):Rules->ValueCopper):Trade?0:CoinValue;
    Row->SetStringField(TEXT("action"),Action);Row->SetBoolField(TEXT("bank_shop"),bBank);Row->SetNumberField(TEXT("selection"),Selection);
    Row->SetNumberField(TEXT("type"),Type);Row->SetNumberField(TEXT("source_unit_price"),Price);
    Row->SetObjectField(TEXT("before"),Snapshot(*Player));
}
FTransaction::~FTransaction()
{
    if(!Row.IsValid()||!Player){return;}auto* Ledger=Sessions.Find(Instance);if(!Ledger||Ledger->Session!=Session){return;}
    if(Ledger->Rows.Num()>=MaxRows){Ledger->bOverflow=true;return;}
    const auto After=Snapshot(*Player);const auto Before=Row->GetObjectField(TEXT("before"));
    Row->SetObjectField(TEXT("after"),After);Row->SetBoolField(TEXT("accepted"),bAccepted);Row->SetNumberField(TEXT("ordinal"),Ledger->Rows.Num());
    const int32 Type=int32(Row->GetNumberField(TEXT("type")));
    int32 BeforeCount=0;for(const auto& Object:Before->GetArrayField(TEXT("objects")))
    {if(Object->AsObject()->GetNumberField(TEXT("type"))==Type){++BeforeCount;}}
    Row->SetNumberField(TEXT("item_count_before"),BeforeCount);
    Row->SetNumberField(TEXT("item_count_after"),Type>0?Player->GetItemCount(Type):0);
    if(bAccepted)
    {
        Ledger->WalletDelta+=int64(After->GetNumberField(TEXT("wallet")))-int64(Before->GetNumberField(TEXT("wallet")));
        Ledger->BankDelta+=int64(After->GetNumberField(TEXT("bank")))-int64(Before->GetNumberField(TEXT("bank")));
    }
    Ledger->Rows.Add(MakeShared<FJsonValueObject>(Row));
}

bool ValidateJson(const FJsonObject& Proof,FString& Error)
{
    const auto Fail=[&](const TCHAR* Reason){Error=Reason;return false;};
    int64 Schema=0,Count=0,ExpectedWallet=0,ExpectedBank=0;bool Enabled=false,Overflowed=false;FString Session;FGuid Guid;
    const TArray<TSharedPtr<FJsonValue>>* Rows=nullptr;
    if(!Number(Proof,TEXT("schema"),Schema,1,1)||!Proof.TryGetBoolField(TEXT("enabled"),Enabled)||!Enabled
        ||!Proof.TryGetStringField(TEXT("session"),Session)||!FGuid::Parse(Session,Guid)
        ||!Proof.TryGetBoolField(TEXT("overflowed"),Overflowed)||Overflowed
        ||!Number(Proof,TEXT("row_count"),Count,0,MaxRows)||!Proof.TryGetArrayField(TEXT("rows"),Rows)||Count!=Rows->Num()
        ||!Number(Proof,TEXT("net_wallet_delta"),ExpectedWallet,-9007199254740991LL)
        ||!Number(Proof,TEXT("net_bank_delta"),ExpectedBank,-9007199254740991LL)){return Fail(TEXT("invalid or truncated Town transaction ledger"));}
    const auto* Catalog=UNativeWadHudData::LoadCatalog();
    const auto* Town=LoadObject<UNativeWadTownData>(nullptr,TEXT("/Game/Maps/WadTown_Assets/Town/TownData.TownData"));
    if(!Catalog||!Town){return Fail(TEXT("source Town price/stock catalog is unavailable"));}
    int64 WalletSum=0,BankSum=0;
    for(int32 Index=0;Index<Rows->Num();++Index)
    {
        const TSharedPtr<FJsonObject>* Row=nullptr;const TSharedPtr<FJsonObject>* Before=nullptr;const TSharedPtr<FJsonObject>* After=nullptr;
        int64 Ordinal=0,Type=0,Selection=0,Price=0;bool Accepted=false,BankShop=false;FString Action;
        if(!(*Rows)[Index].IsValid()||!(*Rows)[Index]->TryGetObject(Row)||!Row
            ||!Number(**Row,TEXT("ordinal"),Ordinal)||Ordinal!=Index||!Number(**Row,TEXT("type"),Type,0,MAX_int32)
            ||!Number(**Row,TEXT("selection"),Selection,MIN_int32,MAX_int32)||!Number(**Row,TEXT("source_unit_price"),Price,0,FWadQuestProgress::WalletLimit)
            ||!(*Row)->TryGetBoolField(TEXT("accepted"),Accepted)||!(*Row)->TryGetBoolField(TEXT("bank_shop"),BankShop)
            ||!(*Row)->TryGetStringField(TEXT("action"),Action)||!(*Row)->TryGetObjectField(TEXT("before"),Before)||!Before
            ||!(*Row)->TryGetObjectField(TEXT("after"),After)||!After||!StateValid(**Before)||!StateValid(**After))
        {return Fail(TEXT("malformed Town transaction, ordinal or ownership snapshot"));}
        const auto& B=**Before;const auto& A=**After;
        const int64 BW=int64(B.GetNumberField(TEXT("wallet"))),AW=int64(A.GetNumberField(TEXT("wallet")));
        const int64 BB=int64(B.GetNumberField(TEXT("bank"))),AB=int64(A.GetNumberField(TEXT("bank")));
        const auto& OldObjects=B.GetArrayField(TEXT("objects"));const auto& NewObjects=A.GetArrayField(TEXT("objects"));
        int64 CountBefore=0,CountAfter=0;int32 ActualBefore=0,ActualAfter=0;
        for(const auto& Object:OldObjects){if(Object->AsObject()->GetNumberField(TEXT("type"))==Type){++ActualBefore;}}
        for(const auto& Object:NewObjects){if(Object->AsObject()->GetNumberField(TEXT("type"))==Type){++ActualAfter;}}
        if(!Number(**Row,TEXT("item_count_before"),CountBefore,0,65536)||!Number(**Row,TEXT("item_count_after"),CountAfter,0,65536)
            ||CountBefore!=ActualBefore||CountAfter!=ActualAfter){return Fail(TEXT("Town item count differs from owned object witnesses"));}
        const bool Buy=Action==TEXT("purchase"),Sell=Action==TEXT("sale");
        const bool Deposit=Action==TEXT("deposit"),Withdraw=Action==TEXT("withdraw"),Inn=Action==TEXT("inn_room");
        if(!Buy&&!Sell&&!Deposit&&!Withdraw&&!Inn){return Fail(TEXT("unknown Town action"));}
        const auto* Rules=(Buy||Sell)?Catalog->ItemDetails.Find(int32(Type)):nullptr;
        if(Buy||Sell)
        {
            const int64 SourcePrice=Rules?(Sell?SalePrice(*Rules,int32(Type),BankShop):Rules->ValueCopper):0;
            if(Price!=SourcePrice){return Fail(TEXT("Town price differs from original item/merchant rules"));}
        }
        else if(Inn)
        {
            // INNUI.C: commons, small, large and suite prices in copper.
            constexpr int64 Rooms[]={0,200,1000,2000};
            if(BankShop||Type!=0||(Selection>=0&&Selection<4?Price!=Rooms[Selection]:Accepted||Price!=0))
            {return Fail(TEXT("invalid original Inn room or price"));}
        }
        else
        {
            constexpr int64 Coins[]={1000,100,10,1};
            if(!BankShop||Type!=0||Selection<0||Selection>=4||Price!=Coins[Selection]){return Fail(TEXT("invalid original bank denomination"));}
        }
        if(!Accepted)
        {
            if(!FJsonValue::CompareEqual(FJsonValueObject(*Before),FJsonValueObject(*After)))
            {return Fail(TEXT("refused Town action mutated cash or owned object state"));}
            continue;
        }
        if(A.GetNumberField(TEXT("tier"))!=B.GetNumberField(TEXT("tier"))){return Fail(TEXT("trade mutated stock progression"));}
        if(Buy||Sell)
        {
            if(!Rules||AB!=BB||AW-BW!=(Buy?-Price:Price)||(Sell&&Price<=0)
                ||(Buy&&Selection!=Type)||(Sell&&(!OldObjects.IsValidIndex(int32(Selection))
                    ||OldObjects[int32(Selection)]->AsObject()->GetNumberField(TEXT("type"))!=Type)))
            {return Fail(TEXT("accepted trade has invalid source item or cash delta"));}
            if(Buy)
            {
                const auto* Tier=(BankShop?Town->BankStock:Town->StoreStock).Find(int32(Type));
                if(!Tier||B.GetNumberField(TEXT("tier"))<*Tier||NewObjects.Num()!=OldObjects.Num()+1)
                {return Fail(TEXT("purchase used locked stock or did not add one owned item"));}
                const auto New=NewObjects.Last()->AsObject();
                if(New->GetNumberField(TEXT("type"))!=Type||New->GetNumberField(TEXT("accessory"))!=0||New->GetBoolField(TEXT("recorded")))
                {return Fail(TEXT("purchase invented object accessory metadata"));}
            }
            else if(NewObjects.Num()!=OldObjects.Num()-1){return Fail(TEXT("sale did not remove exactly one owned item"));}
            for(int32 I=0;I<NewObjects.Num()-(Buy?1:0);++I)
            {if(!Same(NewObjects[I],OldObjects[Sell&&I>=Selection?I+1:I])){return Fail(TEXT("trade duplicated, reordered or changed retained object metadata"));}}
            const auto ExpectedSlot=[&](int64 Slot){return Sell?(Slot==Selection?int64(INDEX_NONE):Slot>Selection?Slot-1:Slot):Slot;};
            if(A.GetNumberField(TEXT("ready"))!=ExpectedSlot(int64(B.GetNumberField(TEXT("ready"))))
                ||A.GetNumberField(TEXT("hand"))!=(Buy?OldObjects.Num():ExpectedSlot(int64(B.GetNumberField(TEXT("hand")))))
                ||(Buy&&B.GetNumberField(TEXT("hand"))!=double(INDEX_NONE)))
            {return Fail(TEXT("trade corrupted ready or mouse-hand ownership"));}
            for(const TCHAR* Key:{TEXT("worn"),TEXT("jewelry")})
            {
                const auto& OldSlots=B.GetArrayField(Key);const auto& NewSlots=A.GetArrayField(Key);
                for(int32 I=0;I<OldSlots.Num();++I)
                {if(NewSlots[I]->AsNumber()!=ExpectedSlot(int64(OldSlots[I]->AsNumber()))){return Fail(TEXT("trade corrupted equipment ownership"));}}
            }
            TArray<int32> ExpectedKnown;
            const bool BeforeRecorded=B.GetBoolField(TEXT("identification_recorded"));
            if(Buy&&!BeforeRecorded)
            {
                // IdentifyItemType initializes legacy character knowledge from
                // ALL currently carried objects after the purchase appends one.
                for(const auto& Object:NewObjects)
                {ExpectedKnown.AddUnique(int32(Object->AsObject()->GetNumberField(TEXT("type"))));}
            }
            else
            {
                for(const auto& Value:B.GetArrayField(TEXT("identified"))){ExpectedKnown.Add(int32(Value->AsNumber()));}
                if(Buy){ExpectedKnown.AddUnique(int32(Type));}
            }
            ExpectedKnown.Sort();
            if(A.GetBoolField(TEXT("identification_recorded"))!=(Buy||BeforeRecorded))
            {return Fail(TEXT("trade corrupted the source identification initialization state"));}
            const auto& ActualKnown=A.GetArrayField(TEXT("identified"));
            if(ActualKnown.Num()!=ExpectedKnown.Num()){return Fail(TEXT("trade corrupted identification knowledge"));}
            for(int32 I=0;I<ExpectedKnown.Num();++I)
            {if(ActualKnown[I]->AsNumber()!=ExpectedKnown[I]){return Fail(TEXT("trade corrupted identification knowledge"));}}
        }
        else if(Inn)
        {
            if(AW-BW!=-Price||AB!=BB||BW<Price){return Fail(TEXT("Inn payment differs from source room price"));}
            for(const TCHAR* Key:{TEXT("objects"),TEXT("ready"),TEXT("hand"),TEXT("worn"),TEXT("jewelry"),TEXT("identified"),TEXT("identification_recorded")})
            {if(!Same(A.Values.FindRef(Key),B.Values.FindRef(Key))){return Fail(TEXT("Inn payment mutated owned object state"));}}
        }
        else
        {
            const int64 Amount=Deposit?NativeWadRules::CoinDenominationCount(BW,106-2*int32(Selection))*Price:Price;
            if(AW-BW!=(Deposit?-Amount:Amount)||AB-BB!=(Deposit?Amount:-Amount))
            {return Fail(TEXT("bank transfer violates original denomination or conservation"));}
            for(const TCHAR* Key:{TEXT("objects"),TEXT("ready"),TEXT("hand"),TEXT("worn"),TEXT("jewelry"),TEXT("identified"),TEXT("identification_recorded")})
            {if(!Same(A.Values.FindRef(Key),B.Values.FindRef(Key))){return Fail(TEXT("bank transfer mutated owned object state"));}}
        }
        WalletSum+=AW-BW;BankSum+=AB-BB;
    }
    if(WalletSum!=ExpectedWallet||BankSum!=ExpectedBank){return Fail(TEXT("Town aggregate deltas differ from accepted transaction rows"));}
    return true;
}
}
