#pragma once

#include "CoreMinimal.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformProcess.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/Paths.h"

namespace NativeWadPersistenceRetry
{
    inline constexpr int32 MaximumAttempts = 4;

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
        constexpr uint32 Delays[] = {25, 50, 100};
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
            if (Index + 1 < MaximumAttempts) { WaitMilliseconds(Delays[Index]); }
        }
        return false;
    }

    // Successful first writes have no wait or log overhead. Failed writes get
    // at most 175 ms of backoff, and exhaustion always remains a real failure.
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

    // Keep the production save-game codec and platform slot routing. Serialize
    // once, then retry only identical bytes and require a real exact readback.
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
        return Run([&]()
        {
            Readback.Reset();
            if (!UGameplayStatics::SaveDataToSlot(Data, Slot, 0)) { return false; }
            return UGameplayStatics::LoadDataFromSlot(Readback, Slot, 0) && Readback == Data;
        }, Label);
    }
}
