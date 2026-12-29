#include "NativeWadPlayer.h"
#include "NativeWadCoop.h"
#include "NativeWadOnline.h"
#include "NativeWadCheckpoint.h"
#include "NativeWadTown.h"
#include "NativeWadHudData.h"
#include "NativeWadLevel.h"
#include "NativeWadInterface.h"
#include "NativeWadCom.h"
#include "NativeWadSpellFeedback.h"
#include "NativeWadArt.h"
#include "NativeWadCharacters.h"
#include "NativeWadCharacterMiniature.h"
#include "Components/BillboardComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/GameSession.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/WorldSettings.h"
#include "GameFramework/GameModeBase.h"
#include "Engine/GameInstance.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "UObject/Package.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"
#include "Kismet/GameplayStatics.h"

namespace
{
    const UNativeWadTownData* BodyCatalog()
    {
        static TStrongObjectPtr<UNativeWadTownData> Data(LoadObject<UNativeWadTownData>(nullptr,
            TEXT("/Game/Maps/WadTown_Assets/Town/TownData.TownData")));
        return Data.Get();
    }
}

void ANativeWadPlayer::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ANativeWadPlayer,bCoopReady);
    DOREPLIFETIME(ANativeWadPlayer,CoopLabel);
    DOREPLIFETIME(ANativeWadPlayer,CoopParts);
}

FWadCoopOwnerState ANativeWadPlayer::CaptureCoopState(bool bForSave) const
{
    FWadCoopOwnerState Result;
    Result.Options=MakeTravelOptions(!bForSave);
    Result.Runes=Runes;
    Result.Identified=IdentifiedItemTypes.Array();
    Result.Identified.Sort();
    const auto* Personal=GetCoopState();
    Result.Wallet=Personal->Quest.GetWalletCopper();
    Result.Bank=Personal->Quest.BankCopper;
    Personal->JournalPages.GetKeys(Result.Pages);
    Result.Pages.Sort();
    Result.Notes=Personal->PlayerNotes;
    const auto& Shared=GetGameInstance()->GetSubsystem<UNativeWadTravelState>()->Quest;
    Result.Active=Shared.Active;
    Result.Selected=Shared.Selected;
    Result.Tier=Shared.ShopTier;
    if (GuestState && !bForSave && IsInWadTown())
    {
        Result.ResultQuest=Personal->Quest.ResultQuest;
        Result.bSucceeded=Personal->Quest.bSucceeded;
    }
    for (const auto& Pair:Shared.ResumeMaps) { Result.Resume.Add(Pair.Key); Result.Resume.Add(Pair.Value); }
    return Result;
}

void ANativeWadPlayer::ApplyCoopState(const FWadCoopOwnerState& State,bool bForSave)
{
    const int32 Page=BagPage;
    const FURL URL(nullptr,*(GetWorld()->URL.Map+TEXT("?")+State.Options),TRAVEL_Absolute);
    CarriedItems.Reset();
    CarriedObjectData=FWadCarriedObjectState();
    bCarriedObjectDataInitialized=false;
    bCarriedObjectDataValid=true;
    const int32 OldHealth=Health;
    ReadTravelOptions(URL,!bForSave);
    if (bReceivedCoopState && Health<OldHealth) { DamageView.NotifyHit(OldHealth,Health); }
    if (!bForSave && bReceivedCoopState) { BagPage=FMath::Clamp(Page,0,GetBagLayout().PageCount()-1); }
    Runes=State.Runes;
    TSet<int32> Types;
    for (int32 Type:State.Identified) { Types.Add(Type); }
    RestoreItemIdentification(Types,true);
    auto* Personal=GetCoopState();
    Personal->Quest.SetWalletCopper(State.Wallet);
    Personal->Quest.BankCopper=State.Bank;
    if (bForSave || !bReceivedCoopState) { Personal->PlayerNotes=LastCoopNotes=State.Notes; }
    if (const auto* Data=UNativeWadHudData::LoadCatalog())
    {
        Personal->JournalPages.Reset();
        for (int32 Id:State.Pages)
        {
            if (UTexture2D* Texture=Data->JournalPageCatalog.FindRef(Id)) { Personal->JournalPages.Add(Id,Texture); }
        }
    }
    if (!HasAuthority() && NativeLevel.IsValid()) { NativeLevel->ApplyCoopJournalPages(*Personal); }
    // Only the server's world owns the campaign. Loading a hero cannot roll it back.
    if (!HasAuthority())
    {
        auto& Q=Personal->Quest;
        Q.Active=State.Active;
        Q.Selected=State.Selected;
        Q.ShopTier=State.Tier;
        if (!bReceivedCoopState)
        {
            // Each reader owns their page and dismissal. A new balance or
            // equipment update must never reopen a dismissed result.
            Q.ResultQuest=State.ResultQuest;
            Q.bSucceeded=State.bSucceeded;
            Q.bShowResult=IsInWadTown() && Q.ResultQuest!=INDEX_NONE;
        }
        Q.ResumeMaps.Reset();
        for (int32 I=1;I<State.Resume.Num();I+=2) { Q.ResumeMaps.Add(State.Resume[I-1],State.Resume[I]); }
    }
}

