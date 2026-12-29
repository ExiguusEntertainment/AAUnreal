#include "NativeWadCoop.h"
#include "NativeWadPlayer.h"
#include "NativeWadOnline.h"
#include "NativeWadTown.h"
#include "NativeWadCheckpoint.h"
#include "NativeWadPersistenceRetry.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/NetDriver.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "UObject/Package.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"

namespace
{
    UNativeWadCoopSession* Session(const UObject* Context)
    {
        auto* World = Context ? Context->GetWorld() : nullptr;
        return World ? UGameInstance::GetSubsystem<UNativeWadCoopSession>(World->GetGameInstance()) : nullptr;
    }

    FString NameKey(const FString& Name)
    {
        FString Result;
        for (TCHAR C : Name.ToUpper()) { Result += FString::Printf(TEXT("%02X"),int32(C)); }
        return Result;
    }

    // Only this public world value belongs on the network travel URL.
    // The rest of the character payload stays on the owner channel.
    FString WorldClockOption(const FString& Map,const FString& PlayerOptions)
    {
        const FURL Values(nullptr,*(Map+TEXT("?")+PlayerOptions),TRAVEL_Absolute);
        const TCHAR* Hour=Values.GetOption(TEXT("WadHour="),nullptr);
        double Value=0.;
        if (Hour && LexTryParseString(Value,Hour) && FMath::IsFinite(Value))
        { return FString::Printf(TEXT("?WadHour=%.9f"),Value); }
        return {};
    }

    bool CanStart(ANativeWadPlayer& Player, const FString& Name, int32 ClassIndex, FString& Error)
    {
        if (Player.GetNetMode()!=NM_Standalone || !Player.IsLocallyControlled() || !Session(&Player))
        { Error=TEXT("Leave the current game first."); return false; }
        if (!NativeWadCoop::ValidateName(Name)) { Error=TEXT("Use a name of 1 to 29 letters or numbers."); return false; }
        if (ClassIndex<0 || ClassIndex>=UE_ARRAY_COUNT(NativeWadRules::CharacterClasses))
        { Error=TEXT("Choose a valid class."); return false; }
        Error.Reset();
        return true;
    }
}

bool NativeWadCoop::ValidateName(const FString& Name)
{
    if (Name.IsEmpty() || Name.Len()>29 || Name.TrimStartAndEnd()!=Name) { return false; }
    for (TCHAR C : Name)
    {
        if (C>127 || !(FChar::IsAlnum(C) || C==' ' || C=='-' || C=='_' || C=='\'')) { return false; }
    }
    return true;
}

bool NativeWadCoop::ValidateAddress(const FString& Address)
{
    FString HostName, Port;
    if (Address.IsEmpty() || Address.Len()>21) { return false; }
    if (Address.Split(TEXT(":"),&HostName,&Port))
    {
        if (Port.IsEmpty() || Port.Len()>5 || !Port.IsNumeric()) { return false; }
        const int32 Number=FCString::Atoi(*Port);
        if (Number<1 || Number>65535 || LexToString(Number)!=Port) { return false; }
    }
    else { HostName=Address; }
    if (HostName.Equals(TEXT("localhost"),ESearchCase::IgnoreCase)) { return true; }
    TArray<FString> Bytes;
    HostName.ParseIntoArray(Bytes,TEXT("."),false);
    if (Bytes.Num()!=4) { return false; }
    for (int32 I=0;I<4;++I)
    {
        const int32 Byte=FCString::Atoi(*Bytes[I]);
        if (Bytes[I].Len()>3 || Byte<0 || Byte>255 || LexToString(Byte)!=Bytes[I]
            || (I==0 && (Byte==0 || Byte>=224))) { return false; }
    }
    return true;
}

void UNativeWadCoopSession::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    if (GEngine)
    {
        GEngine->OnNetworkFailure().AddUObject(this,&UNativeWadCoopSession::Failure);
        GEngine->OnTravelFailure().AddUObject(this,&UNativeWadCoopSession::TravelFailure);
    }
}

void UNativeWadCoopSession::Deinitialize()
{
    bLeaving=true;
    NativeWadOnline::Close(*this);
    if (GEngine)
    {
        GEngine->OnNetworkFailure().RemoveAll(this);
        GEngine->OnTravelFailure().RemoveAll(this);
    }
    Super::Deinitialize();
}

