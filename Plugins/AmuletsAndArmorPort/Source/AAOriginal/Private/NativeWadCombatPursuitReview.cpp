#include "NativeWadCreatureTerrain.h"
#include "NativeWadCombatPursuitReview.h"
#include "NativeWadLevel.h"
#include "NativeWadPlayer.h"
#include "NativeWadEncounter.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"

bool WadReviewSegmentAvoidsSectors(const ANativeWadLevel& Level,FVector2D From,FVector2D To,
    double Radius,TConstArrayView<int32> AvoidSectors)
{
    if(AvoidSectors.IsEmpty()){return true;}
    if(From.ContainsNaN()||To.ContainsNaN()||!FMath::IsFinite(Radius)||Radius<0){return false;}
    const int32 Samples=FMath::Max(1,FMath::CeilToInt(FVector2D::Distance(From,To)/4.0));
    for(int32 I=0;I<=Samples;++I)
    {
        TArray<int32> Footprint;
        NativeWadCreatureTerrain::GetSquareSectors(Level,FVector(FMath::Lerp(From,To,double(I)/Samples),0),Radius+8,Footprint);
        for(int32 Sector:Footprint){if(AvoidSectors.Contains(Sector)){return false;}}
    }
    return true;
}

static bool BuildWadReachPath(const ANativeWadLevel& Level,const ANativeWadPlayer& Player,
    const AActor& IgnoredTarget,const FVector& Target,double Reach,TArray<FVector2D>& Out,TConstArrayView<int32> AvoidSectors={},const FVector2D* DirectTo=nullptr,double MinimumSourceFloor=-DBL_MAX,bool ExactWalkGoal=false)
{
    Out.Reset();
    const FVector2D Origin(Player.GetActorLocation()),Goal(Target);
    const auto* Capsule=Player.GetCapsuleComponent();
    const double Half=Capsule->GetScaledCapsuleHalfHeight(),Step=Player.GetCharacterMovement()->MaxStepHeight;
    const int32 StandingSector=Level.FindWadSector(Origin);
    if(StandingSector==INDEX_NONE)
    {UE_LOG(LogTemp,Display,TEXT("Pursuit origin reject: no source center sector at %s, mode %s."),*Player.GetActorLocation().ToString(),DirectTo?TEXT("direct"):TEXT("search"));return false;}
    const double Eye=Player.GetPawnViewLocation().Z-(Level.GetActorLocation().Z+Level.GetWalkingHeight(StandingSector));
    FCollisionQueryParams Query(SCENE_QUERY_STAT(WadReviewPursuit),false,&Player);Query.AddIgnoredActor(&IgnoredTarget);
    const FCollisionResponseParams Response(Capsule->GetCollisionResponseToChannels());
    constexpr double Grid = 8.0;
    constexpr int32 GridExtent = 48; // Keep the existing 384-unit search domain.
    constexpr int32 MaxExpanded = 4096; // Bound review work when no route exists.
    struct FCell { FVector2D XY;double Floor=0,Ceiling=0,Cost=DBL_MAX;FIntPoint Parent;bool Valid=false,Closed=false; };
    TMap<FIntPoint,FCell> Cells;
    int32 RejectedSupport=0,BlockedPoses=0,RejectedSteps=0,BlockedSweeps=0,RejectedReach=0;
    FString InitialReason;int32 InitialSector=INDEX_NONE,ProbeHits=0;double InitialMetadataFloor=0,ClosestProbeError=DBL_MAX;
    TArray<int32> InitialFootprint;FHitResult ClosestProbe;
    bool OriginPerchBridge=false;

    const auto Read=[&](FVector2D XY,FCell& C,bool CheckOccupancy=true,bool CurrentSupport=false)
    {
        if(!WadReviewSegmentAvoidsSectors(Level,XY,XY,Capsule->GetScaledCapsuleRadius(),AvoidSectors)){if(CurrentSupport){InitialReason=TEXT("avoided_footprint");}return false;}
        if(MinimumSourceFloor>-DBL_MAX)
        {
            // Optional review tactic: retain the entire source-square footprint
            // over the high arena. This is checked for origin, every candidate,
            // connection samples and smoothing, never just at endpoint centers.
            TArray<int32> PolicyFootprint;
            NativeWadCreatureTerrain::GetSquareSectors(Level,FVector(XY,Player.GetActorLocation().Z),Capsule->GetScaledCapsuleRadius(),PolicyFootprint);
            if(PolicyFootprint.IsEmpty()){if(CurrentSupport){InitialReason=TEXT("minimum_source_floor");}return false;}
            for(int32 PolicySector:PolicyFootprint)
            {if(Level.GetWalkingHeight(PolicySector)<MinimumSourceFloor){if(CurrentSupport){InitialReason=TEXT("minimum_source_floor");}return false;}}
        }
        C.XY=XY;const int32 Sector=Level.FindWadSector(XY);FVector2D Heights;
        if(!Level.GetSectorSurfaceHeights(Sector,Heights)) { if(CurrentSupport){InitialReason=TEXT("missing_source_heights");InitialSector=Sector;}return false; }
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
        if(CurrentSupport){InitialSector=Sector;InitialFootprint=Footprint;InitialMetadataFloor=C.Floor;}
        if(CurrentSupport)
        { C.Floor=FMath::Max(Level.GetActorLocation().Z+Level.GetWalkingHeight(Sector),FMath::FloorToDouble(Player.GetActorLocation().Z-Half)); }
        if(C.Ceiling-C.Floor<60.0) { if(CurrentSupport){InitialReason=TEXT("source_headroom");}++RejectedSupport;return false; }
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
            const bool ProbeHit=Player.GetWorld()->LineTraceSingleByChannel(FloorHit,Probe+FVector(0,0,3),Probe-FVector(0,0,3),ECC_Pawn,Query);
            if(CurrentSupport&&ProbeHit)
            {
                ++ProbeHits;const double Error=FMath::Abs(FloorHit.ImpactPoint.Z-C.Floor);
                if(Error<ClosestProbeError){ClosestProbeError=Error;ClosestProbe=FloorHit;}
            }
            PhysicalSupport=ProbeHit&&Cast<ANativeWadLevel>(FloorHit.GetActor())&&FloorHit.GetComponent()&&FloorHit.GetComponent()->CanCharacterStepUp(const_cast<ANativeWadPlayer*>(&Player))
                &&FloorHit.ImpactNormal.Z>=Player.GetCharacterMovement()->GetWalkableFloorZ()
                &&FMath::Abs(FloorHit.ImpactPoint.Z-C.Floor)<=2.5;
        }
        if(!PhysicalSupport&&CurrentSupport)
        {
            // A rounded capsule may be standing partway across an actual
            // small riser. Its feet-derived floor is not itself a horizontal
            // source plane, so the candidate-pose flat rays can all miss.
            // Validate ONLY this real current pose through a fresh native
            // capsule floor query; never raise the modeled support to a
            // hypothetical adjacent top or relax candidate-pose checks.
            FFindFloorResult Actual;Player.GetCharacterMovement()->FindFloor(Player.GetActorLocation(),Actual,false);
            bool SourceContact=false;
            for(int32 SourceSector:Footprint)
            {SourceContact|=FMath::Abs(Actual.HitResult.ImpactPoint.Z-(Level.GetActorLocation().Z+Level.GetWalkingHeight(SourceSector)))<=2.5;}
            const auto* Component=Actual.HitResult.GetComponent();
            // Native riser proxies have 0.25-unit half thickness. Their real
            // walkable top can support a rounded capsule just outside the exact
            // source polygon/circle footprint. For ONLY the actual grounded
            // origin, trust fresh same-level native support within the engine's
            // existing floor gap and normal step height. SourceContact remains
            // diagnostic; every hypothetical pose still requires the unchanged
            // metadata, flat support, headroom and physical segment checks.
            PhysicalSupport=Player.GetCharacterMovement()->IsMovingOnGround()
                &&Actual.IsWalkableFloor()&&Actual.HitResult.GetActor()==&Level&&Component
                &&Component->CanCharacterStepUp(const_cast<ANativeWadPlayer*>(&Player))
                &&Actual.GetDistanceToFloor()>=0&&Actual.GetDistanceToFloor()<=UCharacterMovementComponent::MAX_FLOOR_DIST+.1
                &&FMath::Abs(Actual.HitResult.ImpactPoint.Z-(Player.GetActorLocation().Z-Half))<=Step+2.5;
            if(!PhysicalSupport&&Player.GetCharacterMovement()->IsMovingOnGround())
            {
                // FindFloor shrinks its capsule for edge rejection. A real
                // rounded contact on a thin native riser can disappear from
                // that query while the full player capsule still touches it.
                // Independently establish ONLY the actual origin contact;
                // hypothetical source poses retain their original flat tests.
                const FVector Start=Player.GetActorLocation();
                const double Drop=Start.Z-Half-InitialMetadataFloor;
                FHitResult Contact;
                const bool Hit=Player.GetWorld()->SweepSingleByChannel(Contact,Start,
                    Start-FVector(0,0,UCharacterMovementComponent::MAX_FLOOR_DIST),
                    FQuat::Identity,ECC_Pawn,Capsule->GetCollisionShape(),Query,Response);
                const auto* Support=Contact.GetComponent();
                OriginPerchBridge=Drop>=0.0&&Drop<=Step&&Hit&&!Contact.bStartPenetrating
                    &&Contact.Distance>=0.0&&Contact.Distance<=UCharacterMovementComponent::MAX_FLOOR_DIST
                    &&Contact.GetActor()==&Level&&Support
                    &&Support->CanCharacterStepUp(const_cast<ANativeWadPlayer*>(&Player))
                    &&Contact.ImpactNormal.Z>=Player.GetCharacterMovement()->GetWalkableFloorZ();
                PhysicalSupport=OriginPerchBridge;
                static double NextPerchLog=0;
                const double PerchNow=Player.GetWorld()->GetTimeSeconds();
                if(OriginPerchBridge&&PerchNow>=NextPerchLog)
                {
                    NextPerchLog=PerchNow+2;
                    UE_LOG(LogTemp,Display,TEXT("Pursuit actual full-capsule perch bridge: origin %s source drop %.3f max step %.3f contact %s distance %.3f hitZ %.3f; first edge still requires actual horizontal and destination-down sweeps."),
                        *Start.ToString(),Drop,Step,*GetNameSafe(Support),Contact.Distance,Contact.ImpactPoint.Z);
                }
            }
            static double NextContactLog=0;const double Now=Player.GetWorld()->GetTimeSeconds();
            if(Now>=NextContactLog)
            {
                NextContactLog=Now+2;
                UE_LOG(LogTemp,Display,TEXT("Pursuit actual support fallback: accepted %d origin %s modeledFloor %.3f metadataHighest %.3f sourceContact %d freshBlocking %d freshWalkable %d freshFloorDist %.3f freshLineDist %.3f lineTrace %d actor %s component %s hitZ %.3f normalZ %.3f stepUp %d; modeled pose unchanged."),
                    PhysicalSupport,*Player.GetActorLocation().ToString(),C.Floor,InitialMetadataFloor,SourceContact,Actual.bBlockingHit,Actual.IsWalkableFloor(),Actual.FloorDist,Actual.LineDist,Actual.bLineTrace,
                    *GetNameSafe(Actual.HitResult.GetActor()),*GetNameSafe(Component),Actual.HitResult.ImpactPoint.Z,Actual.HitResult.ImpactNormal.Z,Component&&Component->CanCharacterStepUp(const_cast<ANativeWadPlayer*>(&Player)));
            }
        }
        if(!PhysicalSupport){if(CurrentSupport){InitialReason=TEXT("physical_support");}++RejectedSupport;return false;}
        const bool Clear=!CheckOccupancy||!Player.GetWorld()->OverlapBlockingTestByChannel(FVector(XY,C.Floor+Half+1),FQuat::Identity,ECC_Pawn,Capsule->GetCollisionShape(),Query,Response);
        if(!Clear) { ++BlockedPoses; }return Clear;
    };
    const auto CanConnect=[&](const FCell& A,const FCell& B)
    {
        if(!WadReviewSegmentAvoidsSectors(Level,A.XY,B.XY,Capsule->GetScaledCapsuleRadius(),AvoidSectors)){return false;}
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
        if(!Clear) { ++BlockedSweeps;return false; }
        if(OriginPerchBridge&&A.XY.Equals(Origin,0.001))
        {
            // This is an escape from a measured current contact, never a
            // navigation surface. Check the real capsule's horizontal route
            // and its complete landing descent without ignoring other bodies.
            const FVector Start=Player.GetActorLocation();
            const FVector Across(B.XY,Start.Z),Landing(B.XY,B.Floor+Half+1);
            if(Landing.Z>Start.Z||Start.Z-Landing.Z>Step
                ||Player.GetWorld()->SweepSingleByChannel(Hit,Start,Across,FQuat::Identity,
                    ECC_Pawn,Capsule->GetCollisionShape(),Query,Response)
                ||Player.GetWorld()->SweepSingleByChannel(Hit,Across,Landing,FQuat::Identity,
                    ECC_Pawn,Capsule->GetCollisionShape(),Query,Response))
            { ++BlockedSweeps;return false; }
        }
        return true;
    };
    FCell WalkEnd;
    if(ExactWalkGoal&&!Read(Goal,WalkEnd)){return false;}
    const auto AttackSpot=[&](const FCell& C)
    {
        if(ExactWalkGoal)
        { return FVector2D::DistSquared(C.XY,Goal)<=FMath::Square(Grid*2)&&CanConnect(C,WalkEnd); }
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
    if(!First.Valid)
    {
        static TWeakObjectPtr<const ANativeWadPlayer> LastPlayer;static double NextLog=0;
        const double Time=Player.GetWorld()->GetTimeSeconds();
        if(LastPlayer.Get()!=&Player||Time>=NextLog)
        {
            LastPlayer=&Player;NextLog=Time+2;FString Footprint;
            for(int32 Sector:InitialFootprint)
            {Footprint+=FString::Printf(TEXT(" %d:%.3f/%.3f"),Sector,Level.GetWalkingHeight(Sector),Level.GetSourceMovementCeiling(Sector));}
            const auto* Movement=Player.GetCharacterMovement();const auto& Floor=Movement->CurrentFloor;
            UE_LOG(LogTemp,Display,TEXT("Pursuit origin reject: reason %s mode %s origin %s goal %s sector %d metadataHighest %.3f resolvedFloor %.3f ceiling %.3f actualFeet %.3f half %.3f radius %.3f movementMode %d grounded %d floorDist %.3f currentFloor %s/%s hitZ %.3f normalZ %.3f footprint[%s]; probeHits %d closestProbe %s/%s z %.3f dz %.3f normalZ %.3f stepUp %d."),
                *InitialReason,DirectTo?TEXT("direct"):TEXT("search"),*Player.GetActorLocation().ToString(),*(DirectTo?FVector(*DirectTo,Target.Z):Target).ToString(),InitialSector,InitialMetadataFloor,First.Floor,First.Ceiling,
                Player.GetActorLocation().Z-Half,Half,Capsule->GetScaledCapsuleRadius(),int32(Movement->MovementMode),Movement->IsMovingOnGround(),Floor.FloorDist,
                *GetNameSafe(Floor.HitResult.GetActor()),*GetNameSafe(Floor.HitResult.GetComponent()),Floor.HitResult.ImpactPoint.Z,Floor.HitResult.ImpactNormal.Z,*Footprint,
                ProbeHits,*GetNameSafe(ClosestProbe.GetActor()),*GetNameSafe(ClosestProbe.GetComponent()),ClosestProbe.ImpactPoint.Z,ClosestProbeError==DBL_MAX?-1.0:ClosestProbeError,ClosestProbe.ImpactNormal.Z,
                ClosestProbe.GetComponent()&&ClosestProbe.GetComponent()->CanCharacterStepUp(const_cast<ANativeWadPlayer*>(&Player)));
        }
        return false;
    }
    if(DirectTo)
    {
        FCell Last;if(!Read(*DirectTo,Last)||!CanConnect(First,Last)){return false;}
        Out.Add(*DirectTo);return true; // Physical segment validation, not melee arrival.
    }
    const double GoalAllowance=ExactWalkGoal?0.0:Reach-10.0;
    Open.Add({Start,FMath::Max(0.0,FVector2D::Distance(Origin,Goal)-GoalAllowance)});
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
            if(ExactWalkGoal&&(Out.IsEmpty()||!Out.Last().Equals(Goal,0.001))) { Out.Add(Goal); }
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
            Open.Add({Next,Cost+FMath::Max(0.0,FVector2D::Distance(C.XY,Goal)-GoalAllowance)});
        } }
    }
    UE_LOG(LogTemp,Display,TEXT("Combat pursuit has no checked walking path: origin %s, target %s, expanded %d, cells %d, support rejects %d, occupied poses %d, step rejects %d, blocked sweeps %d, 3D reach rejects %d."),
        *Player.GetActorLocation().ToString(),*Target.ToString(),Expanded,Cells.Num(),RejectedSupport,BlockedPoses,RejectedSteps,BlockedSweeps,RejectedReach);
    return false;
}

