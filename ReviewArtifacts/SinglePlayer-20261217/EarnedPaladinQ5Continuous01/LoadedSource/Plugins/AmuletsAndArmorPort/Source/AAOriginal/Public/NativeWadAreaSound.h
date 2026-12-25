#pragma once
#include "CoreMinimal.h"

namespace NativeWadAreaSound
{
    // Literal3D_VIEW.C IQuickSquareRoot/CalculateDistance integer operations.
    // Retain the source word narrowing, including extreme-coordinate wrap.
    inline uint16 Distance(int16 X,int16 Y,int16 ListenX,int16 ListenY)
    {
        const uint32 DX=uint32(FMath::Abs(int32(X)-int32(ListenX)));
        const uint32 DY=uint32(FMath::Abs(int32(Y)-int32(ListenY)));
        if(DX==0){return uint16(DY);}if(DY==0){return uint16(DX);}
        uint32 Low=DX*DX+DY*DY,High=0;uint16 Result=0;
        for(int32 I=0;I<16;++I)
        {
            Result=uint16(Result+Result);High=(High<<2)|((Low>>30)&3);Low<<=2;
            const uint16 Trial=uint16(Result+Result+1);
            if(High>=Trial){++Result;High-=Trial;}
        }
        return Result;
    }
    // SCRIPT.C AreaSound creates AREA_SOUND_TYPE_ONCE. AREASND.C
    // ICalculateVolume ignores height and returns10 outside its radius.
    // Integer truncation can produce zero just INSIDE the boundary.
    inline int32 Volume(const FIntPoint& Position,int32 Radius,int32 MaxVolume,const FVector& LocalListener)
    {
        const int32 D=Distance(int16(Position.X),int16(Position.Y),
            int16(FMath::FloorToInt(LocalListener.X)),int16(FMath::FloorToInt(LocalListener.Y)));
        const int32 R=int16(Radius);
        return D>=R?10:int32(uint32(FMath::Clamp(MaxVolume,0,255))*uint32(R-D)/uint32(R));
    }
}
