#include "NativeWadColorFlash.h"

#include "CanvasItem.h"
#include "Engine/Canvas.h"

int32 FWadColorFlash::SignedScriptByte(int32 Value)
{
    const int32 Byte = int32(uint32(Value) & 255u);
    return Byte < 128 ? Byte : Byte - 256;
}

int32 FWadColorFlash::SignedGlobalWord(int32 Value)
{
    const int32 Word=int32(uint32(Value)&65535u);
    return Word<32768?Word:Word-65536;
}

void FWadColorFlash::AddGlobalRGB(FIntVector RGB)
{
    Offsets.X=FMath::Clamp(Offsets.X+SignedGlobalWord(RGB.X),-Limit,Limit);
    Offsets.Y=FMath::Clamp(Offsets.Y+SignedGlobalWord(RGB.Y),-Limit,Limit);
    Offsets.Z=FMath::Clamp(Offsets.Z+SignedGlobalWord(RGB.Z),-Limit,Limit);
}

void FWadColorFlash::AddScriptRGB(FIntVector RGB)
{
    AddGlobalRGB({SignedScriptByte(RGB.X),SignedScriptByte(RGB.Y),SignedScriptByte(RGB.Z)});
}

void FWadColorFlash::AdvanceTicks(uint16 Ticks)
{
    const auto Decay = [Ticks](int32 Value)
    { return Value < 0 ? FMath::Min(0, Value + int32(Ticks)) : FMath::Max(0, Value - int32(Ticks)); };
    Offsets = FIntVector(Decay(Offsets.X), Decay(Offsets.Y), Decay(Offsets.Z));
}

void FWadColorFlash::UpdateClock(double Seconds)
{
    if (!FMath::IsFinite(Seconds) || Seconds < 0.0 || !FMath::IsFinite(Seconds * TicksPerSecond)) { return; }
    // Source ColorUpdate narrows the unsigned TickerGet difference to word16.
    const uint32 Tick = uint32(FMath::Fmod(FMath::FloorToDouble(Seconds * TicksPerSecond + 1.e-7), 4294967296.0));
    if (bClockStarted) { AdvanceTicks(uint16(Tick - LastTick)); }
    LastTick = Tick;
    bClockStarted = true;
}

void FWadColorFlash::Reset()
{
    Offsets = FIntVector::ZeroValue;
    LastTick = 0;
    bClockStarted = false;
}

int32 FWadColorFlash::ApplyDACChannel(int32 Base, int32 Offset)
{
    return FMath::Clamp(Base + Offset, 0, Limit);
}

FLinearColor FWadColorFlash::PositiveRGB() const
{
    return FLinearColor(FMath::Max(0,Offsets.X)/float(Limit), FMath::Max(0,Offsets.Y)/float(Limit),
        FMath::Max(0,Offsets.Z)/float(Limit), 1);
}

FLinearColor FWadColorFlash::NegativeModulation() const
{
    return FLinearColor(1+FMath::Min(0,Offsets.X)/float(Limit), 1+FMath::Min(0,Offsets.Y)/float(Limit),
        1+FMath::Min(0,Offsets.Z)/float(Limit), 1);
}

void DrawWadColorFlash(UCanvas& Canvas, const FWadColorFlash& Flash)
{
    if (!Canvas.Canvas || !Flash.IsActive()) { return; }
    const FIntVector Offset = Flash.GetOffsets();
    // Each channel has only one sign; these passes cannot attenuate an added
    // positive channel. Canvas is the owning HUD's viewport, not a global RT.
    if (Offset.X < 0 || Offset.Y < 0 || Offset.Z < 0)
    {
        FCanvasTileItem Tile(FVector2D::ZeroVector, FVector2D(Canvas.ClipX,Canvas.ClipY), Flash.NegativeModulation());
        Tile.BlendMode = SE_BLEND_Modulate;
        Canvas.DrawItem(Tile);
    }
    if (Offset.X > 0 || Offset.Y > 0 || Offset.Z > 0)
    {
        FCanvasTileItem Tile(FVector2D::ZeroVector, FVector2D(Canvas.ClipX,Canvas.ClipY), Flash.PositiveRGB());
        Tile.BlendMode = SE_BLEND_Additive;
        Canvas.DrawItem(Tile);
    }
}

void FWadManaFeedback::UpdateClock(double Seconds)
{
    if (!FMath::IsFinite(Seconds)||Seconds<0||!FMath::IsFinite(Seconds*70)) { return; }
    const uint32 Tick=uint32(FMath::Fmod(FMath::FloorToDouble(Seconds*70+1.e-7),4294967296.0));
    if (!bClockStarted) { LastTick=Tick;bClockStarted=true;return; }
    if (uint32(Tick-LastTick)<=8) { return; }
    // BannerUpdate fires once and resets lastupdate; it does not catch up every
    // missed interval after a hitch. Existing native wave animation is separate.
    LastTick=Tick;
    if (RGB.X>20||RGB.Y>0||RGB.Z>0)
    { RGB={FMath::Max(20,RGB.X-2),FMath::Max(0,RGB.Y-2),FMath::Max(0,RGB.Z-2)}; }
}
