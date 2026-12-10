#pragma once

#include "CoreMinimal.h"

// Review-controller observation only. Clearing this plane does not advance an
// objective or move an actor; the pending Walk must still reach its own goal.
namespace NativeWadDoorTraversalReview
{
    inline bool HasClearedExit(const FVector2D& NearSide, const FVector2D& FarSide, const FVector2D& Position)
    {
        const auto IsFinite = [](const FVector2D& Point)
        { return FMath::IsFinite(Point.X) && FMath::IsFinite(Point.Y); };
        if (!IsFinite(NearSide) || !IsFinite(FarSide) || !IsFinite(Position)) { return false; }

        const FVector2D Offset = FarSide - NearSide;
        const double LengthSquared = Offset.SizeSquared();
        if (!IsFinite(Offset) || !FMath::IsFinite(LengthSquared) || LengthSquared <= SMALL_NUMBER) { return false; }

        // Match CrossDoor's authored-point midpoint and normalized crossing axis.
        const FVector2D Middle = (NearSide + FarSide) * 0.5;
        const FVector2D Across = Offset.GetSafeNormal();
        const FVector2D FromMiddle = Position - Middle;
        if (!IsFinite(Middle) || !IsFinite(Across) || !IsFinite(FromMiddle)) { return false; }
        const double Distance = FVector2D::DotProduct(FromMiddle, Across);
        return FMath::IsFinite(Distance) && Distance >= 8.0;
    }
}
