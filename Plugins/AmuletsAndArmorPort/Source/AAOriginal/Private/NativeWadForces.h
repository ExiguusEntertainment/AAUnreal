#pragma once
#include "CoreMinimal.h"
class ACharacter;
namespace NativeWadForces
{
    AAORIGINAL_API void AddImpulse(ACharacter& Target,const FVector& Impulse,bool bVelocityChange=true);
}
