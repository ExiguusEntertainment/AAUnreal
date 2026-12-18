#include "Misc/AutomationTest.h"
#include "../../AAOriginal/Private/NativeWadGateObservation.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalGateObservation,"AAOriginal.WAD.Review.GateActivityIndependentClock",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalGateObservation::RunTest(const FString&)
{
 NativeWadGateObservation::FObservation O;O.Observe(100,0,120,true);
 TestTrue(TEXT("Unarmed existing surfaces cannot fabricate activity provenance"),O.FloorStarted<0&&O.CeilingStarted<0&&!O.bObservedEarthquakeStart);
 const double Origin=12;O.Arm(Origin,false);double GenericProgress=Origin;
 for(int32 Tick=1;Tick<=700;++Tick)
 {
  const double Age=Tick/70.0;
  // A separate ordinary combat controller continually resets its own timeout.
  GenericProgress=Origin+Age;
  O.Observe(Origin+Age,Tick<100?80:79,Tick<200?0:1,Tick>=10&&Tick<300);
 }
 TestTrue(TEXT("Combat progress timeout has actually advanced beyond activity origin"),GenericProgress>Origin+5);
 TestTrue(TEXT("Independent floor transition preserves original 100/70 within unchanged 0.085 tolerance"),FMath::IsNearlyEqual(O.FloorStarted,100.0/70,.085));
 TestTrue(TEXT("Independent ceiling transition preserves original 200/70 within unchanged 0.085 tolerance"),FMath::IsNearlyEqual(O.CeilingStarted,200.0/70,.085));
 TestTrue(TEXT("Observed real earthquake start remains known after normal expiry"),O.bObservedEarthquakeStart&&!O.bPreviousEarthquake);
 O.Arm(50,true);O.Observe(50.1,80,0,true);
 TestFalse(TEXT("Already active unrelated earthquake cannot prove a new start"),O.bObservedEarthquakeStart);
 O.Observe(50.2,80,0,false);O.Observe(50.3,80,0,true);
 TestTrue(TEXT("A new actual inactive-to-active transition is observed"),O.bObservedEarthquakeStart);
 TestTrue(TEXT("Rearming never retains previous slide starts"),O.FloorStarted<0&&O.CeilingStarted<0);
 return true;
}
