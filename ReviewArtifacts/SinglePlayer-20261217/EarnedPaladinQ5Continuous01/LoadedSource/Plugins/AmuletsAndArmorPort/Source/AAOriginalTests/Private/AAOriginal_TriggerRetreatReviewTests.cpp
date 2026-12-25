#include "Misc/AutomationTest.h"
#include "../../AAOriginal/Private/NativeWadTriggerRetreatReview.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalTriggerRetreatGeometry,"AAOriginal.WAD.Review.TriggerRetreatSourceGeometry",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalTriggerRetreatGeometry::RunTest(const FString&)
{
 using namespace NativeWadTriggerRetreatReview;
 // Original L34 sector160 rectangle, verified source lines778..781; neighbors
 // are equal-height162. S34 activity2 begins its 124->20 slide immediately,
 // completing in20 source ticks. These tests model input decisions/geometry,
 // not an Engine movement simulation or an independent SRP decoder.
 const FBox2D Trigger({-832,-2368},{-768,-2208});constexpr double Radius=10;
 for(bool North:{true,false})
 {
  bool Entered=false;const double Edge=North?Trigger.Max.Y:Trigger.Min.Y;
  const double Sign=North?1:-1;
  TestTrue(TEXT("Rim overlap without source sector entry does not trigger activity"),Update(Entered,false,Trigger,{-795,Edge+Sign*5},Radius,North,true,0,0)==EPhase::Approach&&!Entered);
  TestTrue(TEXT("Rectangle boundary alone cannot fabricate a source place event"),Update(Entered,false,Trigger,{-795,Edge},Radius,North,true,0,0)==EPhase::Approach&&!Entered);
  TestTrue(TEXT("Rectangle interior alone cannot replace actual sector ownership"),Update(Entered,false,Trigger,{-795,Edge-Sign*.01},Radius,North,true,0,0)==EPhase::Approach&&!Entered);
  TestTrue(TEXT("Actual source sector entry immediately selects retreat input"),Update(Entered,true,Trigger,{-795,Edge-Sign*.01},Radius,North,true,0,0)==EPhase::Retreat&&Entered);
  TestTrue(TEXT("Center just outside trigger is insufficient full-capsule clearance"),Update(Entered,false,Trigger,{-795,Edge+Sign*.1},Radius,North,true,0,0)==EPhase::Retreat);
  TestTrue(TEXT("Full source radius plus one unit and grounded floor completes retreat"),Update(Entered,false,Trigger,{-795,Edge+Sign*11},Radius,North,true,0,0)==EPhase::Cleared);
  TestTrue(TEXT("Airborne endpoint cannot claim completed source-floor retreat"),Update(Entered,false,Trigger,{-795,Edge+Sign*11},Radius,North,false,0,0)==EPhase::Retreat);
  TestTrue(TEXT("Wrong source floor cannot claim retreat completion"),Update(Entered,false,Trigger,{-795,Edge+Sign*11},Radius,North,true,8,0)==EPhase::Retreat);
  TestTrue(TEXT("Outside corridor wall cannot claim geometric clearance"),Update(Entered,false,Trigger,{-825,Edge+Sign*11},Radius,North,true,0,0)==EPhase::Retreat);
 }
 return true;
}
