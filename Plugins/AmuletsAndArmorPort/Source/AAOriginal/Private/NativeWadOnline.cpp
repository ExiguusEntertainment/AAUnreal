#include "NativeWadOnline.h"
#include "NativeWadCoop.h"
#include "NativeWadPlayer.h"
#include "Engine/GameInstance.h"
#include "Engine/NetConnection.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "IPAddress.h"
#include "Interfaces/OnlineIdentityInterface.h"
#include "Interfaces/OnlineSessionInterface.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Online/OnlineSessionNames.h"
#include "OnlineSessionSettings.h"
#include "OnlineSubsystem.h"
#include "SocketSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS
NativeWadOnline::FTestBrowser* NativeWadOnline::TestBrowser=nullptr;
#endif

namespace
{
    const FName PartyName(TEXT("WadParty"));
    const FName ProtocolKey(TEXT("AA_PROTOCOL"));
    const FName HeroKey(TEXT("AA_HERO"));
    const FString ProtocolVersion(TEXT("UnrealAA-1"));

    UNativeWadCoopSession* GetParty(const UObject& Context)
    {
        auto* World=Context.GetWorld();
        return World ? UGameInstance::GetSubsystem<UNativeWadCoopSession>(World->GetGameInstance()) : nullptr;
    }

    FString CheckedId(const FString& Id)
    {
        FGuid Guid;
        return Id.Len()==32 && FGuid::ParseExact(Id,EGuidFormats::Digits,Guid) && Guid.IsValid()
            ? Guid.ToString(EGuidFormats::Digits) : FString();
    }
}

bool NativeWadOnline::Enabled()
{
#if WITH_DEV_AUTOMATION_TESTS
    if (TestBrowser) { return true; }
#endif
    return FParse::Param(FCommandLine::Get(),TEXT("WadOnline"));
}

FString NativeWadOnline::ProductUser(const FString& Identity)
{
    // UE 5.6 FUniqueNetIdEOS::ToString stores EpicAccountId|ProductUserId.
    FString Account,Product;
    return Identity.Split(TEXT("|"),&Account,&Product) ? CheckedId(Product) : FString();
}

FString NativeWadOnline::RouteUser(const FString& Route)
{
    // Permit only the EOS game socket produced by UE. Never travel to a URL
    // supplied as lobby text, or accept URL options from another player.
    TArray<FString> Parts;
    Route.ParseIntoArray(Parts,TEXT(":"),false);
    if (Parts.Num()!=4 || Parts[0]!=TEXT("EOS") || Parts[2]!=TEXT("GameNetDriver") ||
        Parts[3].IsEmpty() || Parts[3].Len()>5) { return {}; }
    for (TCHAR C:Parts[3]) { if (C<'0'||C>'9') { return {}; } }
    if (FCString::Atoi(*Parts[3])>65535) { return {}; }
    return CheckedId(Parts[1]);
}

FString NativeWadOnline::Listing(const FString& Host,const FString& Protocol,int32 Capacity,int32 Open)
{
    if (Protocol!=ProtocolVersion || !NativeWadCoop::ValidateName(Host) || Capacity!=4 || Open<=0 || Open>=Capacity)
    { return {}; }
    return FString::Printf(TEXT("%s    %d/4"),*Host,Capacity-Open);
}

// Owned by the game instance, spanning every non-seamless level change.
// No Epic credential or reconnect secret appears in the lobby attributes.
struct FWadOnlineParty : TSharedFromThis<FWadOnlineParty>
{
    enum class EStep { Login, Create, Search, Browse, Join, Playing, Closed };
    EStep Step=EStep::Login;
    TWeakObjectPtr<UNativeWadCoopSession> Session;
    TWeakObjectPtr<ANativeWadPlayer> Player;
    IOnlineIdentityPtr Identity;
    IOnlineSessionPtr Sessions;
    TSharedPtr<FOnlineSessionSearch> Search;
    TArray<FOnlineSessionSearchResult> Results;
    TArray<FString> Rows;
    FDelegateHandle LoginHandle,CreateHandle,SearchHandle,JoinHandle;
    FString Hero,LocalUser,ChosenHost;
    int32 Class=0;
    bool bHost=false;
    double Deadline=0.;

