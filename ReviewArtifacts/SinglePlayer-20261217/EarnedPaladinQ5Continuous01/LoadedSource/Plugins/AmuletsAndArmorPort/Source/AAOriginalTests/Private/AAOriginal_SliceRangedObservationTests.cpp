#include "Misc/AutomationTest.h"
#include "../../AAOriginal/Private/NativeWadSliceRangedObservation.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalSliceRangedObservation,"AAOriginal.WAD.Review.SliceRangedDamageTransition",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalSliceRangedObservation::RunTest(const FString&)
{
 using NativeWadSliceRangedObservation::ExactTransition;
 // Actual logged Editor Guardian transition: raw 300, armor 5, resolved 294,
 // health 2200 -> 1906. Later changes below are synthetic follow-ups: the
 // Shipping final health alone does not identify which attacks caused it.
 bool Observed=ExactTransition(2200,1906,300,294,1);
 TestTrue(TEXT("One actual resolved bolt records exact damage event"),Observed);
 const int32 Regenerated=1907;
 Observed=Observed||ExactTransition(1906,Regenerated,300,294,1);
 TestTrue(TEXT("Ordinary regeneration cannot erase an already observed exact event"),Observed);
 Observed=Observed||ExactTransition(Regenerated,1613,300,294,2);
 TestTrue(TEXT("Another real bolt cannot invalidate the first exact damage observation"),Observed);
 TestFalse(TEXT("Aggregate health deficit cannot falsely prove a single exact hit"),ExactTransition(2200,1548,300,294,2));
 TestFalse(TEXT("No projectile fired cannot satisfy the damage proof"),ExactTransition(2200,1906,300,294,0));
 TestFalse(TEXT("Unresolved raw amount cannot substitute for post-armor damage"),ExactTransition(2200,1900,300,294,1));
 TestFalse(TEXT("Unrelated smaller damage cannot satisfy source bolt proof"),ExactTransition(2200,2190,300,294,1));
 TestFalse(TEXT("Healing cannot be classified as projectile damage"),ExactTransition(1906,1907,300,294,1));
 return true;
}
