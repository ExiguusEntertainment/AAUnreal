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
        const FString NativeTarget = AbsolutePath.Replace(TEXT("/"), TEXT("\\"));
        const FString Temporary = NativeTarget + TEXT(".atomic-") + FGuid::NewGuid().ToString(EGuidFormats::Digits) + TEXT(".tmp");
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
        // FileRenameInfoEx POSIX replacement preserves an already-open target
        // generation when its reader grants FILE_SHARE_DELETE. MoveFileExW alone
        // returns ERROR_ACCESS_DENIED even for that permissive reader on NTFS.
        // https://learn.microsoft.com/windows-hardware/drivers/ddi/ntifs/ns-ntifs-_file_rename_information
        const DWORD NameBytes = DWORD(NativeTarget.Len() * sizeof(WCHAR));
        TArray<uint8> RenameBuffer;
        RenameBuffer.SetNumZeroed(int32(STRUCT_OFFSET(FILE_RENAME_INFO, FileName) + NameBytes + sizeof(WCHAR)));
        auto* RenameInfo = reinterpret_cast<FILE_RENAME_INFO*>(RenameBuffer.GetData());
        RenameInfo->Flags = FILE_RENAME_FLAG_REPLACE_IF_EXISTS | FILE_RENAME_FLAG_POSIX_SEMANTICS;
        RenameInfo->RootDirectory = nullptr;
        RenameInfo->FileNameLength = NameBytes;
        FMemory::Memcpy(RenameInfo->FileName, *NativeTarget, NameBytes);
        HANDLE RenameHandle = INVALID_HANDLE_VALUE;
        bool bLegacyRename = false;
        bool bPublicationFlushed = false;
        // UE's Windows header target can hide the newer enum spelling even
        // when the SDK contains its structure/flags. The ABI value is stable;
        // unsupported runtime versions take the checked legacy fallback below.
        constexpr auto RenameInfoExClass = static_cast<FILE_INFO_BY_HANDLE_CLASS>(22);
        const bool Succeeded = NativeWadPersistenceRetry::RunCore([&]()
        {
            if (RenameHandle == INVALID_HANDLE_VALUE && !Published)
            {
                RenameHandle = ::CreateFileW(*Temporary, DELETE | GENERIC_WRITE,
                    FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                    FILE_ATTRIBUTE_NORMAL | FILE_FLAG_WRITE_THROUGH, nullptr);
                if (RenameHandle == INVALID_HANDLE_VALUE)
                {
                    CapturedError = ::GetLastError();
                    FailedStage = TEXT("replace-open");
                    return false;
                }
            }
            if (!Published)
            {
                bool bRenamed = false;
                if (!bLegacyRename)
                {
                    bRenamed = !!::SetFileInformationByHandle(RenameHandle, RenameInfoExClass,
                        RenameInfo, DWORD(RenameBuffer.Num()));
                    if (!bRenamed)
                    {
                        CapturedError = ::GetLastError();
                        // Older Windows/filesystems may lack the extended rename
                        // information class. A legacy atomic rename may still
                        // work once all target readers close; never delete first.
                        bLegacyRename = CapturedError == ERROR_INVALID_PARAMETER
                            || CapturedError == ERROR_NOT_SUPPORTED || CapturedError == ERROR_INVALID_FUNCTION;
                    }
                }
                if (bLegacyRename)
                {
                    bRenamed = !!::MoveFileExW(*Temporary, *NativeTarget, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
                    if (!bRenamed) { CapturedError = ::GetLastError(); }
                }
                if (!bRenamed)
                {
                    FailedStage = TEXT("replace");
                    return false;
                }
                Published = true;
            }
            if (!bPublicationFlushed)
            {
                if (!::FlushFileBuffers(RenameHandle))
                {
                    CapturedError = ::GetLastError();
                    FailedStage = TEXT("replace-flush");
                    return false;
                }
                bPublicationFlushed = true;
            }
            if (RenameHandle != INVALID_HANDLE_VALUE)
            {
                if (!::CloseHandle(RenameHandle))
                {
                    CapturedError = ::GetLastError();
                    FailedStage = TEXT("replace-close");
                    return false;
                }
                RenameHandle = INVALID_HANDLE_VALUE;
            }
            return Verify(NativeTarget);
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
                UE_LOG(LogTemp, Display, TEXT("Atomic persistence stage %s failed with Win32 error %u on attempt %d of %d for %s; retrying identical bytes."),
                    FailedStage, Report.Error, Report.Attempt, NativeWadPersistenceRetry::MaximumAttempts, *AbsolutePath);
            }
        });
        if (RenameHandle != INVALID_HANDLE_VALUE) { ::CloseHandle(RenameHandle); }
        if (!Published) { RemoveTemporary(); }
        return Succeeded;
#else
        return false;
#endif
    }
}
