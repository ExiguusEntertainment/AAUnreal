#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "NativeWadTextPalette.h"
#include "UObject/UObjectGlobals.h"
#include "Components/SceneComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalTextPaletteArithmetic,"AAOriginal.WAD.Interface.TextPaletteArithmetic",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalTextPaletteArithmetic::RunTest(const FString&)
{
    FWadTextPalette P;
    TestEqual(TEXT("First original glow update makes advancement text visible"),P.GetDAC(247),FIntVector(21,22,23));
    const uint32 Random[]={0,1,31,3,5,7,0,0,32};
    TestTrue(TEXT("Nine original random inputs accepted"),P.AdvanceUpdate(Random));
    TestEqual(TEXT("Independent RGB glow velocities"),P.GetDAC(247),FIntVector(22,24,26));
    TestEqual(TEXT("White glow uses source blue channel"),P.GetDAC(248),FIntVector(26));
    TestEqual(TEXT("Red flicker masks low five bits then adds32"),P.GetDAC(234),FIntVector(32,0,0));
    TestEqual(TEXT("Third red flicker can reach63"),P.GetDAC(236),FIntVector(63,0,0));
    TestEqual(TEXT("Orange uses original integer half"),P.GetDAC(237),FIntVector(35,17,0));
    TestEqual(TEXT("Yellow uses n7 and n7minus10"),P.GetDAC(239),FIntVector(32,22,0));
    TestEqual(TEXT("Green uses source n4"),P.GetDAC(242),FIntVector(0,35,0));
    TestEqual(TEXT("Blue uses source n5"),P.GetDAC(243),FIntVector(0,0,37));
    TestEqual(TEXT("Fresh yellow burst immediately decays4"),P.GetDAC(244),FIntVector(59,59,0));
    TestEqual(TEXT("Fresh white burst immediately decays6"),P.GetDAC(245),FIntVector(57));
    TestEqual(TEXT("Third burst uses n9equal32"),P.GetDAC(246),FIntVector(59,59,0));
    // Second update rotates the original red ramp one cell. ColorSetColor clamps65/71.
    TestEqual(TEXT("Ramp rotation wraps last value and clamps DAC"),P.GetDAC(226),FIntVector(63,0,0));
    TestEqual(TEXT("Ramp second cell starts at29"),P.GetDAC(227),FIntVector(29,0,0));
    const uint32 NoBurst[]={1,1,1,1,1,1,1,1,1};P.AdvanceUpdate(NoBurst);
    TestEqual(TEXT("Burst decays rather than persisting"),P.GetDAC(244),FIntVector(55,55,0));
    TestEqual(TEXT("White burst has distinct decay"),P.GetDAC(245),FIntVector(51));
    const FIntVector Before=P.GetDAC(247);const uint32 Bad[]={1,2};
    TestFalse(TEXT("Malformed source random batch rejected"),P.AdvanceUpdate(Bad));TestEqual(TEXT("Failed batch has no partial mutation"),P.GetDAC(247),Before);
    FIntVector Expected(23,26,29),Velocity(1,2,3);
    for(int32 I=0;I<150;++I)
    {
        for(int32 Channel=0;Channel<3;++Channel)
        {Expected[Channel]+=Velocity[Channel];if(Expected[Channel]>63){Expected[Channel]=63;Velocity[Channel]=-Velocity[Channel];}
            else if(Expected[Channel]<20){Expected[Channel]=20;Velocity[Channel]=-Velocity[Channel];}}
        P.AdvanceUpdate(NoBurst);TestEqual(TEXT("Exact source overshoot clamp and reversal"),P.GetDAC(247),Expected);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalTextPaletteClock,"AAOriginal.WAD.Interface.TextPaletteClockIsolation",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalTextPaletteClock::RunTest(const FString&)
{
    FWadTextPalette A,B;const auto Initial=B.GetDAC(247);
    A.UpdateClock(0);A.UpdateClock(7.0/70.0);TestEqual(TEXT("Seven ticks do not advance glow"),A.GetDAC(247),Initial);
    A.UpdateClock(8.0/70.0);TestEqual(TEXT("Eighth tick advances exactly once"),A.GetDAC(247),FIntVector(22,24,26));
    A.UpdateClock(800.0/70.0);TestEqual(TEXT("Source discards long delta remainder instead of catching up"),A.GetDAC(247),FIntVector(23,26,29));
    TestEqual(TEXT("Another view keeps its independent animation state"),B.GetDAC(247),Initial);
    TArray<FColor> Base;Base.Init(FColor(1,2,3,4),256);const auto Before=Base;
    const auto Copy=A.Compose(Base);
    TestTrue(TEXT("Original asset palette remains byte-for-byte unchanged"),Base==Before);
    TestTrue(TEXT("Nonanimated entries remain unchanged"),Copy[0]==Base[0]&&Copy[225]==Base[225]&&Copy[255]==Base[255]);
    TestEqual(TEXT("Animated text gets original DAC-toRGB expansion"),Copy[247],FColor(23*255/63,26*255/63,29*255/63,255));
    TestTrue(TEXT("Invalid palette refuses safely"),A.Compose({}).IsEmpty());
    UObject* ViewA=NewObject<USceneComponent>();UObject* ViewB=NewObject<USceneComponent>();
    const auto StartA=NativeWadTextPalette::ForView(*ViewA,Base,0);
    const auto StartB=NativeWadTextPalette::ForView(*ViewB,Base,0);
    const auto NextA=NativeWadTextPalette::ForView(*ViewA,Base,8.0/70.0);
    const auto SameB=NativeWadTextPalette::ForView(*ViewB,Base,0);
    TestTrue(TEXT("Weak view cache isolates separate HUD clocks"),NextA[247]!=StartA[247]&&SameB[247]==StartB[247]);
    // The reserved palette is controlled by original COLOR.C rather than a new UI theme.
    FString Source;const FString Path=FPaths::ProjectDir()/TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Source/COLOR.C");
    if(!TestTrue(TEXT("Read original animation source"),FFileHelper::LoadFileToString(Source,*Path))){return false;}
    TestTrue(TEXT("Source confirms eight-tick gate and three distinct velocities"),Source.Contains(TEXT("glowupdatetime>=8"))&&Source.Contains(TEXT("gv[3]={1,2,3}")));
    return true;
}