void UNativeWadCoopSession::ClearLocal()
{
    if (auto* State = GetGameInstance()->GetSubsystem<UNativeWadTravelState>())
    {
        State->VisitedLevels.Reset();
        State->CompletedLevels.Reset();
        State->JournalPages.Reset();
        State->IdentifiedItemTypes.Reset();
        State->bItemIdentificationRecorded=false;
        State->PlayerNotes.Reset();
        State->Quest=FWadQuestProgress();
        State->QuestStartCheckpoint.Reset();
        State->ArrivingFromMap=0;
        State->TownGameplayRng=FWadGameplayRngState();
    }
    Started=0.;
    PreviousDilation.Reset();
    bDeparting=false;
    bConnecting=false;
    Leader.Reset();
    Resume=nullptr;
    Campaign=nullptr;
    ObjectiveHolder.Reset();
    Objective=0;
}

void UNativeWadCoopSession::Failure(UWorld* World,UNetDriver* Driver,ENetworkFailure::Type Type,const FString& Detail)
{
    if (World && World->GetGameInstance()!=GetGameInstance()) { return; }
    if (bLeaving || (Driver && Driver->IsServer() && Type!=ENetworkFailure::NetDriverListenFailure)) { return; }
    if (!bConnecting && Hero.IsEmpty()) { return; }
    if (Error.IsEmpty())
    {
        if (!bConnecting) { Error=TEXT("Connection to the host was lost."); }
        else if (Online) { Error=TEXT("Epic connection failed. Check your network and refresh the game list."); }
        else { Error=TEXT("Could not connect. Check the host address and port."); }
    }
    UE_LOG(LogTemp, Warning, TEXT("WAD network failure %d: %s"),int32(Type),*Detail);
    NativeWadOnline::Close(*this);
    ClearLocal();
    Hero.Reset();
}

void UNativeWadCoopSession::TravelFailure(UWorld* World,ETravelFailure::Type Type,const FString& Detail)
{
    if (World && World->GetGameInstance()!=GetGameInstance()) { return; }
    if (!bLeaving && (bConnecting || !Hero.IsEmpty()))
    {
        NativeWadOnline::Close(*this);
        Error=TEXT("Could not load the cooperative map.");
        UE_LOG(LogTemp, Warning, TEXT("WAD network travel failed %d: %s"),int32(Type),*Detail);
        bConnecting=bDeparting=false;
    }
}

FString NativeWadCoop::LastError(const UObject* Context)
{
    auto* S=Session(Context);
    if (!S) { return {}; }
    FString Result=MoveTemp(S->Error);
    S->Error.Reset();
    return Result;
}

bool NativeWadCoop::Host(ANativeWadPlayer& Player,const FString& Name,int32 ClassIndex,FString& Error)
{
    if (!CanStart(Player,Name,ClassIndex,Error)) { return false; }
    auto* S=Session(&Player);
    const FString OnlineOwner=NativeWadOnline::Owner(*S);
    if (S->Online && OnlineOwner.IsEmpty()) { Error=TEXT("Epic host identity unavailable."); return false; }
    const FString Slot=OnlineOwner.IsEmpty() ? TEXT("WadCoop_")+NameKey(Name)
        : TEXT("WadOnline_")+OnlineOwner+TEXT("_")+NameKey(Name);
    FString Map=NativeWadTown::Package;
    UNativeWadCoopSave* Campaign=nullptr;
    UNativeWadCheckpoint* Resume=nullptr;
    if (UGameplayStatics::DoesSaveGameExist(Slot,0))
    {
        Campaign=Cast<UNativeWadCoopSave>(UGameplayStatics::LoadGameFromSlot(Slot,0));
        if (Campaign && Campaign->Version==1 && Campaign->Leader.Equals(Name,ESearchCase::IgnoreCase))
        { Resume=Cast<UNativeWadCheckpoint>(UGameplayStatics::LoadGameFromMemory(Campaign->World)); }
        if (!Resume || !Resume->LevelPackage.StartsWith(TEXT("/Game/Maps/")) || !FPackageName::DoesPackageExist(Resume->LevelPackage))
        { Error=TEXT("This co-op save cannot be opened. Choose another name."); return false; }
        Map=Resume->LevelPackage;
    }
    else
    {
        Campaign=NewObject<UNativeWadCoopSave>();
        Campaign->Version=1;
        Campaign->Leader=Name;
    }
    S->ClearLocal();
    S->Campaign=Campaign;
    S->Resume=Resume;
    S->Slot=Slot;
    S->Hero=Campaign->Leader;
    S->HeroClass=ClassIndex;
    S->bLeaving=false;
    S->bConnecting=true;
    S->Error.Reset();
    FString Options=TEXT("listen?WadCoop");
    if (!S->Online) { Options+=TEXT("?bUseIPSockets"); }
    if (Resume) { Options+=WorldClockOption(Map,Resume->PlayerOptions); }
    UGameplayStatics::OpenLevel(&Player,FName(*Map),true,Options);
    return true;
}

