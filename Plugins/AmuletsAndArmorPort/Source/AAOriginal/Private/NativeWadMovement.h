#pragma once

#include "GameFramework/CharacterMovementComponent.h"
#include "NativeWadMovement.generated.h"

class ANativeWadLevel;
class ANativeWadPlayer;
namespace NativeWadMovementRules
{
    AAORIGINAL_API bool ConstrainVirtualCeiling(ANativeWadPlayer& Player,const ANativeWadLevel& Level,
        const FVector& OldLocation,FVector& Velocity);
}

UCLASS()
class UNativeWadMovement : public UCharacterMovementComponent
{
    GENERATED_BODY()

protected:
    virtual void OnMovementUpdated(float DeltaSeconds,const FVector& OldLocation,const FVector& OldVelocity) override;
    virtual void PhysFalling(float DeltaTime, int32 Iterations) override;
    virtual float GetGravityZ() const override;
    virtual void CalcVelocity(float DeltaTime, float Friction, bool bFluid, float BrakingDeceleration) override;
    virtual void ProcessLanded(const FHitResult& Hit, float RemainingTime, int32 Iterations) override;
    virtual bool ResolvePenetrationImpl(const FVector& Adjustment, const FHitResult& Hit, const FQuat& NewRotation) override;
    virtual FVector NewFallVelocity(const FVector& InitialVelocity, const FVector& Gravity, float DeltaTime) const override;
private:
    bool TrySourceAirborneClimb(float DeltaTime);
};
