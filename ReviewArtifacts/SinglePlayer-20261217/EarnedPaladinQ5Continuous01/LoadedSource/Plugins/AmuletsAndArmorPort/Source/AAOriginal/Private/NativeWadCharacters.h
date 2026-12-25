#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "NativeWadCharacters.generated.h"

class ANativeWadPlayer;
class UNativeWadCheckpoint;

USTRUCT()
struct FNativeWadCharacterEntry
{
    GENERATED_BODY()

    UPROPERTY() bool bOccupied = false;
    UPROPERTY() FString Name;
    UPROPERTY() int32 Class = 0;
    // Optional local character-file gate, not a multiplayer credential.
    UPROPERTY() FString PasswordSalt;
    UPROPERTY() FString PasswordHash;
    bool HasPassword() const { return !PasswordHash.IsEmpty(); }
};

UCLASS()
class AAORIGINAL_API UNativeWadCharacterRoster : public USaveGame
{
    GENERATED_BODY()
public:
    UNativeWadCharacterRoster();
    UPROPERTY() int32 Version = 1;
    UPROPERTY() TArray<FNativeWadCharacterEntry> Slots;
};

struct FNativeWadCharacterPreview
{
    FString Name;
    int32 Class = 0;
    int32 Level = 1;
    int32 Experience = 0;
    int32 NextExperience = 2000;
    int32 Health = 0;
    int32 MaxHealth = 0;
    int32 Mana = 0;
    int32 MaxMana = 0;
    TArray<int32> Attributes;
    TArray<int32> CarriedItems;
    int32 ReadySlot = INDEX_NONE;
    TArray<int32> WornSlots;
};

namespace NativeWadCharacters
{
    inline constexpr int32 SlotCount = 5;
    inline constexpr const TCHAR* RosterSlot = TEXT("NativeWadCharacterRoster");
    AAORIGINAL_API bool IsValidSlot(int32 Slot);
    AAORIGINAL_API bool ValidateName(const FString& Name, FString& Error);
    AAORIGINAL_API bool ValidatePassword(const FString& Password, FString& Error);
    AAORIGINAL_API FString CanonicalSlot(int32 Slot);
    AAORIGINAL_API FString LegacySlot();
    AAORIGINAL_API UNativeWadCharacterRoster* LoadRoster(FString& Error);
    // One-time compatibility bridge: copies an existing unnamed checkpoint only
    // before the first roster exists. Never reimports a deliberately deleted slot.
    AAORIGINAL_API bool InitializeRosterFromLegacy(FString& Error);
    AAORIGINAL_API UNativeWadCheckpoint* LoadPreview(int32 Slot, FString& Error);
    AAORIGINAL_API bool ReadPreview(int32 Slot, FNativeWadCharacterPreview& Preview, FString& Error);
    AAORIGINAL_API bool CheckPassword(int32 Slot, const FString& Password, FString& Error);
    AAORIGINAL_API bool ChangePassword(int32 Slot, const FString& OldPassword, const FString& NewPassword, FString& Error);
    AAORIGINAL_API bool Delete(int32 Slot, const FString& Password, bool bConfirmed, FString& Error);
    AAORIGINAL_API bool BeginSlot(ANativeWadPlayer& Player, int32 Slot, const FString& Password, FString& Error);
    // Copies an existing legacy checkpoint into an empty numbered slot; never
    // rewrites or deletes the original legacy save and never creates a new kit.
    AAORIGINAL_API bool AdoptLegacy(int32 Slot, const FString& Name, FString& Error);

    // Checkpoint integration; explicit review saves stay compatible while F5/F9
    // and the canonical full snapshot remain isolated by numeric character slot.
    AAORIGINAL_API FString ResolveCheckpointSlot(const ANativeWadPlayer& Player, const FString& Requested);
    AAORIGINAL_API bool WriteCanonical(const ANativeWadPlayer& Player, UNativeWadCheckpoint& Save, FString& Error);
    AAORIGINAL_API UNativeWadCheckpoint* ReadValidatedCheckpoint(const FString& Slot);
    void RecordCheckpointWrite(const FString& Slot);
#if WITH_DEV_AUTOMATION_TESTS
    class AAORIGINAL_API FScopedTestStorage
    {
    public:
        FScopedTestStorage();
        ~FScopedTestStorage();
    private:
        FString PreviousPrefix;
        TSet<FString> PreviousWrites;
    };
#endif
}
