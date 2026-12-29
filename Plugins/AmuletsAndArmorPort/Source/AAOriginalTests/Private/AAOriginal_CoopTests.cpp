#include "Misc/AutomationTest.h"
#include "Engine/EngineBaseTypes.h"
#include "../../AAOriginal/Private/NativeWadCoop.h"
#include "NativeWadCoopTypes.h"
#include "../../AAOriginal/Private/NativeWadOnline.h"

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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWadOnlineRouting,"AAOriginal.WAD.Network.Epic.LobbyRoutes",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FWadOnlineRouting::RunTest(const FString&)
{
    using namespace NativeWadOnline;
    const FString User=TEXT("0123456789abcdef0123456789abcdef");
    const FString Route=TEXT("EOS:")+User+TEXT(":GameNetDriver:7777");
    TestEqual(TEXT("Authenticated product user matches the resolved route"),RouteUser(Route),User.ToUpper());
    const FURL URL(nullptr,*Route,TRAVEL_Absolute);
    TestTrue(TEXT("Unreal keeps the EOS host intact through travel"),URL.Valid && URL.Host==Route && URL.Op.IsEmpty());
    TestTrue(TEXT("Empty ID rejected"),ProductUser(TEXT("|00000000000000000000000000000000")).IsEmpty());
    TestTrue(TEXT("IDs cannot contain URL options"),ProductUser(TEXT("|")+User.Left(31)+TEXT("?")).IsEmpty());
    TestEqual(TEXT("Epic ID is distinct from product user"),ProductUser(TEXT("other|")+User),User.ToUpper());
    TestTrue(TEXT("A missing product ID is rejected"),ProductUser(User+TEXT("|")).IsEmpty());
    TestTrue(TEXT("Direct IP rejects online routes"),!NativeWadCoop::ValidateAddress(Route));
    for (const FString& Bad : TArray<FString>{Route+TEXT("?WadLoad=bad"),Route+TEXT("/Game/Maps/L40"),
        Route+TEXT(":1"),TEXT("127.0.0.1:7777"),TEXT("EOS::GameNetDriver:1"),
        TEXT("EOS:")+User+TEXT(":BeaconNetDriver:3"),TEXT("EOS:")+User+TEXT(":GameNetDriver:65536")})
    { TestTrue(TEXT("Reject malformed, non-game or injected routes"),RouteUser(Bad).IsEmpty()); }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWadOnlineListing,"AAOriginal.WAD.Network.Epic.LobbyListings",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FWadOnlineListing::RunTest(const FString&)
{
    using namespace NativeWadOnline;
    const FString Version=TEXT("UnrealAA-1"),Name=TEXT("Priest");
    TestEqual(TEXT("Open party shows occupancy"),Listing(Name,Version,4,3),FString(TEXT("Priest    1/4")));
    TestTrue(TEXT("Full games hidden"),Listing(Name,Version,4,0).IsEmpty());
    TestTrue(TEXT("Invalid capacity hidden"),Listing(Name,Version,5,3).IsEmpty());
    TestTrue(TEXT("Empty lobby hidden"),Listing(Name,Version,4,4).IsEmpty());
    TestTrue(TEXT("Wrong protocol hidden"),Listing(Name,TEXT("other"),4,2).IsEmpty());
    TestTrue(TEXT("Reject palette markup"),Listing(TEXT("^001host"),Version,4,1).IsEmpty());
    TestTrue(TEXT("Reject newlines"),Listing(TEXT("hero\nhost"),Version,4,1).IsEmpty());
    return true;
}
