#include "Misc/AutomationTest.h"
#include "InputCoreTypes.h"
#include "NativeWadTextScrollbar.h"
#include "../../AAOriginal/Private/NativeWadHudData.h"
#include "../../AAOriginal/Private/NativeWadNotes.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalPlayerNotes, "AAOriginal.WAD.Interface.PlayerNotes",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAAOriginalPlayerNotes::RunTest(const FString& Parameters)
{
    FWadTownFont Font;
    Font.Widths.Init(4, 256);
    Font.Widths['W'] = 6;
    Font.Widths['i'] = 1;
    Font.Height = 6;
    FNativeWadNotesEditor Editor(Font, TEXT("gate\r\nkey"));
    TestEqual(TEXT("Original carriage returns normalize without doubling CRLF lines"), Editor.GetText(), FString(TEXT("gate\nkey")));
    TestEqual(TEXT("Opening focuses the first insertion point"), Editor.GetCursor(), 0);
    Editor.Key(EKeys::End, false);
    Editor.Insert('!');
    Editor.Key(EKeys::Down, false);
    Editor.Key(EKeys::Home, false);
    Editor.Key(EKeys::Delete, false);
    Editor.Insert('K');
    TestEqual(TEXT("Cursor editing preserves the other line"), Editor.GetText(), FString(TEXT("gate!\nKey")));
    Editor.Key(EKeys::End, true);
    Editor.Insert('\r');
    Editor.Insert('x');
    Editor.Key(EKeys::BackSpace, false);
    TestEqual(TEXT("Return inserts a line and backspace removes one character"), Editor.GetText(), FString(TEXT("gate!\nKey\n")));
    TestEqual(TEXT("Source tabs advance to the next three-W stop"), Editor.Advance('\t', 4), 14);
    TestFalse(TEXT("Unsupported control characters do not enter the bitmap buffer"), Editor.Insert(TCHAR(1)));
    TestFalse(TEXT("Unsupported Unicode does not enter the source ASCII field"), Editor.Insert(TCHAR(0x2603)));

    FNativeWadNotesEditor Wrapped(Font, TEXT("iiiiiiiiiiiiiiiiiiii alpha beta gamma delta epsilon zeta eta theta"));
    TestTrue(TEXT("Tiny glyph widths produce wrapped lines"), Wrapped.GetLines().Num() > 1);
    for (int32 Row = 0; Row < Wrapped.GetLines().Num(); ++Row)
    {
        const auto& Line = Wrapped.GetLines()[Row];
        TestTrue(TEXT("Each row fits the source field with caret room"),
            Wrapped.CursorX(Row, Line.End) + Wrapped.Advance('W', 0) <= FNativeWadNotesEditor::FieldWidth);
        if (Row + 1 < Wrapped.GetLines().Num())
        { TestEqual(TEXT("Soft wrapping does not lose source characters"), Line.End, Wrapped.GetLines()[Row + 1].Start); }
    }
    Wrapped.Key(EKeys::End, true);
    const int32 LastRow = Wrapped.GetCursorLine();
    Wrapped.Key(EKeys::Up, false);
    TestEqual(TEXT("Up moves through wrapped rows"), Wrapped.GetCursorLine(), LastRow - 1);

    FNativeWadNotesEditor Full(Font, FString::ChrN(1200, 'a'));
    TestEqual(TEXT("Oversized saved text is bounded to the source buffer minus terminator"), Full.GetText().Len(), 999);
    TestFalse(TEXT("Typing refuses overflow without changing the character text"), Full.Insert('z'));
    Full.Key(EKeys::End, true);
    TestTrue(TEXT("The cursor scrolls into view on the final wrapped row"), Full.GetScroll() > 0);
    Full.ScrollLines(-MAX_int32);
    TestEqual(TEXT("Wheel scrolling clamps at the first row"), Full.GetScroll(), 0);
    Full.Key(EKeys::PageUp, false);
    TestTrue(TEXT("Page navigation keeps the cursor in the visible region"),
        Full.GetCursorLine() >= Full.GetScroll() && Full.GetCursorLine() < Full.GetScroll() + Full.GetVisibleRows());
    Full.Key(EKeys::BackSpace, false);
    TestTrue(TEXT("Deleting frees exactly one character of buffer space"), Full.Insert('z'));
    TestEqual(TEXT("Editing at the limit retains the terminator allowance"), Full.GetText().Len(), 999);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalTextScrollbars, "AAOriginal.WAD.Interface.TextScrollbars",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAAOriginalTextScrollbars::RunTest(const FString&)
{
    FWadTextScrollbars Bars;
    // Actual 7-pixel tracks in PICS.RES. Two bars can coexist in Town.
    for (const FWadTextScrollbar Bar : {
        FWadTextScrollbar{{308,26},101,100,20,0}, // Notes
        FWadTextScrollbar{{308,26},60,100,13,0}, // Communication
        FWadTextScrollbar{{308,83},56,100,12,0}, // Credits
        FWadTextScrollbar{{308,26},113,100,22,0}, // Controls
        FWadTextScrollbar{{308,112},26,100,7,0}, // Look
        FWadTextScrollbar{{200,74},54,100,9,0}, // Town Hall
        FWadTextScrollbar{{279,30},118,100,17,0}, // Quest dialogue
        FWadTextScrollbar{{280,63},52,100,9,0}}) // Quest result
    {
        Bars.BeginFrame();
        int32 First = 0;
        Bars.Add(Bar, [&](int32 Row){ First = Row; });
        TestEqual(TEXT("Top inset matches the original track"), Bar.ThumbTop(), Bar.At.Y + 1);
        const FVector2D Grab(Bar.At.X + 3, Bar.ThumbTop() + Bar.ThumbHeight() - 0.25);
        TestTrue(TEXT("Grab at the thumb's lower edge"), Bars.Press(Grab) && Bars.Dragging());
        Bars.Drag(Grab.Y);
        TestEqual(TEXT("The thumb keeps its grab offset"), First, 0);
        Bars.Drag(Grab.Y + Bar.Travel() * 0.5);
        TestEqual(TEXT("Dragging halfway maps to the nearest row"), First, FMath::RoundToInt32(Bar.Last() * 0.5));
        Bars.Drag(240);
        TestEqual(TEXT("Captured movement reaches the last valid line"), First, Bar.Last());
        Bars.Cancel();
        Bars.Drag(-50);
        TestEqual(TEXT("Movement after release is ignored"), First, Bar.Last());
        TestTrue(TEXT("Clicking above the thumb pages up"), Bars.Press(FVector2D(Bar.At.X + 3, Bar.At.Y + 1)));
        TestEqual(TEXT("Page step respects the visible line count"), First, Bar.Last() - Bar.Rows);
        Bars.Cancel();
    }

    FWadTownFont Font;
    Font.Widths.Init(4,256);
    Font.Height=6;
    FNativeWadNotesEditor Notes(Font, FString::ChrN(200,'\n'));
    const auto BindNotes=[&]()
    {
        Bars.Add({{308,26},101,Notes.GetLines().Num(),Notes.GetVisibleRows(),Notes.GetScroll()},
            [&](int32 Row){ Notes.ScrollLines(Row-Notes.GetScroll()); });
    };
    int32 TownLine=0;
    const auto BindTown=[&](){ Bars.Add({{200,74},54,25,9,TownLine},[&](int32 Row){ TownLine=Row; }); };
    Bars.BeginFrame();
    BindNotes(); BindTown();
    TestTrue(TEXT("Capture the Notes thumb"),Bars.Press({311,28}));
    Bars.BeginFrame();
    BindNotes(); BindTown();
    Bars.Drag(140);
    TestEqual(TEXT("A redraw keeps Notes captured"),Notes.GetScroll(),Notes.GetLines().Num()-Notes.GetVisibleRows());
    TestEqual(TEXT("Dragging Notes cannot move the Town quest"),TownLine,0);
    TestEqual(TEXT("Scrolling leaves the insertion point untouched"),Notes.GetCursor(),0);
    Bars.BeginFrame();
    BindTown();
    Bars.Drag(0);
    TestFalse(TEXT("Closing Notes cancels its old drag"),Bars.Dragging());
    TestTrue(TEXT("A click below the Town thumb pages down"),Bars.Press({201,124}));
    TestEqual(TEXT("Town page advances by nine rows"),TownLine,9);
    Bars.Cancel();
    Bars.BeginFrame();
    const FWadTextScrollbar Full{{308,26},101,2,20,0};
    TestEqual(TEXT("Fully visible text fills the track interior"),Full.ThumbHeight(),99);
    Bars.Add(Full,[&](int32){ AddError(TEXT("No scroll for a fully visible field")); });
    TestTrue(TEXT("Inactive track consumes the press without capturing"),Bars.Press({311,70})&&!Bars.Dragging());
    TestFalse(TEXT("One pixel outside misses"),Bars.Press({315,70}));
    return true;
}