    void Detach()
    {
        if (Identity && LoginHandle.IsValid()) { Identity->ClearOnLoginCompleteDelegate_Handle(0,LoginHandle); }
        if (!Sessions) { return; }
        if (CreateHandle.IsValid()) { Sessions->ClearOnCreateSessionCompleteDelegate_Handle(CreateHandle); }
        if (SearchHandle.IsValid()) { Sessions->ClearOnFindSessionsCompleteDelegate_Handle(SearchHandle); }
        if (JoinHandle.IsValid()) { Sessions->ClearOnJoinSessionCompleteDelegate_Handle(JoinHandle); }
    }
    void Stop()
    {
        if (Step==EStep::Closed) { return; }
        const bool bFinding=Step==EStep::Search;
        Step=EStep::Closed;
        Detach();
        if (Sessions)
        {
            if (bFinding) { Sessions->CancelFindSessions(); }
            if (Sessions->GetNamedSession(PartyName)) { Sessions->DestroySession(PartyName); }
        }
    }
    void Fail(const FString& Why)
    {
        if (Step==EStep::Closed) { return; }
        Stop();
        if (auto* S=Session.Get()) { S->Error=Why; }
    }
    void Start()
    {
        Deadline=FPlatformTime::Seconds()+180.;
        if (Identity->GetLoginStatus(0)==ELoginStatus::LoggedIn) { AfterLogin();return; }
        LoginHandle=Identity->AddOnLoginCompleteDelegate_Handle(0,FOnLoginCompleteDelegate::CreateSP(
            AsShared(),&FWadOnlineParty::LoggedIn));
        if (!Identity->Login(0,FOnlineAccountCredentials(TEXT("accountportal"),TEXT(""),TEXT(""))) && Step==EStep::Login)
        { Fail(TEXT("Epic sign-in could not start. Check the development client settings.")); }
    }
    void LoggedIn(int32 User,bool Success,const FUniqueNetId&,const FString&)
    {
        if (Step!=EStep::Login || User!=0) { return; }
        Detach();
        if (!Success) { Fail(TEXT("Epic sign-in failed or was cancelled. Check access to this development product."));return; }
        AfterLogin();
    }
    void AfterLogin()
    {
        const auto User=Identity->GetUniquePlayerId(0);
        if (User) { LocalUser=NativeWadOnline::ProductUser(User->ToString()); }
        if (LocalUser.IsEmpty()) { Fail(TEXT("Epic Connect did not return a product user."));return; }
        Deadline=FPlatformTime::Seconds()+45.;
        if (bHost)
        {
            Step=EStep::Create;
            FOnlineSessionSettings Settings;
            Settings.NumPublicConnections=4;
            Settings.bIsLANMatch=false;
            Settings.bShouldAdvertise=true;
            Settings.bAllowJoinInProgress=true;
            Settings.bUseLobbiesIfAvailable=true;
            Settings.bUsesPresence=true;
            Settings.bAllowJoinViaPresence=true;
            Settings.bAllowInvites=false;
            Settings.Set(SETTING_HOST_MIGRATION,false,EOnlineDataAdvertisementType::DontAdvertise);
            Settings.Set(ProtocolKey,ProtocolVersion,EOnlineDataAdvertisementType::ViaOnlineService);
            Settings.Set(HeroKey,Hero,EOnlineDataAdvertisementType::ViaOnlineService);
            CreateHandle=Sessions->AddOnCreateSessionCompleteDelegate_Handle(
                FOnCreateSessionCompleteDelegate::CreateSP(AsShared(),&FWadOnlineParty::Created));
            if (!Sessions->CreateSession(0,PartyName,Settings) && Step==EStep::Create) { Fail(TEXT("Could not create an Epic lobby.")); }
        }
        else
        {
            Step=EStep::Search;
            Search=MakeShared<FOnlineSessionSearch>();
            Search->bIsLanQuery=false;
            Search->MaxSearchResults=50;
            Search->QuerySettings.Set(SEARCH_LOBBIES,true,EOnlineComparisonOp::Equals);
            Search->QuerySettings.Set(ProtocolKey,ProtocolVersion,EOnlineComparisonOp::Equals);
            SearchHandle=Sessions->AddOnFindSessionsCompleteDelegate_Handle(
                FOnFindSessionsCompleteDelegate::CreateSP(AsShared(),&FWadOnlineParty::Found));
            if (!Sessions->FindSessions(0,Search.ToSharedRef()) && Step==EStep::Search) { Fail(TEXT("Could not search Epic lobbies.")); }
        }
    }
    void Created(FName Name,bool Success)
    {
        if (Step!=EStep::Create || Name!=PartyName) { return; }
        Detach();
        if (!Success || !Player.IsValid()) { Fail(TEXT("Could not advertise your game. Check Epic lobby permissions.")); return; }
        Step=EStep::Playing;
        FString Error;
        if (!NativeWadCoop::Host(*Player.Get(),Hero,Class,Error)) { Fail(Error); }
    }
    void Found(bool Success)
    {
        if (Step!=EStep::Search) { return; }
        Detach();
        if (!Success) { Fail(TEXT("Epic game search failed. Check your connection and try again."));return; }
        for (const FOnlineSessionSearchResult& Match:Search->SearchResults)
        {
            if (!Match.IsValid() || !Match.Session.OwningUserId.IsValid()) { continue; }
            const FString Owner=NativeWadOnline::ProductUser(Match.Session.OwningUserId->ToString());
            if (Owner.IsEmpty() || Owner==LocalUser) { continue; }
            const auto& Settings=Match.Session.SessionSettings;
            FString Version,Leader;
            if (!Settings.bUseLobbiesIfAvailable || !Settings.Get(ProtocolKey,Version) || !Settings.Get(HeroKey,Leader)) { continue; }
            const FString Label=NativeWadOnline::Listing(Leader,Version,Settings.NumPublicConnections,Match.Session.NumOpenPublicConnections);
            if (!Label.IsEmpty()) { Results.Add(Match);Rows.Add(Label); }
        }
        Search.Reset();
        Step=EStep::Browse;
    }
    void Choose(int32 Index)
    {
        if (Step!=EStep::Browse || !Results.IsValidIndex(Index)) { return; }
        auto& Selected=Results[Index];
        ChosenHost=NativeWadOnline::ProductUser(Selected.Session.OwningUserId->ToString());
        Selected.Session.SessionSettings.bUsesPresence=true;
        Step=EStep::Join;
        Deadline=FPlatformTime::Seconds()+45.;
        JoinHandle=Sessions->AddOnJoinSessionCompleteDelegate_Handle(
            FOnJoinSessionCompleteDelegate::CreateSP(AsShared(),&FWadOnlineParty::Joined));
        if (!Sessions->JoinSession(0,PartyName,Selected) && Step==EStep::Join)
        { Fail(TEXT("Could not join. Refresh the game list.")); }
    }
    void Joined(FName Name,EOnJoinSessionCompleteResult::Type Result)
    {
        if (Step!=EStep::Join || Name!=PartyName) { return; }
        Detach();
        FString Route,Error;
        if (Result!=EOnJoinSessionCompleteResult::Success || !Player.IsValid() ||
            !Sessions->GetResolvedConnectString(PartyName,Route) || ChosenHost.IsEmpty() ||
            NativeWadOnline::RouteUser(Route)!=ChosenHost)
        { Fail(TEXT("This game is full, closed, or unavailable. Refresh the game list."));return; }
        Step=EStep::Playing;
        if (!NativeWadCoop::JoinOnline(*Player.Get(),Route,Hero,Class,Error)) { Fail(Error); }
    }
};

