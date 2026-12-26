#pragma once
#include "CoreMinimal.h"
class ANativeWadLevel;
class ANativeWadPlayer;
class FJsonObject;
namespace NativeWadRecoveryCollapseReview
{
    enum class EPhase:uint8 { None, Descent, Rejoin, Complete, Rejected };
    struct FAnchorProbe
    {
        int32 Index=INDEX_NONE,Sector=INDEX_NONE;
        FVector Position=FVector::ZeroVector;
        double Floor=0,ExpectedZ=0;
        bool HeightMatches=false,Footprint=false;
    };
    struct FState
    {
        EPhase Phase=EPhase::None;
        int32 RetiredStart=INDEX_NONE,AnchorIndex=INDEX_NONE,Revision=0;
        FVector Start=FVector::ZeroVector,Previous=FVector::ZeroVector,Anchor=FVector::ZeroVector,Takeoff=FVector::ZeroVector,Landing=FVector::ZeroVector,Reached=FVector::ZeroVector;
        TArray<FVector> RetiredPoints;
        TArray<FVector2D> Path;
        double StartedAt=0,TookOffAt=-1,LandedAt=-1,ReachedAt=-1,RetryAt=0;
        int32 HealthBefore=0,HealthLanded=0;
        bool SawFalling=false;
        bool AnchorMatchesOriginal=false,GroundedAtLanding=false,GroundedAtReach=false;
        FString Error;
        // Read-only admission diagnostics; never a geometry event or cursor credit.
        FString AdmissionReason,LatestRefusal;
        FVector AdmissionPosition=FVector::ZeroVector,AdmissionSupport=FVector::ZeroVector;
        double AdmissionAt=-1,AdmissionArc=0,AdmissionFloorDistance=0;
        int32 AdmissionAttempts=0,AdmissionPending=INDEX_NONE,AdmissionScanned=0;
        bool AdmissionSupportWalkable=false,AdmissionSupportPenetrating=false;
        FString AdmissionSupportComponent;
        TArray<FAnchorProbe> AnchorProbes;
        bool Active() const {return Phase==EPhase::Descent||Phase==EPhase::Rejoin;}
    };
    struct FDecision
    {
        bool Handled=false,Rejected=false,Wait=false,ReleaseInputOnly=false,Complete=false,Brake=false;
        FVector Target=FVector::ZeroVector;
        int32 ResumeIndex=INDEX_NONE;
        FString Reason;
    };
    // Explicit replacement of an obsolete recorded stair span, not airborne
    // breadcrumb credit. All gameplay actors remain read-only.
    AAORIGINAL_API FDecision Plan(ANativeWadLevel& Level,const ANativeWadPlayer& Player,
        TConstArrayView<FVector> Original,int32 Pending,FState& State);
    AAORIGINAL_API TSharedRef<FJsonObject> Describe(const FState& State);
}
