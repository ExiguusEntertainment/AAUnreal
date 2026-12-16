#include "NativeWadCombatPursuitReview.h"
#include "NativeWadLevel.h"
#include "NativeWadPlayer.h"
#include "NativeWadEncounter.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"

static bool BuildWadReachPath(const ANativeWadLevel& Level,const ANativeWadPlayer& Player,
    const AActor& IgnoredTarget,const FVector& Target,double Reach,TArray<FVector2D>& Out)
{
    Out.Reset();
    const FVector2D Origin(Player.GetActorLocation()),Goal(Target);
    const auto* Capsule=Player.GetCapsuleComponent();
    const double Half=Capsule->GetScaledCapsuleHalfHeight(),Step=Player.GetCharacterMovement()->MaxStepHeight;
    const int32 StandingSector=Level.FindWadSector(Origin);
    if(StandingSector==INDEX_NONE) { return false; }
    const double Eye=Player.GetPawnViewLocation().Z-(Level.GetActorLocation().Z+Level.GetWalkingHeight(StandingSector));
    FCollisionQueryParams Query(SCENE_QUERY_STAT(WadReviewPursuit),false,&Player);Query.AddIgnoredActor(&IgnoredTarget);
    const FCollisionResponseParams Response(Capsule->GetCollisionResponseToChannels());
    constexpr double Grid = 8.0;
    constexpr int32 GridExtent = 48; // Keep the existing 384-unit search domain.
    constexpr int32 MaxExpanded = 4096; // Bound review work when no route exists.
    struct FCell { FVector2D XY;double Floor=0,Ceiling=0,Cost=DBL_MAX;FIntPoint Parent;bool Valid=false,Closed=false; };
    TMap<FIntPoint,FCell> Cells;
    int32 RejectedSupport=0,BlockedPoses=0,RejectedSteps=0,BlockedSweeps=0,RejectedReach=0;
    const auto Read=[&](FVector2D XY,FCell& C,bool CheckOccupancy=true,bool CurrentSupport=false)
    {
        C.XY=XY;const int32 Sector=Level.FindWadSector(XY);FVector2D Heights;
        if(!Level.GetSectorSurfaceHeights(Sector,Heights)) { return false; }
        C.Floor=Level.GetActorLocation().Z+Level.GetWalkingHeight(Sector);
        C.Ceiling=Level.GetActorLocation().Z+Level.GetSourceMovementCeiling(Sector);
        TArray<int32> Footprint;
        Level.GetOverlappingWadSectors(FVector(XY,Player.GetActorLocation().Z),Capsule->GetScaledCapsuleRadius(),Footprint);
        for(int32 Other:Footprint)
        {
            C.Floor=FMath::Max(C.Floor,Level.GetActorLocation().Z+Level.GetWalkingHeight(Other));
            C.Ceiling=FMath::Min(C.Ceiling,Level.GetActorLocation().Z+Level.GetSourceMovementCeiling(Other));
        }
        // A standing capsule can straddle a riser while its center remains in
        // the lower sector. Test that pose at its highest supporting floor.
        // The search origin must retain the player's real support instead of
        // hypothetically starting on top of an adjacent unclimbable ledge.
        if(CurrentSupport)
        { C.Floor=FMath::Max(Level.GetActorLocation().Z+Level.GetWalkingHeight(Sector),FMath::FloorToDouble(Player.GetActorLocation().Z-Half)); }
        if(C.Ceiling-C.Floor<60.0) { ++RejectedSupport;return false; }
        bool PhysicalSupport=false;
        for(int32 Sample=0;Sample<25&&!PhysicalSupport;++Sample)
        {
            const double Angle=(Sample-1)*2.0*PI/16.0;
            const double R=Capsule->GetScaledCapsuleRadius();
            // Source floor extent is flat. Exact boundary contact must not
            // disappear because the support probe was shrunk by .001 units.
            const FVector2D Square[]={{-R,-R},{0,-R},{R,-R},{R,0},{R,R},{0,R},{-R,R},{-R,0}};
            const FVector2D Offset=Sample==0?FVector2D::ZeroVector:Sample<17?FVector2D(FMath::Cos(Angle),FMath::Sin(Angle))*R:Square[Sample-17];
            FHitResult FloorHit;const FVector Probe(C.XY+Offset,C.Floor);
            PhysicalSupport=Player.GetWorld()->LineTraceSingleByChannel(FloorHit,Probe+FVector(0,0,3),Probe-FVector(0,0,3),ECC_Pawn,Query)
                &&Cast<ANativeWadLevel>(FloorHit.GetActor())&&FloorHit.GetComponent()&&FloorHit.GetComponent()->CanCharacterStepUp(const_cast<ANativeWadPlayer*>(&Player))
                &&FloorHit.ImpactNormal.Z>=Player.GetCharacterMovement()->GetWalkableFloorZ()
                &&FMath::Abs(FloorHit.ImpactPoint.Z-C.Floor)<=2.5;
        }
        if(!PhysicalSupport){++RejectedSupport;return false;}
        const bool Clear=!CheckOccupancy||!Player.GetWorld()->OverlapBlockingTestByChannel(FVector(XY,C.Floor+Half+1),FQuat::Identity,ECC_Pawn,Capsule->GetCollisionShape(),Query,Response);
        if(!Clear) { ++BlockedPoses; }return Clear;
    };
    const auto CanConnect=[&](const FCell& A,const FCell& B)
    {
        double Highest=FMath::Max(A.Floor,B.Floor),LowestCeiling=FMath::Min(A.Ceiling,B.Ceiling),Last=A.Floor;
        const int32 Samples=FMath::Max(4,FMath::CeilToInt(FVector2D::Distance(A.XY,B.XY)/4.0));
        for(int32 I=1;I<=Samples;++I)
        {
            // Riser-adjacent intermediate poses are tested by the raised
            // capsule sweep below, just as normal step-up clears a stair.
            FCell C;if(!Read(FMath::Lerp(A.XY,B.XY,double(I)/Samples),C,false)||FMath::Abs(C.Floor-Last)>Step) { ++RejectedSteps;return false; }
            Highest=FMath::Max(Highest,C.Floor);LowestCeiling=FMath::Min(LowestCeiling,C.Ceiling);Last=C.Floor;
        }
        if(LowestCeiling-Highest<60) { return false; }
        FHitResult Hit;
        const bool Clear=!Player.GetWorld()->SweepSingleByChannel(Hit,FVector(A.XY,Highest+Half+1),FVector(B.XY,Highest+Half+1),
            FQuat::Identity,ECC_Pawn,Capsule->GetCollisionShape(),Query,Response);
        if(!Clear) { ++BlockedSweeps; }return Clear;
    };
    const auto AttackSpot=[&](const FCell& C)
    {
        if(FVector2D::DistSquared(C.XY,Goal)>FMath::Square(Reach-10.0)) { return false; }
        const FVector EyePosition(C.XY,C.Floor+Eye);
        // Native melee traces 78 units in 3D; XY proximity alone can leave a
        // player below a ledge with no reachable strike.
        if(FVector::DistSquared(EyePosition,Target)>FMath::Square(Reach)) { ++RejectedReach;return false; }
        FHitResult Hit;
        return !Player.GetWorld()->LineTraceSingleByChannel(Hit,FVector(C.XY,C.Floor+Eye),Target,ECC_Visibility,Query);
    };
    struct FOpen {FIntPoint Key;double Score;};TArray<FOpen> Open;
    const FIntPoint Start(0,0);auto& First=Cells.Add(Start);First.Valid=Read(Origin,First,false,true);First.Cost=0;First.Parent=Start;
    if(!First.Valid) { return false; }
    Open.Add({Start,FMath::Max(0.0,FVector2D::Distance(Origin,Goal)-(Reach-10.0))});
    int32 Expanded=0;
    while(!Open.IsEmpty()&&Expanded++<MaxExpanded)
    {
        int32 Best=0;for(int32 I=1;I<Open.Num();++I) { if(Open[I].Score<Open[Best].Score) { Best=I; } }
        const FIntPoint Key=Open[Best].Key;Open.RemoveAtSwap(Best);
        if(Cells[Key].Closed) { continue; }
        Cells[Key].Closed=true;
        // Copy before inserting neighbors, which can reallocate the map.
        const FCell Current=Cells[Key];
        if(AttackSpot(Current))
        {
            FIntPoint Cursor=Key;
            while(Cursor!=Start) { const auto& C=Cells[Cursor];Out.Insert(C.XY,0);Cursor=C.Parent; }
            // Avoid steering through every tiny grid center. A shortcut is
            // accepted only through the same sampled floor/headroom checks
            // and real capsule sweep used for search edges.
            TArray<FVector2D> Smoothed;FCell Anchor=Cells[Start];
            for(int32 Index=0;Index<Out.Num();)
            {
                int32 NextIndex=Index;FCell NextCell;
                for(int32 Candidate=Out.Num()-1;Candidate>=Index;--Candidate)
                {
                    FCell Trial;
                    if(Read(Out[Candidate],Trial)&&CanConnect(Anchor,Trial))
                    { NextIndex=Candidate;NextCell=Trial;break; }
                }
                if(!Read(Out[NextIndex],NextCell)) { Out.Reset();return false; }
                Smoothed.Add(Out[NextIndex]);Anchor=NextCell;Index=NextIndex+1;
            }
            Out=MoveTemp(Smoothed);
            return !Out.IsEmpty();
        }
        for(int32 Y=-1;Y<=1;++Y) { for(int32 X=-1;X<=1;++X)
        {
            if(X==0&&Y==0) { continue; }
            const FIntPoint Next=Key+FIntPoint(X,Y);
            if(FMath::Abs(Next.X)>GridExtent||FMath::Abs(Next.Y)>GridExtent) { continue; }
            if(!Cells.Contains(Next))
            { FCell C;C.Valid=Read(Origin+FVector2D(Next.X*Grid,Next.Y*Grid),C);Cells.Add(Next,C); }
            auto& C=Cells[Next];if(!C.Valid||C.Closed) { continue; }
            const double Cost=Current.Cost+FVector2D::Distance(Current.XY,C.XY)+FMath::Abs(Current.Floor-C.Floor)*0.1;
            if(Cost>=C.Cost||!CanConnect(Current,C)) { continue; }
            C.Cost=Cost;C.Parent=Key;
            Open.Add({Next,Cost+FMath::Max(0.0,FVector2D::Distance(C.XY,Goal)-(Reach-10.0))});
        } }
    }
    UE_LOG(LogTemp,Display,TEXT("Combat pursuit has no checked walking path: origin %s, target %s, expanded %d, cells %d, support rejects %d, occupied poses %d, step rejects %d, blocked sweeps %d, 3D reach rejects %d."),
        *Player.GetActorLocation().ToString(),*Target.ToString(),Expanded,Cells.Num(),RejectedSupport,BlockedPoses,RejectedSteps,BlockedSweeps,RejectedReach);
    return false;
}

bool BuildWadCombatPursuitPath(const ANativeWadLevel& Level,const ANativeWadPlayer& Player,
    const ANativeWadGuardian& Enemy,TArray<FVector2D>& Out)
{
    return BuildWadReachPath(Level,Player,Enemy,Enemy.GetActorLocation()+FVector(0,0,Enemy.GetCapsuleComponent()->GetScaledCapsuleHalfHeight()*0.35),78.0,Out);
}
bool BuildWadPickupApproachPath(const ANativeWadLevel& Level,const ANativeWadPlayer& Player,
    const ANativeWadPickup& Pickup,TArray<FVector2D>& Out)
{
    return BuildWadReachPath(Level,Player,Pickup,Pickup.GetActorLocation(),60.0,Out);
}
