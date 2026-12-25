#pragma once

#include "CoreMinimal.h"
#include "NativeWadAtomicFile.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformProcess.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/Paths.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"

namespace NativeWadPersistenceRetry
{
    inline constexpr int32 MaximumAttempts = 8;
    inline constexpr uint32 BackoffMilliseconds[] = {25, 50, 100, 200, 400, 800, 1600};
    inline constexpr int32 DelayCount = UE_ARRAY_COUNT(BackoffMilliseconds);
    inline constexpr uint32 MaximumBackoffMilliseconds = 3175;
    static_assert(DelayCount == MaximumAttempts - 1, "Every retry has one delay; the final failure has none.");
    static_assert([]() constexpr
    {
        uint32 Total = 0;
        for (uint32 Delay : BackoffMilliseconds) { Total += Delay; }
        return Total;
    }() == MaximumBackoffMilliseconds, "The declared persistence backoff budget must match its delays.");

    struct FAttemptReport
    {
        int32 Attempt = 0;
        uint32 Error = 0;
        bool bSucceeded = false;
    };

    // Attempt must perform only the same persistence operation on each call.
    // Serialize and validate beforehand; never put gameplay mutations here.
    // CaptureError runs immediately after every failed attempt, before reporting
    // or waiting. Unknown error codes still receive the same bounded budget.
    template <typename FAttempt, typename FWait, typename FCaptureError, typename FReport>
    bool RunCore(FAttempt&& Attempt, FWait&& WaitMilliseconds, FCaptureError&& CaptureError, FReport&& Report)
    {
        uint32 LastError = 0;
        for (int32 Index = 0; Index < MaximumAttempts; ++Index)
        {
            if (Attempt())
            {
                if (Index > 0) { Report(FAttemptReport{Index + 1, LastError, true}); }
                return true;
            }
            LastError = CaptureError();
            Report(FAttemptReport{Index + 1, LastError, false});
            if (Index + 1 < MaximumAttempts) { WaitMilliseconds(BackoffMilliseconds[Index]); }
        }
        return false;
    }

    // Successful first writes have no wait or log overhead. Failed writes get
    // at most 3175 ms of requested backoff, and exhaustion remains a real failure.
    template <typename FAttempt>
    bool Run(FAttempt&& Attempt, const FString& Label)
    {
        return RunCore(Forward<FAttempt>(Attempt),
            [](uint32 Milliseconds) { FPlatformProcess::Sleep(float(Milliseconds) / 1000.0f); },
            []() { return FPlatformMisc::GetLastError(); },
            [&Label](const FAttemptReport& Result)
            {
                if (Result.bSucceeded)
                {
                    UE_LOG(LogTemp, Display, TEXT("Persistence recovered for %s on attempt %d of %d; previous OS error %u."),
                        *Label, Result.Attempt, MaximumAttempts, Result.Error);
                }
                else if (Result.Attempt == MaximumAttempts)
                {
                    UE_LOG(LogTemp, Error, TEXT("Persistence failed for %s after %d attempts; final OS error %u."),
                        *Label, Result.Attempt, Result.Error);
                }
                else if (Result.Attempt == 1)
                {
                    UE_LOG(LogTemp, Warning, TEXT("Persistence write failed for %s on attempt 1 of %d; captured OS error %u; retrying the same write."),
                        *Label, MaximumAttempts, Result.Error);
                }
            });
    }

    // Windows' default save system stores these exact serialized bytes at this
    // local path. A configured platform provider keeps its own slot routing.
    inline bool UsesLocalWindowsSlots()
    {
#if PLATFORM_WINDOWS
        FString Provider;
        return GConfig && !GEngineIni.IsEmpty()
            && (!GConfig->GetString(TEXT("PlatformFeatures"), TEXT("SaveGameSystemModule"), Provider, GEngineIni)
                || Provider.IsEmpty());
#else
        return false;
#endif
    }

    // Keep the production save-game codec and ordinary platform readback.
    // The default local Windows slot publishes a complete new generation;
    // retries never truncate the last good save or repeat gameplay mutations.
    inline bool SaveGame(USaveGame* Save, const FString& Slot)
    {
        TArray<uint8> Data;
        if (Slot.IsEmpty() || !UGameplayStatics::SaveGameToMemory(Save, Data) || Data.IsEmpty())
        {
            UE_LOG(LogTemp, Error, TEXT("Persistence serialization failed for save-game slot %s; no write attempted."), *Slot);
            return false;
        }
        const FString Path = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("SaveGames") / (Slot + TEXT(".sav")));
        const FString Label = FString::Printf(TEXT("%s (%d bytes)"), *Path, Data.Num());
        TArray<uint8> Readback;
        const bool bAtomicLocal = UsesLocalWindowsSlots();
        if (bAtomicLocal && !IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path), true))
        {
            UE_LOG(LogTemp, Error, TEXT("Could not create local save directory for %s; no save replaced."), *Slot);
            return false;
        }
        if (bAtomicLocal && !NativeWadAtomicFile::Save(Path, Data)) { return false; }
        return Run([&]()
        {
            Readback.Reset();
            if (!bAtomicLocal && !UGameplayStatics::SaveDataToSlot(Data, Slot, 0))
            {
                const uint32 Error = FPlatformMisc::GetLastError();
                UE_LOG(LogTemp, Warning, TEXT("Save slot write stage failed for %s; OS error %u."), *Slot, Error);
                FPlatformMisc::SetLastError(Error); return false;
            }
            if (!UGameplayStatics::LoadDataFromSlot(Readback, Slot, 0))
            {
                const uint32 Error = FPlatformMisc::GetLastError();
                UE_LOG(LogTemp, Warning, TEXT("Save slot readback stage failed for %s; OS error %u, expected %d bytes, received %d."),
                    *Slot, Error, Data.Num(), Readback.Num());
                FPlatformMisc::SetLastError(Error); return false;
            }
            if (Readback != Data)
            {
                UE_LOG(LogTemp, Warning, TEXT("Save slot readback byte comparison failed for %s; expected %d bytes, received %d."),
                    *Slot, Data.Num(), Readback.Num());
                FPlatformMisc::SetLastError(13); return false;
            }
            return true;
        }, Label);
    }

    inline bool SaveText(const FString& Text, const FString& Path)
    {
        if (!IFileManager::Get().MakeDirectory(*FPaths::GetPath(FPaths::ConvertRelativePathToFull(Path)), true))
        {
            UE_LOG(LogTemp, Error, TEXT("Could not create report directory for %s; no report replaced."), *Path);
            return false;
        }
#if PLATFORM_WINDOWS
        const FTCHARToUTF8 Encoded(*Text);
        TArray<uint8> Bytes;
        Bytes.Append(reinterpret_cast<const uint8*>(Encoded.Get()), Encoded.Length());
        if (!NativeWadAtomicFile::Save(FPaths::ConvertRelativePathToFull(Path), Bytes)) { return false; }
#else
        if (!Run([&]() { return FFileHelper::SaveStringToFile(Text, *Path); }, Path)) { return false; }
#endif
        FString Readback;
        return Run([&]()
        {
            Readback.Reset();
            if (!FFileHelper::LoadFileToString(Readback, *Path)) { return false; }
            if (Readback != Text) { FPlatformMisc::SetLastError(13); return false; }
            return true;
        }, TEXT("text readback: ") + Path);
    }
}
