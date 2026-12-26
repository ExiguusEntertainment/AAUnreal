#include "NativeWadLevel.h"
#include "NativeWadPlayer.h"
#include "NativeWadEncounter.h"
#include "NativeWadScenery.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NativeWadObjectSupport.h"
#include "NativeWadHudData.h"

namespace
{
    constexpr double SourcePlayerHeight = 60.0; // PLAYER.H PLAYER_OBJECT_HEIGHT.

    double CharacterSourceHeight(const ACharacter& Character, const FTransform& Map)
    {
        if (Cast<ANativeWadPlayer>(&Character)) { return SourcePlayerHeight; }
        if(const auto* Creature=Cast<ANativeWadGuardian>(&Character);Creature&&Creature->GetEncounterProfile().SpriteSize.Y>0.0)
        { return Creature->GetEncounterProfile().SpriteSize.Y; }
        const auto* Capsule = Character.GetCapsuleComponent();
        return Map.InverseTransformVector(FVector(0,0,Capsule->GetScaledCapsuleHalfHeight()*2.0)).Size();
    }
}

void ANativeWadLevel::GetOverlappingWadSectors(const FVector& Position, double Radius, TArray<int32>& Out) const
{
    Out.Reset();
    if (!FMath::IsFinite(Radius) || Radius < 0.0 || Position.ContainsNaN()) { return; }
    const FTransform Map = GetActorTransform();
    const FVector2D Center(Map.InverseTransformPosition(Position));
    const double LocalRadius = FMath::Max(Map.InverseTransformVector(FVector(Radius,0,0)).Size(),
        Map.InverseTransformVector(FVector(0,Radius,0)).Size());
    const double RadiusSquared = LocalRadius * LocalRadius;
    // Sector edges are immutable at runtime; only their floor/ceiling heights
    // move. Reject distant footprints with cached XY bounds before testing
    // polygon edges, so ordinary player ticks do not scan every map edge.
    if(CrushSectorBounds.Num()!=Sectors.Num())
    {
        CrushSectorBounds.SetNum(Sectors.Num());
        for(int32 Sector=0;Sector<Sectors.Num();++Sector)
        {
            auto& Bounds=CrushSectorBounds[Sector];Bounds.Init();
            const auto AddPoints=[&](const auto& Points)
            { for(const auto& Point:Points) { Bounds+=FVector2D(double(Point.X),double(Point.Y)); } };
            const auto& Entry=Sectors[Sector];
            if(!Entry.RepairedBoundaryPoints.IsEmpty()) { AddPoints(Entry.RepairedBoundaryPoints); }
            else if(!Entry.RepairedBoundary.IsEmpty()) { AddPoints(Entry.RepairedBoundary); }
            else if(LinesBySector.IsValidIndex(Sector))
            {
                for(int32 Index:LinesBySector[Sector])
                {
                    if(!WallTopology.Lines.IsValidIndex(Index)) { continue; }
                    const auto& Line=WallTopology.Lines[Index];
                    if(Vertices.IsValidIndex(Line.From)&&Vertices.IsValidIndex(Line.To))
                    { Bounds+=FVector2D(Vertices[Line.From]);Bounds+=FVector2D(Vertices[Line.To]); }
                }
            }
        }
    }
    const auto Touches = [&](const auto& A, const auto& B)
    {
        const FVector2D Start(double(A.X),double(A.Y)), End(double(B.X),double(B.Y));
        const FVector2D Edge=End-Start;
        const double Fraction=Edge.SizeSquared()>0.0?FMath::Clamp(FVector2D::DotProduct(Center-Start,Edge)/Edge.SizeSquared(),0.0,1.0):0.0;
        return FVector2D::DistSquared(Center,Start+Edge*Fraction)<=RadiusSquared;
    };
    for (int32 Sector=0;Sector<Sectors.Num();++Sector)
    {
        if(!CrushSectorBounds[Sector].bIsValid||!CrushSectorBounds[Sector].ExpandBy(LocalRadius).IsInsideOrOn(Center)) { continue; }
        bool Overlaps=ContainsSectorPoint(Sector,Center);
        const auto CheckEdges=[&](const auto& Edges)
        {
            for(int32 I=0;!Overlaps&&I+1<Edges.Num();I+=2) { Overlaps=Touches(Edges[I],Edges[I+1]); }
        };
        const auto& Entry=Sectors[Sector];
        if(!Entry.RepairedBoundaryPoints.IsEmpty()) { CheckEdges(Entry.RepairedBoundaryPoints); }
        else if(!Entry.RepairedBoundary.IsEmpty()) { CheckEdges(Entry.RepairedBoundary); }
        else if(LinesBySector.IsValidIndex(Sector))
        {
            for(int32 Index:LinesBySector[Sector])
            {
                if(Overlaps||!WallTopology.Lines.IsValidIndex(Index)) { continue; }
                const auto& Line=WallTopology.Lines[Index];
                if(WallTopology.GetSectorForSide(Line.Side[0])!=WallTopology.GetSectorForSide(Line.Side[1])
                    &&Vertices.IsValidIndex(Line.From)&&Vertices.IsValidIndex(Line.To))
                { Overlaps=Touches(Vertices[Line.From],Vertices[Line.To]); }
            }
        }
        if(Overlaps) { Out.Add(Sector); }
    }
}

