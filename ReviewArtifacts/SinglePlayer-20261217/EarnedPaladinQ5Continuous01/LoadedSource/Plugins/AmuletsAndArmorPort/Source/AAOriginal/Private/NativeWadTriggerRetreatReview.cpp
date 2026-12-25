#include "NativeWadTriggerRetreatReview.h"
NativeWadTriggerRetreatReview::EPhase NativeWadTriggerRetreatReview::Update(bool& Entered,bool ActualSourceSector,const FBox2D& Trigger,
 FVector2D Position,double Radius,bool ReturnNorth,bool Grounded,double Feet,double SourceFloor)
{
 if(!Trigger.bIsValid||Position.ContainsNaN()||!FMath::IsFinite(Radius)||Radius<0
  ||!FMath::IsFinite(Feet)||!FMath::IsFinite(SourceFloor)){return EPhase::Approach;}
 // Only the actual Level.FindWadSector result establishes source place
 // activation. Rectangle edges do not establish source sector ownership.
 if(ActualSourceSector){Entered=true;}
 if(!Entered){return EPhase::Approach;}
 const bool Corridor=Position.X>Trigger.Min.X+Radius&&Position.X<Trigger.Max.X-Radius;
 const bool Outside=ReturnNorth?Position.Y>=Trigger.Max.Y+Radius+1:Position.Y<=Trigger.Min.Y-Radius-1;
 return Corridor&&Outside&&Grounded&&FMath::Abs(Feet-SourceFloor)<=4?EPhase::Cleared:EPhase::Retreat;
}
