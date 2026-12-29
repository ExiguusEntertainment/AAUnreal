#pragma once
#include "CoreMinimal.h"
#include "Engine/EngineBaseTypes.h"
#include "NativeWadCoopTypes.h"
#include "GameFramework/SaveGame.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "NativeWadCoop.generated.h"

struct FCollisionQueryParams;
class UNetDriver;
class ANativeWadPlayer;
class UNativeWadTravelState;
class UNativeWadCheckpoint;

namespace NativeWadCoop
{
    AAORIGINAL_API bool ValidateName(const FString& Name);
    AAORIGINAL_API bool ValidateAddress(const FString& Address);
    AAORIGINAL_API bool Host(ANativeWadPlayer& Player, const FString& Name, int32 ClassIndex, FString& Error);
    AAORIGINAL_API bool Join(ANativeWadPlayer& Player, const FString& Address, const FString& Name, int32 ClassIndex, FString& Error);
    bool JoinOnline(ANativeWadPlayer& Player,const FString& Route,const FString& Name,int32 ClassIndex,FString& Error);
    AAORIGINAL_API void Leave(ANativeWadPlayer& Player);
    AAORIGINAL_API FString LastError(const UObject* Context);
    AAORIGINAL_API UNativeWadTravelState* State(const ANativeWadPlayer& Player);
    void Chat(ANativeWadPlayer& Player, const FString& Text, int32 Phrase);
    bool Save(const ANativeWadPlayer& Player);
    bool Travel(ANativeWadPlayer& Player, const FString& Package);
    void BeforeReturn(ANativeWadPlayer& Player);
    bool CompleteQuest(ANativeWadPlayer& Player, int32 Item, bool bKeep);
    void AwardParty(ANativeWadPlayer& Player, int32 Gold, int32 XP);
    UNativeWadCheckpoint* PendingSave(const ANativeWadPlayer& Player);
    // A party member at a shared spawn must not shield a switch or loot.
    void IgnorePartyForInteraction(UWorld* World, FCollisionQueryParams& Query);
    void ReviewTick(ANativeWadPlayer& Player);
}

USTRUCT()
struct FWadCoopMember
{
    GENERATED_BODY()
    UPROPERTY() FGuid Key;
    UPROPERTY() FWadCoopOwnerState State;
    UPROPERTY() int32 PendingGold = 0;
    UPROPERTY() int32 PendingXP = 0;
    UPROPERTY() bool bTravelling = false;
    UPROPERTY() FVector Position = FVector::ZeroVector;
    UPROPERTY() FRotator Rotation = FRotator::ZeroRotator;
    UPROPERTY() FString Map;
    UPROPERTY() double NeedsTime = 0;
};

UCLASS()
class UNativeWadCoopSave : public USaveGame
{
    GENERATED_BODY()
public:
    UPROPERTY() int32 Version = 0;
    UPROPERTY() FString Leader;
    UPROPERTY() TArray<uint8> World;
    UPROPERTY() TMap<FString, FWadCoopMember> Members;
};

UCLASS()
class UNativeWadCoopSession : public UGameInstanceSubsystem
{
    GENERATED_BODY()
public:
    void Initialize(FSubsystemCollectionBase& Collection) override;
    void Deinitialize() override;
    void ClearLocal();
    void Failure(UWorld* World, UNetDriver* Driver, ENetworkFailure::Type Type, const FString& Detail);
    void TravelFailure(UWorld* World, ETravelFailure::Type Type, const FString& Detail);
    UPROPERTY(Transient) TObjectPtr<UNativeWadCoopSave> Campaign;
    UPROPERTY(Transient) TObjectPtr<UNativeWadCheckpoint> Resume;
    TSharedPtr<struct FWadOnlineParty> Online;
    FString Hero, Error, Slot;
    FGuid ClientKey;
    int32 HeroClass = 0;
    bool bConnecting = false;
    bool bDeparting = false;
    bool bLeaving = false;
    FString ObjectiveHolder;
    int32 Objective = 0;
    TWeakObjectPtr<ANativeWadPlayer> Leader;
    double Started = 0.;
    TOptional<float> PreviousDilation;
};

namespace NativeWadCoop { bool WaitingForParty(const UWorld* World); }
