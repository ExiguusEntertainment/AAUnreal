#pragma once
#include "CoreMinimal.h"
#include "NativeWadColorFlash.h"

// Private presentation state, deliberately absent from save/gameplay ownership.
class AAORIGINAL_API FWadDamageView
{
public:
    static bool ShouldSmack(int32 Damage,int32 PostHitHealth,int32 GateRoll);
    static uint16 SmackUnits(int32 FirstRoll,int32 SecondRoll);
    static float Degrees(uint16 Units){return float(Units)*(360.0f/65536.0f);}
    static FIntVector DefeatFilter(bool Defeated){return Defeated?FIntVector(0,-63,-63):FIntVector::ZeroValue;}
    static FWadColorFlash ComposeFlash(const FWadColorFlash& Transient,bool Defeated);
    void NotifyHit(int32 Damage,int32 PostHitHealth);
    void Queue(uint16 Units){PendingUnits=Units;bPending=true;}
    uint16 ConsumeForView(uint64 Frame,bool Paused);
    bool HasPending()const{return bPending;}
    uint16 GetPendingUnits()const{return PendingUnits;}
    void Reset(){PendingUnits=ActiveUnits=0;bPending=false;ActiveFrame=MAX_uint64;}
private:
    uint16 PendingUnits=0,ActiveUnits=0;
    uint64 ActiveFrame=MAX_uint64;
    bool bPending=false;
};
