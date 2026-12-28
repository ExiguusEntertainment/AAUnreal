#pragma once

#include "CoreMinimal.h"

// COMWIN.C, COMWIN.H. Keep each caption paired with its recording.
// The same sentence can have a different voice in another class.
namespace NativeWadCom
{
    struct FLine { const TCHAR* Caption; int32 Sound; };
    inline constexpr FLine Lines[] = {
        {TEXT("Come here!"), 7008},
        {TEXT("Follow me."), 7007},
        {TEXT("Greetings."), 7006},
        {TEXT("Help!"), 7005},
        {TEXT("Hey you!"), 7002},
        {TEXT("Thats nice."), 7003},
        {TEXT("Sorry."), 7004},
        {TEXT("Wait!"), 7001},
        {TEXT("Yeah, right."), 7000},
        {TEXT("Ahem."), 7020},
        {TEXT("I apologise."), 7019},
        {TEXT("Come here!"), 7018},
        {TEXT("Death becomes you."), 7017},
        {TEXT("I failed."), 7016},
        {TEXT("Follow."), 7015},
        {TEXT("Help me!"), 7014},
        {TEXT("Nothrak!"), 7013},
        {TEXT("Hmm.. Not bad."), 7012},
        {TEXT("Salutations."), 7011},
        {TEXT("I think not."), 7010},
        {TEXT("Assistance!"), 7030},
        {TEXT("Come hither."), 7029},
        {TEXT("Defend thyself!"), 7028},
        {TEXT("Halt!"), 7027},
        {TEXT("Hurrah."), 7026},
        {TEXT("How goes there?"), 7025},
        {TEXT("You jest."), 7024},
        {TEXT("Pardon me."), 7023},
        {TEXT("To me!"), 7022},
        {TEXT("Who goes there?"), 7021},
        {TEXT("<belch>"), 7040},
        {TEXT("My bad."), 7039},
        {TEXT("Come here!"), 7038},
        {TEXT("Come on!"), 7037},
        {TEXT("Fantastic."), 7036},
        {TEXT("Help!"), 7035},
        {TEXT("Hey you!"), 7034},
        {TEXT("Whatr you lookin at?"), 7033},
        {TEXT("Stand fast."), 7032},
        {TEXT("Yeah."), 7031},
    };

    inline TConstArrayView<FLine> ForClass(int32 Class)
    {
        constexpr int32 Groups[] = {0,2,1,1,0,3,0,3,2,2,1};
        constexpr int32 Bounds[] = {0,9,20,30,40};
        static_assert(UE_ARRAY_COUNT(Lines) == Bounds[4]);
        const int32 Group = Class >= 0 && Class < UE_ARRAY_COUNT(Groups) ? Groups[Class] : 0;
        return MakeArrayView(Lines).Slice(Bounds[Group], Bounds[Group+1] - Bounds[Group]);
    }

    constexpr int32 MaxLength = 40;
    inline int32 VisibleRows(int32 Height) { return 78 / FMath::Max(1, Height); }
}