bool NativeWadCoop::Join(ANativeWadPlayer& Player,const FString& Address,const FString& Name,int32 ClassIndex,FString& Error)
{
    if (!CanStart(Player,Name,ClassIndex,Error)) { return false; }
    auto* PC=Player.GetController<APlayerController>();
    if (!PC || !ValidateAddress(Address)) { Error=TEXT("Enter a host IPv4 address and optional port."); return false; }
    FString Endpoint=Address;
    if (Endpoint.StartsWith(TEXT("localhost"))) { Endpoint=TEXT("127.0.0.1")+Endpoint.Mid(9); }
    if (!Endpoint.Contains(TEXT(":"))) { Endpoint+=TEXT(":7777"); }
    // A local opaque reconnect key stays out of the travel URL, log and public player state.
    const FString File=FPaths::ProjectSavedDir()/TEXT("SaveGames")/
        (TEXT("WadPeer_")+NameKey(Endpoint)+TEXT("_")+NameKey(Name)+TEXT(".id"));
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(File),true);
    FGuid Key; FString Saved;
    if (FPaths::FileExists(File))
    {
        if (!FFileHelper::LoadFileToString(Saved,*File) || !FGuid::Parse(Saved,Key) || !Key.IsValid())
        { Error=TEXT("Could not read this hero's reconnect key."); return false; }
    }
    else
    {
        Key=FGuid::NewGuid();
        if (!FFileHelper::SaveStringToFile(Key.ToString(),*File))
        { Error=TEXT("Cannot store a reconnect key."); return false; }
    }
    auto* S=Session(&Player);
    S->ClearLocal();
    S->Hero=Name;
    S->HeroClass=ClassIndex;
    S->ClientKey=Key;
    S->bConnecting=true;
    S->bLeaving=false;
    S->Error.Reset();
    PC->ClientTravel(Endpoint,TRAVEL_Absolute);
    return true;
}

bool NativeWadCoop::JoinOnline(ANativeWadPlayer& Player,const FString& Route,const FString& Name,int32 ClassIndex,FString& Error)
{
    if (!CanStart(Player,Name,ClassIndex,Error)) { return false; }
    auto* S=Session(&Player);
    auto* PC=Player.GetController<APlayerController>();
    if (!PC || !S->Online || NativeWadOnline::RouteUser(Route).IsEmpty())
    { Error=TEXT("No valid Epic connection for this party."); return false; }
    S->ClearLocal();
    S->Hero=Name;
    S->HeroClass=ClassIndex;
    // The host derives the character owner from the authenticated EOS socket.
    S->ClientKey.Invalidate();
    S->bConnecting=true;
    S->bLeaving=false;
    S->Error.Reset();
    PC->ClientTravel(Route,TRAVEL_Absolute);
    return true;
}

void NativeWadCoop::Leave(ANativeWadPlayer& Player)
{
    auto* S=Session(&Player);
    if (!S || !Player.IsLocallyControlled() || S->bLeaving) { return; }
    if (Player.GetNetMode()==NM_ListenServer && !Save(Player))
    { Player.ShowInteractionMessage(TEXT("Cannot save here. Try again on safe ground.")); return; }
    S->bLeaving=true;
    NativeWadOnline::Close(*S);
    S->ClearLocal();
    S->Hero.Reset();
    UGameplayStatics::OpenLevel(&Player,FName(NativeWadTown::Package),true,TEXT("WadSkipTitle"));
}

UNativeWadTravelState* NativeWadCoop::State(const ANativeWadPlayer& Player) { return Player.GetCoopState(); }

UNativeWadTravelState* ANativeWadPlayer::GetCoopState() const
{
    if (GuestState) { return GuestState; }
    return UGameInstance::GetSubsystem<UNativeWadTravelState>(GetGameInstance());
}

UNativeWadCheckpoint* NativeWadCoop::PendingSave(const ANativeWadPlayer& Player)
{
    auto* S=Session(&Player);
    return S && Player.IsLocallyControlled() && Player.GetNetMode()==NM_ListenServer ? S->Resume.Get() : nullptr;
}

bool NativeWadCoop::Save(const ANativeWadPlayer& Player)
{
    auto* S=Session(&Player);
    return S && S->Leader.IsValid() && Player.HasAuthority() && S->Leader->SaveCoopCampaign();
}

