#include "Misc/AutomationTest.h"
#include "../../AAOriginal/Private/NativeWadDoorTraversalReview.h"
#include <limits>

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWadDoorTraversalActualL73Poses,
    "AAOriginal.WAD.DoorTraversalReview.ActualL73ExitPosesDoNotRewind",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FWadDoorTraversalActualL73Poses::RunTest(const FString& Parameters)
{
    const FVector2D Near(-2048.0, 1136.0), Far(-1944.0, 1136.0);
    const FVector2D Rejoin(-1407.87, 1113.98), Failure(-1525.656, 1135.986);
    const FVector2D Across = (Far - Near).GetSafeNormal();
    const double SignedRejoin = FVector2D::DotProduct(Rejoin - (Near + Far) * 0.5, Across);
    TestTrue(TEXT("The measured rejoin is 588.13 units beyond the authored midpoint"), FMath::IsNearlyEqual(SignedRejoin, 588.13, 0.001));
    TestTrue(TEXT("The actual safe rejoin is already on the exit side"), NativeWadDoorTraversalReview::HasClearedExit(Near, Far, Rejoin));
    TestTrue(TEXT("The failed reverse approach is also already on the exit side"), NativeWadDoorTraversalReview::HasClearedExit(Near, Far, Failure));
    TestFalse(TEXT("The original near-side approach still needs a normal door crossing"), NativeWadDoorTraversalReview::HasClearedExit(Near, Far, Near));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWadDoorTraversalDirectionAndBoundary,
    "AAOriginal.WAD.DoorTraversalReview.InclusiveEightUnitPlaneAndMirroredDirection",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FWadDoorTraversalDirectionAndBoundary::RunTest(const FString& Parameters)
{
    const FVector2D Near(-2048.0, 1136.0), Far(-1944.0, 1136.0), Middle(-1996.0, 1136.0);
    TestFalse(TEXT("The midpoint itself has not cleared the doorway"), NativeWadDoorTraversalReview::HasClearedExit(Near, Far, Middle));
    TestFalse(TEXT("A point just before eight units remains before the exit threshold"), NativeWadDoorTraversalReview::HasClearedExit(Near, Far, Middle + FVector2D(7.999, 0.0)));
    TestTrue(TEXT("Exactly eight units satisfies the existing inclusive threshold"), NativeWadDoorTraversalReview::HasClearedExit(Near, Far, Middle + FVector2D(8.0, 0.0)));
    TestTrue(TEXT("Swapping authored sides correctly admits westward travel"), NativeWadDoorTraversalReview::HasClearedExit(Far, Near, Middle - FVector2D(8.0, 0.0)));
    TestFalse(TEXT("Westward travel does not admit a point eight units east"), NativeWadDoorTraversalReview::HasClearedExit(Far, Near, Middle + FVector2D(8.0, 0.0)));
    TestTrue(TEXT("The signed plane is unchanged by a perpendicular offset"), NativeWadDoorTraversalReview::HasClearedExit(Near, Far, Middle + FVector2D(8.0, 100.0)));
    const FVector2D DiagonalFar(30.0, 40.0);
    const FVector2D DiagonalMiddle = DiagonalFar * 0.5;
    TestFalse(TEXT("A diagonal axis is normalized before comparing distance"), NativeWadDoorTraversalReview::HasClearedExit(FVector2D::ZeroVector, DiagonalFar, DiagonalMiddle + FVector2D(0.6, 0.8) * 7.0));
    TestTrue(TEXT("Nine units along a diagonal clears its exit"), NativeWadDoorTraversalReview::HasClearedExit(FVector2D::ZeroVector, DiagonalFar, DiagonalMiddle + FVector2D(0.6, 0.8) * 9.0));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWadDoorTraversalRejectsInvalidGeometry,
    "AAOriginal.WAD.DoorTraversalReview.InvalidGeometryCannotDeclareAnExit",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FWadDoorTraversalRejectsInvalidGeometry::RunTest(const FString& Parameters)
{
    const double Nan = std::numeric_limits<double>::quiet_NaN();
    const double Infinity = std::numeric_limits<double>::infinity();
    const FVector2D Near(0.0, 0.0), Far(100.0, 0.0), Position(80.0, 0.0);
    TestFalse(TEXT("Coincident authored sides cannot define an exit plane"), NativeWadDoorTraversalReview::HasClearedExit(Near, Near, Position));
    TestFalse(TEXT("A numerically degenerate axis is rejected conservatively"), NativeWadDoorTraversalReview::HasClearedExit(Near, FVector2D(1.e-12, 0.0), Position));
    TestFalse(TEXT("A NaN near side is invalid"), NativeWadDoorTraversalReview::HasClearedExit(FVector2D(Nan, 0.0), Far, Position));
    TestFalse(TEXT("An infinite far side is invalid"), NativeWadDoorTraversalReview::HasClearedExit(Near, FVector2D(Infinity, 0.0), Position));
    TestFalse(TEXT("A nonfinite observed position is invalid"), NativeWadDoorTraversalReview::HasClearedExit(Near, Far, FVector2D(80.0, Nan)));
    TestFalse(TEXT("Finite endpoints whose squared axis overflows are invalid"), NativeWadDoorTraversalReview::HasClearedExit(FVector2D(-1.e308, 0.0), FVector2D(1.e308, 0.0), Position));
    return true;
}
#endif