bool ANativeWadLevel::IsWadCharacterCrushed(const ACharacter& Character) const
{
    const auto* Capsule=Character.GetCapsuleComponent();
    if(!Capsule||Character.IsHidden()||!Character.GetActorEnableCollision()) { return false; }
    const FTransform Map=GetActorTransform();
    // ObjectGetZ16 is a signed >>16. Floor source inputs, including negative
    // coordinates; the UE contact margin must not turn exact headroom into harm.
    const double Feet=FMath::FloorToDouble(Map.InverseTransformPosition(Character.GetActorLocation()-FVector(0,0,Capsule->GetScaledCapsuleHalfHeight())).Z);
    const double Head=Feet+CharacterSourceHeight(Character,Map);
    TArray<int32> Footprint;
    GetOverlappingWadSectors(Character.GetActorLocation(),Capsule->GetScaledCapsuleRadius(),Footprint);
    for(int32 Sector:Footprint)
    {
        FVector2D SurfaceHeights;
        // OBJECT.C ObjectIsBeingCrushed uses strict head > ceiling. Merely
        // touching a ceiling pauses a nice slider but does not injure a player.
        if(!GetSectorSurfaceHeights(Sector,SurfaceHeights)||Head<=FMath::FloorToDouble(SurfaceHeights.Y)){continue;}
        // Native capsule contact can overlap a sealed door's source footprint
        // by less than a unit while its center remains outside the doorway.
        // That is lateral wall contact, not occupation below its ceiling. Do
        // not change radii or discard genuine nonsealed overhang compression.
        const FVector2D Center(Map.InverseTransformPosition(Character.GetActorLocation()));
        if(SurfaceHeights.Y<=GetWalkingHeight(Sector)&&!ContainsSectorPoint(Sector,Center)){continue;}
        // Original box collision prevented that exterior state; native capsule
        // integration must allow a ceiling moving away to relieve it. Evaluate
        // per sector so a different actual crusher still causes normal damage.
        bool Relieving=ActivitySlides.ContainsByPredicate([&](const auto& Slide)
            {return Slide.Sector==Sector&&Slide.bCeiling&&Slide.To>SurfaceHeights.Y&&Slide.To>Slide.From;});
        if(const int32* Index=DoorBySector.Find(Sector);Index&&Doors.IsValidIndex(*Index))
        {
            const auto* Door=ActiveDoors.Find(*Index);
            Relieving|=Door&&Door->Phase==EDoorPhase::Opening&&Doors[*Index].OpenZ>SurfaceHeights.Y;
        }
        if(Relieving){continue;}
        return true;
    }
    return false;
}

