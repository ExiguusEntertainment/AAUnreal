#include "Misc/AutomationTest.h"
#include "../../AAOriginal/Private/NativeWadCoop.h"
#include "NativeWadCoopTypes.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWadCoopIdentity,"AAOriginal.WAD.Network.Session.Identity",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FWadCoopIdentity::RunTest(const FString&)
{
    for (const auto* Endpoint:{TEXT("localhost"),TEXT("127.0.0.1:17777"),TEXT("192.168.0.1"),TEXT("10.0.0.1:65535")})
    { TestTrue(Endpoint,NativeWadCoop::ValidateAddress(Endpoint)); }
    for (const auto* Endpoint:{TEXT(""),TEXT("127.1"),TEXT("127..0.1"),TEXT("127.0.0.1:0"),TEXT("127.0.0.1:65536"),
        TEXT("256.1.2.3"),TEXT("0.0.0.0"),TEXT("127.0.0.1?listen"),TEXT("localhost:1?WadLoad=foo"),
        TEXT("127.0.0.1/Game/Maps/L30"),TEXT("localhost:"),TEXT("10.0.0.1:1:2"),TEXT("010.0.0.1")})
    { TestFalse(Endpoint,NativeWadCoop::ValidateAddress(Endpoint)); }
    TestTrue(TEXT("character name"),NativeWadCoop::ValidateName(TEXT("O'Neil the 2nd")));
    for (const auto* Name:{TEXT(""),TEXT(" Trail"),TEXT("Space "),TEXT("../path"),TEXT("A?WadClass=2"),
        TEXT("A\nB"),TEXT("012345678901234567890123456789")})
    { TestFalse(Name,NativeWadCoop::ValidateName(Name)); }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWadCoopDelta,"AAOriginal.WAD.Network.Session.OwnerChanges",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FWadCoopDelta::RunTest(const FString&)
{
    FWadCoopOwnerState A;
    A.Options=TEXT("WadHealth=1000?WadItems=1");
    auto B=A;
    TestTrue(TEXT("unchanged owner state"),A==B);
    B.Options=TEXT("WadHealth=1000");
    TestFalse(TEXT("last removal"),A==B);
    B=A; B.Identified.Add(10);
    TestFalse(TEXT("knowledge"),A==B);
    B=A; B.Pages.Add(15);
    TestFalse(TEXT("journal"),A==B);
    B=A; B.Bank=400;
    TestFalse(TEXT("account"),A==B);
    B=A; B.Resume={1,12};
    TestFalse(TEXT("campaign"),A==B);
    B=A; B.ResultQuest=0;
    TestFalse(TEXT("a failed first quest still has its own result page"),A==B);
    A=B; B.bSucceeded=true;
    TestFalse(TEXT("victory pages differ from failure pages"),A==B);
    return true;
}
