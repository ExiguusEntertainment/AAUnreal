#pragma once
#include "CoreMinimal.h"
class ANativeWadPlayer;
// Read-only snapshot taken before the review releases its held inputs.
void CaptureNativeWadReviewMovementFailure(ANativeWadPlayer& Player,FVector2D Target,
    const FString& Path,bool Walking,bool Backing,const FString& HeldKey);