bool ANativeWadLevel::IsActivityCrushObstructed(int32 Sector,double NewHeight,bool bCeiling) const
{
    FVector2D Current;
    if(GetSectorSurfaceHeights(Sector,Current)&&((bCeiling&&NewHeight>=Current.Y)||(!bCeiling&&NewHeight<=Current.X)))
    {
        // A nice slider pauses a squeeze, never a move which creates space.
        // This bounded native integration correction avoids an opening door
        // deadlocking on the capsule's exterior contact with its source edge.
        return false;
    }
    const FTransform Map=GetActorTransform();
    const double RadiusScale=FMath::Max(Map.InverseTransformVector(FVector(1,0,0)).Size(),
        Map.InverseTransformVector(FVector(0,1,0)).Size());
    const double Proposed=FMath::FloorToDouble(NewHeight);
    const auto WouldCrush=[&](const FVector& Position,double Radius,double Bottom,double Height)
    {
        // Most objects are nowhere near this moving sector. Reuse the cached
        // bounds before asking for their full neighboring-sector footprint.
        if(CrushSectorBounds.Num()==Sectors.Num()&&CrushSectorBounds.IsValidIndex(Sector)
            &&CrushSectorBounds[Sector].bIsValid
            &&!CrushSectorBounds[Sector].ExpandBy(Radius*RadiusScale).IsInsideOrOn(FVector2D(Map.InverseTransformPosition(Position)))) { return false; }
        TArray<int32> Footprint;
        GetOverlappingWadSectors(Position,Radius,Footprint);
        if(!Footprint.Contains(Sector)) { return false; }
        Bottom=FMath::FloorToDouble(Bottom);
        if(bCeiling) { return Proposed<=Bottom+Height; }
        const double Head=FMath::Max(Bottom,Proposed)+Height;
        for(int32 Other:Footprint)
        {
            FVector2D SurfaceHeights;
            // MAP.C MapCheckCrushByFloor compares the raised object to the
            // LOWEST ceiling of all its occupied sectors, including equality.
            if(GetSectorSurfaceHeights(Other,SurfaceHeights)&&Head>=FMath::FloorToDouble(SurfaceHeights.Y)) { return true; }
        }
        return false;
    };
    for(TActorIterator<ACharacter> It(GetWorld());It;++It)
    {
        const auto* Capsule=It->GetCapsuleComponent();
        if(!Capsule||It->IsHidden()||!It->GetActorEnableCollision()
            ||Capsule->GetCollisionEnabled()==ECollisionEnabled::NoCollision) { continue; }
        if(const auto* Player=Cast<ANativeWadPlayer>(*It);Player&&Player->IsDefeated()) { continue; }
        const double Bottom=Map.InverseTransformPosition(It->GetActorLocation()-FVector(0,0,Capsule->GetScaledCapsuleHalfHeight())).Z;
        if(WouldCrush(It->GetActorLocation(),Capsule->GetScaledCapsuleRadius(),Bottom,CharacterSourceHeight(**It,Map))) { return true; }
    }
    for(TActorIterator<ANativeWadScenery> It(GetWorld());It;++It)
    {
        const auto& Definition=It->GetSceneryDefinition();
        if(It->IsHidden()||Definition.bPassable||Definition.Frames.IsEmpty()||Definition.Frames[0].Views.IsEmpty()) { continue; }
        const double Height=Definition.Frames[0].Views[0].Size.Y;
        const double Bottom=Map.InverseTransformPosition(FVector(It->GetActorLocation().X,It->GetActorLocation().Y,
            It->GetSourceSupportTop()-Height)).Z;
        if(WouldCrush(It->GetActorLocation(),Definition.Radius,Bottom,Height)) { return true; }
    }
    if(const auto* Catalog=UNativeWadHudData::LoadCatalog())
    {
        for(TActorIterator<ANativeWadPickup> It(GetWorld());It;++It)
        {
            if(It->IsHidden()||!It->IsAvailable()||It->GetSourceScenery()) { continue; }
            const auto* D=Catalog->ItemDetails.Find(It->GetItemType());
            if(!D||(D->WorldAttributes&0x0001)||D->SpriteSize.Y<=0) { continue; }
            const double Bottom=Map.InverseTransformPosition(It->GetActorLocation()-FVector(0,0,D->SpriteSize.Y*0.5)).Z;
            if(WouldCrush(It->GetActorLocation(),D->WorldRadius,Bottom,D->SpriteSize.Y)) { return true; }
        }
    }
    return false;
}

void ANativeWadPlayer::AdvanceWadCrushDamage(const ANativeWadLevel& Level,double DeltaSeconds)
{
    if(!FMath::IsFinite(DeltaSeconds)||DeltaSeconds<=0.0) { return; }
    if(IsDefeated()||!Level.IsWadCharacterCrushed(*this)) { CrushTickFraction=0.0;return; }
    const double Ticks=CrushTickFraction+DeltaSeconds*NativeWadRules::TicksPerSecond;
    const int32 WholeTicks=int32(FMath::Min(FMath::FloorToDouble(Ticks+1.e-8),double(MAX_int32/30)));
    CrushTickFraction=Ticks-WholeTicks;
    // PLAYER.C PlayerUpdate: StatsTakeDamage(EFFECT_DAMAGE_NORMAL,delta*30).
    // Keep fractional frame time until a real source tick, with no minimum
    // invented frame damage and no bypass of armor, effects or normal defeat.
    if(WholeTicks>0) { ReceiveTypedHit(WholeTicks*30,NativeWadRules::NormalDamage); }
}

