#pragma once
#include "CoreMinimal.h"
namespace NativeWadSliceRangedObservation
{
 // Observe the actual one-hit transition, not a later health snapshot which
 // ordinary needs regeneration or another real bolt may already have changed.
 inline bool ExactTransition(int32 Before,int32 After,int32 Raw,int32 Resolved,int32 BoltsFired)
 {return Before>After&&Raw>0&&Resolved>0&&BoltsFired>0&&int64(Before)-After==Resolved;}
}
