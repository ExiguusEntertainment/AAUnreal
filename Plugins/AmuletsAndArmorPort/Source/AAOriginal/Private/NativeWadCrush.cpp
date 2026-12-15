#include "NativeWadLevel.h"
#include "NativeWadPlayer.h"
#include "NativeWadEncounter.h"
#include "NativeWadScenery.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"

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
        if(GetSectorSurfaceHeights(Sector,SurfaceHeights)&&Head>FMath::FloorToDouble(SurfaceHeights.Y)) { return true; }
    }
    return false;
}

bool ANativeWadLevel::IsActivityCrushObstructed(int32 Sector,double NewHeight,bool bCeiling) const
{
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
