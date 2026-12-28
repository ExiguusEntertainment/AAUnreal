#pragma once

#include "CoreMinimal.h"
#include "NativeWadCoopTypes.generated.h"

// Owner channel only. Neither the connection credential nor other heroes'
// private state is included in the replicated representation.
USTRUCT()
struct FWadCoopOwnerState
{
    GENERATED_BODY()
    UPROPERTY() FString Options;
    UPROPERTY() FString Runes;
    UPROPERTY() int64 Wallet = 0;
    UPROPERTY() int64 Bank = 0;
    UPROPERTY() int32 Active = INDEX_NONE;
    UPROPERTY() int32 Selected = 0;
    UPROPERTY() int32 Tier = 0;
    UPROPERTY() int32 ResultQuest = INDEX_NONE;
    UPROPERTY() bool bSucceeded = false;
    UPROPERTY() TArray<int32> Pages;
    UPROPERTY() TArray<int32> Identified;
    UPROPERTY() TArray<int32> Resume;
    UPROPERTY() FString Notes;

    bool operator==(const FWadCoopOwnerState& Other) const
    {
        return Options == Other.Options && Runes == Other.Runes && Wallet == Other.Wallet
            && Bank == Other.Bank && Active == Other.Active && Selected == Other.Selected
            && ResultQuest == Other.ResultQuest && bSucceeded == Other.bSucceeded
            && Tier == Other.Tier && Pages == Other.Pages && Identified == Other.Identified
            && Resume == Other.Resume && Notes == Other.Notes;
    }
};

UENUM()
enum class EWadCoopCommand : uint8 { Use, Attack, Revive, Rune, Clear, Cast, Leave };
