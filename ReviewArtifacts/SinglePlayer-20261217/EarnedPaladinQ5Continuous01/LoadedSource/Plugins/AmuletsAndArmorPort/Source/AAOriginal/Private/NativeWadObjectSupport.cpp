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

void NativeWadObjectSupport::PushFloorStack(TArray<FStackObject>& Objects, double Floor)
{
    Floor=FMath::FloorToDouble(Floor);
    TSet<int32> Ancestors;
    TFunction<void(int32,double)> Push=[&](int32 Index,double Bottom)
    {
        if(Ancestors.Contains(Index)) { return; } // Invalid intersecting stacks must not recurse forever.
        auto& Moving=Objects[Index].Object;
        Moving.Bottom=Bottom;
        if((Moving.Attributes&0x0001)||Moving.Height<=0) { return; }
        Ancestors.Add(Index);
        const double Top=Bottom+Moving.Height;
        for(int32 Other=0;Other<Objects.Num();++Other)
        {
            if(Other==Index||Ancestors.Contains(Other)) { continue; }
            const auto& Candidate=Objects[Other].Object;
            const double HalfWidth=Moving.Radius+Candidate.Radius;
            if(FMath::Abs(FMath::FloorToDouble(Moving.XY.X)-FMath::FloorToDouble(Candidate.XY.X))>HalfWidth
                ||FMath::Abs(FMath::FloorToDouble(Moving.XY.Y)-FMath::FloorToDouble(Candidate.XY.Y))>HalfWidth) { continue; }
            const double CandidateBottom=FMath::FloorToDouble(Candidate.Bottom);
            if(CandidateBottom<Top&&CandidateBottom+Candidate.Height>Bottom) { Push(Other,Top); }
        }
        Ancestors.Remove(Index);
    };
    for(int32 Index=0;Index<Objects.Num();++Index)
    { if(Objects[Index].bOnFloor&&FMath::FloorToDouble(Objects[Index].Object.Bottom)<Floor) { Push(Index,Floor); } }
}
