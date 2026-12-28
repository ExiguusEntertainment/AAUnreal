#pragma once

#include "Components/StaticMeshComponent.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"

namespace NativeWadBillboard
{
    inline APlayerController* LocalController(const UWorld* World)
    {
        if (!World || World->GetNetMode() == NM_DedicatedServer) { return nullptr; }
        if (World->GetNetMode() == NM_Standalone) { return World->GetFirstPlayerController(); }
        for (auto It = World->GetPlayerControllerIterator(); It; ++It)
        {
            if (auto* PC = It->Get(); PC && PC->IsLocalController()) { return PC; }
        }
        return nullptr;
    }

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
