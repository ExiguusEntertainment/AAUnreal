#include "NativeWadPlayer.h"
#include "NativeWadEncounter.h"
#include "NativeWadLevel.h"
#include "NativeWadHudData.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"

bool ANativeWadPlayer::ThrowWadMouseHand(FVector2D Point)
{
    if(!HasAuthority()){return RequestInventoryAction(EInventoryAction::Throw,INDEX_NONE,Point);}
    ANativeWadLevel* Level=NativeLevel.Get();
    if(IsDefeated()||!Level||UGameplayStatics::IsGamePaused(this)||!EnsureCarriedObjectData()) {return false;}
    const int32 Slot=SelectedInventorySlot,Type=GetMouseHandItem();
    const auto* Details=GetItemRules(Type);const auto* Metadata=GetCarriedObjectData(Slot);
    if(!Details||!Metadata||Point.ContainsNaN()) {return false;}
    Point.X=FMath::Clamp(Point.X,0.0,211.0);Point.Y=FMath::Clamp(Point.Y,0.0,139.0);
    // INVENTOR.C cursor direction uses original 16-bit angle units.
    const double Yaw=GetControlRotation().Yaw-(106.0-Point.X)*64.0*360.0/65536.0;
    const FVector Direction=FRotator(0,Yaw,0).Vector();
    const double Bottom=GetActorLocation().Z-GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+30;
    const FVector Start(GetActorLocation().X,GetActorLocation().Y,Bottom+Details->SpriteSize.Y*0.5);
    const FVector Check=Start+Direction*(30.0+Details->WorldRadius*1.5);
    FCollisionQueryParams Query(SCENE_QUERY_STAT(WadThrow),false,this);
    const int32 Sector=Level->FindWadSector(FVector2D(Check));FVector2D Heights;
    if(!Level->GetSectorSurfaceHeights(Sector,Heights)||Bottom<Level->GetActorLocation().Z+Heights.X
        ||Bottom+Details->SpriteSize.Y>=Level->GetActorLocation().Z+Heights.Y
        ||GetWorld()->SweepTestByChannel(Start,Check,FQuat::Identity,ECC_Visibility,
            FCollisionShape::MakeSphere(FMath::Max(1,Details->WorldRadius)),Query))
    {ShowInteractionMessage(TEXT("You can't throw that object in that direction."));return false;}
    // SERVER.C uses the player's original facing for initial placement, then
    // the cursor-derived angle for velocity; source initial vertical speed is 0.
    FVector Position=Start+FRotator(0,GetControlRotation().Yaw,0).Vector()*40;
    if(GetWorld()->LineTraceTestByChannel(Start,Position,ECC_Visibility,Query)){Position=Start;}
    auto* Item=ANativeWadPickup::SpawnDropped(*Level,Type,Position);if(!Item){return false;}
    Item->RestoreAccessoryData(Metadata->AccessoryData,Metadata->bAccessoryDataRecorded);
    if(!RemoveInventorySlot(Slot)){Item->Destroy();return false;}
    const double Speed=FMath::Max(10,140-(int32(Point.Y)>>1))*NativeWadRules::TicksPerSecond/8.0;
    Item->StartThrow(*Level,Direction*Speed);
    ShowInteractionMessage(FString::Printf(TEXT("Threw %s"),*GetInventoryItemDescription(Type)));
    return true;
}

void ANativeWadPickup::StartThrow(ANativeWadLevel& Level,const FVector& Velocity,double Phase)
{
    if(Velocity.ContainsNaN()||!FMath::IsFinite(Phase)||!bDropped){return;}
    DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
    ThrowLevel=&Level;ThrowVelocity=Velocity;ThrowPhase=FMath::Clamp(Phase,0.0,1.0/70.0);
}

void ANativeWadPickup::AdvanceThrow(float DeltaSeconds)
{
    if(!ThrowLevel.IsValid()||DeltaSeconds<=0||!FMath::IsFinite(DeltaSeconds)){return;}
    auto* Level=ThrowLevel.Get();
    const auto* Catalog=UNativeWadHudData::LoadCatalog();
    const auto* Details=Catalog?Catalog->ItemDetails.Find(ItemType):nullptr;
    if(!Details){ThrowVelocity=FVector::ZeroVector;return;}
    constexpr double Step=1.0/70.0;
    ThrowPhase+=DeltaSeconds;
    while(ThrowPhase+1.e-9>=Step&&!ThrowVelocity.IsNearlyZero())
    {
        ThrowPhase-=Step;
        // Native projectile integration deliberately shares Unreal gravity;
        // exact OBJMOVE fixed-point bounce/friction remains a separate parity task.
        ThrowVelocity.Z-=980.0*Step;
        FVector Next=GetActorLocation()+ThrowVelocity*Step;
        FCollisionQueryParams Query(SCENE_QUERY_STAT(WadThrownItem),false,this);
        FHitResult Hit;
        if(GetWorld()->SweepSingleByChannel(Hit,GetActorLocation(),Next,FQuat::Identity,ECC_Visibility,
            FCollisionShape::MakeSphere(FMath::Max(1,Details->WorldRadius)),Query))
        {Next=Hit.Location;ThrowVelocity-=Hit.Normal*FMath::Min(0.0,FVector::DotProduct(ThrowVelocity,Hit.Normal));}
        const int32 Sector=Level->FindWadSector(FVector2D(Next));FVector2D Heights;
        if(!Level->GetSectorSurfaceHeights(Sector,Heights)){ThrowVelocity=FVector::ZeroVector;break;}
        const double Floor=Level->GetActorLocation().Z+Level->GetWalkingHeight(Sector)+Details->SpriteSize.Y*0.5+1;
        const double Ceiling=Level->GetActorLocation().Z+Heights.Y-Details->SpriteSize.Y*0.5;
        if(Next.Z<=Floor)
        {Next.Z=Floor;ThrowVelocity=FVector::ZeroVector;SetActorLocation(Next);Level->AttachActorToWadFloor(*this,Sector);break;}
        if(Next.Z>Ceiling){Next.Z=Ceiling;ThrowVelocity.Z=FMath::Min(0.0,ThrowVelocity.Z);}
        SetActorLocation(Next);
    }
    ThrowPhase=ThrowVelocity.IsNearlyZero()?0.0:FMath::Max(0.0,ThrowPhase);
}
