#pragma once

#include "CoreMinimal.h"

namespace NativeWadShopPrice
{
    // OBJTYPE.C stores value as T_word16. DISOAF prints that word as
    // signed16, so -30536 in AMULET11.INF is the shipped value35000.
    // OBJECT.C ObjectGetValue multiplies in T_word32, divides first,
    // then returns T_word16. Keep that final narrowing after division.
    inline bool TrySourceValue(int32 InfWord, int32 ObjectType, int32& Copper)
    {
        if (InfWord < MIN_int16 || InfWord > MAX_uint16 || ObjectType < 0 || ObjectType > MAX_uint16)
        {
            return false;
        }
        constexpr uint32 Percent[16] = {100,5,25,50,100,150,200,300,400,600,800,1200,100,100,100,100};
        const uint32 Base = uint16(InfWord);
        Copper = uint16(Base * Percent[(ObjectType >> 12) & 15] / 100u);
        return true;
    }
}