bool BuildWadCombatPursuitPath(const ANativeWadLevel& Level,const ANativeWadPlayer& Player,
    const ANativeWadGuardian& Enemy,TArray<FVector2D>& Out,TConstArrayView<int32> AvoidSectors,double MinimumSourceFloor)
{
    return BuildWadReachPath(Level,Player,Enemy,Enemy.GetActorLocation()+FVector(0,0,Enemy.GetCapsuleComponent()->GetScaledCapsuleHalfHeight()*0.35),78.0,Out,AvoidSectors,nullptr,MinimumSourceFloor);
}
bool BuildWadGroundedWalkPath(const ANativeWadLevel& Level,const ANativeWadPlayer& Player,
    FVector2D Goal,TArray<FVector2D>& Out,TConstArrayView<int32> AvoidSectors)
{
    if(!Player.GetCharacterMovement()->IsMovingOnGround()||Player.CanFly()){Out.Reset();return false;}
    return BuildWadReachPath(Level,Player,Player,FVector(Goal,Player.GetPawnViewLocation().Z),0,
        Out,AvoidSectors,nullptr,-DBL_MAX,true);
}
bool BuildWadPickupApproachPath(const ANativeWadLevel& Level,const ANativeWadPlayer& Player,
    const ANativeWadPickup& Pickup,TArray<FVector2D>& Out)
{
    return BuildWadReachPath(Level,Player,Pickup,Pickup.GetActorLocation(),60.0,Out);
}