void ANativeWadPlayer::ClientCoopState_Implementation(const FWadCoopOwnerState& State)
{
    ApplyCoopState(State,false);
    if (!bReceivedCoopState)
    {
        UE_LOG(LogTemp,Display,TEXT("WAD COOP owner ready %s class=%d items=%d"),*CharacterName,CharacterClass,CarriedItems.Num());
        GetGameInstance()->GetSubsystem<UNativeWadCoopSession>()->bConnecting=false;
        GetCharacterMovement()->SetComponentTickEnabled(true);
    }
    bReceivedCoopState=true;
}

void ANativeWadPlayer::ServerCoopJoin_Implementation(const FString& Name,int32 ClassIndex,FGuid Key)
{
    if (IsLocallyControlled() || bCoopReady || !GetController() || bSentHello) { return; }
    bSentHello=true;
    auto* S=GetGameInstance()->GetSubsystem<UNativeWadCoopSession>();
    if (S->Online && !NativeWadOnline::MemberKey(*S,*this,Key))
    { ClientCoopReject(TEXT("Join this party through the Epic game list.")); return; }
    if (!S->Campaign || !S->Leader.IsValid() || S->bDeparting || !NativeWadCoop::ValidateName(Name) ||
        !Key.IsValid() || ClassIndex<0 || ClassIndex>=UE_ARRAY_COUNT(NativeWadRules::CharacterClasses))
    { ClientCoopReject(TEXT("Host unavailable or invalid character.")); return; }
    const auto* Stored=S->Campaign->Members.Find(Name.ToUpper());
    if ((Stored && Stored->Key!=Key) || Name.Equals(S->Hero,ESearchCase::IgnoreCase))
    { ClientCoopReject(TEXT("Name already reserved. Choose another name.")); return; }
    int32 Active=0;
    for (TActorIterator<ANativeWadPlayer> It(GetWorld());It;++It)
    {
        if (!It->bCoopReady) { continue; }
        if (Name.Equals(It->CoopLabel,ESearchCase::IgnoreCase))
        { ClientCoopReject(TEXT("That character is already playing.")); return; }
        ++Active;
    }
    if (Active>=4 || (!Stored && S->Campaign->Members.Num()>=32))
    { ClientCoopReject(TEXT("This party is full.")); return; }
    RegisterCoopHero(Name,ClassIndex,Key);
}

void ANativeWadPlayer::ClientCoopReject_Implementation(const FString& Reason)
{
    UE_LOG(LogTemp,Display,TEXT("WAD COOP join refused: %s"),*Reason);
    GetGameInstance()->GetSubsystem<UNativeWadCoopSession>()->Error=Reason;
    NativeWadCoop::Leave(*this);
}

