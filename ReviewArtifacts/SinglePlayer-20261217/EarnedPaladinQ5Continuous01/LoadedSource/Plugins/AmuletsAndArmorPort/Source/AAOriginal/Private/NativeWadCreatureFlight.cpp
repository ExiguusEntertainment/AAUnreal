#include "NativeWadCreatureFlight.h"
#include "NativeWadGameplayRng.h"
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
int32 ProjectileIdentity(int32 Type,int32 Explicit)
{
    if(Explicit!=0){return Explicit;}
    // Source CREDATA missileType, used only as missing presentation/metadata
    // identity. Do not overwrite custom IDs, damage amounts or payload rules.
    switch(Type)
    {
    case 1002:case 1005:return 4004;
    case 1006:case 50158:return 4020;
    case 1008:return 888;
    case 1009:case 1018:return 886;
    case 1010:return 4017;
    case 1014:return 890;
    case 1015:return 4006;
    case 1016:case 1025:case 3001:case 3002:case 4090:return 4011;
    case 1019:return 4018;
    case 1020:case 54268:return 4001;
    case 1021:case 1037:return 4005;
    case 1022:case 33787:case 37883:case 46075:return 4015;
    case 37866:return 4009;
    case 37886:return 4002;
    default:return 0;
    }
}
int32 FacingDelay(int32 Type)
{
    switch(Type)
    {
    case 1002:case 1017:case 37866:return 4;
    case 1011:case 3000:return 8;
    case 3003:return 12;
    case 1010:return 20;
    default:return 6;
    }
}
bool ValidSteeringState(int32 Type,const FIntVector& Counters,bool Initialized)
{
    if(!Initialized){return Counters==FIntVector::ZeroValue;}
    return Counters.X>=0&&Counters.X<FacingDelay(Type)&&Counters.Y>=0&&Counters.Y<5
        &&(Counters.Y==0?Counters.Z==0:(Counters.Z==-1||Counters.Z==1));
}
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

void ANativeWadGuardian::ResetSourceSteering()
{SourceSteeringCounters=FIntVector::ZeroValue;bSourceSteeringInitialized=false;}
bool ANativeWadGuardian::RestoreSourceSteering(const FIntVector& Counters,bool Initialized)
{
    if(!NativeWadCreatureFlight::ValidSteeringState(GetLookSourceType(),Counters,Initialized)){return false;}
    SourceSteeringCounters=Counters;bSourceSteeringInitialized=Initialized;return true;
}
FVector ANativeWadGuardian::SourceMoveDirection(const AActor& Target,const FVector& Desired,int32 Updates,float DeltaSeconds)
{
    const int32 Type=GetLookSourceType();
    if(Type<=0||Desired.ContainsNaN()||Desired.IsNearlyZero()){return Desired.GetSafeNormal();}
    const int32 Delay=NativeWadCreatureFlight::FacingDelay(Type);
    if(!bSourceSteeringInitialized)
    {
        // First approach chooses its real target. Later frames retain the
        // heading until the source AI update counter permits another facing.
        const double Yaw=FMath::FloorToDouble((Desired.Rotation().Yaw+22.5)/45.0)*45.0;
        SetActorRotation(FRotator(0,Yaw,0));bSourceSteeringInitialized=true;
    }
    FVector Heading=GetActorForwardVector().GetSafeNormal2D();
    if(Updates<=0){return Heading;}
    auto* Capsule=GetCapsuleComponent();auto* Movement=GetCharacterMovement();
    const double Ahead=FMath::Max(1.0,double(FMath::Max(Profile.WalkSpeed,float(Movement->Velocity.Size2D())))*FMath::Clamp(double(DeltaSeconds),0.0,.25));
    const FVector Next=GetActorLocation()+Heading*Ahead;
    FHitResult Hit;FCollisionQueryParams Query(SCENE_QUERY_STAT(WadCreatureBlockedSteering),false,this);Query.AddIgnoredActor(&Target);
    const FCollisionResponseParams Response(Capsule->GetCollisionResponseToChannels());
    bool Physical=GetWorld()->SweepSingleByChannel(Hit,GetActorLocation(),Next,Capsule->GetComponentQuat(),Capsule->GetCollisionObjectType(),Capsule->GetCollisionShape(),Query,Response)
        &&Hit.bBlockingHit&&!Movement->IsWalkable(Hit);
    if(Physical&&Movement->IsMovingOnGround()&&Hit.GetComponent()&&Hit.GetComponent()->CanCharacterStepUp(this)&&Movement->MaxStepHeight>0)
    {
        // A forward capsule hit is not a navigation obstruction when ordinary
        // movement can climb its riser. Probe support and the same body without
        // moving the actor; actual StepUp/collision remains the movement owner's.
        const FVector Start=GetActorLocation();const double Feet=Start.Z-Capsule->GetScaledCapsuleHalfHeight();
        const FVector Support=Hit.ImpactPoint+Heading*(Capsule->GetScaledCapsuleRadius()+1.0);
        FHitResult FloorHit;
        if(GetWorld()->LineTraceSingleByChannel(FloorHit,FVector(Support.X,Support.Y,Feet+Movement->MaxStepHeight+.1),
            FVector(Support.X,Support.Y,Feet+.1),Capsule->GetCollisionObjectType(),Query,Response)
            &&!FloorHit.bStartPenetrating&&Movement->IsWalkable(FloorHit))
        {
            const double Rise=FloorHit.ImpactPoint.Z-Feet;
            const FVector Raised=Start+FVector(0,0,Rise+.2);
            if(Rise>0&&Rise<=Movement->MaxStepHeight
                &&!GetWorld()->SweepTestByChannel(Start,Raised,Capsule->GetComponentQuat(),Capsule->GetCollisionObjectType(),Capsule->GetCollisionShape(),Query,Response)
                &&!GetWorld()->SweepTestByChannel(Raised,Raised+Heading*Ahead,Capsule->GetComponentQuat(),Capsule->GetCollisionObjectType(),Capsule->GetCollisionShape(),Query,Response))
            {Physical=false;}
        }
    }
    const bool Blocked=Physical||!CanTakeSourceGroundStep(GetActorLocation(),Next)
        ||(Profile.bDipper&&!CanMoveOnLiquid(Heading,DeltaSeconds));
    if(Blocked||SourceSteeringCounters.Y>0)
    {
        // IHandleBlockedMove remembers one side for five AI updates and turns
        // 45 degrees on its first two updates. Collision still owns all motion.
        if(SourceSteeringCounters.Z==0)
        {SourceSteeringCounters.Z=(NativeWadGameplayRng::Range(this,EWadGameplayRng::AI,0,65535)&1)?1:-1;}
        if(SourceSteeringCounters.Y<=1)
        {SetActorRotation(FRotator(0,GetActorRotation().Yaw+45.0*SourceSteeringCounters.Z,0));}
        ++SourceSteeringCounters.Y;
        if(SourceSteeringCounters.Y>=5){SourceSteeringCounters.Y=SourceSteeringCounters.Z=0;}
    }
    else
    {
        if(SourceSteeringCounters.X==0||SourceSteeringCounters.X+Updates>Delay)
        {SetActorRotation(FRotator(0,FMath::FloorToDouble((Desired.Rotation().Yaw+22.5)/45.0)*45.0,0));}
        SourceSteeringCounters.X=(SourceSteeringCounters.X+Updates)%Delay;
    }
    return GetActorForwardVector().GetSafeNormal2D();
}
