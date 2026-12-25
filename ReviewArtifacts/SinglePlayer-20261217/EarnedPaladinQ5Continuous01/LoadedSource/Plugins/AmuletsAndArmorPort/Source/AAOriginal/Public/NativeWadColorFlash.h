#pragma once

#include "CoreMinimal.h"

class UCanvas;

// COLOR.C's transient client palette offsets, not an item effect or saved buff.
class AAORIGINAL_API FWadColorFlash
{
public:
    static constexpr int32 TicksPerSecond = 70;
    static constexpr int32 Limit = 63;
    static int32 SignedScriptByte(int32 Value);
    static int32 SignedGlobalWord(int32 Value);
    void AddGlobalRGB(FIntVector RGB);
    void AddScriptRGB(FIntVector RGB);
    void AdvanceTicks(uint16 Ticks);
    void UpdateClock(double Seconds);
    void Reset();
    FIntVector GetOffsets() const { return Offsets; }
    bool IsActive() const { return Offsets != FIntVector::ZeroValue; }
    // Exact source DAC channel result. Rendering below deliberately approximates it.
    static int32 ApplyDACChannel(int32 Base, int32 Offset);
    FLinearColor PositiveRGB() const;
    FLinearColor NegativeModulation() const;
private:
    FIntVector Offsets = FIntVector::ZeroValue;
    uint32 LastTick = 0;
    bool bClockStarted = false;
};

// Final owner-canvas composition, after HUD/cursor and after the scene's private
// NightVision. Positive RGB adds; negative RGB modulates. This is an SDR native
// approximation, especially for negative values, not an indexed DAC simulation.
AAORIGINAL_API void DrawWadColorFlash(UCanvas& Canvas, const FWadColorFlash& Flash);

// BANNER.C palette225 feedback, private to this player's original mana display.
class AAORIGINAL_API FWadManaFeedback
{
public:
    void Notify(bool bAccepted) { RGB=bAccepted?FIntVector(30,0,30):FIntVector(55,0,0); }
    void Reset() { RGB=FIntVector(10);LastTick=0;bClockStarted=false; }
    void UpdateClock(double Seconds);
    FIntVector GetDAC() const { return RGB; }
    FColor GetColor() const { return FColor(uint8(RGB.X*255/63),uint8(RGB.Y*255/63),uint8(RGB.Z*255/63)); }
private:
    FIntVector RGB=FIntVector(10);
    uint32 LastTick=0;
    bool bClockStarted=false;
};
