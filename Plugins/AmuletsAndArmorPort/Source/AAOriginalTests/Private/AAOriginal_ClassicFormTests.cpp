#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/OutputDeviceNull.h"
#include "Misc/Paths.h"
#include "NativeWadArt.h"
#include "NativeWadBagLayout.h"
#include "NativeWadTextPalette.h"
#include "../../AAOriginal/Private/NativeWadFormField.h"
#include "../../AAOriginal/Private/NativeWadHudArchive.h"
#include "../../AAOriginal/Private/NativeWadInterface.h"
#include "../../AAOriginal/Private/NativeWadItemSource.h"

namespace
{
    FString ClassicSource()
    {
        return FPaths::ProjectDir() / TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor");
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalClassicFormFields, "AAOriginal.WAD.Interface.ClassicFormFields",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAAOriginalClassicFormFields::RunTest(const FString& Parameters)
{
    using namespace NativeWadForm;
    TestTrue(TEXT("Quest text starts one original pixel inside each field"),
        Title.TextOffset() == FVector2D(62, 36) && Goal.TextOffset() == FVector2D(62, 47)
        && Gold.TextOffset() == FVector2D(83, 56) && Experience.TextOffset() == FVector2D(157, 56)
        && Notes.TextOffset() == FVector2D(7, 65) && Result.TextOffset() == FVector2D(32, 53)
        && Dialogue.TextOffset() == FVector2D(31, 21));
    TestTrue(TEXT("Scroll widths and scaled first rows stay aligned"),
        Notes.Width() == 192 && Result.Width() == 245 && Dialogue.Width() == 244
        && Notes.TextOffset() * 5 == FVector2D(35, 325));
    for (const FWadFormField& Box : {Title, Goal, Gold, Experience})
    {
        for (int32 Run = 1; Run <= Box.Width(); ++Run)
        {
            if ((Box.CenterSpan() - Run) / 2 != Box.Width() / 2 - Run / 2)
            {
                AddError(TEXT("The original integer centering rule changed."));
                return false;
            }
        }
    }

    TArray<uint8> Archive, Font;
    FString Form;
    if (!FFileHelper::LoadFileToArray(Archive, *(ClassicSource() / TEXT("Exe/PICS.RES")))
        || !FFileHelper::LoadFileToArray(Font, *(ClassicSource() / TEXT("Resources/ArtFinal/FONTS/TINY.FNT")))
        || !FFileHelper::LoadFileToString(Form, *(ClassicSource() / TEXT("Exe/BAN00002.FRM"))))
    {
        AddError(TEXT("Could not read original equipment references."));
        return false;
    }
    const auto Art = NativeWadHudArchive::FindEntry(Archive, TEXT("UI/3DUI/EQPBAR"));
    if (Art.Num() != 4 + 111 * 152 || Font.Num() != 261 + 256 * 6 || Font[4] != 6) { return false; }
    static_assert(UE_ARRAY_COUNT(Percentages) == 8);
    for (int32 I = 0; I < 8; ++I)
    {
        const FWadFormField& Box = Percentages[I];
        const FString Line = FString::Printf(TEXT("5,%d,%d,%d,%d,%d,"), 500 + I, Box.Left, Box.Top, Box.Right, Box.Bottom);
        if (!TestTrue(TEXT("Percentage field matches BAN00002.FRM"), Form.Contains(Line))) { return false; }
        // A dirty field must clear every printed pixel. Reconstruct 0% using the
        // reference font and compare to the actual sample under the live text.
        TArray<uint8> Pixels;
        Pixels.Init(255, (Box.Width() + 1) * (Box.Height() + 1));
        const auto Put = [&](int32 X, int32 Y, uint8 Ink)
        {
            Pixels[(Y - Box.Top) * (Box.Width() + 1) + X - Box.Left] = Ink;
        };
        Box.PaintBackground([&](int32 X, int32 Y, int32 W, int32 H, uint8 Ink)
        {
            for (int32 Row = Y; Row < Y + H; ++Row)
                for (int32 Column = X; Column < X + W; ++Column) { Put(Column, Row, Ink); }
        });
        if (!TestFalse(TEXT("No old digits remain after painting"), Pixels.Contains(255))) { return false; }
        const int32 Run = Font[5 + '0'] + Font[5 + '%'];
        int32 Pen = int32(Box.TextOffset().X) + (Box.CenterSpan() - Run) / 2;
        for (const int32 Glyph : {'0', '%'})
        {
            for (int32 Offset : {1, 0})
                for (int32 Y = 0; Y < Font[4]; ++Y)
                    for (int32 X = 0; X < Font[5 + Glyph]; ++X)
                        if (Font[261 + Glyph * Font[4] + Y] & (0x80 >> X))
                        {
                            Put(Pen + X + Offset, int32(Box.TextOffset().Y) + Y + Offset, Offset ? 0 : 210);
                        }
            Pen += Font[5 + Glyph];
        }
        for (int32 Y = 0; Y <= Box.Height(); ++Y)
        {
            const int32 At = 4 + (Box.Top + Y) * 111 + Box.Left - 209;
            if (FMemory::Memcmp(Art.GetData() + At, Pixels.GetData() + Y * (Box.Width() + 1), Box.Width() + 1))
            {
                AddError(FString::Printf(TEXT("Equipment field %d differs from the original on row %d."), 500 + I, Y));
                return false;
            }
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalInventoryGlowMasks, "AAOriginal.WAD.Interface.InventoryGlowMasks",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAAOriginalInventoryGlowMasks::RunTest(const FString& Parameters)
{
    const auto* Data = UNativeWadInterfaceData::LoadCatalog();
    if (!TestNotNull(TEXT("Cooked UI catalog"), Data)) { return false; }
    TArray<uint8> Archive;
    if (!FFileHelper::LoadFileToArray(Archive, *(ClassicSource() / TEXT("Exe/PICS.RES")))) { return false; }
    TArray<FColor> Palette;
    Palette.Init(FColor::Black, 256);
    FWadTextPalette View;
    View.UpdateClock(0);
    const auto Before = View.Compose(Palette);
    View.UpdateClock(8.0 / 70);
    const auto After = View.Compose(Palette);
    for (int32 Type : {400, 426, 427, 432})
    {
        const auto* Mask = Data->ItemGlows.Find(Type);
        if (!TestNotNull(TEXT("Each starting Bank ring has an animation mask"), Mask)) { return false; }
        const auto Picture = NativeWadHudArchive::FindEntry(Archive, FString::Printf(TEXT("OBJS/%05d/00001"), Type));
        FWadIndexedMipChain Sprite;
        if (!NativeWadArt::DecodeSpriteIndices(Picture, Sprite)) { return false; }
        TestEqual(TEXT("Mask preserves original ring dimensions"), Mask->Size, Sprite.OriginalSize);
        auto& Expected = Sprite.Mips[0].Indices;
        int32 Changes = 0;
        for (uint8& Pixel : Expected)
        {
            if (Pixel < 226 || Pixel > 254) { Pixel = 0; }
            if (Before[Pixel] != After[Pixel]) { ++Changes; }
        }
        TestTrue(TEXT("Metal, empty pixels and glow channels match PICS.RES"), Mask->Indices == Expected);
        TestEqual(TEXT("Only original glow pixels animate on the next update"), Changes, (Type == 426 || Type == 427) ? 4 : 2);
    }
    TestFalse(TEXT("The plain Ring of Map acquires no tint"), Data->ItemGlows.Contains(435));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalMerchantItemArt, "AAOriginal.WAD.Interface.MerchantItemArt",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAAOriginalMerchantItemArt::RunTest(const FString& Parameters)
{
    const auto* Data = UNativeWadInterfaceData::LoadCatalog();
    const auto* Catalog = static_cast<UNativeWadHudData*>(LoadObject<UObject>(nullptr, UNativeWadHudData::ObjectPath));
    TArray<uint8> Archive;
    if (!Data || !Catalog || !FFileHelper::LoadFileToArray(Archive, *(ClassicSource() / TEXT("Exe/PICS.RES"))))
    {
        AddError(TEXT("Missing merchant art references."));
        return false;
    }
    // These are the original stock images containing indices above 224 across
    // all tiers. Check against the independent compiled archive, including the
    // mace's static index 255 and the dark gaps in the wands' animated runs.
    const TSet<int32> Reserved{224, 227, 228, 900, 901, 902, 903, 904, 905, 906, 912, 920,
        400, 405, 408, 426, 427, 429, 430, 432, 438, 600, 602, 603};
    FOutputDeviceNull Output;
    int32 Leggings = 0;
    for (bool bBank : {false, true})
    {
        TMap<int32, int32> Stock;
        if (!ReadWadShopStock(bBank, Stock, Output)) { return false; }
        TestEqual(TEXT("Every original merchant tier is covered"), Stock.Num(), bBank ? 21 : 187);
        int32 MaskCount = 0, Pixels = 0;
        for (const auto& Entry : Stock)
        {
            const int32 Type = Entry.Key;
            const FIntPoint Size = Catalog->GetItemBitmapSize(Type);
            const FIntPoint Cells = FWadBagLayout::Footprint(Size);
            const FIntPoint Offset = FWadBagLayout::BitmapOffset(Size);
            const FIntPoint Span(Cells.X * FWadBagLayout::CellWidth, Cells.Y * FWadBagLayout::CellHeight);
            TestTrue(FString::Printf(TEXT("Stock item %d fits inside the inclusive grid"), Type),
                Offset.X >= 0 && Offset.Y >= 0 && Offset.X + Size.X <= Span.X + 1 && Offset.Y + Size.Y <= Span.Y + 1);
            if ((Type & 0x0fff) == 707)
            {
                ++Leggings;
                TestEqual(TEXT("Chain leggings retain their original CPC size"), Size, FIntPoint(39, 15));
                TestEqual(TEXT("Chain leggings retain their three-cell footprint"), Cells, FIntPoint(3, 1));
                TestEqual(TEXT("Last row stays on the frame, not in the next cell"), Offset, FIntPoint(7, 0));
            }
            else
            {
                TestEqual(TEXT("Other merchant icons retain the original one-pixel inset"),
                    Offset, FIntPoint(1 + (Span.X - Size.X) / 2, 1 + (Span.Y - Size.Y) / 2));
            }
            const auto* Mask = Data->ItemGlows.Find(Type);
            TestEqual(FString::Printf(TEXT("Stock item %d has the expected palette treatment"), Type),
                Mask != nullptr, Reserved.Contains(Type));
            if (!Mask) { continue; }
            ++MaskCount;
            const auto Picture = NativeWadHudArchive::FindEntry(Archive, FString::Printf(TEXT("OBJS/%05d/00001"), Type));
            FWadIndexedMipChain Sprite;
            if (!NativeWadArt::DecodeSpriteIndices(Picture, Sprite)) { return false; }
            auto& Expected = Sprite.Mips[0].Indices;
            for (uint8& Index : Expected)
            {
                if (Index <= 224) { Index = 0; }
                else { ++Pixels; }
            }
            TestTrue(FString::Printf(TEXT("Stock item %d preserves exact reserved pixels"), Type),
                Mask->Size == Size && Mask->Size == Sprite.OriginalSize && Mask->Indices == Expected);
        }
        TestEqual(TEXT("All merchant items with special colors receive masks"), MaskCount, 12);
        TestEqual(TEXT("Only the original reserved pixels are overlaid"), Pixels, bBank ? 59 : 73);
    }
    TestEqual(TEXT("Iron and all four shop variants use the corrected placement"), Leggings, 5);
    return true;
}
