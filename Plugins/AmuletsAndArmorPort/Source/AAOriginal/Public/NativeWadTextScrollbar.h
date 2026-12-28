#pragma once

#include "CoreMinimal.h"

// All of the original text scrollbars are seven source pixels wide. Geometry
// is shared by painting, hit testing and captured motion in the 320x200 space.
struct FWadTextScrollbar
{
    FIntPoint At;
    int32 Height;
    int32 Total;
    int32 Rows;
    int32 First;

    int32 Last() const { return FMath::Max(0, Total - Rows); }
    int32 ThumbHeight() const
    {
        // TXTBOX.C draws both endpoints of the proportional inner rectangle.
        if (!Last()) { return Height - 2; }
        return FMath::Clamp(1 + int32(int64(Height - 3) * Rows / Total), 3, Height - 3);
    }
    int32 Travel() const { return Height - 2 - ThumbHeight(); }
    int32 ThumbTop() const { return At.Y + 1 + int32(int64(Travel()) * First / FMath::Max(1, Last())); }
    bool Contains(FVector2D Point) const
    {
        return Point.X >= At.X && Point.X < At.X + 7 && Point.Y >= At.Y && Point.Y < At.Y + Height;
    }
};

// The right banner and the Town Hall may each own a different scrollbar.
// A drag follows the selected track across redraws, never the next open page.
class FWadTextScrollbars
{
    struct FBinding
    {
        FWadTextScrollbar Bar;
        TFunction<void(int32)> SetFirst;
    };
    TArray<FBinding, TInlineAllocator<2>> Visible;
    FIntPoint CapturedAt = FIntPoint::ZeroValue;
    int32 CapturedHeight = 0;
    int32 StartRow = 0;
    double StartY = 0;
public:
    void BeginFrame() { Visible.Reset(); }
    void Cancel() { CapturedHeight = 0; }
    bool Dragging() const { return CapturedHeight != 0; }
    void Add(FWadTextScrollbar Bar, TFunction<void(int32)> SetFirst)
    {
        Visible.Add(FBinding{Bar, MoveTemp(SetFirst)});
    }
    bool Press(FVector2D Point)
    {
        Cancel();
        for (int32 Index = Visible.Num() - 1; Index >= 0; --Index)
        {
            FBinding& Binding = Visible[Index];
            auto& Bar = Binding.Bar;
            if (!Bar.Contains(Point)) { continue; }
            if (!Bar.Last()) { return true; }
            const int32 Top = Bar.ThumbTop();
            const int32 Page = Point.Y < Top ? -1 : Point.Y >= Top + Bar.ThumbHeight() ? 1 : 0;
            StartY = Point.Y;
            StartRow = FMath::Clamp(Bar.First + Page * Bar.Rows, 0, Bar.Last());
            CapturedAt = Bar.At;
            CapturedHeight = Bar.Height;
            if (StartRow != Bar.First) { Bar.First = StartRow; Binding.SetFirst(StartRow); }
            return true;
        }
        return false;
    }
    void Drag(double Y)
    {
        if (!Dragging()) { return; }
        for (auto& Binding : Visible)
        {
            auto& Bar = Binding.Bar;
            if (CapturedAt != Bar.At || CapturedHeight != Bar.Height || Bar.Travel() <= 0) { continue; }
            const double Offset = FMath::Clamp((Y - StartY) / Bar.Travel(), -1.0, 1.0);
            const int32 Row = FMath::Clamp(StartRow + FMath::RoundToInt32(Offset * Bar.Last()), 0, Bar.Last());
            if (Row != Bar.First) { Bar.First = Row; Binding.SetFirst(Row); }
            return;
        }
        Cancel();
    }
};
