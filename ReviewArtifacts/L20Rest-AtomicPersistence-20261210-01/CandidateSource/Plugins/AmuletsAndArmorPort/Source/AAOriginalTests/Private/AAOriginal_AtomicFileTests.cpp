#include "Misc/AutomationTest.h"
#include "../../AAOriginal/Private/NativeWadAtomicFile.h"
#include "Async/Async.h"
#include "HAL/Event.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformProcess.h"
#include "HAL/PlatformTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

#if PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#endif

#if WITH_DEV_AUTOMATION_TESTS
namespace AAOriginalAtomicFileTests
{
    struct FFixture
    {
        FString Directory = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()
            / (TEXT("AtomicFileTest-") + FGuid::NewGuid().ToString(EGuidFormats::Digits)));
        FString Path = Directory / TEXT("Checkpoint.sav");
        FFixture() { IFileManager::Get().MakeDirectory(*Directory, true); }
        ~FFixture()
        {
            // This GUID directory is owned entirely by this fixture. Delete
            // only immediate files, then the empty directory; no recursion.
            TArray<FString> Files;
            IFileManager::Get().FindFiles(Files, *(Directory / TEXT("*")), true, false);
            for (const FString& File : Files) { IFileManager::Get().Delete(*(Directory / File), false, true); }
            IFileManager::Get().DeleteDirectory(*Directory, false, false);
        }
        int32 TemporaryCount() const
        {
            TArray<FString> Files;
            IFileManager::Get().FindFiles(Files, *(Directory / TEXT("*.tmp")), true, false);
            return Files.Num();
        }
    };
    TArray<uint8> Payload(int32 Size, uint8 Seed)
    {
        TArray<uint8> Bytes;
        Bytes.SetNumUninitialized(Size);
        for (int32 Index = 0; Index < Size; ++Index) { Bytes[Index] = uint8((Index * 37 + Seed) % 251); }
        return Bytes;
    }
#if PLATFORM_WINDOWS
    struct FReaderResult
    {
        bool bOpened = false;
        bool bRead = false;
        double HeldSeconds = 0;
        TArray<uint8> Bytes;
    };
    FReaderResult ReadHandle(HANDLE Reader)
    {
        FReaderResult Result;
        Result.bOpened = Reader != INVALID_HANDLE_VALUE;
        if (!Result.bOpened) { return Result; }
        LARGE_INTEGER Size;
        if (!::GetFileSizeEx(Reader, &Size) || Size.QuadPart < 0 || Size.QuadPart > MAX_int32) { return Result; }
        Result.Bytes.SetNumUninitialized(int32(Size.QuadPart));
        DWORD Read = 0;
        Result.bRead = Result.Bytes.IsEmpty()
            || (::ReadFile(Reader, Result.Bytes.GetData(), DWORD(Result.Bytes.Num()), &Read, nullptr)
                && Read == DWORD(Result.Bytes.Num()));
        return Result;
    }
