#include "NativeWadControls.h"
#include "NativeWadOptions.h"
namespace NativeWadControls
{
    const TArray<FRow>& Rows()
    {
        // Coordinates/order and labels are the authored ESCMENU1..5.FRM, not key-index order.
        static const TArray<FRow> Value = {
            {0,0,25,TEXT("Forward"),TEXT("Forward"),false},
            {0,1,34,TEXT("Backward"),TEXT("Backward"),false},
            {0,2,43,TEXT("Left"),TEXT("TurnLeft"),false},
            {0,3,52,TEXT("Right"),TEXT("TurnRight"),false},
            {0,4,61,TEXT("Sidestep mode"),TEXT("Sidestep"),false},
            {0,23,70,TEXT("Look mode"),TEXT("MouseLook"),false},
            {0,6,79,TEXT("Jump"),TEXT("Jump"),false},
            {0,7,88,TEXT("Open Door / Activate Wall / Grab (Look mode)"),TEXT("Use"),false},
            {0,8,97,TEXT("Attack / Use Readied Item"),TEXT("Attack"),false},
            {0,9,106,TEXT("Look Up"),TEXT("LookUp"),false},
            {0,10,115,TEXT("Look Down"),TEXT("LookDown"),false},
            {0,11,124,TEXT("Center Up/Down View"),TEXT("CenterView"),false},
            {1,12,25,TEXT("Cast spell"),TEXT("CastSpell"),false},
            {1,13,34,TEXT("Abort spell"),TEXT("AbortSpell"),false},
            {1,14,43,TEXT("Spell rune 1"),TEXT("Rune1"),false},
            {1,15,52,TEXT("Spell rune 2"),TEXT("Rune2"),false},
            {1,16,61,TEXT("Spell rune 3"),TEXT("Rune3"),false},
            {1,17,70,TEXT("Spell rune 4"),TEXT("Rune4"),false},
            {1,18,79,TEXT("Spell rune 5"),TEXT("Rune5"),false},
            {1,19,88,TEXT("Spell rune 6"),TEXT("Rune6"),false},
            {1,20,97,TEXT("Spell rune 7"),TEXT("Rune7"),false},
            {1,21,106,TEXT("Spell rune 8"),TEXT("Rune8"),false},
            {1,22,115,TEXT("Spell rune 9"),TEXT("Rune9"),false},
            {1,5,124,TEXT("Slower movement (modifier)"),TEXT("Slower"),false},
            {2,24,25,TEXT("Inventory"),TEXT("InventoryAlt"),true},
            {2,25,34,TEXT("Equipment"),TEXT("EquipmentAlt"),true},
            {2,26,43,TEXT("Stats"),TEXT("StatisticsAlt"),true},
            {2,27,52,TEXT("Options"),TEXT("OptionsAlt"),true},
            {2,28,61,TEXT("Communications"),TEXT("CommunicationsAlt"),true},
            {2,29,70,TEXT("Finances"),TEXT("FinancesAlt"),true},
            {2,30,79,TEXT("Ammo"),TEXT("AmmoAlt"),true},
            {2,31,88,TEXT("Notes"),TEXT("NotesAlt"),true},
            {2,32,97,TEXT("Journal"),TEXT("JournalAlt"),true},
            {2,33,106,TEXT("Talk"),NAME_None,false},
            {2,35,115,TEXT("Pause game"),TEXT("Pause"),false},
            {3,36,25,TEXT("Canned Message 1"),NAME_None,false},
            {3,37,34,TEXT("Canned Message 2"),NAME_None,false},
            {3,38,43,TEXT("Canned Message 3"),NAME_None,false},
            {3,39,52,TEXT("Canned Message 4"),NAME_None,false},
            {3,40,61,TEXT("Canned Message 5"),NAME_None,false},
            {3,41,70,TEXT("Canned Message 6"),NAME_None,false},
            {3,42,79,TEXT("Canned Message 7"),NAME_None,false},
            {3,43,88,TEXT("Canned Message 8"),NAME_None,false},
            {3,44,97,TEXT("Canned Message 9"),NAME_None,false},
            {3,45,106,TEXT("Canned Message 10"),NAME_None,false},
            {3,46,115,TEXT("Canned Message 11"),NAME_None,false},
            {3,47,124,TEXT("Canned Message 12"),NAME_None,false},
            {4,48,25,TEXT("Map display"),TEXT("Map1"),false},
            {4,49,34,TEXT("Map rotate"),TEXT("Map2"),false},
            {4,50,43,TEXT("Map translucent"),TEXT("Map3"),false},
            {4,51,52,TEXT("Map see through"),TEXT("Map4"),false},
            {4,52,61,TEXT("Map zoom out"),TEXT("Map5"),false},
            {4,53,70,TEXT("Map zoom in"),TEXT("Map6"),false},
            {4,54,79,TEXT("Map position"),TEXT("Map7"),false},
            {4,55,88,TEXT("Scroll messages up"),TEXT("MessagesUp"),false},
            {4,56,97,TEXT("Scroll messages down"),TEXT("MessagesDown"),false},
            {4,57,106,TEXT("Time of day"),NAME_None,false},
            {4,58,115,TEXT("Gamma correct"),NAME_None,true},
        };
        return Value;
    }
    bool RequiresAlt(FName Action)
    { for (const FRow& Row:Rows()) { if (!Action.IsNone()&&Row.Action==Action) { return Row.bAlt; } } return false; }
    FString KeyLabel(FKey Key)
    {
        if (!Key.IsValid()) { return TEXT("NONE"); }
        if (Key==EKeys::LeftControl||Key==EKeys::RightControl) { return TEXT("CTRL"); }
        if (Key==EKeys::LeftShift||Key==EKeys::RightShift) { return TEXT("SHIFT"); }
        if(Key==EKeys::LeftAlt||Key==EKeys::RightAlt){return TEXT("ALT");}
        const TPair<FKey,const TCHAR*> SourceNames[]={
            {EKeys::Insert,TEXT("INS")},{EKeys::Delete,TEXT("DEL")},{EKeys::CapsLock,TEXT("CAPLK")},
            {EKeys::NumLock,TEXT("NUMLK")},{EKeys::ScrollLock,TEXT("SCRLK")},{EKeys::NumPadZero,TEXT("KPAD0")},
            {EKeys::Decimal,TEXT("KPAD.")},{EKeys::Divide,TEXT("KPAD/")},{EKeys::Multiply,TEXT("KPAD*")},
            {EKeys::Subtract,TEXT("KPAD-")},{EKeys::Add,TEXT("KPAD+")},
            {EKeys::Semicolon,TEXT(";")},{EKeys::Equals,TEXT("=")},{EKeys::Comma,TEXT(",")},
            {EKeys::Hyphen,TEXT("-")},{EKeys::Period,TEXT(".")},{EKeys::Slash,TEXT("/")},
            {EKeys::Tilde,TEXT("`")},{EKeys::LeftBracket,TEXT("[")},{EKeys::RightBracket,TEXT("]")},
            {EKeys::Backslash,TEXT("\\")},{EKeys::Apostrophe,TEXT("'")}};
        for(const auto& Entry:SourceNames){if(Key==Entry.Key){return Entry.Value;}}
        if (Key==EKeys::SpaceBar) { return TEXT("SPACE"); }
        if (Key==EKeys::BackSpace) { return TEXT("<--"); }
        if (Key==EKeys::PageUp) { return TEXT("PGUP"); }
        if (Key==EKeys::PageDown) { return TEXT("PGDN"); }
        const FKey Pads[]={EKeys::NumPadOne,EKeys::NumPadTwo,EKeys::NumPadThree,EKeys::NumPadFour,EKeys::NumPadFive,EKeys::NumPadSix,EKeys::NumPadSeven,EKeys::NumPadEight,EKeys::NumPadNine};
        for(int32 I=0;I<UE_ARRAY_COUNT(Pads);++I) { if(Key==Pads[I]) { return FString::Printf(TEXT("KPAD%d"),I+1); } }
        return Key.GetDisplayName().ToString().ToUpper();
    }
    float MovementScale(bool bSlower) { return bSlower?1.0f/3.0f:1.0f; }
    float KeyboardLookPitch(float Pitch,float Direction,float Seconds,bool bCenter)
    {
        if(bCenter){return 0;}
        if(!FMath::IsFinite(Pitch)||!FMath::IsFinite(Direction)||!FMath::IsFinite(Seconds)){return 0;}
        // CLIENT.C changes the horizon by 3 pixels/tick at 70 Hz; VIEW.C selects
        // 312x148, and 3D_VIEW.C bounds it to half-height minus two (72).
        // Native angular camera adaptation: focal length=156 at the source 90-degree view.
        // This preserves source horizon rate/bounds, not the old off-axis projection itself.
        constexpr float Focal=156,Limit=72;
        const float Offset=FMath::Tan(FMath::DegreesToRadians(FMath::Clamp(FMath::UnwindDegrees(Pitch),-89.0f,89.0f)))*Focal;
        return FMath::RadiansToDegrees(FMath::Atan(FMath::Clamp(Offset+FMath::Clamp(Direction,-1.0f,1.0f)*210*FMath::Max(0.0f,Seconds),-Limit,Limit)/Focal));
    }
    void CycleGameplayOption(int32 Row)
    {
        auto Value=NativeWadOptions::GetGameplayPreferences();
        // ESCMENU.C cycles 20..200 percent in ten-percent increments.
        const auto Next=[](float Percent) { int32 N=FMath::RoundToInt(Percent)+10; return float(N>200?20:N); };
        switch(Row)
        {
            case 0: Value.bHeadBob=!Value.bHeadBob; break;
            case 1: Value.bInvertMouse=!Value.bInvertMouse; break;
            case 2: Value.MouseSensitivity=Next(Value.MouseSensitivity*100)/100; break;
            case 3: Value.KeyboardTurnDegrees=Next(Value.KeyboardTurnDegrees/1.2f)*1.2f; break;
            case 4: Value.bDyingDropsItems=!Value.bDyingDropsItems; break;
            default: return;
        }
        NativeWadOptions::SetGameplayPreferences(Value);
    }
}
