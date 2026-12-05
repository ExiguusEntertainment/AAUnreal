#include "Misc/AutomationTest.h"
#include "NativeWadPlayerVoice.h"
#include "../../AAOriginal/Private/NativeWadHudData.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalPlayerVoiceSource,"AAOriginal.WAD.Presentation.PlayerVoiceSource",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalPlayerVoiceSource::RunTest(const FString&)
{
    using namespace NativeWadPlayerVoice;
    TestEqual(TEXT("Source jump has a silent half"),Jump(1,0),0);
    TestEqual(TEXT("Source first jump variant"),Jump(0,0),9020);
    TestEqual(TEXT("Source last jump variant"),Jump(0,2),9022);
    TestEqual(TEXT("Strictly below quarter health uses light hurt"),Hurt(249,1000,0),9010);
    TestEqual(TEXT("Exactly quarter health uses heavy hurt"),Hurt(250,1000,0),9014);
    TestEqual(TEXT("Source health shifts before comparison"),Hurt(249,999,3),9017);
    const auto* Data=LoadObject<UNativeWadHudData>(nullptr,UNativeWadHudData::ObjectPath);
    if(!TestNotNull(TEXT("Cooked HUD catalog"),Data)){return false;}
    for(int32 ID:{2000,6014,9010,9011,9012,9013,9014,9015,9016,9017,9020,9021,9022,9030,9031,9033,9034})
    {
        const auto* Sample=Data->SpellFeedbackSounds.Find(ID);
        TestTrue(*FString::Printf(TEXT("Original voice/advancement sample%d is embedded for runtime"),ID),
            Sample&&!Sample->UnsignedSamples.IsEmpty());
    }
    TestFalse(TEXT("Original missing death voice9032 has no fabricated replacement"),Data->SpellFeedbackSounds.Contains(9032));
    return true;
}
