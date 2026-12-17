#include "Misc/AutomationTest.h"
#include "../../AAOriginal/Private/NativeWadSliceRangedObservation.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalSliceRangedObservation,"AAOriginal.WAD.Review.SliceRangedDamageTransition",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalSliceRangedObservation::RunTest(const FString&)
{
 using NativeWadSliceRangedObservation::ExactTransition;
 // Recovered Shipping failure: the player began at 2200, received two
 // 326-point hits and later stood at 1548. The first exact event must remain
 // accepted without pretending the later snapshot is a one-hit transition.
 bool Observed=ExactTransition(2200,1874,400,326,1);
 TestTrue(TEXT("One actual resolved bolt records exact damage event"),Observed);
 const int32 Regenerated=1875;
 Observed=Observed||ExactTransition(1874,Regenerated,400,326,1);
 TestTrue(TEXT("Ordinary regeneration cannot erase an already observed exact event"),Observed);
 Observed=Observed||ExactTransition(Regenerated,1549,400,326,2);
 TestTrue(TEXT("Another real bolt cannot invalidate the first exact damage observation"),Observed);
 TestFalse(TEXT("Two-hit aggregate cannot falsely prove a single exact hit"),ExactTransition(2200,1548,400,326,2));
 TestFalse(TEXT("No projectile fired cannot satisfy the damage proof"),ExactTransition(2200,1874,400,326,0));
 TestFalse(TEXT("Unresolved raw amount cannot substitute for post-armor damage"),ExactTransition(2200,1800,400,326,1));
 TestFalse(TEXT("Unrelated smaller damage cannot satisfy source bolt proof"),ExactTransition(2200,2190,400,326,1));
 TestFalse(TEXT("Healing cannot be classified as projectile damage"),ExactTransition(1874,1875,400,326,1));
 return true;
}
