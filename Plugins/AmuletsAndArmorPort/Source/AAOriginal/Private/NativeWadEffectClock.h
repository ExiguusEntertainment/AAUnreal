#pragma once
#include "CoreMinimal.h"
namespace NativeWadEffectClock
{
    // UPDATE.C invokes EffectUpdate only from the game view. Real Town hard
    // forms do not update it; EFFECT.C refreshes last_update during pause.
    // Never accumulate a debt to replay after Town/pause. The native port's
    // persisted timed ownership across save/travel is an intentional extension
    // (source StatsSaveCharacter removes timed effects, then reREADies gear).
    inline double ModeDelta(double Seconds,bool Town,bool Paused)
    {return Town||Paused||!FMath::IsFinite(Seconds)||Seconds<=0?0.0:Seconds;}
}
