#include "Misc/AutomationTest.h"
#include "../../AAOriginal/Private/NativeWadLogicalCampaignViewport.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalLogicalViewportMouse,"AAOriginal.WAD.Review.LogicalViewportEngineMouse",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalLogicalViewportMouse::RunTest(const FString&)
{
 NativeWadLogicalCampaignViewport::FViewport View(nullptr);
 TestEqual(TEXT("Engine viewport supplies actual logical dimensions"),View.GetSizeXY(),FIntPoint(640,400));
 View.SetMouse(117,93);FIntPoint Mouse;View.GetMousePos(Mouse);
 TestEqual(TEXT("Engine virtual mouse methods retain ordinary input location"),Mouse,FIntPoint(117,93));
 TestTrue(TEXT("Engine mouse getters agree with stored input"),View.GetMouseX()==117&&View.GetMouseY()==93);
 View.SetMouse(-20,700);View.GetMousePos(Mouse);TestEqual(TEXT("Mouse stays inside actual viewport"),Mouse,FIntPoint(0,399));
 TestEqual(TEXT("Constructing logical viewport initializes no RHI resource"),View.UnexpectedRhiInitializations,0);
 return true;
}