void ANativeWadPlayer::RegisterCoopHero(const FString& Name,int32 ClassIndex,const FGuid& Key)
{
    auto* S=GetGameInstance()->GetSubsystem<UNativeWadCoopSession>();
    const bool bHost=IsLocallyControlled();
    if (bHost)
    {
        S->Leader=this;
        S->bDeparting=S->bConnecting=false;
    }
    else
    {
        GuestState=NewObject<UNativeWadTravelState>(GetGameInstance());
        CoopKey=Key;
    }
    auto* Entry=S->Campaign->Members.Find(Name.ToUpper());
    const bool bAnnounce=!bHost && (!Entry || !Entry->bTravelling);
    if (bHost && S->Resume)
    {
        RestoreWadCheckpoint();
        S->Resume=nullptr;
        if (!bWadCharacterCreated || !CharacterName.Equals(Name,ESearchCase::IgnoreCase))
        {
            S->Error=TEXT("Could not restore the party save.");
            S->Campaign=nullptr;
            S->Hero.Reset();
            UGameplayStatics::OpenLevel(this,FName(NativeWadTown::Package),true,TEXT("WadSkipTitle"));
            return;
        }
    }
    else if (Entry)
    {
        ApplyCoopState(Entry->State,true);
        NeedsTime=Entry->Map==GetWorld()->GetOutermost()->GetName()?Entry->NeedsTime:0.;
        UE_LOG(LogTemp,Display,TEXT("WAD COOP arriving %s HP=%d XP=%d needs=%.3f"),*Name,Health,Experience,NeedsTime);
        if (bHost)
        {
            if (NativeLevel.IsValid() && TravelHour.IsSet()) { NativeLevel->SetTimeOfDayHours(*TravelHour); }
            RestoreVisitedLevel();
        }
        else if (!Entry->bTravelling && !IsInWadTown() && Entry->Map==GetWorld()->GetOutermost()->GetName() &&
            TeleportTo(Entry->Position,Entry->Rotation))
        { GetController()->SetControlRotation(Entry->Rotation); }
    }
    else
    {
        TGuardValue<bool> Creating(bCreatingCoopCharacter,true);
        if (!ChooseWadClass(ClassIndex))
        {
            if (!bHost) { ClientCoopReject(TEXT("Could not create that character.")); }
            UE_LOG(LogTemp,Error,TEXT("WAD COOP character creation failed"));
            return;
        }
    }
    if (!bHost && NativeLevel.IsValid() && (!Entry || Entry->bTravelling || Entry->Map!=GetWorld()->GetOutermost()->GetName()))
    {
        // The original maps usually have a single player start. Pick an
        // adjacent reachable standing spot, falling back to that same start
        // in narrow passages. Party capsules never cage another player.
        const FVector Base=GetActorLocation();
        const auto* Capsule=GetCapsuleComponent();
        FCollisionQueryParams IgnoreSelf(SCENE_QUERY_STAT(WadPartySpawn),false,this);
        const FCollisionResponseParams Responses(Capsule->GetCollisionResponseToChannels());
        for (double Offset:{90.,-90.,180.,45.,-45.,0.})
        {
            FVector Goal=Base+FRotator(0,GetActorRotation().Yaw+Offset,0).Vector()*32.;
            const int32 Sector=NativeLevel->FindWadSector(FVector2D(Goal));
            FVector2D Heights;
            if (!NativeLevel->GetSectorSurfaceHeights(Sector,Heights) || NativeLevel->FindLevelLinkAt(FVector2D(Goal))!=INDEX_NONE) { continue; }
            Goal.Z=NativeLevel->GetActorLocation().Z+NativeLevel->GetWalkingHeight(Sector)+CapsuleHalfHeight+2.;
            if (FMath::Abs(Goal.Z-Base.Z)>6. || Goal.Z+CapsuleHalfHeight>NativeLevel->GetActorLocation().Z+Heights.Y) { continue; }
            bool Free=true;
            for (TActorIterator<ANativeWadPlayer> It(GetWorld());It;++It)
            {
                if (*It!=this && It->bCoopReady && FVector::Dist2D(It->GetActorLocation(),Goal)<25.) { Free=false;break; }
            }
            if (Free && !GetWorld()->SweepTestByChannel(Base,Goal,FQuat::Identity,Capsule->GetCollisionObjectType(),
                Capsule->GetCollisionShape(),IgnoreSelf,Responses) && TeleportTo(Goal,GetActorRotation(),false,true))
            { ReviveTransform=GetActorTransform(); break; }
        }
    }
    // Include newly created late joiners and a host loading a dungeon save.
    if (NativeLevel.IsValid()) { NativeLevel->ApplyCoopJournalPages(*GetCoopState()); }
    CharacterName=Name;
    CharacterSlot=INDEX_NONE;
    CoopLabel=CharacterName;
    bCoopReady=true;
    if (IsInWadTown() || IsDefeated()) { GetCharacterMovement()->DisableMovement(); }
    else { GetCharacterMovement()->SetMovementMode(MOVE_Falling); }
    TickItemStatuses(0.f);
    if (bHost)
    {
        S->Campaign->Members.Remove(Name.ToUpper());
        S->Started=IsInWadTown()?0.:FPlatformTime::Seconds();
        if (NativeWadCoop::WaitingForParty(GetWorld()))
        {
            // Keep the engine's game-time timers in step with the held
            // sector/creature simulation. Login and the timeout use real time.
            auto* Settings=GetWorld()->GetWorldSettings();
            S->PreviousDilation=Settings->TimeDilation;
            Settings->SetTimeDilation(0.f);
            ShowInteractionMessage(TEXT("Waiting for the party..."));
        }
        if (IsInWadTown())
        {
            CompleteTownArrival();
            SaveCoopCampaign();
        }
    }
    else
    {
        const auto& Shared=GetGameInstance()->GetSubsystem<UNativeWadTravelState>()->Quest;
        GuestState->Quest.ShopTier=Shared.ShopTier;
        if (Entry)
        {
            // AwardParty clears the travel bit on success. A failed outing
            // has no pending award and still carries its travel bit.
            if (IsInWadTown() && Entry->State.Active==Shared.ResultQuest &&
                (Entry->bTravelling || Entry->PendingGold>0 || Entry->PendingXP>0))
            {
                GuestState->Quest.ResultQuest=Shared.ResultQuest;
                GuestState->Quest.bSucceeded=Shared.bSucceeded;
            }
            CoopQuestReward(Entry->PendingGold,Entry->PendingXP);
            Entry->PendingGold=Entry->PendingXP=0;
        }
        RememberCoopMember(false);
    }
    if (bAnnounce)
    {
        const FString Joined=Name+TEXT(" joined the party.");
        for (TActorIterator<ANativeWadPlayer> It(GetWorld());It;++It)
        {
            if (It->bCoopReady && *It!=this) { It->ShowInteractionMessage(Joined); }
        }
    }
    ForceNetUpdate();
    UE_LOG(LogTemp,Display,TEXT("WAD COOP %s ready %s class=%d items=%d"),bHost?TEXT("host"):TEXT("guest"),*Name,CharacterClass,CarriedItems.Num());
}

