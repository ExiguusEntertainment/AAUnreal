#pragma once
#include "CoreMinimal.h"
namespace NativeWadDayNight
{
    inline const FName ExcludedTag(TEXT("WadDayNightExcluded"));
    AAORIGINAL_API bool IsDayAtSourceTicks(uint32 Ticks,uint32 Offset=0);
    AAORIGINAL_API bool IsDayAtCivilHour(double Hours);
    AAORIGINAL_API bool PlaceAuthoredObject(bool SpecialMap,bool Creature,uint16 AccData,bool Day);
}
