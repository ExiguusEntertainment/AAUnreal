#include "Misc/AutomationTest.h"
#include "Components/InputComponent.h"
#include "Engine/World.h"
#include "NativeWadMessageHistory.h"
#include "NativeWadPlayer.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalMessageHistory, "AAOriginal.WAD.Presentation.MessageHistory",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAAOriginalMessageHistory::RunTest(const FString&)
{
    FWadMessageHistory History;
    TestEqual(TEXT("Empty history is safe to draw"), History.Visible().Num(), 0);
    for (int32 I = 0; I < 6; ++I) { History.Add(FString::FromInt(I)); }
    TestEqual(TEXT("Source auto-follow exposes four retained messages"), History.Visible().Num(), 4);
    TestEqual(TEXT("Source latest window begins at third message"), History.Visible()[0], FString(TEXT("2")));
    History.Up(); History.Up();
    TestEqual(TEXT("Up reaches original first message"), History.Visible()[0], FString(TEXT("0")));
    History.Add(TEXT("6"));
    TestEqual(TEXT("While scrolled back, source follows only one step"), History.Visible()[0], FString(TEXT("1")));
    for (int32 I = 0; I < 70; ++I) { History.Down(); }
    TestEqual(TEXT("Down can show the final message alone as in MESSAGE.C"), History.Visible().Num(), 1);
    TestEqual(TEXT("Last message remains accessible"), History.Visible()[0], FString(TEXT("6")));
    History.Clear();
    for (int32 I = 0; I < 55; ++I) { History.Add(FString::FromInt(I)); }
    TestEqual(TEXT("Source circular buffer retains fifty entries"), History.Lines.Num(), 50);
    TestEqual(TEXT("Overflow drops only the five oldest entries"), History.Lines[0], FString(TEXT("5")));
    TestEqual(TEXT("Source overflow leaves current index stable"), History.First, 46);
    History.Clear();
    History.Add(TEXT("^009First\r\n^014Second"));
    TestEqual(TEXT("Compound cue retains both rows and source color codes"), History.Lines.Num(), 2);
    TestEqual(TEXT("Second cue color survives CRLF normalization"), History.Lines[1], FString(TEXT("^014Second")));
    History.Add(FString::ChrN(90, TCHAR('x')));
    TestEqual(TEXT("Source bounded copy retains at most sixty-nine characters"), History.Lines.Last().Len(), 69);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalMessageHistoryInput, "AAOriginal.WAD.Presentation.MessageHistoryInputAndIsolation",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAAOriginalMessageHistoryInput::RunTest(const FString&)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("World"), World)) { return false; }
    ANativeWadPlayer* A = World->SpawnActor<ANativeWadPlayer>();
    ANativeWadPlayer* B = World->SpawnActor<ANativeWadPlayer>();
    if (!A || !B) { World->DestroyWorld(false); return false; }
    for (int32 I = 0; I < 6; ++I) { A->ShowInteractionMessage(FString::Printf(TEXT("Player A %d"), I)); }
    B->ShowInteractionMessage(TEXT("Player B private message"));
    UInputComponent* Input = NewObject<UInputComponent>(A);
    A->SetupPlayerInputComponent(Input);
    auto Press = [&](FKey Key)
    {
        for (const auto& Binding : Input->KeyBindings)
        {
            if (Binding.Chord == FInputChord(Key) && Binding.KeyEvent == IE_Pressed)
            { Binding.KeyDelegate.Execute(Key); return true; }
        }
        return false;
    };
    TestTrue(TEXT("Original PageUp has a real input binding"), Press(EKeys::PageUp));
    TestEqual(TEXT("PageUp scrolls messages even with bag closed"), A->GetMessageHistory()[0], FString(TEXT("Player A 1")));
    TestTrue(TEXT("PageDown has a real input binding"), Press(EKeys::PageDown));
    TestEqual(TEXT("PageDown returns toward latest messages"), A->GetMessageHistory()[0], FString(TEXT("Player A 2")));
    TestEqual(TEXT("Another player's history is isolated"), B->GetMessageHistory()[0], FString(TEXT("Player B private message")));
    TestEqual(TEXT("Presentation keeps four entries independently of latest interaction text"), A->GetMessageHistory().Num(), 4);
    World->DestroyWorld(false);
    return true;
}
