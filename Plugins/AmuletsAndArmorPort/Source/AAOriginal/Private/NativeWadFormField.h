#pragma once

#include "CoreMinimal.h"

class UCanvas;
struct FWadTownFont;

// Original TXTBOX.C rectangles include both ends. Inset glyphs in logical
// pixels before scaling, leaving control and scrollbar hit boxes unchanged.
struct FWadFormField
{
    int32 Left, Top, Right, Bottom;

    constexpr int32 Width() const { return Right - Left; }
    constexpr int32 Height() const { return Bottom - Top; }
    FVector2D TextOffset() const { return FVector2D(Left + 1, Top + 1); }
    // TXTBOX.C divides the field width and the glyph run separately.
    // Using an odd span gives (span - run)/2 == width/2 - run/2.
    constexpr int32 CenterSpan() const { return Width() | 1; }
    template<typename FillRect>
    void PaintBackground(FillRect&& Fill) const
    {
        // Clear the entire field, including the sample 0% printed into EQPBAR.
        Fill(Left, Top, Width() + 1, Height() + 1, 68);
        Fill(Left, Top, Width(), 1, 66);
        Fill(Left, Top, 1, Height(), 66);
        Fill(Left + 1, Bottom, Width(), 1, 70);
        Fill(Right, Top + 1, 1, Height(), 70);
    }
    void Draw(UCanvas& Canvas, const FWadTownFont& Font, TConstArrayView<FColor> Palette,
        const FString& Text, FVector2D Origin, double Scale, int32 Rows = 1, int32 Scroll = 0) const;
};

namespace NativeWadForm
{
    // TOWNUI.C and the PMPTBULL and PMPTDLG forms.
    inline constexpr FWadFormField Title{61, 35, 186, 44};
    inline constexpr FWadFormField Goal{61, 46, 206, 53};
    inline constexpr FWadFormField Gold{82, 55, 114, 62};
    inline constexpr FWadFormField Experience{156, 55, 206, 62};
    inline constexpr FWadFormField Notes{6, 64, 198, 137};
    inline constexpr FWadFormField Result{31, 52, 276, 125};
    inline constexpr FWadFormField Dialogue{30, 20, 274, 157};
    // BAN00001, BAN00006 and BAN00007 share the original shadowed form renderer.
    inline constexpr FWadFormField Load{213,129,265,136};
    inline constexpr FWadFormField Page{287,129,314,136};
    constexpr FWadFormField Money(int32 Row, bool bBank)
    {
        const int32 Y = (bBank ? 101 : 32) + Row * 12;
        return {bBank ? 260 : 284, Y, 312, Y + 9};
    }
    constexpr FWadFormField Ammo(int32 Row, bool bCount)
    {
        const int32 Y = (bCount ? 26 : 18) + Row * 19;
        return {bCount ? 270 : 214, Y, 292, Y + 7};
    }
    // BAN00002.FRM, fields 500 through 507, in source order.
    inline constexpr FWadFormField Percentages[] = {
        {241, 99, 258, 106}, {241, 108, 258, 115}, {241, 117, 258, 124}, {241, 126, 258, 133},
        {294, 99, 311, 106}, {294, 108, 311, 115}, {294, 117, 311, 124}, {294, 126, 311, 133}
    };
}
