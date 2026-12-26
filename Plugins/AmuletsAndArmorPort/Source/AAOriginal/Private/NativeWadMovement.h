#pragma once

#include "GameFramework/CharacterMovementComponent.h"
#include "NativeWadMovement.generated.h"

class ANativeWadLevel;
class ANativeWadPlayer;
namespace NativeWadMovementRules
{
    AAORIGINAL_API bool ConstrainVirtualCeiling(ANativeWadPlayer& Player,const ANativeWadLevel& Level,
        const FVector& OldLocation,FVector& Velocity);
    AAORIGINAL_API bool ConstrainPhysicalCeiling(ANativeWadPlayer& Player,const ANativeWadLevel& Level,
        FVector& Velocity);
}

UCLASS()
class UNativeWadMovement : public UCharacterMovementComponent
{
    GENERATED_BODY()

public:
    virtual void UpdateBasedMovement(float DeltaSeconds) override;
    virtual FVector GetImpartedMovementBaseVelocity() const override;

protected:
    virtual bool MoveUpdatedComponentImpl(const FVector& Delta,const FQuat& NewRotation,bool bSweep,
        FHitResult* OutHit=nullptr,ETeleportType Teleport=ETeleportType::None) override;
    virtual void OnMovementUpdated(float DeltaSeconds,const FVector& OldLocation,const FVector& OldVelocity) override;
    virtual void PhysFalling(float DeltaTime, int32 Iterations) override;
    virtual bool StepUp(const FVector& GravDir,const FVector& Delta,const FHitResult& Hit,FStepDownResult* OutStepDownResult=nullptr) override;
    virtual void ComputeFloorDist(const FVector& CapsuleLocation,float LineDistance,float SweepDistance,FFindFloorResult& OutFloorResult,float SweepRadius,const FHitResult* DownwardSweepResult=nullptr) const override;
    virtual float GetGravityZ() const override;
    virtual void CalcVelocity(float DeltaTime, float Friction, bool bFluid, float BrakingDeceleration) override;
    virtual void ProcessLanded(const FHitResult& Hit, float RemainingTime, int32 Iterations) override;
    virtual bool ResolvePenetrationImpl(const FVector& Adjustment, const FHitResult& Hit, const FQuat& NewRotation) override;
    virtual FVector NewFallVelocity(const FVector& InitialVelocity, const FVector& Gravity, float DeltaTime) const override;
private:
    bool TrySourceAirborneClimb(float DeltaTime);
    bool FindSourceStepFloor(const FVector& Position,FFindFloorResult& Out) const;
    bool FindRestoredSourceStepFloor(const FVector& Position,FFindFloorResult& Out) const;
    TWeakObjectPtr<ANativeWadLevel> SourceStepLevel;
    FVector SourceStepDirection=FVector::ZeroVector;
    double SourceStepFloor=0;
    FVector2D SourceStepOrigin=FVector2D::ZeroVector;
};
