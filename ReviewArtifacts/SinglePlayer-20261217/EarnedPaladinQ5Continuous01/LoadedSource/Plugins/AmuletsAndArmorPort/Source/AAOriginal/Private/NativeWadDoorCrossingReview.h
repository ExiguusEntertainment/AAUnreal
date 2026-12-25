#pragma once
#include "CoreMinimal.h"

namespace NativeWadDoorCrossingReview
{
    // A route interruption never authorizes opening some other obstacle.
    inline bool CanReopen(int32 PreviousDoor,int32 ViewedDoor,bool PreviousStepIsDoor,
        bool AuthoredDoor,bool LevelBlocksCapsule,double Ceiling,double RequiredCeiling)
    {
        return PreviousStepIsDoor&&AuthoredDoor&&LevelBlocksCapsule&&PreviousDoor!=INDEX_NONE
            &&ViewedDoor==PreviousDoor&&FMath::IsFinite(Ceiling)&&FMath::IsFinite(RequiredCeiling)
            &&Ceiling<RequiredCeiling;
    }
}