void ANativeWadPlayer::TickCoop()
{
    auto* S=GetGameInstance()->GetSubsystem<UNativeWadCoopSession>();
    // The session spans maps. Only the new listen pawn may end the
    // departing phase, once the previous world's pawn has gone away.
    if (S->bLeaving || (S->bDeparting && (bCoopReady || !HasAuthority() || !IsLocallyControlled()))) { return; }
    const double Now=GetWorld()->GetTimeSeconds();
    if (HasAuthority())
    {
        // UE schedules normal replication with the world's dilated game
        // clock. A second connection can miss the first GameState update
        // (including BeginPlay) and then wait for the whole arrival timeout.
        // Refresh just the channels needed to initialize all local pawns.
        if (S->Started>0. && IsLocallyControlled() && GFrameCounter%4==0)
        {
            auto* W=GetWorld();
            if (auto* Shared=W->GetGameState()) { Shared->ForceNetUpdate(); }
            W->GetWorldSettings()->ForceNetUpdate();
            for (auto It=W->GetPlayerControllerIterator();It;++It)
            {
                if (auto* PC=It->Get())
                {
                    PC->ForceNetUpdate();
                    if (auto* Info=PC->GetPlayerState<APlayerState>()) { Info->ForceNetUpdate(); }
                    if (APawn* Pawn=PC->GetPawn()) { Pawn->ForceNetUpdate(); }
                }
            }
        }
        if (!bCoopReady && GetController())
        {
            if (IsLocallyControlled() && S->Campaign) { RegisterCoopHero(S->Hero,S->HeroClass,{}); }
            else if (GetGameTimeSinceCreation()>30.f)
            {
                if (auto* Mode=GetWorld()->GetAuthGameMode(); Mode && Mode->GameSession)
                { Mode->GameSession->KickPlayer(GetController<APlayerController>(),FText::FromString(TEXT("Character login timed out."))); }
            }
        }
        if (!bCoopReady || Now<NextCoopSync) { return; }
        NextCoopSync=Now+0.12;
        if (!IsInWadTown())
        {
            if (const auto* Data=BodyCatalog())
            {
                FNativeWadCharacterPreview Preview;
                Preview.CarriedItems=CarriedItems;
                Preview.ReadySlot=ReadySlot;
                Preview.WornSlots.Append(WornSlots,UE_ARRAY_COUNT(WornSlots));
                CoopParts=NativeWadCharacterMiniature::ResolveParts(*Data,Preview);
            }
        }
        if (GuestState)
        {
            auto Current=CaptureCoopState();
            GuestState->Quest.ShopTier=Current.Tier;
            if (!(Current==LastCoopState))
            {
                ClientCoopState(Current);
                LastCoopState=MoveTemp(Current);
            }
        }
    }
    else if (IsLocallyControlled() && !bSentHello && !S->Hero.IsEmpty())
    {
        GetCharacterMovement()->SetComponentTickEnabled(false);
        bSentHello=true;
        ServerCoopJoin(S->Hero,S->HeroClass,S->ClientKey);
    }
    UpdateCoopAvatar();
}

