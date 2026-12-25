#pragma once

#include "Components/StaticMeshComponent.h"
#include "GameFramework/PlayerController.h"

namespace NativeWadBillboard
{
    inline FVector AlignToCamera(UStaticMeshComponent& Sprite, const APlayerController& Controller)
    {
        FVector Eye;
        FRotator View;
        Controller.GetPlayerViewPoint(Eye, View);
        // Keep the billboard parallel to the camera plane. Using the vector from the
        // sprite to the camera makes it yaw toward the player while strafing nearby.
        const FVector CameraForward = View.Vector().GetSafeNormal2D();
        if (!CameraForward.IsNearlyZero())
        {
            const FVector Facing = -CameraForward;
            const FVector Right = FVector::CrossProduct(FVector::UpVector, Facing);
            Sprite.SetWorldRotation(FRotationMatrix::MakeFromXY(Right, -FVector::UpVector).Rotator());
            return Facing;
        }
        return FVector::ZeroVector;
    }
}
