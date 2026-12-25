#include "Misc/AutomationTest.h"
#include "Misc/ConfigCacheIni.h"
#include "../../AAOriginal/Private/NativeWadOptions.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalGameplayPreferences,"AAOriginal.WAD.Interface.GameplayPreferences",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalGameplayPreferences::RunTest(const FString&)
{
    using namespace NativeWadOptions;
    const auto Original=GetGameplayPreferences();
    TestNotEqual(TEXT("Loaded controls repair legacy synthetic AnyKey captures"),GetGameplayKey(TEXT("Attack")),EKeys::AnyKey);
    const auto Audio=GetAudioPreferences();
    auto Changed=Original;
    Changed.bInvertMouse=!Original.bInvertMouse;
    Changed.bHeadBob=!Original.bHeadBob;
    Changed.bDyingDropsItems=!Original.bDyingDropsItems;
    Changed.MouseSensitivity=100;
    Changed.KeyboardTurnDegrees=-100;
    SetGameplayPreferences(Changed);
    TestEqual(TEXT("Mouse speed clamps supported bounds"),GetGameplayPreferences().MouseSensitivity,4.0f);
    TestEqual(TEXT("Turn speed clamps supported bounds"),GetGameplayPreferences().KeyboardTurnDegrees,24.0f);
    FConfigFile Disk;Disk.Read(AudioSettingsPath());
    bool Invert=Original.bInvertMouse,Drop=Original.bDyingDropsItems,Bob=Original.bHeadBob;
    const TCHAR* Section=TEXT("AmuletsAndArmor.Controls");
    TestTrue(TEXT("Inverse mouse is stored outside character checkpoints"),Disk.GetBool(Section,TEXT("InvertMouse"),Invert)&&Invert==Changed.bInvertMouse);
    TestTrue(TEXT("Defeat drop policy is saved"),Disk.GetBool(Section,TEXT("DyingDropsItems"),Drop)&&Drop==Changed.bDyingDropsItems);
    TestTrue(TEXT("Head bob is saved"),Disk.GetBool(Section,TEXT("HeadBob"),Bob)&&Bob==Changed.bHeadBob);
    TestEqual(TEXT("Control edits preserve audio gain"),GetAudioPreferences().MusicVolume,Audio.MusicVolume);
    TestTrue(TEXT("Supported action accepts a keyboard binding"),RebindGameplayKey(TEXT("Forward"),EKeys::V));
    TestTrue(TEXT("Second action can replace that unmodified binding"),RebindGameplayKey(TEXT("Backward"),EKeys::V));
    TestFalse(TEXT("Source duplicate assignment clears old action"),GetGameplayKey(TEXT("Forward")).IsValid());
    TestEqual(TEXT("New action owns duplicate key"),GetGameplayKey(TEXT("Backward")),EKeys::V);
    TestFalse(TEXT("Reserved Escape cannot be bound"),RebindGameplayKey(TEXT("Attack"),EKeys::Escape));
    TestFalse(TEXT("Synthetic AnyKey cannot replace a physical capture binding"),RebindGameplayKey(TEXT("Attack"),EKeys::AnyKey));
    TestEqual(TEXT("Rejected pseudo key preserves the existing physical assignment"),GetGameplayKey(TEXT("Backward")),EKeys::V);
    TestFalse(TEXT("Unknown action cannot create arbitrary config"),RebindGameplayKey(TEXT("Missing"),EKeys::V));
    FConfigFile Keys;Keys.Read(AudioSettingsPath());FString Stored;
    TestTrue(TEXT("Changed key survives independent disk read"),Keys.GetString(Section,TEXT("Key_Backward"),Stored)&&Stored==EKeys::V.ToString());
    SetGameplayPreferences(Original);
    return true;
}