bool NativeWadOnline::Begin(ANativeWadPlayer& Player,bool bHost,const FString& Hero,int32 Class,FString& Error)
{
    auto* S=GetParty(Player);
    if (!S || !Enabled() || Player.GetNetMode()!=NM_Standalone || !Player.IsLocallyControlled()) { Error=TEXT("Leave the current game first.");return false; }
    if (!NativeWadCoop::ValidateName(Hero)) { Error=TEXT("Enter a valid character name.");return false; }
    Close(*S);
    bool Configured=false;
    GConfig->GetBool(TEXT("WadOnline"),TEXT("Configured"),Configured,GEngineIni);
#if WITH_DEV_AUTOMATION_TESTS
    if (TestBrowser)
    {
        if (!bHost && TestBrowser->bConfigured)
        {
            auto Browse=MakeShared<FWadOnlineParty>();
            Browse->Step=FWadOnlineParty::EStep::Browse;
            Browse->Rows=TestBrowser->Rows;
            S->Online=Browse;
            ++TestBrowser->Searches;
            return true;
        }
        Configured=false;
    }
#endif
    IOnlineSubsystem* OSS=Configured ? IOnlineSubsystem::Get() : nullptr;
    if (!OSS || OSS->GetSubsystemName()!=FName(TEXT("EOS")) || !OSS->GetIdentityInterface() ||
        !OSS->GetSessionInterface() || !ISocketSubsystem::Get(FName(TEXT("EOS"))))
    { Error=TEXT("Epic Online Services is unavailable. Check setup or use the LAN launcher."); return false; }
    if (OSS->GetSessionInterface()->GetNamedSession(PartyName))
    { Error=TEXT("Still leaving the previous party. Try again shortly.");return false; }
    S->Error.Reset();
    auto Party=MakeShared<FWadOnlineParty>();
    S->Online=Party;
    Party->Session=S;
    Party->Player=&Player;
    Party->Identity=OSS->GetIdentityInterface();
    Party->Sessions=OSS->GetSessionInterface();
    Party->bHost=bHost;
    Party->Hero=Hero;
    Party->Class=Class;
    Party->Start();
    return true;
}
void NativeWadOnline::Close(UNativeWadCoopSession& Session)
{
    auto Party=MoveTemp(Session.Online);
    if (Party) { Party->Stop(); }
}
void NativeWadOnline::Cancel(const UObject& Context)
{
    if (auto* S=GetParty(Context)) { Close(*S); }
}
void NativeWadOnline::Choose(const UObject& Context,int32 Index)
{
#if WITH_DEV_AUTOMATION_TESTS
    if (TestBrowser)
    {
        if (const auto* Rows=Games(Context); Rows && Rows->IsValidIndex(Index)) { TestBrowser->Selection=Index; }
        return;
    }
#endif
    if (auto* S=GetParty(Context); S && S->Online) { S->Online->Choose(Index); }
}
const TArray<FString>* NativeWadOnline::Games(const UObject& Context)
{
    if (auto* S=GetParty(Context); S && S->Online && S->Online->Step==FWadOnlineParty::EStep::Browse)
    { return &S->Online->Rows; }
    return nullptr;
}
FString NativeWadOnline::Status(const UObject& Context)
{
    auto* S=GetParty(Context);
    if (!S || !S->Online) { return {}; }
    auto& Party=*S->Online;
    using E=FWadOnlineParty::EStep;
    if (Party.Step!=E::Playing && Party.Step!=E::Browse && FPlatformTime::Seconds()>Party.Deadline)
    { Party.Fail(TEXT("Epic request timed out. Please try again."));return {}; }
    switch (Party.Step)
    {
    case E::Login: return TEXT("Sign in to Epic in your browser");
    case E::Search: return TEXT("Finding online games...");
    case E::Create: return TEXT("Creating your online game...");
    case E::Join: return TEXT("Joining the party...");
    default: return {};
    }
}
FString NativeWadOnline::Owner(const UNativeWadCoopSession& S)
{
    return S.Online && S.Online->bHost ? S.Online->LocalUser : FString();
}

bool NativeWadOnline::MemberKey(const UNativeWadCoopSession& S,ANativeWadPlayer& Guest,FGuid& Key)
{
    // Bind the hero to a verified transport peer in this lobby, never to a
    // client-supplied ID. This remains stable when the host changes IPs.
    if (!S.Online || !S.Online->bHost || !S.Online->Sessions) { return false; }
    const auto* Lobby=S.Online->Sessions->GetNamedSession(PartyName);
    auto* Controller=Guest.GetController<APlayerController>();
    auto* Connection=Controller ? Controller->GetNetConnection() : nullptr;
    if (!Lobby || !Connection || !Connection->GetRemoteAddr()) { return false; }
    const FString Remote=RouteUser(Connection->GetRemoteAddr()->ToString(true));
    if (Remote.IsEmpty() || Remote==S.Online->LocalUser) { return false; }
    for (const auto& Member:Lobby->SessionSettings.MemberSettings)
    {
        if (ProductUser(Member.Key->ToString())==Remote)
        { return FGuid::ParseExact(Remote,EGuidFormats::Digits,Key); }
    }
    return false;
}
