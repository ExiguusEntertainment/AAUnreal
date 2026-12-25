#pragma once
#include "CoreMinimal.h"
#include "NativeWadPreparationPolicy.h"

class UWorld;
class ANativeWadPlayer;

namespace NativeWadCampaignPreparation
{
    enum class EState : uint8 { Busy, Ready, ReplayEarlierQuest, Stopped };
    struct FResult
    {
        EState State=EState::Busy;
        NativeWadPreparationPolicy::EDecision Decision=NativeWadPreparationPolicy::EDecision::Invalid;
        FString Reason;
        int64 DeficitCopper=0;
        int64 MissingCostCopper=0;
    };
    // Pure source-catalog projection. Availability and class permission come
    // from the real imported stock/details, never a generated price table.
    struct FItem
    {
        int32 Type=0,Count=0,Price=0,StockTier=INDEX_NONE,WeaponDamage=0;
        bool bPermitted=false,bMelee=false;
    };
    struct FNeed { int32 Type=0,Count=0,Price=0,StockTier=INDEX_NONE; };
    struct FBasket
    {
        TArray<FNeed> Missing;
        int64 CostCopper=0;
        bool bValid=false,bStockAvailable=false,bPrerequisitesReady=false;
        FString Reason;
    };
    AAORIGINAL_API FBasket BuildBasket(int32 TargetQuest,int32 CharacterClass,int32 ShopTier,
        bool HasLavawalkRunes,TConstArrayView<FItem> Items);
    // Original Bank coin-arrow row, largest useful denomination first.
    AAORIGINAL_API int32 WithdrawalRow(int64 Wallet,int64 Bank,int64 MissingCost);

    class AAORIGINAL_API FController
    {
    public:
        FController();
        ~FController();
        FController(const FController&)=delete;
        FController& operator=(const FController&)=delete;
        void Reset(int32 TargetQuest,int32 CompletedReplays=0,
            TOptional<int64> PreviousDeficit=TOptional<int64>(),bool PreviousSucceeded=false);
        FResult Tick(UWorld& World,ANativeWadPlayer& Player);
        FString Describe() const;
    private:
        struct FState;
        TUniquePtr<FState> State;
    };
}
