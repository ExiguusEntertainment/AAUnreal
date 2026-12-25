#pragma once

#include "CoreMinimal.h"

// MESSAGE.C: fifty retained messages, four displayed, one-step auto-follow.
// Transient per-player presentation; no world state or save migration.
struct FWadMessageHistory
{
    static constexpr int32 Capacity = 50;
    static constexpr int32 Viewed = 4;
    TArray<FString> Lines;
    int32 First = 0;

    void Add(const FString& Message)
    {
        TArray<FString> Parts;
        Message.Replace(TEXT("\r"), TEXT("")).ParseIntoArray(Parts, TEXT("\n"), false);
        for (const FString& Part : Parts)
        {
            if (Lines.Num() == Capacity) { Lines.RemoveAt(0); }
            // Original strncpy uses MAX_SIZE_MESSAGE-1 (69 characters).
            Lines.Add(Part.Left(69));
            if (Lines.Num() - First > Viewed) { Down(); }
        }
    }
    void Up() { First = FMath::Max(0, First - 1); }
    void Down() { if (First + 1 < Lines.Num()) { ++First; } }
    void Clear() { Lines.Reset(); First = 0; }
    TConstArrayView<FString> Visible() const
    {
        return MakeArrayView(Lines).Slice(First, FMath::Min(Viewed, Lines.Num() - First));
    }
};
