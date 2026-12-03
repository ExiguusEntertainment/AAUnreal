#include "NativeWadObjectSupport.h"

NativeWadObjectSupport::FResult NativeWadObjectSupport::Resolve(const FObject& Moving,
    TConstArrayView<FObject> Candidates, double Floor, double Ceiling, bool bInitialSentinel)
{
    FResult Result{Floor, INDEX_NONE};
    // Ordinary PASSABLE items still stand on objects; FULLY_PASSABLE items do not.
    if (Moving.Attributes & 0x2000) { return Result; }
    const double MovingTop = Moving.Bottom + Moving.Height;
    double Highest = -0x7FFF;
    int32 HighestThing = INDEX_NONE;
    bool bFound = false;
    for (const FObject& Candidate : Candidates)
    {
        if ((Moving.Thing != INDEX_NONE && Candidate.Thing == Moving.Thing)
            || (Candidate.Attributes & 0x0001)) { continue; }
        const double HalfWidth = double(Candidate.Radius) + Moving.Radius;
        if (FMath::Abs(Moving.XY.X - Candidate.XY.X) > HalfWidth
            || FMath::Abs(Moving.XY.Y - Candidate.XY.Y) > HalfWidth) { continue; }
        // ObjMoveInit starts Z at -0x7FFFFFFE (16.16). That sentinel deliberately
        // permits initial placement on objects whose bottom is above the item.
        if (!bInitialSentinel && MovingTop >= -0x7000 && Candidate.Bottom >= MovingTop) { continue; }
        const double Top = Candidate.Bottom + Candidate.Height;
        if (Top > Highest)
        {
            Highest = Top;
            HighestThing = Candidate.Thing;
            bFound = true;
        }
    }
    // Source chooses its highest object before checking headroom; it does not
    // retry a shorter object if the highest leaves insufficient ceiling space.
    if (bFound && Highest > Floor && Highest + Moving.Height < Ceiling)
    {
        Result.Floor = Highest;
        Result.SupportThing = HighestThing;
    }
    return Result;
}