#endif
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWadAtomicFileGenerations,
    "AAOriginal.WAD.AtomicFile.CreateGrowShrinkExactBytes",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FWadAtomicFileGenerations::RunTest(const FString& Parameters)
{
#if PLATFORM_WINDOWS
    using namespace AAOriginalAtomicFileTests;
    FFixture Fixture;
    for (const int32 Size : {37, 1024 * 1024 + 93, 7, 0, 4097})
    {
        const TArray<uint8> Expected = Payload(Size, 91);
        TestTrue(TEXT("Publish actual first creation or differently sized replacement"), NativeWadAtomicFile::Save(Fixture.Path, Expected));
        TArray<uint8> Actual;
        TestTrue(TEXT("Read the actual published file independently"), FFileHelper::LoadFileToArray(Actual, *Fixture.Path));
        TestTrue(TEXT("Every generation has exact length and bytes, with no stale suffix"), Actual == Expected);
        TestEqual(TEXT("No staging file survives successful publication"), Fixture.TemporaryCount(), 0);
    }
#else
    AddInfo(TEXT("Native atomic publication requires Windows; not exercised here."));
#endif
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWadAtomicFilePermissiveReader,
    "AAOriginal.WAD.AtomicFile.OpenReaderRetainsOldGenerationDuringReplace",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FWadAtomicFilePermissiveReader::RunTest(const FString& Parameters)
{
#if PLATFORM_WINDOWS
    using namespace AAOriginalAtomicFileTests;
    FFixture Fixture;
    const auto Old = Payload(8001, 17), Replacement = Payload(17003, 211);
    if (!TestTrue(TEXT("Create actual original file"), NativeWadAtomicFile::Save(Fixture.Path, Old))) { return false; }
    FEvent* Opened = FPlatformProcess::GetSynchEventFromPool(true);
    FEvent* Published = FPlatformProcess::GetSynchEventFromPool(true);
    TFuture<FReaderResult> Reader = Async(EAsyncExecution::Thread, [Path = Fixture.Path, Opened, Published]()
    {
        HANDLE Handle = ::CreateFileW(*Path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
            nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        Opened->Trigger();
        (void)Published->Wait(10000);
        FReaderResult Result = ReadHandle(Handle);
        if (Handle != INVALID_HANDLE_VALUE) { ::CloseHandle(Handle); }
        return Result;
    });
    const bool Started = Opened->Wait(5000);
    TestTrue(TEXT("Independent permissive reader opens before replacement"), Started);
    const bool Saved = Started && NativeWadAtomicFile::Save(Fixture.Path, Replacement);
    Published->Trigger();
    const FReaderResult Held = Reader.Get();
    FPlatformProcess::ReturnSynchEventToPool(Opened);
    FPlatformProcess::ReturnSynchEventToPool(Published);
    TestTrue(TEXT("Publication succeeds while the independent reader remains open"), Saved);
    TestTrue(TEXT("Held handle still reads the complete original generation after replacement"), Held.bOpened && Held.bRead && Held.Bytes == Old);
    TArray<uint8> Actual;
    TestTrue(TEXT("A new pathname reader opens the published generation"), FFileHelper::LoadFileToArray(Actual, *Fixture.Path));
    TestTrue(TEXT("The new pathname contains exactly the replacement, independently of the old handle"), Actual == Replacement);
    TestEqual(TEXT("Successful generation switch leaves no temporary files"), Fixture.TemporaryCount(), 0);
#endif
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWadAtomicFileTemporaryDenyDelete,
    "AAOriginal.WAD.AtomicFile.IndependentDenyDeleteReaderReleasedAfter600ms",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FWadAtomicFileTemporaryDenyDelete::RunTest(const FString& Parameters)
{
#if PLATFORM_WINDOWS
    using namespace AAOriginalAtomicFileTests;
    FFixture Fixture;
    const auto Old = Payload(4093, 31), Replacement = Payload(503, 89);
    if (!TestTrue(TEXT("Create original bytes before the real reader"), NativeWadAtomicFile::Save(Fixture.Path, Old))) { return false; }
    FEvent* Opened = FPlatformProcess::GetSynchEventFromPool(true);
    TFuture<FReaderResult> Reader = Async(EAsyncExecution::Thread, [Path = Fixture.Path, Opened]()
    {
        HANDLE Handle = ::CreateFileW(*Path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
            nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        const double Start = FPlatformTime::Seconds();
        Opened->Trigger();
        FPlatformProcess::Sleep(0.6f);
        FReaderResult Result = ReadHandle(Handle);
        if (Handle != INVALID_HANDLE_VALUE) { ::CloseHandle(Handle); }
        Result.HeldSeconds = FPlatformTime::Seconds() - Start;
        return Result;
    });
    const bool Started = Opened->Wait(5000);
    TestTrue(TEXT("Independent deny-delete reader starts before the real publication"), Started);
    AddExpectedError(TEXT("Atomic persistence stage replace failed with Win32 error 32 on attempt 1 of 8"), EAutomationExpectedErrorFlags::Contains, 1);
    const double Start = FPlatformTime::Seconds();
    const bool Saved = Started && NativeWadAtomicFile::Save(Fixture.Path, Replacement);
    const double Elapsed = FPlatformTime::Seconds() - Start;
    const FReaderResult Held = Reader.Get();
    FPlatformProcess::ReturnSynchEventToPool(Opened);
    TestTrue(TEXT("The real independent reader actually held old bytes beyond the former 175 ms budget"), Held.bOpened && Held.bRead && Held.Bytes == Old && Held.HeldSeconds >= 0.55);
    TestTrue(TEXT("Publication waits for actual sharing permission before succeeding"), Saved && Elapsed > 0.5);
    TArray<uint8> Actual;
    TestTrue(TEXT("Read the actual replacement after reader release"), FFileHelper::LoadFileToArray(Actual, *Fixture.Path));
    TestTrue(TEXT("Recovered atomic publication is byte-exact"), Actual == Replacement);
    TestEqual(TEXT("Recovery leaves no staging file"), Fixture.TemporaryCount(), 0);
#endif
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWadAtomicFilePermanentDenyDelete,
    "AAOriginal.WAD.AtomicFile.PersistentDenyDeletePreservesOldGeneration",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FWadAtomicFilePermanentDenyDelete::RunTest(const FString& Parameters)
{
#if PLATFORM_WINDOWS
    using namespace AAOriginalAtomicFileTests;
    FFixture Fixture;
    const auto Old = Payload(12007, 4), Replacement = Payload(501, 128);
    if (!TestTrue(TEXT("Create actual old generation"), NativeWadAtomicFile::Save(Fixture.Path, Old))) { return false; }
    HANDLE Reader = ::CreateFileW(*Fixture.Path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
        nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (!TestTrue(TEXT("Open a real deny-delete reader for the entire retry budget"), Reader != INVALID_HANDLE_VALUE)) { return false; }
    AddExpectedError(TEXT("Atomic persistence stage replace failed with Win32 error 32 on attempt 1 of 8"), EAutomationExpectedErrorFlags::Contains, 1);
    AddExpectedError(TEXT("Atomic persistence stage replace failed with Win32 error 32 on attempt 8 of 8"), EAutomationExpectedErrorFlags::Contains, 1);
    const double Start = FPlatformTime::Seconds();
    const bool Saved = NativeWadAtomicFile::Save(Fixture.Path, Replacement);
    const double Elapsed = FPlatformTime::Seconds() - Start;
    const auto Held = ReadHandle(Reader);
    ::CloseHandle(Reader);
    TestFalse(TEXT("Permanent replacement denial cannot report success"), Saved);
    TestTrue(TEXT("The real retry operation exhausts the bounded backoff without an extra final delay"), Elapsed >= 3.0 && Elapsed < 4.5);
    TestTrue(TEXT("The still-open reader retains every byte of the original generation"), Held.bRead && Held.Bytes == Old);
    TArray<uint8> Actual;
    TestTrue(TEXT("Old target pathname still opens after permanent publication failure"), FFileHelper::LoadFileToArray(Actual, *Fixture.Path));
    TestTrue(TEXT("Replacement failure preserves original length and bytes at the actual target name"), Actual == Old);
    TestEqual(TEXT("Permanent failure removes its staging file"), Fixture.TemporaryCount(), 0);
#endif
    return true;
}
#endif
