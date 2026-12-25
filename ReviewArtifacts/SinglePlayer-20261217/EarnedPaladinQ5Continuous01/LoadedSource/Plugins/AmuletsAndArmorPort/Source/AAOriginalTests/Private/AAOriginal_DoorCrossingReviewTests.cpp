#include "Misc/AutomationTest.h"
#include "../../AAOriginal/Private/NativeWadDoorCrossingReview.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWadDoorCrossingGuard,"AAOriginal.WAD.Campaign.TimedDoorCrossingGuard",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FWadDoorCrossingGuard::RunTest(const FString& Parameters)
{
    using NativeWadDoorCrossingReview::CanReopen;
    TestTrue(TEXT("closed authored previous door blocks the real crossing and normal E ray"),CanReopen(101,101,true,true,true,296,354.15));
    TestFalse(TEXT("a creature or scenery collision cannot authorize a door interaction"),CanReopen(101,101,true,true,false,296,354.15));
    TestFalse(TEXT("an unrelated or nonadjacent route action cannot authorize reopening"),CanReopen(101,101,false,true,true,296,354.15));
    TestFalse(TEXT("a different visible door cannot be opened instead"),CanReopen(101,103,true,true,true,296,354.15));
    TestFalse(TEXT("an occluded or out-of-range E ray cannot be bypassed"),CanReopen(101,INDEX_NONE,true,true,true,296,354.15));
    TestFalse(TEXT("missing imported door definition cannot authorize an E retry"),CanReopen(101,101,true,false,true,296,354.15));
    TestFalse(TEXT("adequate headroom continues walking without a retry"),CanReopen(101,101,true,true,true,384,354.15));
    TestFalse(TEXT("exact headroom does not repeatedly reset the door"),CanReopen(101,101,true,true,true,354.15,354.15));
    TestFalse(TEXT("missing preceding door never qualifies"),CanReopen(INDEX_NONE,INDEX_NONE,true,true,true,296,354.15));
    return true;
}
#endif
