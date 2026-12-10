#include "Misc/AutomationTest.h"
#include "../../AAOriginal/Private/NativeWadPersistenceRetry.h"
#include "../../AAOriginal/Private/NativeWadCharacters.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformFileManager.h"
#include "GameFramework/SaveGame.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Async/Async.h"
#include "HAL/Event.h"
#include "HAL/PlatformTime.h"
#include "Misc/ScopeExit.h"

#if WITH_DEV_AUTOMATION_TESTS
namespace AAOriginalPersistenceRetryTests
{
    struct FLockedFile
    {
        FString Path = FPaths::CreateTempFilename(*FPaths::ProjectSavedDir(), TEXT("PersistenceRetry-"), TEXT(".txt"));
        TUniquePtr<IFileHandle> Reader;
        ~FLockedFile()
        {
            Reader.Reset();
            IFileManager::Get().Delete(*Path, false, true);
        }
    };

    struct FSaveSlot
    {
        FString Name = TEXT("AAOriginalPersistenceRetry-") + FGuid::NewGuid().ToString(EGuidFormats::Digits);
        ~FSaveSlot() { UGameplayStatics::DeleteGameInSlot(Name, 0); }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAWadPersistenceFirstSuccess,
    "AAOriginal.WAD.PersistenceRetry.FirstWriteHasNoBackoff",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAAWadPersistenceFirstSuccess::RunTest(const FString& Parameters)
{
    int32 Attempts = 0, Waits = 0, Captures = 0, Reports = 0;
    const bool Saved = NativeWadPersistenceRetry::RunCore(
        [&]() { ++Attempts; return true; },
        [&](uint32) { ++Waits; },
        [&]() { ++Captures; return uint32(32); },
        [&](const NativeWadPersistenceRetry::FAttemptReport&) { ++Reports; });
    TestTrue(TEXT("Successful initial persistence is accepted"), Saved);
    TestEqual(TEXT("Only the actual initial write executes"), Attempts, 1);
    TestEqual(TEXT("A successful write never waits"), Waits, 0);
    TestEqual(TEXT("A successful write never reads a stale OS error"), Captures, 0);
    TestEqual(TEXT("A successful initial write produces no retry report"), Reports, 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAWadPersistenceFailureBudget,
    "AAOriginal.WAD.PersistenceRetry.PersistentFailurePreservesFailureAndCapturesErrors",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAAWadPersistenceFailureBudget::RunTest(const FString& Parameters)
{
    int32 Attempts = 0;
    uint32 SimulatedLastError = 0;
    constexpr uint32 Errors[] = {32, 33, 0, 5, 32, 0, 5, 33};
    constexpr uint32 ExpectedDelays[] = {25, 50, 100, 200, 400, 800, 1600};
    TArray<uint32> Waits, Captured;
    TArray<FString> Order;
    TArray<NativeWadPersistenceRetry::FAttemptReport> Reports;
    const bool Saved = NativeWadPersistenceRetry::RunCore(
        [&]()
        {
            SimulatedLastError = Errors[Attempts];
            ++Attempts;
            Order.Add(FString::Printf(TEXT("attempt %d"), Attempts));
            return false;
        },
        [&](uint32 Delay)
        {
            Waits.Add(Delay); Order.Add(TEXT("wait")); SimulatedLastError = 999;
        },
        [&]()
        {
            Order.Add(TEXT("capture")); Captured.Add(SimulatedLastError); return SimulatedLastError;
        },
        [&](const NativeWadPersistenceRetry::FAttemptReport& Result)
        {
            Reports.Add(Result); Order.Add(TEXT("report")); SimulatedLastError = 777;
        });
    TestFalse(TEXT("Persistent I/O failure is never accepted as saved"), Saved);
    TestEqual(TEXT("The persistence callback has a strict eight-attempt limit"), Attempts, 8);
    TestEqual(TEXT("There is no wait after final failure"), Waits.Num(), 7);
    uint32 TotalDelay = 0;
    for(int32 Index=0;Index<Waits.Num()&&Index<UE_ARRAY_COUNT(ExpectedDelays);++Index)
    {
        TestEqual(TEXT("Every exponential backoff keeps its exact bounded order"),Waits[Index],ExpectedDelays[Index]);
        TotalDelay+=Waits[Index];
    }
    TestEqual(TEXT("Maximum total wait is 3175 ms"),TotalDelay,uint32(3175));
    TestEqual(TEXT("Declared production backoff budget matches the actual waits"),NativeWadPersistenceRetry::MaximumBackoffMilliseconds,TotalDelay);
    TestEqual(TEXT("Every failed write captures and reports its own OS error"), Reports.Num(), 8);
    TestEqual(TEXT("Every failure captures before any reporting or backoff"), Captured.Num(), 8);
    for (int32 Index = 0; Index < Reports.Num() && Index < 8 && Index < Captured.Num(); ++Index)
    {
        TestEqual(TEXT("Captured error survives later callback clobbering"), Captured[Index], Errors[Index]);
        TestEqual(TEXT("Report contains the immediately captured error"), Reports[Index].Error, Errors[Index]);
        TestEqual(TEXT("Attempt ordinal is preserved"), Reports[Index].Attempt, Index + 1);
        TestFalse(TEXT("A failed write does not report recovery"), Reports[Index].bSucceeded);
    }
    int32 Position = 0;
    for (int32 Index = 0; Index < 8; ++Index)
    {
        if (Position + 2 >= Order.Num()) { AddError(TEXT("Missing failure/capture/report ordering evidence")); break; }
        TestEqual(TEXT("The failed write occurs first"), Order[Position++], FString::Printf(TEXT("attempt %d"), Index + 1));
        TestEqual(TEXT("Error capture is immediate"), Order[Position++], FString(TEXT("capture")));
        TestEqual(TEXT("Reporting follows error capture"), Order[Position++], FString(TEXT("report")));
        if (Index < 7 && Position < Order.Num()) { TestEqual(TEXT("Backoff follows reporting"), Order[Position++], FString(TEXT("wait"))); }
    }
    TestEqual(TEXT("No callbacks or waits follow the final failure report"),Position,Order.Num());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAWadPersistenceLockedFile,
    "AAOriginal.WAD.PersistenceRetry.ExclusiveReaderThenActualWriteAndReadback",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAAWadPersistenceLockedFile::RunTest(const FString& Parameters)
{
    AAOriginalPersistenceRetryTests::FLockedFile Fixture;
    const FString Original = TEXT("original persistence evidence");
    const FString Expected = TEXT("replacement persistence evidence\nexact second line\n");
    if (!TestTrue(TEXT("Create the actual original file"), FFileHelper::SaveStringToFile(Original, *Fixture.Path))) { return false; }
    Fixture.Reader.Reset(FPlatformFileManager::Get().GetPlatformFile().OpenRead(*Fixture.Path));
    if (!TestNotNull(TEXT("Hold an actual native read handle"), Fixture.Reader.Get())) { return false; }
    int32 Attempts = 0;
    TArray<uint32> Waits;
    bool Results[NativeWadPersistenceRetry::MaximumAttempts] = {};
    TArray<NativeWadPersistenceRetry::FAttemptReport> Reports;
    const bool Saved = NativeWadPersistenceRetry::RunCore(
        [&]()
        {
            ++Attempts;
            // Avoid allocations or diagnostic calls between the actual failure
            // and RunCore's immediate OS-error capture.
            return Results[Attempts - 1] = FFileHelper::SaveStringToFile(Expected, *Fixture.Path);
        },
        [&](uint32 Delay) { Waits.Add(Delay); Fixture.Reader.Reset(); },
        []() { return FPlatformMisc::GetLastError(); },
        [&](const NativeWadPersistenceRetry::FAttemptReport& Result) { Reports.Add(Result); });
    TestTrue(TEXT("A real write succeeds after releasing the conflicting reader"), Saved);
    TestEqual(TEXT("There are exactly two real write attempts"), Attempts, 2);
    TestEqual(TEXT("Only the first backoff is requested"), Waits.Num(), 1);
    if (Waits.Num() == 1) { TestEqual(TEXT("The recovery requests 25 ms before retry"), Waits[0], uint32(25)); }
    if (Attempts == 2)
    {
        TestFalse(TEXT("The first actual engine write fails while the reader is held"), Results[0]);
        TestTrue(TEXT("The second actual engine write succeeds after unlock"), Results[1]);
    }
    TestEqual(TEXT("The initial failure and recovery are both observed"), Reports.Num(), 2);
    if (Reports.Num() == 2)
    {
        TestFalse(TEXT("First report is the real write failure"), Reports[0].bSucceeded);
        TestTrue(TEXT("Second report records successful recovery"), Reports[1].bSucceeded);
        TestEqual(TEXT("Recovery is attributed to attempt two"), Reports[1].Attempt, 2);
        TestEqual(TEXT("Recovery retains the captured prior OS error"), Reports[1].Error, Reports[0].Error);
    }
    FString Actual;
    TestTrue(TEXT("Read back the actual saved file"), FFileHelper::LoadFileToString(Actual, *Fixture.Path));
    TestEqual(TEXT("Recovered persistence contains exactly the requested payload"), Actual, Expected);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAWadPersistenceSaveGameRoundtrip,
    "AAOriginal.WAD.PersistenceRetry.ProductionSaveGameSlotRoundtrip",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAAWadPersistenceSaveGameRoundtrip::RunTest(const FString& Parameters)
{
    AAOriginalPersistenceRetryTests::FSaveSlot Fixture;
    auto* Save = NewObject<UNativeWadCharacterRoster>();
    Save->Slots.SetNum(5);
    Save->Slots[0].bOccupied = true;
    Save->Slots[0].Name = TEXT("Persistence fixture Priest");
    Save->Slots[0].Class = 4;
    if (!TestTrue(TEXT("Production helper saves a real platform save-game slot"), NativeWadPersistenceRetry::SaveGame(Save, Fixture.Name))) { return false; }
    TestTrue(TEXT("The save actually exists through the platform slot API"), UGameplayStatics::DoesSaveGameExist(Fixture.Name, 0));
    TArray<uint8> Data;
    TestTrue(TEXT("Read actual persisted bytes through the production API"), UGameplayStatics::LoadDataFromSlot(Data, Fixture.Name, 0));
    TestTrue(TEXT("The stored save contains serialized bytes"), Data.Num() > 0);
    auto* Loaded = Cast<UNativeWadCharacterRoster>(UGameplayStatics::LoadGameFromSlot(Fixture.Name, 0));
    if (TestNotNull(TEXT("The saved bytes deserialize as a real save-game object"), Loaded))
    {
        TestEqual(TEXT("The platform roundtrip preserves the real roster slots"), Loaded->Slots.Num(), 5);
        if (Loaded->Slots.Num() == 5)
        {
            TestTrue(TEXT("The occupied-slot witness persists"), Loaded->Slots[0].bOccupied);
            TestEqual(TEXT("The character name persists exactly"), Loaded->Slots[0].Name, Save->Slots[0].Name);
            TestEqual(TEXT("The original class witness persists"), Loaded->Slots[0].Class, 4);
        }
    }
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAWadPersistenceGrowingSlot,
    "AAOriginal.WAD.PersistenceRetry.ProductionSlotGrowthAndShrinkExactReadback",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAAWadPersistenceGrowingSlot::RunTest(const FString& Parameters)
{
    AAOriginalPersistenceRetryTests::FSaveSlot Fixture;
    auto* Save = NewObject<UNativeWadCharacterRoster>();
    for (int32 Count : {5, 128, 3, 192, 5})
    {
        Save->Slots.SetNum(Count);
        for (int32 Index = 0; Index < Count; ++Index)
        {
            Save->Slots[Index].bOccupied = true;
            Save->Slots[Index].Class = Index % 11;
            Save->Slots[Index].Name = FString::ChrN(1024, TCHAR('A' + Index % 26));
        }
        TArray<uint8> Expected, Actual;
        if (!TestTrue(TEXT("Serialize the requested generation once"), UGameplayStatics::SaveGameToMemory(Save, Expected))
            || !TestTrue(TEXT("Replace actual production slot as payload grows or shrinks"), NativeWadPersistenceRetry::SaveGame(Save, Fixture.Name))) { return false; }
        TestTrue(TEXT("Ordinary platform API reads exact complete replacement without stale tail"),
            UGameplayStatics::LoadDataFromSlot(Actual, Fixture.Name, 0) && Actual == Expected);
        auto* Loaded = Cast<UNativeWadCharacterRoster>(UGameplayStatics::LoadGameFromSlot(Fixture.Name, 0));
        if (TestNotNull(TEXT("Each actual replacement deserializes through the original codec"), Loaded))
        { TestEqual(TEXT("The resized roster belongs entirely to the new generation"), Loaded->Slots.Num(), Count); }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAWadPersistenceUnicodeText,
    "AAOriginal.WAD.PersistenceRetry.UnicodeProvenanceTextRoundtrip",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAAWadPersistenceUnicodeText::RunTest(const FString& Parameters)
{
    AAOriginalPersistenceRetryTests::FLockedFile Fixture;
    const FString Directory = Fixture.Path + TEXT(".reports");
    const FString Nested = Directory / TEXT("nested");
    Fixture.Path = Nested / TEXT("Report.json");
    ON_SCOPE_EXIT
    {
        IFileManager::Get().Delete(*Fixture.Path, false, true);
        IFileManager::Get().DeleteDirectory(*Nested, false, false);
        IFileManager::Get().DeleteDirectory(*Directory, false, false);
    };
    TestFalse(TEXT("Report parent directory does not already exist"), IFileManager::Get().DirectoryExists(*Nested));
    for (const FString& Text : {FString(TEXT("{\"name\":\"Pr\u00eatre \u03a9\",\"complete\":false}\n")),
        FString(TEXT("{\"complete\":true}\n"))})
    {
        if (!TestTrue(TEXT("Persist Unicode provenance then a shorter complete generation"), NativeWadPersistenceRetry::SaveText(Text, Fixture.Path))) { return false; }
        FString Actual;
        TestTrue(TEXT("Ordinary text loader sees the exact logical text without an old tail"),
            FFileHelper::LoadFileToString(Actual, *Fixture.Path) && Actual == Text);
    }
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAWadPersistenceLongPlatformReader,
    "AAOriginal.WAD.PersistenceRetry.ProductionSlotRecoversAfterIndependentLongReader",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAAWadPersistenceLongPlatformReader::RunTest(const FString& Parameters)
{
#if PLATFORM_WINDOWS
    AAOriginalPersistenceRetryTests::FSaveSlot Fixture;
    auto* Save=NewObject<UNativeWadCharacterRoster>();
    Save->Slots.SetNum(5);Save->Slots[0].bOccupied=true;Save->Slots[0].Class=4;
    Save->Slots[0].Name=TEXT("Original held-reader slot");
    if(!TestTrue(TEXT("Create actual production platform slot before locking"),NativeWadPersistenceRetry::SaveGame(Save,Fixture.Name))){return false;}
    const FString SlotPath=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("SaveGames")/(Fixture.Name+TEXT(".sav")));
    TUniquePtr<IFileHandle> Reader(FPlatformFileManager::Get().GetPlatformFile().OpenRead(*SlotPath));
    if(!TestNotNull(TEXT("An actual Windows read handle denies replacing the real save slot"),Reader.Get())){return false;}
    Save->Slots[0].Name=TEXT("Exact replacement after independent 600 ms reader");
    Save->Slots[4].bOccupied=true;Save->Slots[4].Name=TEXT("Retained fifth slot");Save->Slots[4].Class=10;
    TArray<uint8> Expected;
    if(!TestTrue(TEXT("Serialize exact requested replacement before retry work"),UGameplayStatics::SaveGameToMemory(Save,Expected))){return false;}
    FEvent* Started=FPlatformProcess::GetSynchEventFromPool(true);
    ON_SCOPE_EXIT{FPlatformProcess::ReturnSynchEventToPool(Started);};
    // The helper and its real sleeps run on the game thread. Only this separate
    // OS thread owns/releases the reader; no injected wait callback unlocks it.
    TFuture<double> Unlock=Async(EAsyncExecution::Thread,[Held=MoveTemp(Reader),Started]() mutable
    {
        const double Begin=FPlatformTime::Seconds();Started->Trigger();
        FPlatformProcess::Sleep(0.6f);Held.Reset();
        return FPlatformTime::Seconds()-Begin;
    });
    if(!TestTrue(TEXT("Independent reader thread started before the production write"),Started->Wait(5000)))
    {Unlock.Wait();return false;}
    AddExpectedError(NativeWadPersistenceRetry::UsesLocalWindowsSlots()
        ? TEXT("Atomic persistence stage replace failed with Win32 error 32 on attempt 1")
        : TEXT("captured OS error 32; retrying the same write."),EAutomationExpectedErrorFlags::Contains,1);
    const double WriteStarted=FPlatformTime::Seconds();
    const bool Saved=NativeWadPersistenceRetry::SaveGame(Save,Fixture.Name);
    const double WriteElapsed=FPlatformTime::Seconds()-WriteStarted;
    const double HeldSeconds=Unlock.Get();
    TestTrue(TEXT("Real reader outlives the previous 175 ms budget"),HeldSeconds>0.175);
    TestTrue(TEXT("Independent thread actually retained the handle for approximately 600 ms"),HeldSeconds>=0.55);
    TestTrue(TEXT("Production write really needed more than the old retry budget"),WriteElapsed>0.175);
    TestTrue(TEXT("Unmodified production SaveGame helper recovers from the actual long sharing conflict"),Saved);
    TArray<uint8> Actual;
    TestTrue(TEXT("Actual recovered platform slot can be read back"),UGameplayStatics::LoadDataFromSlot(Actual,Fixture.Name,0));
    TestTrue(TEXT("Actual platform bytes exactly match the once-requested replacement"),Actual==Expected);
    auto* Loaded=Cast<UNativeWadCharacterRoster>(UGameplayStatics::LoadGameFromSlot(Fixture.Name,0));
    if(TestNotNull(TEXT("Actual replacement remains a valid save-game object"),Loaded))
    {
        TestEqual(TEXT("Real slot retains all five roster entries"),Loaded->Slots.Num(),5);
        if(Loaded->Slots.Num()==5)
        {
            TestEqual(TEXT("Recovered replacement name is exact"),Loaded->Slots[0].Name,Save->Slots[0].Name);
            TestTrue(TEXT("Recovered fifth owner remains occupied"),Loaded->Slots[4].bOccupied);
            TestEqual(TEXT("Recovered fifth owner class is exact"),Loaded->Slots[4].Class,10);
        }
    }
#else
    AddInfo(TEXT("Independent exclusive-reader recovery requires Windows sharing semantics; not exercised on this platform."));
#endif
    return true;
}
#endif
