#pragma once
#include "CoreMinimal.h"
#include "NativeWadCarriedObjectData.h"

class UWorld;
class ANativeWadPlayer;
class FJsonObject;
struct FWadBagPlacement;

// Review-controller policy only. Never revives, reloads, restores ownership or
// changes the world. The caller sends one ordinary Space press/release pair.
namespace NativeWadCampaignRetry
{
    enum class EAction : uint8 { Continue, Wait, PressSpace, RestartSameMap, Stop };
    enum class EProgress : uint8 { FirstDefeat, Advanced, NoProgress };

    struct FIdentity
    {
        UPTRINT World = 0, Pawn = 0;
        int32 Quest = INDEX_NONE, Run = INDEX_NONE, Map = 0, ResumeMap = 0;
        AAORIGINAL_API bool operator==(const FIdentity& Other) const;
    };
    struct FOwnership
    {
        TArray<int32> Items;
        TArray<FWadCarriedObjectData> Objects;
        TArray<int32> Ammo;
        int64 Wallet = 0, Bank = 0;
        int32 Experience = 0;
        AAORIGINAL_API bool operator==(const FOwnership& Other) const;
    };
    struct FObservation
    {
        FIdentity Identity;
        FOwnership Ownership;
        int32 RoutePoint = 0;
        double Now = 0;
        bool bDefeated = false;
        bool bReadyForSpace = false;
        // Explicit caller attestation: the SAME changed map can be navigated
        // from its entrance, including actual death-drop recovery if required.
        // False by default; this is not permission to reset a puzzle or grant gear.
        bool bRecoverySupported = false;
    };
    struct FLimits
    {
        int32 TotalDefeats = 3, DefeatsPerQuest = 3, ConsecutiveNoProgress = 2;
        int32 SpaceAttempts = 4;
        double PauseSeconds = 0.25, SpaceInterval = 0.5, RevivalTimeout = 5.0;
    };
    struct FEvent
    {
        FIdentity Identity;
        FOwnership Before, AfterDefeat;
        int32 RoutePoint = 0, SpaceAttempts = 0;
        EProgress Progress = EProgress::FirstDefeat;
        double DefeatedAt = 0, RevivedAt = -1;
        double RecoveredAt = -1;
        bool bRevived = false, bRecovered = false;
        FOwnership AfterRecovery;
    };
    struct FDecision
    {
        EAction Action = EAction::Continue;
        FString Reason;
    };

    // A conservative audit, not proof of every world pickup's provenance.
    // Actual drops can fail placement and retain ownership, but cannot increase
    // it; source rune types 300..317, bank and XP must survive unchanged.
    AAORIGINAL_API bool ValidateDefeatOwnership(const FOwnership& Before, const FOwnership& After, FString& Error);
    // Account only for source row overflow corroborated by actual new drops.
    AAORIGINAL_API bool ValidateRecoveryObjects(const FEvent& Event, TConstArrayView<FWadBagPlacement> Placements,
        TConstArrayView<FWadCarriedObjectData> Drops, TConstArrayView<FWadCarriedObjectData> Recovered, FString& Error);
    AAORIGINAL_API EProgress ClassifyProgress(int32 PreviousFarthestDefeat, int32 CurrentPoint);

    class AAORIGINAL_API FPolicy
    {
    public:
        explicit FPolicy(const FLimits& InLimits = FLimits());
        FDecision Tick(const FObservation& Observation);
        // Runtime sampling adapter; caller provides the authored current map,
        // run ordinal and route point. Read-only, including travel state.
        FDecision Tick(UWorld& World, ANativeWadPlayer& Player, int32 Map,
            int32 Run, int32 RoutePoint, bool bRecoverySupported, double Now);
        bool MarkRecoveryComplete(const FObservation& Observation, FString& Error);
        bool MarkRecoveryComplete(UWorld& World, ANativeWadPlayer& Player, int32 Map,
            int32 Run, int32 PendingPoint, double Now, FString& Error);
        TSharedRef<FJsonObject> Describe(bool bRecovering) const;
        const TArray<FEvent>& GetEvents() const { return Events; }
        bool IsWaitingForRevival() const { return bWaiting; }
    private:
        FDecision Stop(const FString& Reason);
        FLimits Limits;
        TArray<FEvent> Events;
        TMap<int32, int32> QuestDefeats;
        FObservation LastAlive;
        bool bHaveAlive = false, bWaiting = false, bStopped = false;
        double LastTime = -1, LastSpaceAt = -1;
        int32 FarthestDefeat = INDEX_NONE, NoProgressDefeats = 0;
        FIdentity ProgressIdentity;
        FString StopReason;
    };
    AAORIGINAL_API void Publish(UWorld& World, const FPolicy& Policy, bool bRecovering);
    AAORIGINAL_API TSharedPtr<FJsonObject> CaptureJson(const UWorld& World);
    AAORIGINAL_API bool ValidateJson(const FJsonObject& Report, FString& Error, bool bRequireComplete);
}
