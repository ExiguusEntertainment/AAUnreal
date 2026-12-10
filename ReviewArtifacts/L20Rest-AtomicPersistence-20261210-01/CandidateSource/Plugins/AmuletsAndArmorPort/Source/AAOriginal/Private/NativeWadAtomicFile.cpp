#include "NativeWadAtomicFile.h"
#include "NativeWadPersistenceRetry.h"
#include "Misc/Paths.h"

#if PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#endif

namespace NativeWadAtomicFile
{
    bool Save(const FString& AbsolutePath, const TArray<uint8>& Bytes)
    {
#if PLATFORM_WINDOWS
        if (AbsolutePath.IsEmpty() || FPaths::IsRelative(AbsolutePath) || FPaths::GetCleanFilename(AbsolutePath).IsEmpty())
        {
            UE_LOG(LogTemp, Error, TEXT("Atomic persistence rejected a nonabsolute file path; no write attempted."));
            return false;
        }
        const FString Temporary = AbsolutePath + TEXT(".atomic-") + FGuid::NewGuid().ToString(EGuidFormats::Digits) + TEXT(".tmp");
        const auto RemoveTemporary = [&]()
        {
            if (!::DeleteFileW(*Temporary))
            {
                const DWORD Error = ::GetLastError();
                if (Error != ERROR_FILE_NOT_FOUND)
                { UE_LOG(LogTemp, Warning, TEXT("Atomic persistence temporary cleanup failed with Win32 error %u for %s."), uint32(Error), *Temporary); }
            }
        };
        const auto PreparationFailure = [&](const TCHAR* Stage, DWORD Error)
        {
            UE_LOG(LogTemp, Error, TEXT("Atomic persistence stage %s failed with Win32 error %u for %s; target was not replaced."),
                Stage, uint32(Error), *AbsolutePath);
            RemoveTemporary();
            return false;
        };
        HANDLE File = ::CreateFileW(*Temporary, GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (File == INVALID_HANDLE_VALUE)
        {
            const DWORD Error = ::GetLastError();
            // CREATE_NEW failure does not confer ownership of that path.
            UE_LOG(LogTemp, Error, TEXT("Atomic persistence stage create failed with Win32 error %u for %s; target was not replaced."),
                uint32(Error), *AbsolutePath);
            return false;
        }
        int32 Offset = 0;
        while (Offset < Bytes.Num())
        {
            const DWORD Wanted = DWORD(FMath::Min(Bytes.Num() - Offset, 1024 * 1024));
            DWORD Written = 0;
            if (!::WriteFile(File, Bytes.GetData() + Offset, Wanted, &Written, nullptr))
            {
                const DWORD Error = ::GetLastError();
                ::CloseHandle(File);
                return PreparationFailure(TEXT("write"), Error);
            }
            if (Written == 0)
            {
                ::CloseHandle(File);
                return PreparationFailure(TEXT("write"), ERROR_WRITE_FAULT);
            }
            Offset += int32(Written);
        }
        if (!::FlushFileBuffers(File))
        {
            const DWORD Error = ::GetLastError();
            ::CloseHandle(File);
            return PreparationFailure(TEXT("flush"), Error);
        }
        if (!::CloseHandle(File))
        {
            const DWORD Error = ::GetLastError();
            return PreparationFailure(TEXT("close"), Error);
        }

        bool Published = false;
        const TCHAR* FailedStage = TEXT("replace");
        DWORD CapturedError = ERROR_SUCCESS;
        const auto Verify = [&](const FString& ReadPath)
        {
            HANDLE Reader = ::CreateFileW(*ReadPath, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE,
                nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (Reader == INVALID_HANDLE_VALUE)
            {
                CapturedError = ::GetLastError();
                FailedStage = TEXT("verify-open");
                return false;
            }
            LARGE_INTEGER Length;
            if (!::GetFileSizeEx(Reader, &Length))
            {
                CapturedError = ::GetLastError();
                FailedStage = TEXT("verify-size");
                ::CloseHandle(Reader);
                return false;
            }
            if (Length.QuadPart != Bytes.Num())
            {
                CapturedError = ERROR_CRC;
                FailedStage = TEXT("verify-size");
                ::CloseHandle(Reader);
                return false;
            }
            TArray<uint8> Actual;
            Actual.SetNumUninitialized(Bytes.Num());
            int32 ReadOffset = 0;
            while (ReadOffset < Actual.Num())
            {
                DWORD Read = 0;
                if (!::ReadFile(Reader, Actual.GetData() + ReadOffset,
                    DWORD(FMath::Min(Actual.Num() - ReadOffset, 1024 * 1024)), &Read, nullptr))
                {
                    CapturedError = ::GetLastError();
                    FailedStage = TEXT("verify-read");
                    ::CloseHandle(Reader);
                    return false;
                }
                if (Read == 0)
                {
                    CapturedError = ERROR_HANDLE_EOF;
                    FailedStage = TEXT("verify-read");
                    ::CloseHandle(Reader);
                    return false;
                }
                ReadOffset += int32(Read);
            }
            if (!::CloseHandle(Reader))
            {
                CapturedError = ::GetLastError();
                FailedStage = TEXT("verify-close");
                return false;
            }
            if (Actual != Bytes)
            {
                CapturedError = ERROR_CRC;
                FailedStage = TEXT("verify-bytes");
                return false;
            }
            return true;
        };
        if (!Verify(Temporary))
        {
            const FString Stage = FString(TEXT("staged-")) + FailedStage;
            return PreparationFailure(*Stage, CapturedError);
        }
        const bool Succeeded = NativeWadPersistenceRetry::RunCore([&]()
        {
            if (!Published)
            {
                if (!::MoveFileExW(*Temporary, *AbsolutePath, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
                {
                    CapturedError = ::GetLastError();
                    FailedStage = TEXT("replace");
                    return false;
                }
                Published = true;
            }
            return Verify(AbsolutePath);
        }, [](uint32 Milliseconds) { FPlatformProcess::Sleep(float(Milliseconds) / 1000.0f); },
        [&]() { return uint32(CapturedError); },
        [&](const NativeWadPersistenceRetry::FAttemptReport& Report)
        {
            if (Report.bSucceeded)
            {
                UE_LOG(LogTemp, Display, TEXT("Atomic persistence recovered after stage %s on attempt %d of %d; previous Win32 error %u for %s."),
                    FailedStage, Report.Attempt, NativeWadPersistenceRetry::MaximumAttempts, Report.Error, *AbsolutePath);
            }
            else if (Report.Attempt == NativeWadPersistenceRetry::MaximumAttempts)
            {
                UE_LOG(LogTemp, Error, TEXT("Atomic persistence stage %s failed with Win32 error %u on attempt %d of %d for %s; published %d."),
                    FailedStage, Report.Error, Report.Attempt, NativeWadPersistenceRetry::MaximumAttempts, *AbsolutePath, Published);
            }
            else if (Report.Attempt == 1)
            {
                UE_LOG(LogTemp, Warning, TEXT("Atomic persistence stage %s failed with Win32 error %u on attempt %d of %d for %s; retrying identical bytes."),
                    FailedStage, Report.Error, Report.Attempt, NativeWadPersistenceRetry::MaximumAttempts, *AbsolutePath);
            }
            else
            {
                UE_LOG(LogTemp, Warning, TEXT("Atomic persistence stage %s failed with Win32 error %u on attempt %d of %d for %s; retrying identical bytes."),
                    FailedStage, Report.Error, Report.Attempt, NativeWadPersistenceRetry::MaximumAttempts, *AbsolutePath);
            }
        });
        if (!Published) { RemoveTemporary(); }
        return Succeeded;
#else
        return false;
#endif
    }
}
