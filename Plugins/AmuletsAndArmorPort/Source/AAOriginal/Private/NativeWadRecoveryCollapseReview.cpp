#include "NativeWadRecoveryCollapseReview.h"
#include "NativeWadCombatPursuitReview.h"
#include "NativeWadLevel.h"
#include "NativeWadPlayer.h"
#include "NativeWadScript.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace NativeWadRecoveryCollapseReview
{
    namespace
    {
        constexpr int32 Stairs[]{126,132,133,134,135,136};
        bool IsStair(int32 Sector){for(int32 Value:Stairs){if(Value==Sector){return true;}}return false;}
        bool Finite(FVector P){return FMath::IsFinite(P.X)&&FMath::IsFinite(P.Y)&&FMath::IsFinite(P.Z);}
        bool Geometry(const ANativeWadLevel& Level,FString* Error=nullptr)
        {
            const auto Refuse=[&](const TCHAR* Why){if(Error){*Error=Why;}return false;};
            const auto* World=Level.GetWorld();
            if(!World||(!World->GetMapName().EndsWith(TEXT("L12"))&&!World->URL.Map.EndsWith(TEXT("/L12")))){return Refuse(TEXT("not actual L12 world"));}
            const auto* Activity=Level.GetWadActivity(5);if(!Activity){return Refuse(TEXT("persisted activity5 missing"));}
            for(int32 Sector:Stairs)
            {
                FVector2D H;if(!Level.GetSectorSurfaceHeights(Sector,H)||!FMath::IsNearlyEqual(H.X,-120.0,0.001)
                    ||!FMath::IsNearlyEqual(Level.GetWalkingHeight(Sector),-120.0,0.001)){return Refuse(TEXT("one of six source/walking floors is not collapsed-120"));}
                const auto* Command=Activity->Commands.FindByPredicate([Sector](const auto& C)
                    {return C.Operation==EWadScriptOperation::SlideFloor&&C.Target==Sector&&C.Value==-120&&C.Ticks==210;});
                if(!Command){return Refuse(TEXT("persisted six-floor lowering schema differs"));}
            }
            FVector2D East;if(!Level.GetSectorSurfaceHeights(288,East)||!FMath::IsNearlyEqual(East.X,20.0,0.001)){return Refuse(TEXT("eastern source288 floor is not20"));}return true;
        }
        bool DryFootprint(const ANativeWadLevel& Level,FVector P,double Radius,double Half,bool LowerOnly)
        {
            TArray<int32> Sectors;Level.GetOverlappingWadSectors(P,Radius,Sectors);if(Sectors.IsEmpty()){return false;}
            for(int32 Sector:Sectors)
            {
                FVector2D H;if(!Level.GetSectors().IsValidIndex(Sector)||!Level.GetSectorSurfaceHeights(Sector,H)){return false;}
                const auto& Row=Level.GetSectors()[Sector];
                if(Row.bAcid||Row.bWater||Row.bLava||H.Y-Level.GetWalkingHeight(Sector)<Half*2+2.5
                    ||(LowerOnly&&!FMath::IsNearlyEqual(Level.GetWalkingHeight(Sector),-120.0,0.001))){return false;}
            }
            return true;
        }
        bool AnchorFootprint(const ANativeWadLevel& Level,const ANativeWadPlayer& Player,FVector Point)
        {
            const auto* Capsule=Player.GetCapsuleComponent();const double MaxStep=Player.GetCharacterMovement()->MaxStepHeight;
            const int32 Center=Level.FindWadSector(FVector2D(Point));
            if(Center==INDEX_NONE||!DryFootprint(Level,Point,Capsule->GetScaledCapsuleRadius(),Capsule->GetScaledCapsuleHalfHeight(),false)){return false;}
            const double Floor=Level.GetWalkingHeight(Center);
            // The actual authored turn leaves unchanged137(-120) for138(-140).
            // Retain ordinary step limits instead of requiring an all-120 pad.
            if(FMath::Abs(Floor-(-120.0))>MaxStep){return false;}
            TArray<int32> Sectors;Level.GetOverlappingWadSectors(Point,Capsule->GetScaledCapsuleRadius(),Sectors);
            for(int32 Sector:Sectors){if(FMath::Abs(Level.GetWalkingHeight(Sector)-Floor)>MaxStep){return false;}}
            return true;
        }
        bool NativeAnchor(const ANativeWadLevel& Level,const ANativeWadPlayer& Player,FVector Point)
        {
            const int32 Sector=Level.FindWadSector(FVector2D(Point));if(!Level.GetSectors().IsValidIndex(Sector)){return false;}
            FFindFloorResult Floor;Player.GetCharacterMovement()->FindFloor(Point,Floor,false);
            const auto& Row=Level.GetSectors()[Sector];const auto* Component=Floor.HitResult.GetComponent();
            if(!Floor.IsWalkableFloor()||Floor.HitResult.bStartPenetrating||Floor.HitResult.GetActor()!=&Level
                ||Floor.GetDistanceToFloor()<0||Floor.GetDistanceToFloor()>UCharacterMovementComponent::MAX_FLOOR_DIST
                ||!Component||!Component->CanCharacterStepUp(const_cast<ANativeWadPlayer*>(&Player))
                ||(Component!=Row.Floor.Get()&&Component!=Row.WalkingFloor.Get())){return false;}
            const auto* Capsule=Player.GetCapsuleComponent();FCollisionQueryParams Query(SCENE_QUERY_STAT(RecoveryUnchangedAnchor),false,&Player);
            return !Player.GetWorld()->OverlapBlockingTestByChannel(Point,FQuat::Identity,ECC_Pawn,
                FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(),Capsule->GetScaledCapsuleHalfHeight()),Query,
                FCollisionResponseParams(Capsule->GetCollisionResponseToChannels()));
        }
        bool DropCorridor(const ANativeWadLevel& Level,const ANativeWadPlayer& Player,FVector Start)
        {
            const auto* Capsule=Player.GetCapsuleComponent();const double Radius=Capsule->GetScaledCapsuleRadius(),Half=Capsule->GetScaledCapsuleHalfHeight();
            const FTransform Map=Level.GetActorTransform();const FVector Local=Map.InverseTransformPosition(Start);
            const double Lower=-120+Half+2.15;
            FCollisionQueryParams Query(SCENE_QUERY_STAT(RecoveryCollapsedStairDrop),false,&Player);
            const FCollisionResponseParams Response(Capsule->GetCollisionResponseToChannels());const auto Shape=FCollisionShape::MakeCapsule(Radius,Half);
            // The initial rounded perch still overlaps source288. Prove the
            // entire native inertia landing corridor beyond that physical edge.
            for(double X=-76.5;X>=-224.5;X-=4)
            {
                const FVector Top=Map.TransformPosition(FVector(X,Local.Y,Local.Z));
                const FVector Bottom=Map.TransformPosition(FVector(X,Local.Y,Lower));
                if(!DryFootprint(Level,Bottom,Radius,Half,true)
                    ||Player.GetWorld()->OverlapBlockingTestByChannel(Bottom,FQuat::Identity,ECC_Pawn,Shape,Query,Response)){return false;}
                FHitResult Hit;
                if(!Player.GetWorld()->SweepSingleByChannel(Hit,Top,Bottom-FVector(0,0,4),FQuat::Identity,ECC_Pawn,Shape,Query,Response)
                    ||Hit.bStartPenetrating||Hit.GetActor()!=&Level||!Player.GetCharacterMovement()->IsWalkable(Hit)
                    ||!Hit.GetComponent()||!Hit.GetComponent()->CanCharacterStepUp(const_cast<ANativeWadPlayer*>(&Player))
                    ||FMath::Abs(Hit.ImpactPoint.Z-Map.TransformPosition(FVector(X,Local.Y,-120)).Z)>0.1){return false;}
            }
            return true;
        }
        bool InRecordedCorridor(const FState& State,FVector2D Point)
        {
            FVector2D Previous(State.Start);
            for(const FVector& P:State.RetiredPoints)
            {
                const FVector2D Next(P);const FVector2D Edge=Next-Previous;const double T=Edge.SizeSquared()>0?FMath::Clamp(FVector2D::DotProduct(Point-Previous,Edge)/Edge.SizeSquared(),0.0,1.0):0;
                if(FVector2D::Distance(Point,Previous+Edge*T)<=24){return true;}Previous=Next;
            }
            const FVector2D Next(State.Anchor),Edge=Next-Previous;
            const double T=Edge.SizeSquared()>0?FMath::Clamp(FVector2D::DotProduct(Point-Previous,Edge)/Edge.SizeSquared(),0.0,1.0):0;
            return FVector2D::Distance(Point,Previous+Edge*T)<=24;
        }
    }
    FDecision Plan(ANativeWadLevel& Level,const ANativeWadPlayer& Player,TConstArrayView<FVector> Original,int32 Pending,FState& State)
    {
        FDecision D;const auto* Move=Player.GetCharacterMovement();const auto* Capsule=Player.GetCapsuleComponent();
        const FVector Position=Player.GetActorLocation();const double Now=Player.GetWorld()->GetTimeSeconds();
        const auto Reject=[&](const TCHAR* Why){State.Phase=EPhase::Rejected;State.Error=Why;++State.Revision;D.Handled=true;D.Rejected=true;D.Reason=Why;return D;};
        if(State.Phase==EPhase::Rejected){D.Handled=true;D.Rejected=true;D.Reason=State.Error;return D;}
        if(State.Phase==EPhase::Complete){return D;}
        if(State.Phase==EPhase::None)
        {
            const FVector Local=Level.GetActorTransform().InverseTransformPosition(Position);
            const bool Observe=Local.X>=-100&&Local.X<=-32&&Local.Y>=3550&&Local.Y<=3650
                &&(Player.GetWorld()->GetMapName().EndsWith(TEXT("L12"))||Player.GetWorld()->URL.Map.EndsWith(TEXT("/L12")));
            const bool Grounded=Move&&Move->IsMovingOnGround();
            if(Observe&&Grounded)
            {
                ++State.AdmissionAttempts;State.AdmissionPosition=Position;State.AdmissionAt=Now;State.AdmissionPending=Pending;
                State.AdmissionScanned=0;State.AdmissionArc=0;State.AnchorProbes.Reset();State.AdmissionReason.Reset();
            }
            const auto Refuse=[&](const FString& Why)
            {if(Observe){State.LatestRefusal=Why;if(Grounded){State.AdmissionReason=Why;}}return D;};
            if(!Move||!Capsule||Player.IsDefeated()||Player.CanFly()||!Move->IsMovingOnGround()){return Refuse(TEXT("living nonflying grounded capsule guard refused"));}
            FString GeometryError;if(!Geometry(Level,Observe?&GeometryError:nullptr)){return Refuse(GeometryError);}
            if(!Original.IsValidIndex(Pending)){return Refuse(TEXT("pending original cursor invalid"));}
            if(Local.X< -74.5||Local.X> -48||Local.Y<3598||Local.Y>3634||FMath::Abs(Move->Velocity.Z)>0.1){return Refuse(TEXT("physical eastern perch admission position/vertical velocity window refused"));}
            FFindFloorResult Support;Move->FindFloor(Position,Support,false);
            if(Observe){State.AdmissionSupport=Support.HitResult.ImpactPoint;State.AdmissionFloorDistance=Support.GetDistanceToFloor();State.AdmissionSupportWalkable=Support.IsWalkableFloor();State.AdmissionSupportPenetrating=Support.HitResult.bStartPenetrating;State.AdmissionSupportComponent=GetNameSafe(Support.HitResult.GetComponent());}
            if(!Support.IsWalkableFloor()||Support.HitResult.bStartPenetrating||Support.HitResult.GetActor()!=&Level
                ||Support.GetDistanceToFloor()>UCharacterMovementComponent::MAX_FLOOR_DIST+0.1
                ||FMath::Abs(Support.HitResult.ImpactPoint.Z-Level.GetActorTransform().TransformPosition(FVector(Local.X,Local.Y,20)).Z)>0.1){return Refuse(TEXT("fresh physical source288 perch floor contact guard refused"));}
            bool SawStair=false;int32 Anchor=INDEX_NONE;double Arc=0;FVector Prior=Position;
            for(int32 I=Pending;I<Original.Num()&&I-Pending<256;++I)
            {
                const FVector P=Original[I];if(!Finite(P)){return Refuse(TEXT("nonfinite original trail point"));}Arc+=FVector::Dist(P,Prior);Prior=P;
                if(Observe){++State.AdmissionScanned;State.AdmissionArc=Arc;}if(Arc>512){break;}
                const int32 Sector=Level.FindWadSector(FVector2D(P));const FVector L=Level.GetActorTransform().InverseTransformPosition(P);
                if(IsStair(Sector)){SawStair=true;continue;}
                if(!SawStair){continue;}
                if(L.X> -256||L.X< -320||L.Y<3520||L.Y>3648){if(Observe){State.AdmissionReason=TEXT("first nonstair point left anchor search window");}break;}
                const double Expected=Level.GetActorTransform().TransformPosition(FVector(L.X,L.Y,Level.GetWalkingHeight(Sector))).Z+Capsule->GetScaledCapsuleHalfHeight()+2.15;
                // Original point coordinates remain immutable. Fresh physical
                // support at that exact3D point proves it is unchanged now.
                const bool HeightMatches=NativeAnchor(Level,Player,P);
                const bool Footprint=AnchorFootprint(Level,Player,P);
                if(Observe){FAnchorProbe Probe;Probe.Index=I;Probe.Sector=Sector;Probe.Position=P;Probe.Floor=Level.GetWalkingHeight(Sector);Probe.ExpectedZ=Expected;Probe.HeightMatches=HeightMatches;Probe.Footprint=Footprint;State.AnchorProbes.Add(Probe);}
                if(HeightMatches&&Footprint)
                {Anchor=I;break;}
            }
            if(Anchor==INDEX_NONE)
            {
                Refuse(State.AdmissionReason.IsEmpty()?TEXT("no original point has unchanged native floor contact and a step-safe dry footprint"):State.AdmissionReason);
                if(SawStair)
                {
                    D.Handled=true;D.Wait=true;D.Brake=true;
                    D.Reason=TEXT("Recognized collapsed stair span has no currently safe unchanged original anchor; wait before its edge.");
                }
                return D;
            }
            if(!DropCorridor(Level,Player,Position))
            {
                if(Observe){State.AdmissionReason=TEXT("full native descent landing corridor blocked");State.LatestRefusal=State.AdmissionReason;}
                D.Handled=true;D.Wait=true;D.Brake=true;
                D.Reason=TEXT("The recognized collapsed stair span has no clear full-capsule native landing corridor; do not approach its edge.");return D;
            }
            State.Phase=EPhase::Descent;State.RetiredStart=Pending;State.AnchorIndex=Anchor;State.Anchor=Original[Anchor];
            if(Observe){State.AdmissionReason=TEXT("admitted");State.LatestRefusal.Reset();}
            State.Start=Position;State.Previous=Position;State.StartedAt=Now;State.HealthBefore=Player.GetHealth();State.AnchorMatchesOriginal=true;
            State.RetiredPoints.Append(Original.GetData()+Pending,Anchor-Pending);++State.Revision;
        }
        D.Handled=true;D.Target=Position;
        State.AnchorMatchesOriginal=Original.IsValidIndex(State.AnchorIndex)&&Original[State.AnchorIndex].Equals(State.Anchor,0.001);
        if(!Move||!Capsule||Player.GetWorld()!=Level.GetWorld()||Player.IsDefeated()||Player.CanFly()||!Geometry(Level)||!Finite(Position)
            ||!State.AnchorMatchesOriginal
            ||FVector::Dist2D(Position,State.Previous)>24||FMath::Abs(Position.Z-State.Previous.Z)>44)
        {return Reject(TEXT("Scripted stair rejoin lost its unchanged native capsule/geometry or observed a teleport-sized movement."));}
        State.Previous=Position;
        if(Now-State.StartedAt>20){return Reject(TEXT("Scripted stair descent/rejoin exceeded its twenty-second bound."));}
        if(State.Phase==EPhase::Descent)
        {
            const FVector Local=Level.GetActorTransform().InverseTransformPosition(Position),Origin=Level.GetActorTransform().InverseTransformPosition(State.Start);
            if(Local.X< -225||Local.X>Origin.X+2||FMath::Abs(Local.Y-Origin.Y)>8||Position.Z>State.Start.Z+0.5
                ||Position.Z<Level.GetActorLocation().Z-120+Capsule->GetScaledCapsuleHalfHeight()-1)
            {return Reject(TEXT("Native scripted stair descent left its proved landing corridor."));}
            if(!Move->IsMovingOnGround())
            {
                if(Move->MovementMode!=MOVE_Falling||Move->Velocity.Z>0.1){return Reject(TEXT("Scripted stair descent observed flight/jump rather than native downward gravity."));}
                if(!State.SawFalling){State.SawFalling=true;State.Takeoff=Position;State.TookOffAt=Now;++State.Revision;}
                D.Wait=true;D.ReleaseInputOnly=true;D.Reason=TEXT("Release ordinary input during verified native140-unit stair descent; no breadcrumb credit.");return D;
            }
            if(!State.SawFalling)
            {
                if(Now-State.StartedAt>2){return Reject(TEXT("Normal stair approach did not reach its verified physical edge."));}
                D.Target=Level.GetActorTransform().TransformPosition(FVector(-80,Origin.Y,Origin.Z));
                D.Reason=TEXT("Ordinary input approaches the verified collapsed stair edge; original elevated span is retired.");return D;
            }
            FFindFloorResult Floor;Move->FindFloor(Position,Floor,false);
            if(!Floor.IsWalkableFloor()||Floor.HitResult.bStartPenetrating||Floor.HitResult.GetActor()!=&Level
                ||Floor.GetDistanceToFloor()>UCharacterMovementComponent::MAX_FLOOR_DIST+0.1
                ||!DryFootprint(Level,Position,Capsule->GetScaledCapsuleRadius(),Capsule->GetScaledCapsuleHalfHeight(),true))
            {return Reject(TEXT("Native stair landing did not establish real unchanged lower-floor capsule support."));}
            State.Landing=Position;State.LandedAt=Now;State.HealthLanded=Player.GetHealth();State.GroundedAtLanding=Move->IsMovingOnGround();State.Phase=EPhase::Rejoin;++State.Revision;
        }
        if(!Move->IsMovingOnGround()){return Reject(TEXT("Current-geometry stair rejoin left its actual lower walking floor."));}
        if(FVector::Dist(Position,State.Anchor)<=2)
        {
            State.Reached=Position;State.ReachedAt=Now;State.GroundedAtReach=Move->IsMovingOnGround();State.Phase=EPhase::Complete;++State.Revision;
            D.Complete=true;D.ResumeIndex=State.AnchorIndex+1;D.Reason=TEXT("Physically reached the unchanged original anchor after separately witnessed native descent and lower-floor walk.");return D;
        }
        while(!State.Path.IsEmpty()&&FVector2D::Distance(FVector2D(Position),State.Path[0])<=2){State.Path.RemoveAt(0);}
        if(State.Path.IsEmpty()&&Now>=State.RetryAt)
        {
            State.RetryAt=Now+1;
            if(BuildWadGroundedWalkPath(Level,Player,FVector2D(State.Anchor),State.Path))
            {for(FVector2D P:State.Path){if(!InRecordedCorridor(State,P)){State.Path.Reset();break;}}}
        }
        if(State.Path.IsEmpty()){D.Wait=true;D.Reason=TEXT("Wait for a capsule-clear current-floor path inside the retired stair corridor.");return D;}
        const FVector2D Next=State.Path[0];
        if(!WadReviewGroundSegmentSafe(Level,Player,Player,Next))
        {State.Path.Reset();State.RetryAt=Now+1;D.Wait=true;D.Reason=TEXT("An actual collider or changed support blocks the next lower-floor rejoin chord.");return D;}
        D.Target=FVector(Next,Position.Z);D.Brake=Move->Velocity.SizeSquared2D()>100&&FVector2D::DotProduct(FVector2D(Move->Velocity).GetSafeNormal(),(Next-FVector2D(Position)).GetSafeNormal())<0.85;
        D.Reason=TEXT("Walk the separately checked current-floor corridor to the unchanged original anchor.");return D;
    }
    TSharedRef<FJsonObject> Describe(const FState& S)
    {
        auto J=MakeShared<FJsonObject>();const auto V=[](FVector P){auto R=MakeShared<FJsonObject>();R->SetNumberField(TEXT("x"),P.X);R->SetNumberField(TEXT("y"),P.Y);R->SetNumberField(TEXT("z"),P.Z);return R;};
        J->SetStringField(TEXT("scope"),TEXT("Retired obsolete recorded3D stair span; separate native descent and current-floor path to an unchanged original anchor."));
        J->SetNumberField(TEXT("phase"),int32(S.Phase));J->SetStringField(TEXT("error"),S.Error);J->SetNumberField(TEXT("retired_start"),S.RetiredStart);J->SetNumberField(TEXT("anchor_index"),S.AnchorIndex);
        J->SetBoolField(TEXT("old_3d_points_claimed_reached"),false);J->SetBoolField(TEXT("saw_native_falling"),S.SawFalling);J->SetBoolField(TEXT("completed"),S.Phase==EPhase::Complete);
        J->SetBoolField(TEXT("source_grants"),false);J->SetBoolField(TEXT("actor_teleports"),false);J->SetBoolField(TEXT("regen_cheats"),false);
        J->SetBoolField(TEXT("native_gravity_only"),true);J->SetBoolField(TEXT("health_mutation_by_review"),false);
        J->SetBoolField(TEXT("anchor_matches_original"),S.AnchorMatchesOriginal);J->SetBoolField(TEXT("grounded_at_landing"),S.GroundedAtLanding);J->SetBoolField(TEXT("grounded_at_anchor_reach"),S.GroundedAtReach);
        J->SetNumberField(TEXT("retired_span_end_exclusive"),S.AnchorIndex);J->SetNumberField(TEXT("resume_index"),S.Phase==EPhase::Complete?S.AnchorIndex+1:S.RetiredStart);
        J->SetNumberField(TEXT("started_at"),S.StartedAt);J->SetNumberField(TEXT("took_off_at"),S.TookOffAt);J->SetNumberField(TEXT("landed_at"),S.LandedAt);J->SetNumberField(TEXT("reached_at"),S.ReachedAt);
        J->SetNumberField(TEXT("health_before"),S.HealthBefore);J->SetNumberField(TEXT("health_landed"),S.HealthLanded);
        J->SetObjectField(TEXT("start"),V(S.Start));J->SetObjectField(TEXT("takeoff"),V(S.Takeoff));J->SetObjectField(TEXT("landing"),V(S.Landing));J->SetObjectField(TEXT("anchor"),V(S.Anchor));J->SetObjectField(TEXT("reached"),V(S.Reached));
        TArray<TSharedPtr<FJsonValue>> Points;for(FVector P:S.RetiredPoints){Points.Add(MakeShared<FJsonValueObject>(V(P)));}J->SetArrayField(TEXT("retired_original_points"),Points);
        auto Admission=MakeShared<FJsonObject>();Admission->SetStringField(TEXT("reason"),S.AdmissionReason);Admission->SetStringField(TEXT("latest_refusal"),S.LatestRefusal);
        Admission->SetNumberField(TEXT("attempts"),S.AdmissionAttempts);Admission->SetNumberField(TEXT("world_seconds"),S.AdmissionAt);Admission->SetNumberField(TEXT("pending_index"),S.AdmissionPending);
        Admission->SetNumberField(TEXT("scanned_points"),S.AdmissionScanned);Admission->SetNumberField(TEXT("scanned_arc"),S.AdmissionArc);Admission->SetNumberField(TEXT("candidate_count"),S.AnchorProbes.Num());
        Admission->SetObjectField(TEXT("position"),V(S.AdmissionPosition));Admission->SetObjectField(TEXT("support_impact"),V(S.AdmissionSupport));
        Admission->SetNumberField(TEXT("support_distance"),S.AdmissionFloorDistance);Admission->SetBoolField(TEXT("support_walkable"),S.AdmissionSupportWalkable);Admission->SetBoolField(TEXT("support_penetrating"),S.AdmissionSupportPenetrating);Admission->SetStringField(TEXT("support_component"),S.AdmissionSupportComponent);
        TArray<TSharedPtr<FJsonValue>> Probes;
        for(const auto& P:S.AnchorProbes)
        {auto Row=MakeShared<FJsonObject>();Row->SetNumberField(TEXT("index"),P.Index);Row->SetNumberField(TEXT("sector"),P.Sector);Row->SetObjectField(TEXT("position"),V(P.Position));Row->SetNumberField(TEXT("source_walking_floor"),P.Floor);Row->SetNumberField(TEXT("expected_z"),P.ExpectedZ);Row->SetBoolField(TEXT("height_matches"),P.HeightMatches);Row->SetBoolField(TEXT("footprint_matches"),P.Footprint);Probes.Add(MakeShared<FJsonValueObject>(Row));}
        Admission->SetArrayField(TEXT("candidates"),Probes);J->SetObjectField(TEXT("admission"),Admission);return J;
    }
}
