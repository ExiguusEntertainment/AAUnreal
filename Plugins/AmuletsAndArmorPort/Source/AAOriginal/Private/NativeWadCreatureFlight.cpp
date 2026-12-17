#include "NativeWadCreatureFlight.h"
#include "NativeWadCreatureTerrain.h"
#include "NativeWadEncounter.h"
#include "NativeWadPlayer.h"
#include "NativeWadLevel.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"

namespace NativeWadCreatureFlight
{
FRules Rules(int32 Type)
{
    // Original CREDATA.H: flat acceleration, velocity cap, independent Z step.
    switch(Type)
    {
    case 1003:return {14,20,20};
    case 1010:return {30,30,10};
    case 1012:return {1,30,10};
    case 1021:return {25,25,7};
    case 1023:return {15,15,15};
    case 1037:return {20,20,7};
    default:return {};
    }
}
double UpdateSeconds(int32 Ticks,bool Slowed,bool Retreat)
{
    Ticks=FMath::Clamp(Ticks,1,1000);Ticks=Slowed?Ticks*3:Ticks+(Ticks>>1);
    if(Retreat){Ticks-=Ticks>>2;}return Ticks/70.0;
}
double Acceleration(int32 Type,int32 Ticks,bool Slowed,bool Retreat)
{return Rules(Type).Acceleration*(70.0/8.0)/UpdateSeconds(Ticks,Slowed,Retreat);}
double VerticalStep(double Travel,double Distance,double Feet,double Desired,int32 StepSize,bool Away)
{
    if(!FMath::IsFinite(Travel)||!FMath::IsFinite(Distance)||!FMath::IsFinite(Feet)||!FMath::IsFinite(Desired)||Travel<0||Distance<0||StepSize<=0){return 0;}
    const double Difference=FMath::FloorToDouble(Desired)-FMath::FloorToDouble(Feet);
    if(Difference==0){return 0;}
    const double D=FMath::FloorToDouble(Distance),Moved=FMath::FloorToDouble(Travel);
    // CRELOGIC IMoveForwardViaFlying truncates the slope, then enforces min4
    // for nonzero slopes and min1 when stuck. Native zero-distance direction
    // follows the target; stop at it rather than introducing source bobbing.
    double Step=D>0?FMath::TruncToDouble(Moved*Difference/D):FMath::Sign(Difference)*StepSize;
    if(Step>0&&Step<4){Step=4;}else if(Step<0&&Step>-4){Step=-4;}
    if(Step==0){Step=FMath::Sign(Difference);}
    if(!Away){Step=FMath::Clamp(Step,-FMath::Abs(Difference),FMath::Abs(Difference));}
    return Away?-Step:Step;
}
void ResetMovement(UCharacterMovementComponent& Movement)
{
    if(const auto* Defaults=Cast<UCharacterMovementComponent>(Movement.GetClass()->GetDefaultObject())){Movement.MaxAcceleration=Defaults->MaxAcceleration;}
}
void ConfigureMovement(UCharacterMovementComponent& Movement,const FWadEncounterProfile& Profile,bool Slowed,bool Earthbound,bool Retreat)
{
    if(!Profile.bCanFly||Earthbound){ResetMovement(Movement);return;}
    const auto R=Rules(Profile.SourceType);if(R.MaxVelocity<=0){return;}
    if(Profile.SourceType==1012){Retreat=false;} // Native/source roaming Banshee does not health-flee.
    Movement.MaxAcceleration=float(Acceleration(Profile.SourceType,Profile.UpdateTicks,Slowed,Retreat));
    Movement.MaxFlySpeed=float((Slowed?2:R.MaxVelocity)*(70.0/8.0));
}
FStepResult Move(ANativeWadGuardian& Creature,const AActor& Target,const FVector& Direction,int32 Updates,bool Slowed,bool Away)
{
    FStepResult Result;const auto& Profile=Creature.GetEncounterProfile();auto* Movement=Creature.GetCharacterMovement();
    const auto R=Rules(Profile.SourceType);
    if(!Movement||!Movement->IsFlying()||!Profile.bCanFly||R.MaxVelocity<=0||Creature.IsDefeated()||Direction.ContainsNaN()){return Result;}
    Result.Guided=true;
    const bool Retreat=Profile.SourceType!=1012&&Creature.GetEncounterHealth()<Profile.RetreatHealth;
    ConfigureMovement(*Movement,Profile,Slowed,false,Retreat);
    Creature.AddMovementInput(Direction.GetSafeNormal2D(),1,true);
    if(Updates<=0||!Movement->UpdatedComponent){return Result;}
    const auto* Capsule=Creature.GetCapsuleComponent();if(!Capsule){return Result;}
    const double Half=Capsule->GetScaledCapsuleHalfHeight();const double Height=Profile.SpriteSize.Y>0?Profile.SpriteSize.Y:Half*2;
    const FVector Position=Creature.GetActorLocation();double Desired=Target.GetActorLocation().Z-Height*.5;
    if(const auto* Character=Cast<ACharacter>(&Target))
    {
        const double TargetHalf=Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();double TargetHeight=TargetHalf*2;
        if(Cast<ANativeWadPlayer>(Character)){TargetHeight=60;}
        else if(const auto* Other=Cast<ANativeWadGuardian>(Character);Other&&Other->GetEncounterProfile().SpriteSize.Y>0){TargetHeight=Other->GetEncounterProfile().SpriteSize.Y;}
        Desired=Target.GetActorLocation().Z-TargetHalf+TargetHeight*.5-Height*.5;
    }
    const double Feet=Position.Z-Half;
    const double Travel=Movement->Velocity.Size2D()*UpdateSeconds(Profile.UpdateTicks,Slowed,Retreat);
    const double Step=VerticalStep(Travel,FVector::Dist2D(Position,Target.GetActorLocation()),Feet,Desired,R.Step,Away);
    Result.RequestedZ=Step;if(Step==0){return Result;}
    const TActorIterator<ANativeWadLevel> Level(Creature.GetWorld());if(!Level){Result.SourceBoundsBlocked=true;return Result;}
    TArray<int32> Sectors;NativeWadCreatureTerrain::GetSquareSectors(**Level,Position,Profile.CollisionRadius,Sectors);
    if(Sectors.IsEmpty()){Result.SourceBoundsBlocked=true;return Result;}
    const double ProposedLocal=Level->GetActorTransform().InverseTransformPosition(Position+FVector(0,0,Step-Half)).Z;
    for(int32 Sector:Sectors)
    {
        if(ProposedLocal<Level->GetWalkingHeight(Sector)||ProposedLocal+Height>Level->GetSourceMovementCeiling(Sector))
        {Result.SourceBoundsBlocked=true;return Result;}
    }
    FHitResult Hit;Movement->SafeMoveUpdatedComponent(FVector(0,0,Step),Movement->UpdatedComponent->GetComponentQuat(),true,Hit);
    Result.AppliedZ=Creature.GetActorLocation().Z-Position.Z;Result.WorldBlocked=Hit.bBlockingHit;
    return Result;
}
}
