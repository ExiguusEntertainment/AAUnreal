#pragma once
#include "CoreMinimal.h"
#include "NativeWadBagLayout.h"

namespace NativeWadDeathDrops
{
    struct FRow
    {
        int32 Type=0;
        TArray<int32> Slots;
        TArray<int32> DroppedSlots;
    };
    struct FAmmo { int32 Index=0,Type=0,Quantity=0; };
    struct FCoinPile { int32 Type=0;int64 OriginalCopper=0; };
    struct FPlan
    {
        bool bAcid=false;
        TArray<FRow> Rows;
        TArray<int32> RetainedRuneSlots;
        TArray<int32> RemovedSlots;
        TArray<int32> DroppedSlots;
        TArray<FAmmo> Ammo;
        TArray<FCoinPile> CoinPiles;
    };

    // CLIENT.C ClientDropInventoryItem/ClientDropAll: source inventory ROWS
    // drop at most three copies, then destroy the row. Full packed types and
    // separately equipped/held records never merge. Native per-object auxiliary
    // data remains with the selected first three owners rather than sharing it.
    // This pure expected plan assumes successful placement; the runtime retains
    // a complete row if any of its staged placements fails (native correction).
    inline bool Resolve(TConstArrayView<int32> Types,TConstArrayView<FWadBagPlacement> Placements,
        TConstArrayView<int32> Bolts,int64 Wallet,bool bAcid,FPlan& Output,FString& Error)
    {
        if(Types.Num()!=Placements.Num()||Types.Num()>FWadBagLayout::MaxSlots||Bolts.Num()!=7||Wallet<0)
        {Error=TEXT("Invalid death-drop ownership dimensions or wallet.");return false;}
        FPlan Plan;Plan.bAcid=bAcid;TMap<int32,int32> RowByLeader;
        for(int32 Slot=0;Slot<Types.Num();++Slot)
        {
            const int32 Type=Types[Slot],Leader=Placements[Slot].Leader;
            if(Type<=0||Type>MAX_uint16||Leader<INDEX_NONE||Leader>=Types.Num()
                ||(Leader!=INDEX_NONE&&(Types[Leader]!=Type||Placements[Leader].Leader!=Leader)))
            {Error=TEXT("Invalid full type or inventory row in death-drop ownership.");return false;}
            if(Type>=300&&Type<=317){Plan.RetainedRuneSlots.Add(Slot);continue;}
            const int32 Key=Leader==INDEX_NONE?Slot:Leader;
            int32* Existing=RowByLeader.Find(Key);int32 Row=INDEX_NONE;
            if(Existing){Row=*Existing;}
            else{Row=Plan.Rows.AddDefaulted();Plan.Rows[Row].Type=Type;RowByLeader.Add(Key,Row);}
            auto& Entry=Plan.Rows[Row];Entry.Slots.Add(Slot);Plan.RemovedSlots.Add(Slot);
            if(!bAcid&&Entry.DroppedSlots.Num()<3){Entry.DroppedSlots.Add(Slot);Plan.DroppedSlots.Add(Slot);}
        }
        constexpr int32 Quivers[7]={144,146,147,145,149,150,148};
        for(int32 I=0;I<7;++I)
        {
            if(Bolts[I]<0||Bolts[I]>MAX_uint16){Error=TEXT("Invalid source bolt quantity in death-drop ownership.");return false;}
            if(!bAcid&&Bolts[I]>0){Plan.Ammo.Add({I,Quivers[I],Bolts[I]});}
        }
        constexpr int32 Units[4]={1,10,100,1000};int64 Counts[4]={};
        for(int32 I=3;I>=0;--I){Counts[I]=Wallet/Units[I];Wallet%=Units[I];}
        for(int32 I=0;I<4;++I)
        {if(!bAcid&&Counts[I]>=5){Plan.CoinPiles.Add({101+I*2,Counts[I]*Units[I]});}}
        Output=MoveTemp(Plan);Error.Reset();return true;
    }
}
