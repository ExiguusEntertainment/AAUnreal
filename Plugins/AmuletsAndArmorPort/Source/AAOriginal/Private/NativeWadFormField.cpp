#include "NativeWadFormField.h"
#include "NativeWadTown.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"

void FWadFormField::Draw(UCanvas& Canvas, const FWadTownFont& Font, TConstArrayView<FColor> Palette,
    const FString& Text, FVector2D Origin, double Scale, int32 Rows, int32 Scroll) const
{
    if (!Canvas.Canvas || Scale <= 0 || Palette.Num() != 256) { return; }
    PaintBackground([&](int32 X, int32 Y, int32 W, int32 H, uint8 Ink)
    {
        FCanvasTileItem Tile(Origin + FVector2D(X, Y) * Scale, FVector2D(W, H) * Scale,
            FLinearColor::FromSRGBColor(Palette[Ink]));
        Canvas.DrawItem(Tile);
    });
    const bool bCentered = Rows == 1;
    DrawWadBitmapText(Canvas, Font, Palette, Text, Origin + TextOffset() * Scale,
        Scale, bCentered ? CenterSpan() : Width(), Rows, Scroll, bCentered, 210, true);
}
