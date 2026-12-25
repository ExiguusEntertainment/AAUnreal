#pragma once

#include "CoreMinimal.h"
class ANativeWadLevel;

namespace NativeWadObjectSupport
{
    // Coordinates and Bottom use source map units. Source object Z denotes feet;
    // Height is stance0/frame0/angle0 picture height, not billboard half-height.
    struct FObject
    {
        int32 Thing = INDEX_NONE;
        FVector2D XY = FVector2D::ZeroVector;
        int32 Radius = 0;
        double Bottom = 0.0;
        int32 Height = 0;
        uint16 Attributes = 0;
    };

    struct FResult
    {
        double Floor = 0.0;
        int32 SupportThing = INDEX_NONE;
    };

    // OBJMOVE.C ObjMoveFindHighestObject + ObjMoveSetUpSectors. Candidates
    // represent the existing world in its source order; this does not recursively
    // reposition supports or invent chains. RAISED's separate +32 is caller-owned.
    AAORIGINAL_API FResult Resolve(const FObject& Moving, TConstArrayView<FObject> Candidates,
        double Floor, double Ceiling, bool bInitialSentinel = false);

    struct FStackObject
    {
        FObject Object;
        bool bOnFloor = false;
    };
    // MAP.C IMoveUpObjects/IMapPushUpObjects. Source integer coordinates and
    // square footprints; passable objects can be lifted but cannot push others.
    AAORIGINAL_API void PushFloorStack(TArray<FStackObject>& Objects, double Floor);
    AAORIGINAL_API void PushFloorObjects(ANativeWadLevel& Level, int32 Sector, double Floor);
    AAORIGINAL_API void MoveCeilingObjects(ANativeWadLevel& Level, int32 Sector);
    AAORIGINAL_API double ClampCrushedFloor(const ANativeWadLevel& Level,int32 Sector,double Floor);
}