void ANativeWadPlayer::UpdateCoopAvatar()
{
    if (IsLocallyControlled() || !bCoopReady || IsInWadTown() || CoopParts==DrawnCoopParts) { return; }
    const auto* Data=BodyCatalog();
    if (!Data) { return; }
    for (UBillboardComponent* Part:CoopSprites) { if (Part) { Part->DestroyComponent(); } }
    CoopSprites.Reset();
    DrawnCoopParts=CoopParts;
    for (int32 Id:CoopParts)
    {
        UTexture2D* Texture=Data->Pictures.FindRef(NativeWadCharacterMiniature::PictureKey(Id));
        const auto* Source=Texture?NativeWadArt::GetSource(*Texture):nullptr;
        if (!Source) { continue; }
        const auto Size=Source->OriginalSize;
        auto* Part=NewObject<UBillboardComponent>(this);
        Part->SetupAttachment(GetRootComponent());
        Part->SetHiddenInGame(false);
        Part->SetOwnerNoSee(true);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetSprite(Texture);
        Part->SetWorldScale3D(FVector(2.0*Size.Y/FMath::Max(1,Texture->GetSizeY())));
        Part->SetRelativeLocation(FVector(0,0,Size.Y*0.5-GetCapsuleComponent()->GetScaledCapsuleHalfHeight()));
        Part->SetTranslucentSortPriority(CoopSprites.Num());
        Part->RegisterComponent();
        CoopSprites.Add(Part);
    }
}

bool ANativeWadPlayer::AllowCoopCommand()
{
    const auto* S=GetGameInstance()->GetSubsystem<UNativeWadCoopSession>();
    if (!HasAuthority() || !bCoopReady || !GetController() || !S->Campaign || S->bDeparting || S->bLeaving) { return false; }
    if (NativeWadCoop::WaitingForParty(GetWorld())) { return false; }
    const double Now=GetWorld()->GetRealTimeSeconds();
    if (Now-CoopWindow>=1.) { CoopWindow=Now; CoopCommands=0; }
    return ++CoopCommands<=48;
}

void ANativeWadPlayer::ServerCoopAction_Implementation(EWadCoopCommand Command,int32 Value)
{
    if (!GuestState || !AllowCoopCommand()) { return; }
    if (IsDefeated())
    {
        if (Command==EWadCoopCommand::Revive && !IsInWadTown()) { JumpOrRevive(); }
        return;
    }
    const double Now=GetWorld()->GetTimeSeconds();
    switch (Command)
    {
    case EWadCoopCommand::Use:
        if (!IsInWadTown() && Now>=NextCoopUse) { NextCoopUse=Now+0.08; Use(); }
        break;
    case EWadCoopCommand::Attack: if (!IsInWadTown()) { UseReadyHand(); } break;
    case EWadCoopCommand::Rune: if (Value>=1 && Value<=9) { EnterRune(Value); } break;
    case EWadCoopCommand::Clear: RuneBackspace(); break;
    case EWadCoopCommand::Cast:
        if (Now>=NextCoopCast) { NextCoopCast=Now+0.15; CastRejuvenate(); }
        break;
    default: break;
    }
}