bool WadReviewGroundSegmentSafe(const ANativeWadLevel& Level,const ANativeWadPlayer& Player,
    const AActor& IgnoredTarget,FVector2D To,TConstArrayView<int32> AvoidSectors,double MinimumSourceFloor)
{
    TArray<FVector2D> Segment;
    return BuildWadReachPath(Level,Player,IgnoredTarget,Player.GetPawnViewLocation(),78,Segment,AvoidSectors,&To,MinimumSourceFloor);
}

bool WadReviewCanWalkOverNativeStep(const ANativeWadLevel& Level,const ANativeWadPlayer& Player,
    const FHitResult& Obstacle,FVector2D Goal)
{
    const auto* Movement=Player.GetCharacterMovement();const auto* Component=Obstacle.GetComponent();
    if(!Movement->IsMovingOnGround()||Player.CanFly()||Obstacle.GetActor()!=&Level||!Component
        ||Obstacle.bStartPenetrating||!Component->CanCharacterStepUp(const_cast<ANativeWadPlayer*>(&Player))) { return false; }
    const auto* Capsule=Player.GetCapsuleComponent();const FVector Start=Player.GetActorLocation();
    const double Feet=Start.Z-Capsule->GetScaledCapsuleHalfHeight();
    const double Rise=Component->Bounds.Origin.Z+Component->Bounds.BoxExtent.Z-Feet;
    if(Rise<0||Rise>Movement->MaxStepHeight){return false;}
    const FVector2D Offset=Goal-FVector2D(Start);
    const double Across=FMath::Min(Offset.Size(),FMath::Max(32.0,
        Obstacle.Distance+2*Capsule->GetScaledCapsuleRadius()+4));
    if(Across<=0){return false;}
    return WadReviewGroundSegmentSafe(Level,Player,Player,FVector2D(Start)+Offset.GetSafeNormal()*Across);
}
