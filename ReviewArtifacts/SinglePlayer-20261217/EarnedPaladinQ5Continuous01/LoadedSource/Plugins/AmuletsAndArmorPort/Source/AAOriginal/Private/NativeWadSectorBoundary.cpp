#include "NativeWadLevel.h"
bool ANativeWadLevel::GetWadSectorBoundaryEdges(int32 Sector,TArray<FVector2D>& Out)const
{
 Out.Reset();if(!Sectors.IsValidIndex(Sector)){return false;}const auto& S=Sectors[Sector];
 if(!S.RepairedBoundaryPoints.IsEmpty()){Out=S.RepairedBoundaryPoints;return Out.Num()>=2;}
 if(!S.RepairedBoundary.IsEmpty())
 {for(const auto& P:S.RepairedBoundary){Out.Add(FVector2D(P));}return Out.Num()>=2;}
 const auto AddLine=[&](int32 Index)
 {
  if(!Lines.IsValidIndex(Index)){return;}const auto& L=Lines[Index];
  const int32 A=Sides.IsValidIndex(L.Sides.X)?Sides[L.Sides.X].Sector:INDEX_NONE;
  const int32 B=Sides.IsValidIndex(L.Sides.Y)?Sides[L.Sides.Y].Sector:INDEX_NONE;
  // Same-sector two-sided seams are not the sector's outer/hole boundary.
  if(A==B||(A!=Sector&&B!=Sector)||!Vertices.IsValidIndex(L.Endpoints.X)||!Vertices.IsValidIndex(L.Endpoints.Y)){return;}
  Out.Add(FVector2D(Vertices[L.Endpoints.X]));Out.Add(FVector2D(Vertices[L.Endpoints.Y]));
 };
 if(LinesBySector.Num()==Sectors.Num())
 {for(int32 Index:LinesBySector[Sector]){AddLine(Index);}}
 else
 {for(int32 Index=0;Index<Lines.Num();++Index){AddLine(Index);}} // Read-only before runtime topology initialization.
 return Out.Num()>=2;
}
