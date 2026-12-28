#include "NativeWadRecoveryTrailReview.h"
#include "NativeWadLevel.h"
#include "NativeWadPlayer.h"
#include "Components/CapsuleComponent.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace NativeWadRecoveryTrailReview
{
    namespace
    {
        constexpr double Reach = 2.0, MaximumMove = 24.0, MaximumArc = 32.0;
        bool FinitePoint(const FVector& Point)
        { return FMath::IsFinite(Point.X) && FMath::IsFinite(Point.Y) && FMath::IsFinite(Point.Z); }
        bool ShortMovement(const FVector& Previous, const FVector& Current)
        { return FinitePoint(Previous) && FinitePoint(Current) && FVector::Dist2D(Previous,Current) <= MaximumMove
            && FMath::Abs(Current.Z-Previous.Z)<=44.0; }
        struct FSupport { double Floor=0, Ceiling=0; };
        bool ReadSupport(ANativeWadLevel& Level, const FVector& Point, FSupport& Out)
        {
            const int32 Sector = Level.FindWadSector(FVector2D(Point)); FVector2D Heights;
            if (Sector == INDEX_NONE || !Level.GetSectorSurfaceHeights(Sector,Heights)) { return false; }
            const FTransform Transform = Level.GetActorTransform();
            const FVector Local = Transform.InverseTransformPosition(Point);
            Out.Floor = Transform.TransformPosition(FVector(Local.X,Local.Y,Level.GetWalkingHeight(Sector))).Z;
            Out.Ceiling = Transform.TransformPosition(FVector(Local.X,Local.Y,Heights.Y)).Z;
            return FMath::IsFinite(Out.Floor) && FMath::IsFinite(Out.Ceiling);
        }
        bool SupportedPath(ANativeWadLevel& Level, const FVector& Start, const FVector& Target,
            double HalfHeight, double MaxStep, FSupport& End)
        {
            FSupport Previous;
            if (!ReadSupport(Level,Start,Previous) || !SupportAllows(Previous.Floor,Previous.Ceiling,Previous.Floor,HalfHeight,MaxStep)) { return false; }
            const int32 Samples = FMath::Max(1,FMath::CeilToInt(FVector::Dist2D(Start,Target)/4.0));
            for (int32 Index=1;Index<=Samples;++Index)
            {
                FSupport Current;
                if (!ReadSupport(Level,FMath::Lerp(Start,Target,double(Index)/Samples),Current)
                    || !SupportAllows(Current.Floor,Current.Ceiling,Previous.Floor,HalfHeight,MaxStep)) { return false; }
                Previous = Current;
            }
            End = Previous; return true;
        }
    }
    int32 AdvanceReached(TConstArrayView<FVector> Trail, int32 Pending,
        const FVector& Previous, const FVector& Current, bool bHavePrevious)
    {
        if (Pending<0 || Pending>Trail.Num() || !FinitePoint(Current)
            || (bHavePrevious && !ShortMovement(Previous,Current))) { return Pending; }
        const FVector From = bHavePrevious ? Previous : Current;
        const FVector Movement=Current-From; const double LengthSquared=Movement.SizeSquared(); double PreviousAlong=-1;
        while (Pending<Trail.Num() && FinitePoint(Trail[Pending])
            && FMath::PointDistToSegment(Trail[Pending],From,Current)<=Reach)
        {
            const double Along=LengthSquared>UE_SMALL_NUMBER
                ? FMath::Clamp(FVector::DotProduct(Trail[Pending]-From,Movement)/LengthSquared,0.0,1.0) : 1.0;
            if (Along<PreviousAlong && FVector::Dist(Trail[Pending],Current)>Reach) { break; }
            PreviousAlong=FMath::Max(PreviousAlong,Along); ++Pending;
        }
        return Pending;
    }
    // A capsule ascending a stair can be directly under a recorded point.
    // Turning back and forth over its XY never gets up onto the step. Take
    // another run from a nearby, already walked point on the same straight.
    int32 StairApproach(TConstArrayView<FVector> Trail, int32 Pending, const FVector& Position, int32 Attempt)
    {
        if (Pending<=0 || !Trail.IsValidIndex(Pending) || Attempt<0 || Attempt>=4 || !FinitePoint(Position))
        { return INDEX_NONE; }
        const FVector Lip=Trail[Pending];
        const double Rise=Lip.Z-Position.Z;
        if (!FinitePoint(Lip) || Rise<=Reach || Rise>12. || FVector::Dist2D(Position,Lip)>4.) { return INDEX_NONE; }
        const double Distance=7.+3.*Attempt;
        double Arc=0.;
        for (int32 I=Pending-1;I>=0 && Pending-I<=32;--I)
        {
            if (!FinitePoint(Trail[I])) { return INDEX_NONE; }
            Arc+=FVector::Dist(Trail[I],Trail[I+1]);
            if (Arc>MaximumArc || FMath::Abs(Trail[I].Z-Lip.Z)>24.) { return INDEX_NONE; }
            if (FVector::Dist2D(Trail[I],Lip)<Distance) { continue; }
            if (Trail[I].Z>=Lip.Z || FVector::Dist2D(Trail[I],Lip)>20.) { return INDEX_NONE; }
            for (int32 J=I+1;J<Pending;++J)
            {
                if (FMath::PointDistToSegment(FVector(Trail[J].X,Trail[J].Y,0),
                    FVector(Trail[I].X,Trail[I].Y,0),FVector(Lip.X,Lip.Y,0))>Reach) { return INDEX_NONE; }
            }
            return I;
        }
        return INDEX_NONE;
    }
    bool ChordFollowsTrail(TConstArrayView<FVector> Trail, int32 Pending,
        int32 TargetIndex, const FVector& Current)
    {
        if (Pending<0 || TargetIndex<Pending || !Trail.IsValidIndex(TargetIndex)
            || TargetIndex-Pending>=128 || !FinitePoint(Current) || !FinitePoint(Trail[TargetIndex])) { return false; }
        double Arc = 0; FVector Previous = Current;
        for (int32 Index=Pending;Index<=TargetIndex;++Index)
        {
            if (!FinitePoint(Trail[Index])) { return false; }
            Arc += FVector::Dist(Previous,Trail[Index]); Previous = Trail[Index];
            if (Arc>MaximumArc || FMath::PointDistToSegment(Trail[Index],Current,Trail[TargetIndex])>Reach) { return false; }
        }
        return true;
    }
    bool SupportAllows(double Floor, double Ceiling, double PreviousFloor,
        double CapsuleHalfHeight, double MaxStepHeight)
    {
        return FMath::IsFinite(Floor) && FMath::IsFinite(Ceiling) && FMath::IsFinite(PreviousFloor)
            && FMath::IsFinite(CapsuleHalfHeight) && CapsuleHalfHeight>0
            && FMath::IsFinite(MaxStepHeight) && MaxStepHeight>=0
            && FMath::Abs(Floor-PreviousFloor)<=MaxStepHeight
            && Ceiling-Floor>=CapsuleHalfHeight*2.0+2.5;
    }
    bool ObserveMotion(ANativeWadLevel& Level,const ANativeWadPlayer& Player,FState& State)
    {
        auto& Motion=State.Motion;if(!Motion.Error.IsEmpty()){return false;}
        const FVector Position=Player.GetActorLocation();const auto* Move=Player.GetCharacterMovement();
        Motion.AttemptPosition=Position;Motion.LastSampleAt=Player.GetWorld()->GetTimeSeconds();
        const auto Reject=[&](const TCHAR* Why){Motion.Error=Why;Motion.LastReason=Why;return false;};
        if(!FinitePoint(Position)||!Move||Player.IsDefeated()||Player.CanFly()||Player.GetWorld()!=Level.GetWorld())
        {return Reject(TEXT("Recovery motion observation lost its living nonflying native capsule/world."));}
        if(Motion.bHavePosition&&Motion.Level.Get()!=&Level){return Reject(TEXT("Recovery motion observation changed native worlds."));}
        ++Motion.Samples;
        if(!Move->IsMovingOnGround()&&!State.Collapse.Active())
        {
            if(Motion.bHaveGrounded||State.bHavePrevious){return Reject(TEXT("Recovery motion observation left its supported grounded path."));}
            // Native revival may start airborne. No path credit is recorded
            // until its first real entrance landing.
            Motion.Deferred.Reset();
            Motion.LastReason=TEXT("Waiting for first native entrance landing; no original path credit.");
        }
        else if(State.Collapse.Active())
        {
            // Its separate native descent/rejoin witness owns this interval;
            // none of these points consume the retired original3D span.
            Motion.Deferred.Reset();
            // The admitted airborne descent has its own native corridor,
            // gravity and timeout checks in Collapse::Plan, called this tick.
            // Grounded utility pauses still require each actual short motion.
            if(Move->IsMovingOnGround()&&!State.Collapse.SawFalling)
            {
                if(Motion.bHavePosition&&!ShortMovement(Motion.Position,Position))
                {return Reject(TEXT("A single grounded stair-approach motion exceeded24/44."));}
                State.Collapse.Previous=Position;
            }
            else if(Move->IsMovingOnGround()&&State.Collapse.Phase==NativeWadRecoveryCollapseReview::EPhase::Rejoin)
            {
                if(Motion.bHavePosition&&!ShortMovement(Motion.Position,Position))
                {return Reject(TEXT("A single grounded stair-rejoin motion exceeded24/44."));}
                State.Collapse.Previous=Position;
            }
            Motion.LastReason=TEXT("Separate scripted stair witness owns native descent/rejoin; no retired-point credit.");
        }
        else
        {
            if(Motion.bHavePosition&&Motion.bHaveGrounded&&!ShortMovement(Motion.Position,Position))
            {return Reject(TEXT("A single observed recovery motion exceeded the unchanged24-unit/44-vertical bound."));}
            if(Motion.bHavePosition&&Motion.bHaveGrounded&&Motion.Position!=Position)
            {
                if(Motion.Deferred.Num()>=256){return Reject(TEXT("Recovery motion observation exceeded256 unplanned actual short segments."));}
                FMotionSegment Segment;Segment.From=Motion.Position;Segment.To=Position;Motion.Deferred.Add(Segment);
                Motion.PeakDeferred=FMath::Max(Motion.PeakDeferred,Motion.Deferred.Num());Motion.LastReason=TEXT("Deferred one actual bounded grounded motion without cursor credit.");
            }
            else{Motion.LastReason=TEXT("First grounded observation or exact stationary duplicate; no motion discarded.");}
        }
        Motion.Level=&Level;Motion.Position=Position;Motion.bHavePosition=true;Motion.bHaveGrounded|=Move->IsMovingOnGround();return true;
    }
    FPlan Plan(ANativeWadLevel& Level, const ANativeWadPlayer& Player,
        TConstArrayView<FVector> Trail, FState& State)
    {
        FPlan Result; const FVector Position = Player.GetActorLocation(); Result.SteeringTarget = Position;
        const auto Reject = [&](const TCHAR* Reason) { Result.bRejected=true; Result.Reason=Reason; Result.NextIndex=State.NextIndex; return Result; };
        if (Trail.IsEmpty() || State.NextIndex<0 || State.NextIndex>Trail.Num() || !FinitePoint(Position))
        { return Reject(TEXT("Recovery trail or pending cursor is invalid.")); }
        if (State.TrailCount==INDEX_NONE) { State.TrailCount=Trail.Num(); State.BoundLevel=&Level; }
        if (State.TrailCount!=Trail.Num() || State.BoundLevel.Get()!=&Level || Player.GetWorld()!=Level.GetWorld())
        { return Reject(TEXT("Recovery trail or original world changed during replay.")); }
        const auto* Movement=Player.GetCharacterMovement(); const auto* Capsule=Player.GetCapsuleComponent();
        if (Player.IsDefeated() || !Movement || !Capsule || Player.CanFly())
        { return Reject(TEXT("Grounded recovery lost its actual living walking capsule.")); }
        if(!State.Motion.Error.IsEmpty()){return Reject(*State.Motion.Error);}
        if(State.Motion.bHavePosition&&!State.Motion.Position.Equals(Position,0.0001))
        {return Reject(TEXT("Recovery changed position after its required physical observation."));}
        const int32 Revision=State.Collapse.Revision;
        const auto Rejoin=NativeWadRecoveryCollapseReview::Plan(Level,Player,Trail,State.NextIndex,State.Collapse);
        Result.bGeometryEvent=Revision!=State.Collapse.Revision;
        if(Rejoin.Handled)
        {
            Result.bRejected=Rejoin.Rejected;Result.bWait=Rejoin.Wait;Result.bReleaseInputOnly=Rejoin.ReleaseInputOnly;
            Result.bBrake=Rejoin.Brake;Result.SteeringTarget=Rejoin.Target;Result.Reason=Rejoin.Reason;Result.NextIndex=State.NextIndex;
            if(State.Collapse.Phase!=NativeWadRecoveryCollapseReview::EPhase::None)
            {State.Motion.Deferred.Reset();}
            if(!Rejoin.Complete){return Result;}
            State.NextIndex=Rejoin.ResumeIndex;State.PreviousPosition=Position;State.bHavePrevious=true;
        }
        if (!Movement->IsMovingOnGround())
        {
            if (State.bHavePrevious) { return Reject(TEXT("Recovery left its supported grounded path.")); }
            Result.bWait=true; Result.Reason=TEXT("Waiting for native entrance landing after Space revival."); return Result;
        }
        if(State.Motion.bHavePosition)
        {
            // Validate a contiguous queue before changing its ordered cursor.
            // Never replace several physical segments by their endpoint chord.
            FVector Previous=State.bHavePrevious?State.PreviousPosition
                :(State.Motion.Deferred.IsEmpty()?Position:State.Motion.Deferred[0].From);
            int32 Next=State.NextIndex;
            for(const auto& Segment:State.Motion.Deferred)
            {
                if(!Previous.Equals(Segment.From,0.0001)||!ShortMovement(Segment.From,Segment.To))
                {return Reject(TEXT("Deferred recovery motion is discontinuous or exceeds its unchanged short-segment guard."));}
                Next=AdvanceReached(Trail,Next,Segment.From,Segment.To,true);Previous=Segment.To;
            }
            if(!Previous.Equals(Position,0.0001))
            {return Reject(TEXT("Recovery planning has no observed physical path from its previous sample."));}
            Next=AdvanceReached(Trail,Next,Position,Position,false);
            State.NextIndex=Next;State.Motion.AppliedSegments+=State.Motion.Deferred.Num();State.Motion.Deferred.Reset();
            State.Motion.LastPlannedAt=Player.GetWorld()->GetTimeSeconds();
        }
        else
        {
            if (State.bHavePrevious && !ShortMovement(State.PreviousPosition,Position))
            { return Reject(TEXT("A flight/teleport-sized movement cannot consume recorded breadcrumbs.")); }
            State.NextIndex=AdvanceReached(Trail,State.NextIndex,State.PreviousPosition,Position,State.bHavePrevious);
        }
        State.PreviousPosition=Position; State.bHavePrevious=true; Result.NextIndex=State.NextIndex;
        if (State.NextIndex==Trail.Num())
        { Result.bComplete=true; Result.Reason=TEXT("Every recorded breadcrumb was physically reached."); return Result; }
        if (!FinitePoint(Trail[State.NextIndex])) { return Reject(TEXT("Pending recovery breadcrumb is nonfinite.")); }
        const double Half=Capsule->GetScaledCapsuleHalfHeight(), MaxStep=Movement->MaxStepHeight;
        FSupport StartSupport;
        if (!ReadSupport(Level,Position,StartSupport)) { return Reject(TEXT("Current recovery position has no native supporting sector.")); }
        // A failed farther shortcut only falls back to the pending actual point.
        // Missing floor/headroom on that immediate path waits instead of steering
        // into a changed drop, low ceiling or nonexistent sector.
        FSupport PendingSupport;
        if (!SupportedPath(Level,Position,Trail[State.NextIndex],Half,MaxStep,PendingSupport))
        { Result.bWait=true; Result.Reason=TEXT("Pending recorded path currently lacks safe walking support/headroom."); return Result; }
        Result.TargetIndex=State.NextIndex; Result.SteeringTarget=Trail[State.NextIndex];
        const auto Shape=FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(),Half);
        FCollisionQueryParams Query(SCENE_QUERY_STAT(RecoveryRecordedTrail),false,&Player); Query.bFindInitialOverlaps=false;
        const FCollisionResponseParams Response(Capsule->GetCollisionResponseToChannels());
        double Arc=0; FVector Previous=Position; bool bClearTarget=false;
        for (int32 Index=State.NextIndex;Index<Trail.Num() && Index-State.NextIndex<128;++Index)
        {
            if (!FinitePoint(Trail[Index])) { return Reject(TEXT("Recovery lookahead contains a nonfinite point.")); }
            Arc+=FVector::Dist(Previous,Trail[Index]); Previous=Trail[Index]; if (Arc>MaximumArc) { break; }
            if (!ChordFollowsTrail(Trail,State.NextIndex,Index,Position)) { continue; }
            FSupport End;
            if (!SupportedPath(Level,Position,Trail[Index],Half,MaxStep,End)) { continue; }
            const FVector Target(Trail[Index].X,Trail[Index].Y,Position.Z+End.Floor-StartSupport.Floor);
            FHitResult Hit;
            if (Player.GetWorld()->SweepSingleByChannel(Hit,Position,Target,FQuat::Identity,ECC_Pawn,Shape,Query,Response)
                || Player.GetWorld()->OverlapBlockingTestByChannel(Target,FQuat::Identity,ECC_Pawn,Shape,Query,Response)) { continue; }
            Result.TargetIndex=Index; Result.SteeringTarget=Trail[Index]; bClearTarget=true;
        }
        const double Now=Player.GetWorld()->GetTimeSeconds();
        if (State.WatchedIndex!=State.NextIndex)
        {
            State.WatchedIndex=State.NextIndex;
            State.ApproachIndex=INDEX_NONE;
            State.ApproachAttempts=0;
            State.WatchedSince=Now;
        }
        if (State.ApproachIndex==INDEX_NONE && Now-State.WatchedSince>0.75 && Movement->IsMovingOnGround())
        {
            State.ApproachIndex=StairApproach(Trail,State.NextIndex,Position,State.ApproachAttempts);
            if (State.ApproachIndex!=INDEX_NONE)
            {
                ++State.ApproachAttempts;
                State.WatchedSince=Now;
                UE_LOG(LogTemp,Display,TEXT("Recovery reapproaching stair %d from reached point %d, attempt %d."),
                    State.NextIndex,State.ApproachIndex,State.ApproachAttempts);
            }
        }
        if (State.ApproachIndex!=INDEX_NONE)
        {
            const FVector Back=Trail[State.ApproachIndex];
            FSupport Support;
            FHitResult Block;
            if (Now-State.WatchedSince>0.65 || FVector::Dist2D(Position,Back)<=Reach ||
                !SupportedPath(Level,Position,Back,Half,MaxStep,Support) ||
                Player.GetWorld()->SweepSingleByChannel(Block,Position,FVector(Back.X,Back.Y,Position.Z),
                    FQuat::Identity,ECC_Pawn,Shape,Query,Response))
            {
                State.ApproachIndex=INDEX_NONE;
                State.WatchedSince=Now;
            }
            else
            {
                // Steering alone changes. AdvanceReached still needs the real
                // ordered 3D crossing and the door probe stays on the pending point.
                Result.SteeringTarget=Back;
                Result.bBrake=FVector::DotProduct((Back-Position).GetSafeNormal2D(),Movement->Velocity.GetSafeNormal2D())<0.85;
                Result.Reason=TEXT("Walk back along a supported approach to the pending stair.");
                return Result;
            }
        }
        const FVector Heading=(Result.SteeringTarget-Position).GetSafeNormal2D();
        const FVector Velocity=Movement->Velocity.GetSafeNormal2D();
        Result.bBrake=!bClearTarget || (Movement->Velocity.SizeSquared2D()>100
            && FVector::DotProduct(Heading,Velocity)<0.85);
        Result.Reason=bClearTarget ? TEXT("Follow a capsule-clear supported chord of the actually recorded path without resetting velocity.")
            : TEXT("Brake and approach only the next recorded point; no safe farther chord is available.");
        return Result;
    }
}
