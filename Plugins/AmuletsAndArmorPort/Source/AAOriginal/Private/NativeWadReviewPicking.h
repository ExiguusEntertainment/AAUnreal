#pragma once
#include "CoreMinimal.h"
class ANativeWadPlayer;
class ANativeWadPickup;
// Review camera movement only. True means the current actual centre-pixel
// selection is already the requested object; the caller still sends normal Use.
bool AimReviewAtVisiblePickupPixel(ANativeWadPlayer& Player,ANativeWadPickup& Pickup);
