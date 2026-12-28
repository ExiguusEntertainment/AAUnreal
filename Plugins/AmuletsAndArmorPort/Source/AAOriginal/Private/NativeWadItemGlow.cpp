#include "NativeWadItemGlow.h"
#include "NativeWadInterface.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"

#if WITH_EDITOR
#include "NativeWadArt.h"
#include "NativeWadItemSource.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

bool NativeWadItemGlow::Import(TMap<int32, FWadItemGlowMask>& Out, FOutputDevice& Output)
{
    const UNativeWadHudData* Catalog = UNativeWadHudData::LoadCatalog();
    if (!Catalog) { Output.Log(TEXT("Missing inventory catalog for item palette masks.")); return false; }
    // Merchant stock, carried copies and the mouse hand all use the same icons.
    // Full type IDs retain each material variant's original color table.
    TSet<int32> Types;
    for (const auto& Entry : Catalog->ItemDetails)
    {
        if (Catalog->Items.FindRef(Entry.Key)) { Types.Add(Entry.Key); }
    }
    TMap<int32, FWadAuthoredItem> Items;
    if (Types.IsEmpty() || !ReadWadAuthoredItems(Types, Items, Output) || Items.Num() != Types.Num())
    {
        Output.Log(TEXT("Could not resolve all original inventory pictures."));
        return false;
    }
    const FString Root = FPaths::ProjectDir() /
        TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Resources/ArtFinal/OBJS");
    TMap<int32, FWadItemGlowMask> Masks;
    for (const auto& Entry : Items)
    {
        const FWadAuthoredItem& Item = Entry.Value;
        TArray<uint8> Resource;
        FWadIndexedMipChain Image;
        if (!FFileHelper::LoadFileToArray(Resource, *(Root / Item.Picture))
            || !NativeWadArt::DecodeSpriteIndices(Resource, Image)
            || Image.OriginalSize != Catalog->GetItemBitmapSize(Entry.Key)
            || (!Item.ColorTable.IsEmpty() && Item.ColorTable.Num() != 256))
        {
            Output.Logf(TEXT("Invalid inventory art for item %d at %s."), Entry.Key, *Item.Picture);
            return false;
        }
        // GAME.PAL stores black placeholders. Retain the original CPC indices
        // rather than trying to distinguish the animated pixels by RGB.
        TArray<uint8>& Pixels = Image.Mips[0].Indices;
        bool bUsesReservedColors = false;
        for (uint8& Pixel : Pixels)
        {
            if (Pixel && !Item.ColorTable.IsEmpty()) { Pixel = Item.ColorTable[Pixel]; }
            // COLOR.C updates 226..254. Keep 225 and 255 at their original
            // palette values, even when they share a sprite with a moving glow.
            if (Pixel > 224) { bUsesReservedColors = true; }
            else { Pixel = 0; }
        }
        if (bUsesReservedColors)
        {
            auto& Mask = Masks.Add(Entry.Key);
            Mask.Size = Image.OriginalSize;
            Mask.Indices = MoveTemp(Pixels);
        }
    }
    Output.Logf(TEXT("Retained reserved palette pixels for %d of %d inventory images."), Masks.Num(), Items.Num());
    Out = MoveTemp(Masks);
    return true;
}
#endif

void NativeWadItemGlow::Draw(UCanvas& Canvas, int32 Type, FIntPoint Size, FVector2D Origin, double Scale,
    TConstArrayView<FColor> Palette)
{
    if (Palette.Num() != 256 || Scale <= 0) { return; }
    const auto* Art = UNativeWadInterfaceData::LoadCatalog();
    const FWadItemGlowMask* Mask = Art ? Art->ItemGlows.Find(Type) : nullptr;
    if (!Mask || Mask->Size != Size || Mask->Indices.Num() != int64(Size.X) * Size.Y) { return; }
    // One tinted quad per horizontal run. Adjacent pixels share the canvas batch.
    for (int32 Y = 0; Y < Size.Y; ++Y)
    {
        const uint8* Row = Mask->Indices.GetData() + Y * Size.X;
        for (int32 X = 0; X < Size.X; )
        {
            const int32 Start = X;
            const uint8 Ink = Row[X++];
            while (X < Size.X && Row[X] == Ink) { ++X; }
            if (!Ink) { continue; }
            FCanvasTileItem Tile(Origin + FVector2D(Start, Y) * Scale, FVector2D(X - Start, 1) * Scale,
                FLinearColor::FromSRGBColor(Palette[Ink]));
            Tile.BlendMode = SE_BLEND_Translucent;
            Canvas.DrawItem(Tile);
        }
    }
}
