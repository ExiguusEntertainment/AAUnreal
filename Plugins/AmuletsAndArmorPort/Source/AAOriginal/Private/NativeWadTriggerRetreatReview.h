#pragma once
#include "CoreMinimal.h"
namespace NativeWadTriggerRetreatReview
{
 enum class EPhase:uint8{Approach,Retreat,Cleared};
 // Review input phase only. Rect/position are source-local coordinates; this
 // helper neither moves the pawn nor modifies the source activity/geometry.
 AAORIGINAL_API EPhase Update(bool& Entered,bool ActualSourceSector,const FBox2D& Trigger,FVector2D Position,double Radius,
  bool ReturnNorth,bool Grounded,double Feet,double SourceFloor);
}
