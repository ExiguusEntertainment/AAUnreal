#pragma once

#include "NativeWadLevel.h"
#include "NativeWadPlayer.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "InputCoreTypes.h"

// QA steering only: retain the requested waypoint while deciding whether the
// player can ascend here or must first travel out from beneath a low ceiling.
namespace NativeWadReviewFlight
{
    // L40 has both precision arrivals and wide fly-through waypoints.
    // Once inside the existing radius, let the normal altitude and arrival
    // checks run even if a dragon is still chasing the player.
    inline bool OutsideFlightTarget(double Distance, int32 Radius)
    {
        return Radius > 0 ? Distance > Radius : Distance >= 5.0;
    }

    inline double ApproachGain(int32 Map)
    {
        switch (Map)
        {
        case 40:
        case 72:
            return 3.0;
        case 44:
            return 8.0;
        default:
            return 0.0;
        }
    }

    // Aim for a velocity, not just a heading. Near the waypoint this also
    // cancels tangential speed left over from crossing a portal or turning.
    inline FVector2D ApproachInput(const UCharacterMovementComponent& Movement, const FVector2D& Offset,
                                   double Gain, double DeltaSeconds)
    {
        if (Gain <= 0) { return FVector2D::ZeroVector; }
        const FVector2D Desired = Offset.GetClampedToMaxSize(Movement.GetMaxSpeed() / Gain) * Gain;
        const FVector2D Error = Desired - FVector2D(Movement.Velocity);
        const double Acceleration = Movement.GetMaxAcceleration() * FMath::Max(0.001, DeltaSeconds);
        return Acceleration > 0 ? (Error / Acceleration).GetClampedToMaxSize(1.0) : FVector2D::ZeroVector;
    }

    template<typename FReleaseKey>
    void WaitForExpiryInput(ANativeWadPlayer& Player,double DeltaSeconds,FReleaseKey Release)
    {
        for(const FKey Key:{EKeys::W,EKeys::A,EKeys::S,EKeys::D,EKeys::SpaceBar}) { Release(Key); }
        auto* Movement=Player.GetCharacterMovement();
        if(!Movement->IsFlying()) { return; }
        const FVector2D Velocity(Player.GetVelocity());
        const double Acceleration=Movement->GetMaxAcceleration()*FMath::Max(0.001,DeltaSeconds);
        if(Acceleration<=0.0) { return; }
        const FVector2D Input=(-Velocity/Acceleration).GetClampedToMaxSize(1.0);
        Player.AddMovementInput(FVector(Input.GetSafeNormal(),0),Input.Size());
    }

    inline double DesiredCenterZ(const ANativeWadLevel& Level,const FVector& Position,
        double Radius,double HalfHeight,double RequestedZ)
    {
        TArray<int32> Footprint,Centers;
        Level.GetOverlappingWadSectors(Position,Radius,Footprint);
        Level.GetOverlappingWadSectors(Position,0.0,Centers);
        double Floor=-DBL_MAX,Ceiling=DBL_MAX;
        for(int32 Sector:Footprint)
        {
            FVector2D Heights;if(!Level.GetSectorSurfaceHeights(Sector,Heights)) { continue; }
            const double WalkingFloor=Level.GetWalkingHeight(Sector);
            if(Heights.Y<=WalkingFloor&&!Centers.Contains(Sector)) { continue; }
            Floor=FMath::Max(Floor,WalkingFloor);
            Ceiling=FMath::Min(Ceiling,FMath::FloorToDouble(Level.GetSourceMovementCeiling(Sector)));
        }
        if(Floor==-DBL_MAX||Ceiling==DBL_MAX) { return RequestedZ; }
        const FTransform Map=Level.GetActorTransform();
        FVector Local=Map.InverseTransformPosition(Position);Local.Z=Floor;
        double Desired=FMath::Max(RequestedZ,Map.TransformPosition(Local).Z+HalfHeight+1.0);
        constexpr double SourcePlayerHeight=60.0;
        if(Floor+SourcePlayerHeight<=Ceiling)
        {
            Local.Z=Ceiling-SourcePlayerHeight;
            Desired=FMath::Min(Desired,Map.TransformPosition(Local).Z+HalfHeight);
        }
        return Desired;
    }
}
