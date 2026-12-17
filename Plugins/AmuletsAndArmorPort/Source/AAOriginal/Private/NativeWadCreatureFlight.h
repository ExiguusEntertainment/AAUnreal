#pragma once
#include "CoreMinimal.h"
class ANativeWadGuardian;
class AActor;
class UCharacterMovementComponent;
struct FWadEncounterProfile;
namespace NativeWadCreatureFlight
{
    AAORIGINAL_API int32 ProjectileIdentity(int32 SourceType,int32 ExplicitProjectile);
    AAORIGINAL_API int32 FacingDelay(int32 SourceType);
    AAORIGINAL_API bool ValidSteeringState(int32 SourceType,const FIntVector& Counters,bool Initialized);
    struct FRules {int32 Acceleration=0,MaxVelocity=0,Step=0;};
    AAORIGINAL_API FRules Rules(int32 SourceType);
    AAORIGINAL_API double UpdateSeconds(int32 UpdateTicks,bool Slowed,bool Retreat);
    AAORIGINAL_API double Acceleration(int32 SourceType,int32 UpdateTicks,bool Slowed,bool Retreat);
    AAORIGINAL_API double VerticalStep(double TravelXY,double DistanceXY,double OwnFeet,double DesiredFeet,int32 StepSize,bool Away);
    AAORIGINAL_API void ResetMovement(UCharacterMovementComponent& Movement);
    AAORIGINAL_API void ConfigureMovement(UCharacterMovementComponent& Movement,const FWadEncounterProfile& Profile,bool Slowed,bool Earthbound,bool Retreat);
    struct FStepResult
    {
        bool Guided=false,SourceBoundsBlocked=false,WorldBlocked=false;
        double RequestedZ=0,AppliedZ=0;
    };
    // Horizontal acceleration is independent of target height. Z guidance runs
    // only on existing source AI updates and uses real collision sweeps. Actual
    // velocity*update estimates previous XY travel; fixed-point timing/friction,
    // remembered facing/obstacle-turn state and source RNG chronology stay open.
    AAORIGINAL_API FStepResult Move(ANativeWadGuardian& Creature,const AActor& Target,const FVector& HorizontalDirection,
        int32 Updates,bool Slowed,bool Away);
}
