#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "NativeWadGameplayRng.generated.h"

class AActor;
namespace NativeWadGameplayRng { struct FRestoreTransaction; }

USTRUCT()
struct AAORIGINAL_API FWadGameplayRngState
{
    GENERATED_BODY()
    // Version zero means an older checkpoint, never a modern reset request.
    UPROPERTY() int32 Version=0;
    UPROPERTY() int32 RootSeed=0;
    UPROPERTY() TMap<FString,int32> CurrentSeeds;
    bool IsValid() const;
};

UENUM()
enum class EWadGameplayRng : uint8 { Combat,AI,Loot,World,Character };

UCLASS()
class AAORIGINAL_API UNativeWadGameplayRng : public UWorldSubsystem
{
    GENERATED_BODY()
public:
    static constexpr int32 CurrentVersion=1;
    uint32 Draw(EWadGameplayRng Domain,const FString& Owner);
    FWadGameplayRngState Capture();
    // Transactional: rejected payloads cannot alter any stream or root seed.
    bool Restore(const FWadGameplayRngState& State,const FString& LegacyIdentity);
    bool IsAuthoritative() const;
    bool IsRestorePending() const;
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
    static int32 StableSeed(const FString& Identity);
private:
    friend struct NativeWadGameplayRng::FRestoreTransaction;
    void EnsureInitialized();
    FWadGameplayRngState State;
    TMap<FString,FRandomStream> Streams;
    bool bRestoreCompleted=false;
};

namespace NativeWadGameplayRng
{
    AAORIGINAL_API bool HasAuthority(const UObject* Context);
    AAORIGINAL_API bool IsRestorePending(const UObject* Context);
    AAORIGINAL_API FString ActorIdentity(const AActor& Actor);
    AAORIGINAL_API uint32 Draw(const UObject* Context,EWadGameplayRng Domain,const FString& Owner);
    AAORIGINAL_API uint32 Draw(const AActor* Actor,EWadGameplayRng Domain);
    AAORIGINAL_API int32 Range(const AActor* Actor,EWadGameplayRng Domain,int32 Min,int32 Max);
    AAORIGINAL_API int32 Range(const UObject* Context,EWadGameplayRng Domain,const FString& Owner,int32 Min,int32 Max);
    AAORIGINAL_API FWadGameplayRngState Capture(const UObject* Context);
    AAORIGINAL_API bool Restore(const UObject* Context,const FWadGameplayRngState& State,const FString& LegacyIdentity);
    struct AAORIGINAL_API FRestoreTransaction
    {
        FRestoreTransaction(const UObject* Context,const FWadGameplayRngState& Saved,const FString& LegacyIdentity);
        ~FRestoreTransaction();
        bool IsValid() const{return bValid;}
        void Commit(){bCommitted=true;}
    private:
        UNativeWadGameplayRng* Rng=nullptr;FWadGameplayRngState Before;
        bool bWasRestored=false,bValid=false,bCommitted=false;
    };
}
