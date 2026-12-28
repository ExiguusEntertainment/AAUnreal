#include "NativeWadForces.h"
#include "NativeWadMapHazard.h"
#include "NativeWadEncounter.h"
#include "NativeWadPlayer.h"
#include "Components/CapsuleComponent.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"

bool ANativeWadMapHazard::IsInSourceArea(FVector Center,double Radius,FVector Feet,double Height,double TargetRadius)
{
    // OBJECT.C ObjectsDoToAllAtXYZRadius: XY radius, inclusive vertical span,
    // without visibility or wall rejection. Source coordinates are signed ints.
    Center=FVector(FMath::FloorToDouble(Center.X),FMath::FloorToDouble(Center.Y),FMath::FloorToDouble(Center.Z));
    Feet=FVector(FMath::FloorToDouble(Feet.X),FMath::FloorToDouble(Feet.Y),FMath::FloorToDouble(Feet.Z));
    return FVector::DistSquared2D(Center,Feet)<=FMath::Square(Radius+TargetRadius)
        &&Feet.Z<=Center.Z+Radius&&Feet.Z+Height>=Center.Z-Radius;
}

void ANativeWadMapHazard::RestoreSourcePhase(double Phase,bool Consumed)
{
    if (HasAuthority() && bConsumed != Consumed && GetNetMode() != NM_Standalone) { FlushNetDormancy(); }
    SourcePhase=FMath::IsFinite(Phase)?FMath::Clamp(Phase,0.0,10.0/70.0):0.0;
    bConsumed=Consumed;SetActorHiddenInGame(Consumed);SetActorEnableCollision(false);
}

void ANativeWadMapHazard::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if(!HasAuthority()||bConsumed||IsHidden()||DeltaSeconds<=0||!FMath::IsFinite(DeltaSeconds)) { return; }
    const int32 Type=GetSourceType();
    if(Type!=88&&Type!=89&&Type!=31) { return; }
    const auto& D=GetSceneryDefinition();
    if(D.Frames.IsEmpty()||D.Frames[0].Views.IsEmpty()) { return; }
    // Cloud updateTime7 is expanded by CRELOGIC's updateTime += updateTime>>1.
    const double Interval=10.0/70.0;
    if(Type!=31) { SourcePhase+=DeltaSeconds; }
    const int32 Updates=Type==31?1:int32(FMath::FloorToDouble((SourcePhase+1.e-8)/Interval));
    if(Type!=31) { SourcePhase=FMath::Max(0.0,SourcePhase-Updates*Interval); }
    if(Updates==0) { return; }
    const double Height=D.Frames[0].Views[0].Size.Y;
    const FVector Center=GetActorLocation()+FVector(0,0,Height*0.5);
    for(TActorIterator<ACharacter> It(GetWorld());It;++It)
    {
        auto* Player=Cast<ANativeWadPlayer>(*It);auto* Creature=Cast<ANativeWadGuardian>(*It);
        if((!Player&&!Creature)||It->IsHidden()||(Player&&(!Player->IsCoopParticipant()||Player->IsDefeated()))||(Creature&&Creature->IsDefeated())) { continue; }
        const auto* Capsule=It->GetCapsuleComponent();if(!Capsule) { continue; }
        const FVector Feet=It->GetActorLocation()-FVector(0,0,Capsule->GetScaledCapsuleHalfHeight());
        const double TargetHeight=Player?60.0:Creature->GetEncounterProfile().SpriteSize.Y>0?Creature->GetEncounterProfile().SpriteSize.Y:Capsule->GetScaledCapsuleHalfHeight()*2.0;
        if(!IsInSourceArea(Center,D.Radius,Feet,TargetHeight,Capsule->GetScaledCapsuleRadius())) { continue; }
        if(Type==31)
        {
            // CREDATA31: stationary collision missile, special Push2500.
            FVector Direction=(It->GetActorLocation()-Center).GetSafeNormal();
            if(Direction.IsNearlyZero()) { Direction=GetActorForwardVector(); }
            NativeWadForces::AddImpulse(**It,Direction*((2500/90)*70.0/8.0),true);
            if(Player) { Player->ReceiveTypedHit(2500,NativeWadRules::SpecialDamageFlag(NativeWadRules::ESpecialDamage::Push)); }
            RestoreSourcePhase(SourcePhase, true);break;
        }
        const uint8 Mask=NativeWadRules::DamageFlag(Type==88?NativeWadRules::EProjectileDamage::Fire:NativeWadRules::EProjectileDamage::Poison);
        for(int32 Update=0;Update<Updates;++Update)
        {
            if(Player) { Player->ReceiveTypedHit(Type==88?200:100,Mask); }
            else { Creature->TakeHit(Type==88?200:100,nullptr,Mask); }
        }
    }
}
