#pragma once
#include "CoreMinimal.h"
namespace NativeWadGateObservation
{
 struct FObservation
 {
  double Origin=-1,FloorStarted=-1,CeilingStarted=-1;
  bool bPreviousEarthquake=false,bEarthquakeActiveAtArm=false,bObservedEarthquakeStart=false;
  bool IsArmed()const{return Origin>=0;}
  void Arm(double Now,bool Earthquake){Origin=Now;FloorStarted=CeilingStarted=-1;bPreviousEarthquake=bEarthquakeActiveAtArm=Earthquake;bObservedEarthquakeStart=false;}
  void Observe(double Now,double Floor,double Ceiling,bool Earthquake)
  {
   if(!IsArmed()||Now<Origin){return;}
   const double Age=Now-Origin;
   if(FloorStarted<0&&Floor<80){FloorStarted=Age;}
   if(CeilingStarted<0&&Ceiling>0){CeilingStarted=Age;}
   if(!bPreviousEarthquake&&Earthquake){bObservedEarthquakeStart=true;}
   bPreviousEarthquake=Earthquake;
  }
 };
}
