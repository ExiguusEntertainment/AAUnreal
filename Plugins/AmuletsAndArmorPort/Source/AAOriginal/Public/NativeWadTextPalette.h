#pragma once
#include "CoreMinimal.h"
#include "Math/RandomStream.h"

// COLOR.C reserved animated colours for font glyphs and masked inventory pixels.
// Each HUD/view has its own clock and leaves the saved palette and world untouched.
class AAORIGINAL_API FWadTextPalette
{
public:
    FWadTextPalette();
    void Reset(int32 Seed=0x41414d);
    void UpdateClock(double Seconds);
    // The original glow update consumes nine rand() values. Supplying them makes
    // its colour arithmetic testable without changing the gameplay random stream.
    bool AdvanceUpdate(TConstArrayView<uint32> Random);
    TArray<FColor> Compose(TConstArrayView<FColor> BasePalette) const;
    FIntVector GetDAC(int32 Index) const;
private:
    void RandomUpdate();
    FIntVector Glows=FIntVector(20);
    FIntVector Velocity=FIntVector(1,2,3);
    TArray<FIntVector> Colors;
    TArray<int32> Cycle;
    FIntVector Bursts=FIntVector::ZeroValue;
    int32 CycleStart=0;
    uint32 LastTick=0;
    uint32 Accumulated=0;
    bool bClockStarted=false;
    FRandomStream Stream;
};

namespace NativeWadTextPalette
{
    // Cache is keyed by the weak owning HUD/view object, never by world/global
    // palette. Destroyed views are removed on the next request.
    AAORIGINAL_API TArray<FColor> ForView(const UObject& View,TConstArrayView<FColor> BasePalette,double Seconds);
}
