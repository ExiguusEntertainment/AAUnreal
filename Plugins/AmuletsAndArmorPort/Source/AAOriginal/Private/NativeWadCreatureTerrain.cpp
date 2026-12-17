#include "NativeWadCreatureTerrain.h"
#include "NativeWadLevel.h"
namespace
{
    bool SegmentTouchesSquare(FVector2D A,FVector2D B,const FVector2D& Center,double Radius)
    {
        A-=Center;B-=Center;const FVector2D D=B-A;double Lo=0,Hi=1;
        for(int32 Axis=0;Axis<2;++Axis)
        {
            if(FMath::Abs(D[Axis])<1.e-9) { if(FMath::Abs(A[Axis])>Radius) { return false; } }
            else { double X=(-Radius-A[Axis])/D[Axis],Y=(Radius-A[Axis])/D[Axis];if(X>Y) { Swap(X,Y); }Lo=FMath::Max(Lo,X);Hi=FMath::Min(Hi,Y);if(Lo>Hi) { return false; } }
        }
        return true;
    }
}
void NativeWadCreatureTerrain::GetSquareSectors(const ANativeWadLevel& Level,const FVector& World,double Radius,TArray<int32>& Result)
{
    const FVector2D Center(Level.GetActorTransform().InverseTransformPosition(World));
    const auto& Sectors=Level.GetSectors();const int32 Middle=Level.FindWadSector(FVector2D(World));
    TArray<int32> Candidates;Level.GetOverlappingWadSectors(World,Radius*FMath::Sqrt(2.0),Candidates);
    if(Middle!=INDEX_NONE){Candidates.AddUnique(Middle);}
    for(int32 I:Candidates)
    {
        bool Touches=I==Middle;
        const auto Test=[&](const auto& Edges)
        { for(int32 E=0;!Touches&&E+1<Edges.Num();E+=2) { Touches=SegmentTouchesSquare(FVector2D(double(Edges[E].X),double(Edges[E].Y)),FVector2D(double(Edges[E+1].X),double(Edges[E+1].Y)),Center,Radius); } };
        if(!Sectors[I].RepairedBoundaryPoints.IsEmpty()) { Test(Sectors[I].RepairedBoundaryPoints); }
        else { Test(Sectors[I].RepairedBoundary); }
        if(Touches) { Result.Add(I); }
    }
}
bool NativeWadCreatureTerrain::AllowsGroundSector(int32 SourceType,const FAAWadNativeSector& Sector)
{
    // CRELOGIC.C default: DIRT|ICE|WATER|MUD. CREDATA adds LAVA only
    // for Eastern Archer; both Hydra identities are WATER|LAVA only.
    if(Sector.bAcid){return false;}
    if(SourceType==1022||SourceType==37886){return Sector.bWater||Sector.bLava;}
    return !Sector.bLava||SourceType==1014;
}
bool NativeWadCreatureTerrain::CanTakeLiquidStep(const ANativeWadLevel& Level,const FVector& FromFeet,const FVector& ToFeet,double Radius,double Height)
{
    if(FromFeet.ContainsNaN()||ToFeet.ContainsNaN()||!FMath::IsFinite(Radius)||Radius<0||!FMath::IsFinite(Height)||Height<=0){return false;}
    // A boundary touching the source square names its INSIDE sector only;
    // it cannot establish that the portion beyond an outer map edge is liquid.
    // Keep unknown-region refusal in addition to (not instead of) the complete
    // square/sector intersection below, which catches tiny dry corner sectors.
    const FTransform Map=Level.GetActorTransform();const FVector Destination=Map.InverseTransformPosition(ToFeet);
    for(const FVector2D Offset:{FVector2D::ZeroVector,FVector2D(-Radius,-Radius),FVector2D(Radius,-Radius),FVector2D(-Radius,Radius),FVector2D(Radius,Radius)})
    {
        const FVector Point=Map.TransformPosition(Destination+FVector(Offset,0));
        if(!Level.GetSectors().IsValidIndex(Level.FindWadSector(FVector2D(Point)))){return false;}
    }
    TArray<int32> Before,After;GetSquareSectors(Level,FromFeet,Radius,Before);GetSquareSectors(Level,ToFeet,Radius,After);
    if(Before.IsEmpty()||After.IsEmpty()){return false;}
    const double Lowest=FMath::FloorToDouble(Level.GetActorTransform().InverseTransformPosition(FromFeet).Z)-Height;
    bool AlreadyOnEdge=false;
    for(int32 Sector:Before)
    {
        // IStepForward's escape is only from a footprint which already spans
        // an excessive drop or a disallowed sector type; it is not flying.
        if(Level.GetWalkingHeight(Sector)<=Lowest||Level.GetSectors()[Sector].bAcid){AlreadyOnEdge=true;}
    }
    for(int32 Sector:After)
    {
        const auto& Entry=Level.GetSectors()[Sector];
        // Source always reapplies stayOnSectorType after edge escape. Hydra
        // and Obsidian Hydra both permit WATER|LAVA, never dry terrain.
        if(!Entry.bWater&&!Entry.bLava){return false;}
        if(!AlreadyOnEdge&&Level.GetWalkingHeight(Sector)<=Lowest){return false;}
    }
    return true;
}
