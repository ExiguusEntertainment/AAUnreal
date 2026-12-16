#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Crc.h"
#include "NativeWadArt.h"
#include "../../AAOriginal/Private/NativeWadControls.h"
#include "../../AAOriginal/Private/NativeWadOptions.h"
#include "../../AAOriginal/Private/NativeWadHudArchive.h"
#include "../../AAOriginal/Private/WadSurfaceTextures.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalSourceControlsLayout,"AAOriginal.WAD.Interface.SourceControlsLayout",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalSourceControlsLayout::RunTest(const FString&)
{
    // Parse the independent original forms, including the authored index23/index5 ordering
    // and the commented-out Abort Level row, rather than mirroring the compiled table.
    int32 Count=0;
    for(int32 Page=0;Page<5;++Page)
    {
        FString Text;
        if(!FFileHelper::LoadFileToString(Text,*(FPaths::ProjectDir()/FString::Printf(TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Exe/ESCMENU%d.FRM"),Page+1)))){AddError(TEXT("Missing source controls form"));return false;}
        TArray<FString> Lines;Text.ParseIntoArrayLines(Lines);
        for(const FString& Line:Lines)
        {
            if(!Line.StartsWith(TEXT("4,"))){continue;}
            TArray<FString> Parts;Line.ParseIntoArray(Parts,TEXT(","));
            const int32 Index=FCString::Atoi(*Parts[1])-1000;
            if(Index<0||Index>=60){continue;}
            ++Count;
            const auto* Row=NativeWadControls::Rows().FindByPredicate([&](const auto& R){return R.Page==Page&&R.SourceIndex==Index;});
            if(!TestNotNull(FString::Printf(TEXT("Source page %d key %d retained"),Page+1,Index),Row)){continue;}
            TestEqual(TEXT("Button uses exact authored Y position"),Row->Y,FCString::Atoi(*Parts[3]));
        }
    }
    TestEqual(TEXT("Every authored source key row is represented exactly once"),NativeWadControls::Rows().Num(),Count);
    TestEqual(TEXT("Look mode precedes Jump in the actual first page"),NativeWadControls::Rows()[5].SourceIndex,23);
    TestEqual(TEXT("Space label fits original 38-pixel key button"),NativeWadControls::KeyLabel(EKeys::SpaceBar),FString(TEXT("SPACE")));
    TestEqual(TEXT("Source ALT spelling"),NativeWadControls::KeyLabel(EKeys::LeftAlt),FString(TEXT("ALT")));
    TestEqual(TEXT("Source Insert spelling"),NativeWadControls::KeyLabel(EKeys::Insert),FString(TEXT("INS")));
    TestEqual(TEXT("Source punctuation spelling"),NativeWadControls::KeyLabel(EKeys::Apostrophe),FString(TEXT("'")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalSourceControlGroups,"AAOriginal.WAD.Interface.SourceControlModifierGroups",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalSourceControlGroups::RunTest(const FString&)
{
    using namespace NativeWadOptions;
    const auto Original=GetGameplayPreferences();ON_SCOPE_EXIT{SetGameplayPreferences(Original);};
    TestTrue(TEXT("Ordinary action binds physical V"),RebindGameplayKey(TEXT("Use"),EKeys::V));
    TestTrue(TEXT("Alt action can use the same physical V"),RebindGameplayKey(TEXT("JournalAlt"),EKeys::V));
    TestEqual(TEXT("Alt assignment preserves ordinary V"),GetGameplayKey(TEXT("Use")),EKeys::V);
    TestTrue(TEXT("Another Alt action replaces only its own modifier group"),RebindGameplayKey(TEXT("NotesAlt"),EKeys::V));
    TestFalse(TEXT("Old Alt action clears"),GetGameplayKey(TEXT("JournalAlt")).IsValid());
    TestEqual(TEXT("Ordinary action still owns V"),GetGameplayKey(TEXT("Use")),EKeys::V);
    TestTrue(TEXT("No Key removes the current action"),UnbindGameplayKey(TEXT("Use")));
    TestFalse(TEXT("No Key leaves no active key"),GetGameplayKey(TEXT("Use")).IsValid());
    FConfigFile Disk;Disk.Read(AudioSettingsPath());FString Stored;
    TestTrue(TEXT("No Key persists as None in user config"),Disk.GetString(TEXT("AmuletsAndArmor.Controls"),TEXT("Key_Use"),Stored)&&Stored==FKey().ToString());
    TestEqual(TEXT("No Key preserves other modifier group"),GetGameplayKey(TEXT("NotesAlt")),EKeys::V);
    auto P=GetGameplayPreferences();P.MouseSensitivity=2;P.KeyboardTurnDegrees=240;SetGameplayPreferences(P);
    NativeWadControls::CycleGameplayOption(2);NativeWadControls::CycleGameplayOption(3);
    TestEqual(TEXT("Source mouse speed wraps 200 to 20 percent"),GetGameplayPreferences().MouseSensitivity,0.2f);
    TestEqual(TEXT("Source keyboard speed wraps 200 to 20 percent"),GetGameplayPreferences().KeyboardTurnDegrees,24.0f);
    NativeWadControls::CycleGameplayOption(2);NativeWadControls::CycleGameplayOption(3);
    TestEqual(TEXT("Source mouse increment is ten percent"),GetGameplayPreferences().MouseSensitivity,0.3f);
    TestEqual(TEXT("Source keyboard increment is ten percent"),GetGameplayPreferences().KeyboardTurnDegrees,36.0f);
    const bool Drop=GetGameplayPreferences().bDyingDropsItems;NativeWadControls::CycleGameplayOption(4);
    bool SavedDrop=Drop;Disk.Read(AudioSettingsPath());
    TestTrue(TEXT("Actual source option changes persisted production death policy"),Disk.GetBool(TEXT("AmuletsAndArmor.Controls"),TEXT("DyingDropsItems"),SavedDrop)&&SavedDrop!=Drop);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalSourceControlArt,"AAOriginal.WAD.Interface.SourceControlArchiveArt",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalSourceControlArt::RunTest(const FString&)
{
    struct FCase{const TCHAR* Name;FIntPoint Size;uint32 CRC;};
    const FCase Cases[]={{TEXT("KEYBUT"),{38,8},0xa7b8f8e1u},{TEXT("ESCMLINE"),{292,10},0x778ec3c9u}};
    TArray<FColor> Palette;if(!LoadWadInterfacePalette(Palette)){return false;}
    for(const auto& C:Cases)
    {
        const FString Path=TEXT("UI/3DUI/")+FString(C.Name);TArray<uint8> Source;
        if(!TestTrue(TEXT("Read exact named archive resource"),NativeWadHudArchive::ReadPicture(Path,Source))){continue;}
        TestEqual(TEXT("Original indexed-pixel identity"),FCrc::MemCrc32(Source.GetData()+4,Source.Num()-4),C.CRC);
        FIntPoint Size;TArray<FColor> Pixels;
        if(!TestTrue(TEXT("Production interface loader uses exact archive fallback"),LoadWadInterfacePicture(Path,Size,Pixels))){continue;}
        TestEqual(TEXT("Original button dimensions"),Size,C.Size);
        for(int32 I=0;I<Pixels.Num();++I){if(Pixels[I]!=Palette[Source[I+4]]){AddError(TEXT("Button pixel differs from exact original palette/index"));break;}}
    }
    TArray<uint8> Font;
    if(TestTrue(TEXT("Read named original FontNormal, distinct from FontMedium"),NativeWadHudArchive::ReadNormalFont(Font)))
    {TestEqual(TEXT("Exact shipped FontNormal resource SHA1"),NativeWadArt::SHA1(Font).ToLower(),FString(TEXT("201211def64c20eca85d7f931a1a305970b40c94")));}
    TArray<uint8> Bytes;TestFalse(TEXT("Archive fallback never substitutes another missing UI picture"),NativeWadHudArchive::ReadPicture(TEXT("UI/3DUI/MISSING"),Bytes));
    TestFalse(TEXT("Truncated archive is rejected"),NativeWadHudArchive::DecodePicture(TArray<uint8>{'R','e','s','!'},TEXT("UI/3DUI/KEYBUT"),Bytes));
    return true;
}
