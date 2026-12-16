#include "NativeWadEncounter.h"
#include "NativeWadCreatureTerrain.h"
#include "NativeWadLevel.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "EngineUtils.h"

bool ANativeWadGuardian::CanTakeSourceGroundStep(const FVector& From,const FVector& To) const
{
    if((Profile.bCanFly&&EarthboundSeconds<=0)||Profile.bDipper||IsDefeated()||IsHidden()) { return true; }
    const TActorIterator<ANativeWadLevel> Level(GetWorld());if(!Level) { return true; }
    const FTransform Map=Level->GetActorTransform();
    const double Feet=FMath::FloorToDouble(Map.InverseTransformPosition(From-FVector(0,0,GetCapsuleComponent()->GetScaledCapsuleHalfHeight())).Z);
    const double Height=Profile.SpriteSize.Y>0?Profile.SpriteSize.Y:GetCapsuleComponent()->GetScaledCapsuleHalfHeight()*2;
    const double Lowest=Feet-Height;
    const double Radius=Profile.CollisionRadius;
    TArray<int32> Before,After;NativeWadCreatureTerrain::GetSquareSectors(**Level,From,Radius,Before);NativeWadCreatureTerrain::GetSquareSectors(**Level,To,Radius,After);
    if(Before.IsEmpty()) { return true; }
    // Original IStepForward permits escape when already spanning an excessive
    // drop or an unsuitable sector. Default CREDATA mask includes all but lava.
    for(int32 Sector:Before)
    { if(Level->GetWalkingHeight(Sector)<=Lowest||Level->GetSectors()[Sector].bLava) { return true; } }
    if(After.IsEmpty()) { return false; }
    for(int32 Sector:After) { if(Level->GetWalkingHeight(Sector)<=Lowest) { return false; } }
    return true;
}

void ANativeWadGuardian::ApplySourceExternalImpulse(FVector Impulse,bool bVelocityChange)
{
    if(Impulse.ContainsNaN()||IsDefeated()) { return; }
    auto* Movement=GetCharacterMovement();
    const double Speed=Impulse.Size2D()/(bVelocityChange?1.0:FMath::Max(1.0f,Movement->Mass));
    // Provenance has a finite braking window even while AI continues walking.
    // Source OBJMOVE velocity/friction remains separate from IStepForward.
    ExternalGroundMotionSeconds=FMath::Max(ExternalGroundMotionSeconds,
        FMath::Clamp(Speed/FMath::Max(1.0f,Movement->BrakingDecelerationWalking),1.0/70.0,1.0));
    Movement->AddImpulse(Impulse,bVelocityChange);
}
void ANativeWadGuardian::LaunchCharacter(FVector LaunchVelocity,bool bXYOverride,bool bZOverride)
{
    if(LaunchVelocity.ContainsNaN()) { return; }
    ExternalGroundMotionSeconds=FMath::Max(ExternalGroundMotionSeconds,
        FMath::Clamp(LaunchVelocity.Size2D()/FMath::Max(1.0f,GetCharacterMovement()->BrakingDecelerationWalking),1.0/70.0,1.0));
    Super::LaunchCharacter(LaunchVelocity,bXYOverride,bZOverride);
}
void ANativeWadGuardian::CheckSourceGroundMovement(float DeltaSeconds,FVector OldLocation,FVector OldVelocity)
{
    if(ExternalGroundMotionSeconds>0)
    { ExternalGroundMotionSeconds=FMath::Max(0.0,ExternalGroundMotionSeconds-FMath::Max(0.0f,DeltaSeconds));return; }
    if(!FMath::IsNearlyZero(OldVelocity.Z,0.01)) { return; }
    if(CanTakeSourceGroundStep(OldLocation,GetActorLocation())) { return; }
    SetActorLocation(OldLocation,false,nullptr,ETeleportType::TeleportPhysics);
    auto* Movement=GetCharacterMovement();Movement->StopMovementImmediately();ConsumeMovementInputVector();
    Movement->SetMovementMode(MOVE_Walking);Movement->bForceNextFloorCheck=true;
}