bool ANativeWadPlayer::SaveCoopCampaign() const
{
    auto* S=Session(this);
    if (!S || !S->Campaign || S->Leader.Get()!=this || !bCoopReady || S->bDeparting || S->Slot.IsEmpty()) { return false; }
    UNativeWadCheckpoint* WorldSave=CaptureWadCheckpoint();
    if (!WorldSave) { return false; }
    for (TActorIterator<ANativeWadPlayer> It(GetWorld());It;++It) { It->RememberCoopMember(false); }
    TArray<uint8> Bytes;
    if (!UGameplayStatics::SaveGameToMemory(WorldSave,Bytes)) { return false; }
    S->Campaign->World=MoveTemp(Bytes);
    const bool Ok=NativeWadPersistenceRetry::SaveGame(S->Campaign,S->Slot);
    UE_LOG(LogTemp,Display,TEXT("WAD COOP checkpoint %s members=%d map=%s"),Ok?TEXT("saved"):TEXT("failed"),
        S->Campaign->Members.Num(),*WorldSave->LevelPackage);
    return Ok;
}

void ANativeWadPlayer::RememberCoopMember(bool bTravelling)
{
    auto* S=Session(this);
    if (!S || !S->Campaign || (!GuestState && !bTravelling) || !bCoopReady || !HasAuthority()) { return; }
    auto& Member=S->Campaign->Members.FindOrAdd(CharacterName.ToUpper());
    Member.Key=CoopKey;
    Member.State=CaptureCoopState(true);
    Member.Position=GetActorLocation();
    Member.Rotation=GetControlRotation();
    // As in OpenLevelBySoftObjectPtr, a new map starts a fresh needs
    // interval. A save/reconnect on this map retains the partial interval.
    Member.NeedsTime=bTravelling?0.:NeedsTime;
    if (bTravelling)
    {
        UE_LOG(LogTemp,Display,TEXT("WAD COOP departing %s HP=%d XP=%d needs=%.3f"),*CharacterName,Health,Experience,NeedsTime);
    }
    Member.Map=GetWorld()->GetOutermost()->GetName();
    Member.bTravelling=bTravelling;
}

void ANativeWadPlayer::UnPossessed()
{
    if (HasAuthority() && GuestState && bCoopReady && GetWorld() && !GetWorld()->bIsTearingDown && !IsEngineExitRequested())
    {
        if (auto* S=Session(this); S && !S->bDeparting && !S->bLeaving && S->Campaign)
        {
            RememberCoopMember(false);
            const FString Left=CharacterName+TEXT(" left the party.");
            for (TActorIterator<ANativeWadPlayer> It(GetWorld());It;++It)
            {
                if (*It!=this && It->bCoopReady) { It->ShowInteractionMessage(Left); }
            }
            UE_LOG(LogTemp,Display,TEXT("WAD COOP disconnected %s"),*CharacterName);
        }
        bCoopReady=false;
    }
    Super::UnPossessed();
}

void NativeWadCoop::BeforeReturn(ANativeWadPlayer& Player)
{
    auto* S=Session(&Player);
    if (!S || !S->Campaign) { return; }
    S->Objective=0;
    S->ObjectiveHolder.Reset();
    const auto* Data=LoadObject<UNativeWadTownData>(nullptr,TEXT("/Game/Maps/WadTown_Assets/Town/TownData.TownData"));
    auto* Shared=Player.GetGameInstance()->GetSubsystem<UNativeWadTravelState>();
    if (!Data || !Data->Quests.IsValidIndex(Shared->Quest.Active)) { return; }
    const auto& Quest=Data->Quests[Shared->Quest.Active];
    if (Quest.QuestItem==0 || !S->Leader.IsValid() || S->Leader->GetItemCount(Quest.QuestItem)>0) { return; }
    for (TActorIterator<ANativeWadPlayer> It(Player.GetWorld()); It; ++It)
    {
        if (!It->IsCoopParticipant() || It->GetItemCount(Quest.QuestItem)<1) { continue; }
        if (!Quest.bKeepItem && !It->ConsumeItem(Quest.QuestItem)) { continue; }
        S->Objective=Quest.QuestItem;
        S->ObjectiveHolder=It->GetCharacterName();
        break;
    }
}

bool NativeWadCoop::CompleteQuest(ANativeWadPlayer& Player,int32 Item,bool bKeep)
{
    if (Item==0) { return true; }
    if (Player.GetItemCount(Item)>0) { return bKeep || Player.ConsumeItem(Item); }
    auto* S=Session(&Player);
    if (!S || !S->Campaign || S->Objective!=Item || S->ObjectiveHolder.IsEmpty()) { return false; }
    S->Objective=0;
    S->ObjectiveHolder.Reset();
    return true;
}