void NativeWadObjectSupport::PushFloorObjects(ANativeWadLevel& Level,int32 Sector,double Floor)
{
    UWorld* World=Level.GetWorld();if(!World) { return; }
    struct FActorObject { AActor* Actor; double OriginalBottom; double AnchorOffset; };
    TArray<FActorObject> Actors;
    TArray<FStackObject> Objects;
    const FTransform Map=Level.GetActorTransform();
    FBox2D SectorBounds(ForceInit);
    if(Level.GetSectors().IsValidIndex(Sector))
    { const auto& S=Level.GetSectors()[Sector];for(const auto& P:S.RepairedBoundaryPoints) { SectorBounds+=FVector2D(double(P.X),double(P.Y)); }
      if(!SectorBounds.bIsValid) { for(const auto& P:S.RepairedBoundary) { SectorBounds+=FVector2D(double(P.X),double(P.Y)); } } }
    const auto Add=[&](AActor& Actor,double Bottom,double Height,int32 Radius,uint16 Attributes,bool Hanging,bool AlreadyCarried=false)
    {
        if(Actor.IsHidden()||Height<=0) { return; }
        auto& Entry=Objects.AddDefaulted_GetRef();
        Entry.Object.XY=FVector2D(Map.InverseTransformPosition(Actor.GetActorLocation()));
        Entry.Object.Bottom=FMath::FloorToDouble(Map.InverseTransformPosition(FVector(Actor.GetActorLocation().X,Actor.GetActorLocation().Y,Bottom)).Z);
        Entry.Object.Height=int32(Height);Entry.Object.Radius=Radius;Entry.Object.Attributes=Attributes;
        if(!Hanging&&!AlreadyCarried&&(!SectorBounds.bIsValid||SectorBounds.ExpandBy(Radius).IsInsideOrOn(Entry.Object.XY)))
        { TArray<int32> Footprint;Level.GetOverlappingWadSectors(Actor.GetActorLocation(),Radius,Footprint);Entry.bOnFloor=Footprint.Contains(Sector); }
        Actors.Add({&Actor,Entry.Object.Bottom,Actor.GetActorLocation().Z-Bottom});
    };
    for(TActorIterator<ANativeWadScenery> It(World);It;++It)
    {
        const auto& D=It->GetSceneryDefinition();if(D.Frames.IsEmpty()||D.Frames[0].Views.IsEmpty()) { continue; }
        const double Height=D.Frames[0].Views[0].Size.Y;
        // Read the actual pre-update anchor: the floor mesh has moved already,
        // but scenery elevation has not yet ticked to the new floor.
        Add(**It,It->GetActorLocation().Z-(D.bHanging?Height:0.0),Height,D.Radius,D.SourceAttributes,D.bHanging);
    }
    for(TActorIterator<ACharacter> It(World);It;++It)
    {
        const auto* C=It->GetCapsuleComponent();
        if(!C||!It->GetActorEnableCollision()||C->GetCollisionEnabled()==ECollisionEnabled::NoCollision) { continue; }
        if(const auto* Player=Cast<ANativeWadPlayer>(*It);Player&&Player->IsDefeated()) { continue; }
        Add(**It,It->GetActorLocation().Z-C->GetScaledCapsuleHalfHeight(),CharacterSourceHeight(**It,Map),int32(C->GetScaledCapsuleRadius()),0,false);
    }
    if(const auto* Catalog=UNativeWadHudData::LoadCatalog())
    {
        for(TActorIterator<ANativeWadPickup> It(World);It;++It)
        {
            if(!It->IsAvailable()||It->GetSourceScenery()) { continue; }
            if(const auto* D=Catalog->ItemDetails.Find(It->GetItemType()))
            {
                // Settled drops already followed this floor through their UE
                // attachment. Keep them as stack targets without lifting twice.
                const auto* Parent=It->GetRootComponent()?It->GetRootComponent()->GetAttachParent():nullptr;
                const bool Carried=Level.GetSectors().IsValidIndex(Sector)&&Parent==Level.GetSectors()[Sector].Floor.Get();
                Add(**It,It->GetActorLocation().Z-D->SpriteSize.Y*0.5,D->SpriteSize.Y,D->WorldRadius,D->WorldAttributes,It->IsSourceHanging(),Carried);
            }
        }
    }
    PushFloorStack(Objects,Floor);
    // MAP.C makes all stack decisions in integer source units. UE's floor
    // mesh interpolates between those units. Keep the same fractional offset
    // for pushed capsules so they don't start inside the moving surface.
    const double FloorFraction = Floor - FMath::FloorToDouble(Floor);
    TArray<ACharacter*, TInlineAllocator<8>> MovedCharacters;
    for(int32 Index=0;Index<Objects.Num();++Index)
    {
        const double Bottom=Objects[Index].Object.Bottom;
        if(Bottom==Actors[Index].OriginalBottom) { continue; }
        AActor* Actor=Actors[Index].Actor;
        auto* Character = Cast<ACharacter>(Actor);
        const double PhysicalBottom = Character ? Bottom + FloorFraction : Bottom;
        const double WorldBottom = Map.TransformPosition(FVector(Objects[Index].Object.XY, PhysicalBottom)).Z;
        if(auto* Scene=Cast<ANativeWadScenery>(Actor)) { Scene->SetSourceBottom(WorldBottom); }
        else
        {
            FVector Position = Actor->GetActorLocation();
            Position.Z = WorldBottom + Actors[Index].AnchorOffset;
            if (Actor->SetActorLocation(Position, false, nullptr, ETeleportType::TeleportPhysics) && Character)
            {
                MovedCharacters.Add(Character);
            }
        }
    }
    // Source has already carried these objects. Refresh UE's cached base only
    // after the whole recursive stack is placed, including any character base
    // moved later in the batch, so based movement cannot apply that lift twice.
    for (auto* Character : MovedCharacters)
    {
        if (auto* Movement = Character->GetCharacterMovement())
        {
            Movement->UpdateFloorFromAdjustment();
            Movement->SaveBaseLocation();
            Movement->bForceNextFloorCheck = true;
        }
    }
}

