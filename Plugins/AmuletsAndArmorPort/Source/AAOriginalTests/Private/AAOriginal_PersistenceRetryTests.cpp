#include "Misc/AutomationTest.h"
#include "../../AAOriginal/Private/NativeWadPersistenceRetry.h"
#include "../../AAOriginal/Private/NativeWadCharacters.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformFileManager.h"
#include "GameFramework/SaveGame.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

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
    constexpr uint32 Errors[] = {32, 33, 0, 5};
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
    TestEqual(TEXT("The persistence callback has a strict four-attempt limit"), Attempts, 4);
    TestEqual(TEXT("There is no wait after final failure"), Waits.Num(), 3);
    if (Waits.Num() == 3)
    {
        TestEqual(TEXT("First backoff is 25 ms"), Waits[0], uint32(25));
        TestEqual(TEXT("Second backoff is 50 ms"), Waits[1], uint32(50));
        TestEqual(TEXT("Third backoff is 100 ms"), Waits[2], uint32(100));
        TestEqual(TEXT("Maximum injected wait is 175 ms"), Waits[0] + Waits[1] + Waits[2], uint32(175));
    }
    TestEqual(TEXT("Every failed write captures and reports its own OS error"), Reports.Num(), 4);
    TestEqual(TEXT("Every failure captures before any reporting or backoff"), Captured.Num(), 4);
    for (int32 Index = 0; Index < Reports.Num() && Index < 4 && Index < Captured.Num(); ++Index)
    {
        TestEqual(TEXT("Captured error survives later callback clobbering"), Captured[Index], Errors[Index]);
        TestEqual(TEXT("Report contains the immediately captured error"), Reports[Index].Error, Errors[Index]);
        TestEqual(TEXT("Attempt ordinal is preserved"), Reports[Index].Attempt, Index + 1);
        TestFalse(TEXT("A failed write does not report recovery"), Reports[Index].bSucceeded);
    }
    int32 Position = 0;
    for (int32 Index = 0; Index < 4; ++Index)
    {
        if (Position + 2 >= Order.Num()) { AddError(TEXT("Missing failure/capture/report ordering evidence")); break; }
        TestEqual(TEXT("The failed write occurs first"), Order[Position++], FString::Printf(TEXT("attempt %d"), Index + 1));
        TestEqual(TEXT("Error capture is immediate"), Order[Position++], FString(TEXT("capture")));
        TestEqual(TEXT("Reporting follows error capture"), Order[Position++], FString(TEXT("report")));
        if (Index < 3 && Position < Order.Num()) { TestEqual(TEXT("Backoff follows reporting"), Order[Position++], FString(TEXT("wait"))); }
    }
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
#endif