void NativeWadCoop::AwardParty(ANativeWadPlayer& Player,int32 Gold,int32 XP)
{
    auto* S=Session(&Player);
    if (!S || !S->Campaign || S->Leader.Get()!=&Player) { return; }
    for (auto& Pair : S->Campaign->Members)
    {
        auto& Member=Pair.Value;
        if (!Member.bTravelling) { continue; }
        Member.PendingGold+=Gold;
        Member.PendingXP+=XP;
        Member.bTravelling=false;
    }
    for (TActorIterator<ANativeWadPlayer> It(Player.GetWorld());It;++It)
    {
        if (!It->IsCoopParticipant() || *It==&Player) { continue; }
        if (auto* Entry=S->Campaign->Members.Find(It->GetCharacterName().ToUpper()))
        {
            It->CoopQuestReward(Entry->PendingGold,Entry->PendingXP);
            Entry->PendingGold=Entry->PendingXP=0;
        }
    }
}

void ANativeWadPlayer::CoopQuestReward(int32 Gold,int32 XP)
{
    if (!GuestState || !HasAuthority()) { return; }
    GuestState->Quest.SetWalletCopper(GuestState->Quest.GetWalletCopper()+int64(Gold)*100);
    if (XP>0) { AwardExperience(XP); }
    if (Gold || XP) { ShowInteractionMessage(FString::Printf(TEXT("Quest reward: %d gold and %d experience."),Gold,XP)); }
}

bool NativeWadCoop::Travel(ANativeWadPlayer& Player,const FString& Package)
{
    auto* S=Session(&Player);
    if (!S || !S->Campaign || !S->Leader.IsValid() || !Player.HasAuthority() || S->bDeparting ||
        !Player.IsCoopParticipant() || !Package.StartsWith(TEXT("/Game/Maps/")) || !FPackageName::DoesPackageExist(Package)) { return false; }
    auto* World=Player.GetWorld();
    if (!World || !World->NextURL.IsEmpty()) { return false; }
    const FString Hour=WorldClockOption(Package,S->Leader->CaptureCoopState(true).Options);
    const FString Transport=S->Online ? TEXT("") : TEXT("?bUseIPSockets");
    if (!World->ServerTravel(Package+TEXT("?listen?WadCoop")+Transport+Hour,false)) { return false; }
    if (Package==NativeWadTown::Package) { BeforeReturn(Player); }
    for (auto& Pair : S->Campaign->Members) { Pair.Value.bTravelling=false; }
    for (TActorIterator<ANativeWadPlayer> It(World); It; ++It) { It->RememberCoopMember(true); }
    S->bDeparting=true;
    UE_LOG(LogTemp,Display,TEXT("WAD COOP travel %s participants=%d"),*Package,World->GetNumPlayerControllers());
    return true;
}

// Avoid free regeneration, lethal hits and advancing scripts for the first
// peer through a map load. This is a bounded barrier, not a dependency on
// a dropped client. New arrivals never hold up an active game.
void NativeWadCoop::IgnorePartyForInteraction(UWorld* World, FCollisionQueryParams& Query)
{
    if (!World || World->GetNetMode()==NM_Standalone) { return; }
    for (TActorIterator<ANativeWadPlayer> It(World); It; ++It)
    {
        Query.AddIgnoredActor(*It);
    }
}

bool NativeWadCoop::WaitingForParty(const UWorld* World)
{
    if (!World || World->GetNetMode()!=NM_ListenServer) { return false; }
    auto* S=Session(World);
    if (!S || !S->Campaign || S->Started<=0.) { return false; }
    if (FPlatformTime::Seconds()-S->Started<15.)
    {
        for (const auto& Pair:S->Campaign->Members)
        { if (Pair.Value.bTravelling) { return true; } }
    }
    if (S->PreviousDilation.IsSet())
    {
        World->GetWorldSettings()->SetTimeDilation(*S->PreviousDilation);
        World->GetWorldSettings()->ForceNetUpdate();
        if (FPlatformTime::Seconds()-S->Started>=15.)
        { UE_LOG(LogTemp,Warning,TEXT("WAD COOP arrival timeout: continuing with connected members")); }
        S->PreviousDilation.Reset();
        if (S->Leader.IsValid()) { S->Leader->ShowInteractionMessage(TEXT("Adventure begins.")); }
        UE_LOG(LogTemp,Display,TEXT("WAD COOP party arrival barrier released at %.3f"),World->GetTimeSeconds());
    }
    S->Started=0.;
    return false;
}