double NativeWadObjectSupport::ClampCrushedFloor(const ANativeWadLevel& Level,int32 Sector,double Floor)
{
    FVector2D Heights;if(!Level.GetSectorSurfaceHeights(Sector,Heights)) { return Floor; }
    const FTransform Map=Level.GetActorTransform();
    const double Ceiling=FMath::FloorToDouble(Heights.Y);
    const auto Check=[&](const AActor& Actor,double WorldBottom,double Height,double Radius)
    {
        if(Actor.IsHidden()) { return; }
        const double Bottom=FMath::FloorToDouble(Map.InverseTransformPosition(FVector(Actor.GetActorLocation().X,Actor.GetActorLocation().Y,WorldBottom)).Z);
        if(Bottom+Height<=Ceiling||Bottom>=Floor) { return; }
        TArray<int32> Footprint;Level.GetOverlappingWadSectors(Actor.GetActorLocation(),Radius,Footprint);
        if(Footprint.Contains(Sector)) { Floor=Bottom; }
    };
    for(TActorIterator<ACharacter> It(Level.GetWorld());It;++It)
    {
        const auto* C=It->GetCapsuleComponent();if(!C||!It->GetActorEnableCollision()||C->GetCollisionEnabled()==ECollisionEnabled::NoCollision) { continue; }
        if(const auto* Player=Cast<ANativeWadPlayer>(*It);Player&&Player->IsDefeated()) { continue; }
        Check(**It,It->GetActorLocation().Z-C->GetScaledCapsuleHalfHeight(),CharacterSourceHeight(**It,Map),C->GetScaledCapsuleRadius());
    }
    for(TActorIterator<ANativeWadScenery> It(Level.GetWorld());It;++It)
    {
        const auto& D=It->GetSceneryDefinition();if(D.Frames.IsEmpty()||D.Frames[0].Views.IsEmpty()) { continue; }
        const double Height=D.Frames[0].Views[0].Size.Y;
        Check(**It,It->GetActorLocation().Z-(D.bHanging?Height:0.0),Height,D.Radius);
    }
    if(const auto* Catalog=UNativeWadHudData::LoadCatalog())
    { for(TActorIterator<ANativeWadPickup> It(Level.GetWorld());It;++It)
      { if(!It->IsAvailable()||It->GetSourceScenery()) { continue; }
        if(const auto* D=Catalog->ItemDetails.Find(It->GetItemType()))
        { Check(**It,It->GetActorLocation().Z-D->SpriteSize.Y*0.5,D->SpriteSize.Y,D->WorldRadius); } } }
    return Floor;
}

void NativeWadObjectSupport::MoveCeilingObjects(ANativeWadLevel& Level, int32 Sector)
{
    for (TActorIterator<ANativeWadScenery> Scene(Level.GetWorld()); Scene; ++Scene)
    {
        Scene->RefreshSourceCeilingMount(Level, Sector);
    }
}
