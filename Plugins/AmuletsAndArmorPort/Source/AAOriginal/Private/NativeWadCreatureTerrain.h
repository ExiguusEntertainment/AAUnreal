#pragma once
#include "CoreMinimal.h"
class ANativeWadLevel;
struct FAAWadNativeSector;
namespace NativeWadCreatureTerrain
{
    // Original Collide3dGetSectorsInBox footprint, shared by ordinary walkers
    // and liquid-only Hydra navigation. Positions are world coordinates.
    AAORIGINAL_API void GetSquareSectors(const ANativeWadLevel& Level,const FVector& Position,double Radius,TArray<int32>& Out);
    // Original CREDATA stayOnSectorType; ordinary terrain includes dirt/ice/mud.
    AAORIGINAL_API bool AllowsGroundSector(int32 SourceType,const FAAWadNativeSector& Sector);
    AAORIGINAL_API bool CanTakeLiquidStep(const ANativeWadLevel& Level,const FVector& FromFeet,const FVector& ToFeet,double Radius,double SourceHeight);
}
