#include "Misc/AutomationTest.h"
#include "Misc/OutputDeviceNull.h"
#include "Misc/Paths.h"
#include "NativeWadAreaSound.h"
#include "NativeWadScript.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalScriptAreaGain,"AAOriginal.WAD.Audio.ScriptAreaGain",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalScriptAreaGain::RunTest(const FString& Parameters)
{
    using namespace NativeWadAreaSound;
    const FIntPoint Point(-1099,2817);
    TestEqual(TEXT("Source center retains full255 volume"),Volume(Point,400,255,FVector(-1099,2817,0)),255);
    TestEqual(TEXT("Source horizontal halfway uses integer127"),Volume(Point,400,255,FVector(-899,2817,0)),127);
    TestEqual(TEXT("Vertical separation does not reduce the authored gain"),Volume(Point,400,255,FVector(-899,2817,50000)),127);
    TestEqual(TEXT("Source distant one-shot remains audible at minimum10"),Volume(Point,400,255,FVector(-699,2817,0)),10);
    TestEqual(TEXT("One-shot minimum persists far beyond the radius"),Volume(Point,400,255,FVector(10000,10000,0)),10);
    TestEqual(TEXT("Source integer truncation is retained just inside the boundary"),Volume(Point,400,255,FVector(-700,2817,0)),0);
    TestEqual(TEXT("Zero radius follows source distant branch instead of dividing byzero"),Volume(Point,0,255,FVector(-1099,2817,0)),10);
    TestEqual(TEXT("Signed negative radius follows the same source branch"),Volume(Point,-1,255,FVector(-1099,2817,0)),10);
    TestEqual(TEXT("Authored low maximum volume is retained"),Volume(Point,400,150,FVector(-899,2817,0)),75);
    TestEqual(TEXT("Negative fractional coordinates use source signed integer position"),Volume(FIntPoint::ZeroValue,500,255,FVector(-0.5,0,0)),254);
    TestEqual(TEXT("Original integer square-root returns exact3-4-5 distance"),int32(Distance(0,0,3,4)),5);
    TestEqual(TEXT("Integer square-root floors an irrational diagonal"),int32(Distance(0,0,2,2)),2);
    TestEqual(TEXT("Largest axis distance retains original word width"),int32(Distance(MIN_int16,0,MAX_int16,0)),65535);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalScriptAreaSource,"AAOriginal.WAD.Audio.ScriptAreaSource",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalScriptAreaSource::RunTest(const FString& Parameters)
{
    TArray<FWadScriptActivity> Activities;FOutputDeviceNull Output;const int32 Entries[]={10};
    const FString Source=FPaths::ProjectDir()/TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Exe/S30.SRP");
    if(!TestTrue(TEXT("Actual S30 authored door activity imports"),ImportWadScriptActivities(Source,Entries,4096,4096,Activities,Output))){return false;}
    const auto* Activity=Activities.FindByPredicate([](const auto& A){return A.Id==10;});
    if(!TestNotNull(TEXT("Authored activity10 is present"),Activity)){return false;}
    const auto* Sound=Activity->Commands.FindByPredicate([](const auto& C){return C.Operation==EWadScriptOperation::PlayAreaSound;});
    if(!TestNotNull(TEXT("Door activity retains original AreaSound opcode"),Sound)){return false;}
    TestEqual(TEXT("Original door sample is5001"),Sound->Target,5001);
    TestTrue(TEXT("Original horizontal source position is preserved"),Sound->Position==FIntVector(-1099,2817,0));
    TestEqual(TEXT("Original source radius stays400"),Sound->Ticks,400);
    TestEqual(TEXT("Original maximum volume stays255"),Sound->Value,255);
    TestEqual(TEXT("Real source command evaluates to127 at half radius"),NativeWadAreaSound::Volume(FIntPoint(Sound->Position.X,Sound->Position.Y),
        Sound->Ticks,Sound->Value,FVector(-899,2817,12345)),127);
    return true;
}
