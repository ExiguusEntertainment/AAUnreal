#pragma once
#include "CoreMinimal.h"
class ANativeWadPlayer;
class ANativeWadPickup;
class UStaticMeshComponent;
class AActor;
namespace NativeWadPicking
{
    AAORIGINAL_API bool InGrabRange(FVector Player,FVector Object);
    AAORIGINAL_API bool PlaneUV(const UStaticMeshComponent& Sprite,FVector Origin,FVector Direction,FVector2D& UV,double& Distance);
    AAORIGINAL_API TArray<FIntPoint> PixelOffsets();
    AAORIGINAL_API AActor* FindAt(ANativeWadPlayer& Player,FVector2D ViewportPoint,double ClassicPixelScale);
    AAORIGINAL_API bool CollectAt(ANativeWadPlayer& Player,FVector2D ViewportPoint,double ClassicPixelScale);
    AAORIGINAL_API bool CollectFromView(ANativeWadPlayer& Player);
    bool CollectRequested(ANativeWadPlayer& Player,ANativeWadPickup& Item,bool bAutoEquip);
}
