#pragma once
#include "CoreMinimal.h"
#include "Engine/HitResult.h"
#include "Engine/EngineTypes.h"

class ANativeWadLevel;
class ANativeWadPlayer;

// Controller-only evidence and decisions. No input dispatch or gameplay writes.
namespace NativeWadRecoveryDoorReview
{
    enum class EAction : uint8 { Continue, Wait, PressE, Stop };
    struct FGuard
    {
        int32 Door = INDEX_NONE, ViewedDoor = INDEX_NONE;
        bool bKnownCrossed = false, bImported = false, bLevelBlock = false, bDoorContact = false;
        double Ceiling = 0, RequiredCeiling = 0, HitDistance = 0;
    };
    AAORIGINAL_API bool CanReopen(const FGuard& Guard);

    // Records A -> authored door -> B only when A and B are different known
    // neighboring samples. Turning back or starting inside a door is insufficient.
    class AAORIGINAL_API FCrossingHistory
    {
    public:
        void Reset();
        void SampleSector(int32 Sector, bool bAuthoredDoor);
        void BreakSegment();
        const TSet<int32>& GetKnownCrossed() const { return Known; }
    private:
        int32 Previous = INDEX_NONE, CandidateDoor = INDEX_NONE, Entry = INDEX_NONE;
        bool bPreviousDoor = false;
        TSet<int32> Known;
    };
    class AAORIGINAL_API FCrossedDoors
    {
    public:
        void Reset();
        void Observe(ANativeWadLevel& Level, const ANativeWadPlayer& Player);
        const TSet<int32>& GetKnownCrossed() const { return History.GetKnownCrossed(); }
    private:
        FCrossingHistory History;
        TWeakObjectPtr<ANativeWadLevel> BoundLevel;
        FVector PreviousPosition = FVector::ZeroVector;
        bool bHavePreviousGround = false;
    };
    struct FRetryState
    {
        TMap<int32, int32> Attempts;
        TMap<int32, double> NextUse;
        TWeakObjectPtr<ANativeWadLevel> BoundLevel;
        double Started = -1, LastTime = -1;
        void Reset() { Attempts.Reset(); NextUse.Reset(); BoundLevel.Reset(); Started = LastTime = -1; }
    };
    struct FResult
    {
        EAction Action = EAction::Continue;
        int32 Door = INDEX_NONE, Attempt = 0, ViewedDoor = INDEX_NONE, ContactSector = INDEX_NONE;
        FVector AimTarget = FVector::ZeroVector;
        FHitResult Hit;
        double Ceiling = 0, RequiredCeiling = 0;
        FString Reason;
    };
    // RemainingTrail starts at the pending breadcrumb (world positions). Uses
    // at most 128 samples and 96 units of recorded arc length; it never substitutes
    // a new movement target. Caller closes inventory BEFORE honoring PressE,
    // stops/aims, then sends ordinary E. Reset retry state at each new revival;
    // retain crossed history only for the original unchanged world.
    AAORIGINAL_API FResult Probe(ANativeWadLevel& Level, ANativeWadPlayer& Player,
        const FVector& ImmediateTarget, TConstArrayView<FVector> RemainingTrail,
        const TSet<int32>& KnownCrossed, FRetryState& State, double Now);
}