void ANativeWadPlayer::ClientCoopMessage_Implementation(const FString& Text) { ShowInteractionMessage(Text); }
void ANativeWadPlayer::SyncCoopNotes(const FString& Notes)
{
    if (HasAuthority() || !bReceivedCoopState || Notes==LastCoopNotes || Notes.Len()>8192) { return; }
    LastCoopNotes=Notes;
    ServerCoopNotes(Notes);
}

void ANativeWadPlayer::ServerCoopNotes_Implementation(const FString& Notes)
{
    if (GuestState && Notes.Len()<=8192 && AllowCoopCommand()) { GuestState->PlayerNotes=Notes; }
}

void NativeWadCoop::Chat(ANativeWadPlayer& Player,const FString& Text,int32 Phrase) { Player.SendCoopChat(Text,Phrase); }
void ANativeWadPlayer::SendCoopChat(const FString& Text,int32 Phrase)
{
    if (!IsLocallyControlled() || !bCoopReady) { return; }
    if (Text.Equals(TEXT("/party"),ESearchCase::IgnoreCase))
    {
        TArray<FString> Members;
        for (TActorIterator<ANativeWadPlayer> It(GetWorld());It;++It)
        { if (It->bCoopReady) { Members.Add(It->CoopLabel); } }
        Members.Sort();
        ShowInteractionMessage(FString::Join(Members,TEXT(", ")));
        return;
    }
    ServerCoopSay(Text.Left(128),Phrase);
}
void ANativeWadPlayer::ServerCoopSay_Implementation(const FString& Text,int32 Phrase)
{
    if (!AllowCoopCommand() || Text.Len()>128 || NextCoopChat>GetWorld()->GetRealTimeSeconds()) { return; }
    int32 Voice=0;
    FString Message=Text.TrimStartAndEnd();
    if (Message.IsEmpty())
    {
        const auto Lines=NativeWadCom::ForClass(CharacterClass);
        if (!Lines.IsValidIndex(Phrase)) { return; }
        Message=Lines[Phrase].Caption;
        Voice=Lines[Phrase].Sound;
    }
    else
    {
        for (TCHAR C:Message) { if (C<32 || C>126) { return; } }
    }
    NextCoopChat=GetWorld()->GetRealTimeSeconds()+0.5;
    MulticastCoopSay(CoopLabel,Message,Voice);
}

void ANativeWadPlayer::MulticastCoopSay_Implementation(const FString& Label,const FString& Text,int32 Voice)
{
    if (auto* Local=Cast<ANativeWadPlayer>(UGameplayStatics::GetPlayerPawn(this,0)))
    {
        Local->ShowInteractionMessage(Label+TEXT(": ")+Text);
        if (Voice>0) { NativeWadInterface::PlaySaying(*GetWorld(),Voice); }
    }
}

void ANativeWadPlayer::AddWadColorFlash(FIntVector RGB)
{
    if (HasAuthority() && GuestState && bCoopReady) { ClientCoopFlash(RGB); }
    else { ColorFlash.AddGlobalRGB(RGB); }
}

void ANativeWadPlayer::NotifyWadRuneEntry(bool Accepted)
{
    if (HasAuthority() && GuestState && bCoopReady) { ClientCoopRune(Accepted); }
    else { ManaFeedback.Notify(Accepted); }
}

void ANativeWadPlayer::ClientCoopFlash_Implementation(FIntVector RGB) { ColorFlash.AddGlobalRGB(RGB); }
void ANativeWadPlayer::ClientCoopRune_Implementation(bool bAccepted) { ManaFeedback.Notify(bAccepted); }
void ANativeWadPlayer::ClientCoopVoice_Implementation(int32 Sample) { MakeWadVoiceSound(Sample); }

void ANativeWadPlayer::MulticastCoopAudio_Implementation(int32 Sample,uint8 Volume,int32 AreaRadius,FVector_NetQuantize10 At)
{
    if (HasAuthority() || (AreaRadius<0 && !IsLocallyControlled())) { return; }
    if (auto* Listener=Cast<ANativeWadPlayer>(UGameplayStatics::GetPlayerPawn(this,0)))
    {
        NativeWadSpellFeedback::FCue Cue;
        Cue.Sound=Sample;
        Cue.Volume=Volume;
        Cue.bAreaSound=AreaRadius>=0;
        Cue.AreaRadius=AreaRadius;
        NativeWadSpellFeedback::PresentAt(*Listener,MakeArrayView(&Cue,1),At);
    }
}
