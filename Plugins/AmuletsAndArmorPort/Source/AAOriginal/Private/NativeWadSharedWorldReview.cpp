#include "NativeWadSharedWorldReview.h"

#if WITH_EDITOR
#include "NativeWadEncounter.h"
#include "NativeWadLevel.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "UObject/UnrealType.h"

namespace
{
    // The actors exist in the map package before any network update. Require
    // their nonzero server state on the client as evidence of a live channel.
    template<typename T>
    int32 CountSharedActors(UWorld& World, bool bHost, const TCHAR* FieldName)
    {
        const auto* State = FindFProperty<FByteProperty>(T::StaticClass(), FieldName);
        if (!State) { return 0; }
        int32 Ready = 0;
        for (TActorIterator<T> It(&World); It; ++It)
        {
            if (!It->IsNetStartupActor()) { continue; }
            if (It->HasAuthority() != bHost || !It->GetIsReplicated() || !It->IsReplicatingMovement()) { return 0; }
            if (bHost || State->GetPropertyValue_InContainer(*It) != 0) { ++Ready; }
        }
        return Ready;
    }
}

bool NativeWadSharedWorldReview::Check(ANativeWadLevel& Level, bool bCreateFixture)
{
    UWorld* World = Level.GetWorld();
    if (!World || !Level.HasActorBegunPlay()) { return false; }
    if (World->RemovePIEPrefix(World->GetMapName()) != TEXT("L30")) { return true; }
    const bool bHost = World->GetNetMode() == NM_ListenServer;
    if (!bHost && World->GetNetMode() != NM_Client) { return false; }
    static TWeakObjectPtr<ANativeWadLevel> Current;
    enum class EProgress { Waiting, Geometry, Actors, Passed };
    static EProgress Progress = EProgress::Waiting;
    if (Current.Get() != &Level) { Current = &Level; Progress = EProgress::Waiting; }
    if (Progress == EProgress::Passed) { return true; }

    // L30 door 147 is authored closed at 32, open at 112. Hold it partway
    // open at a distinctive fractional height. Keep the two changes in place
    // for late joins so the probe needs no clock or filesystem coordination.
    constexpr int32 Door = 147, Approach = 14, Light = 173;
    constexpr float Ceiling = 72.25f;
    FVector2D Heights;
    if (Progress == EProgress::Waiting)
    {
        UE_LOG(LogTemp, Display, TEXT("WAD REVIEW checking L30 host=%d authority=%d replicated=%d mapActor=%d"),
            bHost, Level.HasAuthority(), Level.GetIsReplicated(), Level.IsNetStartupActor());
        Progress = EProgress::Geometry;
    }
    if (Level.HasAuthority() != bHost || !Level.GetIsReplicated() || !Level.IsNetStartupActor()
        || !Level.GetSectorSurfaceHeights(Door, Heights)) { return false; }
    if (bHost && bCreateFixture && (Heights.Y != Ceiling || Level.GetSectorLightLevel(Approach) != Light))
    {
        Level.SetSectorCeilingZ(Door, Ceiling);
        if (!Level.SetSectorLightLevel(Approach, Light)) { return false; }
        Level.ForceNetUpdate();
        if (!Level.GetSectorSurfaceHeights(Door, Heights)) { return false; }
    }
    if (Heights != FVector2D(32, Ceiling) || Level.GetSectorLightLevel(Approach) != Light) { return false; }

    const int32 Pickups = CountSharedActors<ANativeWadPickup>(*World, bHost, TEXT("SharedPresence"));
    const int32 Guardians = CountSharedActors<ANativeWadGuardian>(*World, bHost, TEXT("SharedPose"));
    if (Pickups == 0 || Guardians == 0)
    {
        if (Progress == EProgress::Geometry)
        {
            UE_LOG(LogTemp, Display, TEXT("WAD REVIEW L30 geometry arrived, awaiting pickups=%d guardians=%d"),
                Pickups, Guardians);
            Progress = EProgress::Actors;
        }
        return false;
    }
    Progress = EProgress::Passed;
    UE_LOG(LogTemp, Display, TEXT("WAD REVIEW shared L30 authority=%d door147=%.2f light14=%d pickups=%d guardians=%d"),
        bHost, Heights.Y, Level.GetSectorLightLevel(Approach), Pickups, Guardians);
    return true;
}
#endif
