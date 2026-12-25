#pragma once
#include "CoreMinimal.h"

class ANativeWadPlayer;
class ANativeWadGuardian;

namespace NativeWadReviewProgress
{
// QA-only immediate stages. Raw health stages can follow typed resolution;
// they describe the same hit at different boundaries and must not be summed.
void RecordTypedDamage(const ANativeWadPlayer& Player,int32 RawDamage,uint8 Mask,
    int32 HealthDamage,int32 ManaDamage,int32 PoisonDamage,int32 ArmorClass,double FlightSeconds,
    const TCHAR* Resolution=TEXT("resolved"));
void RecordEncounterDamage(const ANativeWadPlayer& Player,int32 Damage,int32 HealthBefore,
    int32 ManaBefore,double FlightSeconds);
void RecordDefeat(const ANativeWadPlayer& Player,int32 Damage,double FlightSeconds);

struct FDriver
{
    int32 Stage=0, NamedStage=0, RiverStage=0, NextPoint=0, RouteMap=INDEX_NONE;
    ANativeWadGuardian* Target=nullptr;
    bool bReturning=false, bWalking=false, bBacking=false;
    int32 TrailCount=0, Strafe=0;
    FString HeldKey;
};

// QA-only state owned by one review. An explicit command-line flag is required.
struct FHeartbeat
{
    void Tick(ANativeWadPlayer& Player,const FDriver& Driver,const FString& ReviewOutput);
private:
    double LastPublished=-DBL_MAX, LastProgress=0.0;
    FVector ProgressPosition=FVector::ZeroVector;
    int32 ProgressXP=INDEX_NONE, ProgressTargetHP=INDEX_NONE, CheckpointSequence=0;
    FString ProgressKey, ProgressTarget, RunToken;
    TSet<FString> AttemptedStages;
    struct FCheckpoint
    {
        FString Key, Slot, Path;
        double RealTime=0.0;
        bool bSaved=false, bFileExists=false;
    };
    TArray<FCheckpoint> Checkpoints;
};
}
