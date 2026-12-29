#include "NativeWadCoop.h"
#if WITH_EDITOR
#include "NativeWadPlayer.h"
#include "NativeWadCheckpoint.h"
#include "NativeWadTown.h"
#include "NativeWadLevel.h"
#include "NativeWadEncounter.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "UnrealClient.h"
#include "UObject/Package.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/CommandLine.h"
#include "Misc/App.h"
#include "NativeWadSharedWorldReview.h"
#include "NativeWadReview.h"
#include "NativeWadLogicalCampaignViewport.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"

// One instance per -game process. Files are barriers only. Inventory, chat,
// movement, world snapshots and map changes still go over the real net driver.
struct FWadCoopReview
{
    FString Peer,Dir,Endpoint;
    bool bHost=false,bGuest=false,bCircuit=false,bReload=false,bDone=false;
    TArray<FString> Guests;
    bool bSubmitted=false,bDeposit=false,bRejoining=false,bChat=false,bMoved=false;
    bool bProbeName=false,bSentRevive=false,bKilled=false,bRetried=false;
    bool bTop=false,bReturned=false;
    bool bRendered=false,bFormReady=false,bDungeon=false;
    FString PendingImage;
    int32 ImageFrames=0;
    int32 GuestManaBefore=-1;
    double NextGuestCast=0.;
    int32 Quest=-1,Maps=0;
    int32 ShopStage=0,PotionsBefore=0;
    int64 CashBefore=0;
    int32 PartyPotions=INDEX_NONE;
    TWeakObjectPtr<ANativeWadPickup> TestDrop;
    bool bClaimSent=false,bAwaitingReturn=false;
    int64 LastGold=-1;
    int32 LastXP=-1;
    FString Stage;
    int32 EarnThrough=0;
    int32 EarnedReturns=0;
    int32 Progress=0;
    int32 AfterQuest=0;
    TWeakObjectPtr<UWorld> CountedMap;
    TArray<int32> Itinerary;
    double NextRevive=0.;
    double DepartureHour=-1.;
    double Began=0,NextLog=0;
    TOptional<FVector> MoveOrigin;
    TWeakObjectPtr<ANativeWadPlayer> Last;
    FWadCoopReview()
    {
        const TCHAR* Line=FCommandLine::Get();
        if (!FApp::IsUnattended() || !FParse::Value(Line,TEXT("WadCoopReview="),Peer)) { bDone=true; return; }
        bHost=Peer==TEXT("Host");
        FParse::Value(Line,TEXT("WadCoopEarnThrough="),EarnThrough);
        FParse::Value(Line,TEXT("WadCoopAfterQuest="),AfterQuest);
        Progress=AfterQuest;
        bGuest=Peer==TEXT("Guest");
        Guests.Add(TEXT("Guest"));
        if (FParse::Param(Line,TEXT("WadCoopThree"))) { Guests.Add(TEXT("Scout")); }
        if (FParse::Param(Line,TEXT("WadCoopFour"))) { Guests.Add(TEXT("Knight")); }
        bReload=FParse::Param(Line,TEXT("WadCoopReload"));
        bRendered=!bReload && FParse::Param(Line,TEXT("WadCoopRendered")) && FParse::Param(Line,TEXT("RenderOffscreen"));
        bDungeon=FParse::Param(Line,TEXT("WadCoopDungeon"));
        bCircuit=FParse::Param(Line,TEXT("WadCoopCircuit"));
        FString Profile=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir());
        FPaths::NormalizeDirectoryName(Profile);
        if ((!bHost && !Guests.Contains(Peer)) ||
            !FParse::Value(Line,TEXT("WadCoopDir="),Dir) || !FParse::Value(Line,TEXT("WadCoopEndpoint="),Endpoint)
            || !NativeWadCoop::ValidateAddress(Endpoint) || !Endpoint.StartsWith(TEXT("127.0.0.1:"))
            || !Dir.Contains(TEXT("/NetworkReview/")) || Dir.Contains(TEXT("..")) || !Profile.StartsWith(Dir+TEXT("/")+Peer+TEXT("/")))
        {
            UE_LOG(LogTemp,Error,TEXT("WAD REVIEW refused unsafe profile %s"),*Profile);
            bDone=true;
            return;
        }
        if (bReload) { Dir+=TEXT("/Reload"); }
    }
    bool Seen(const FString& File) const { return FPaths::FileExists(Dir/File); }
    bool AllGuests(const FString& File) const
    {
        for (const auto& Name:Guests) { if (!Seen(Name+File)) { return false; } }
        return true;
    }
    void Signal(const FString& File) const
    {
        if (!Seen(File)) { FFileHelper::SaveStringToFile(TEXT("ok"),*(Dir/File)); }
    }
    FString Receipt(const ANativeWadPlayer& P) const
    {
        const auto* State=P.GetCoopState();
        return FString::Printf(TEXT("%s class=%d xp=%d level=%d wallet=%lld bank=%lld items=%d inventory=%u pages=%d tier=%d notes=%s"),
            *P.GetCharacterName(),P.GetCharacterClass(),P.GetExperience(),P.GetCharacterLevel(),State->Quest.GetWalletCopper(),
            State->Quest.BankCopper,P.GetCarriedItems().Num(),P.InventoryOwnershipStamp(),State->JournalPages.Num(),
            State->Quest.ShopTier,*State->PlayerNotes);
    }
    void Finish(bool Success,const FString& Reason)
    {
        if (bDone) { return; }
        UE_LOG(LogTemp,Display,TEXT("WAD REVIEW %s %s maps=%d %s"),Success?TEXT("PASS"):TEXT("FAIL"),*Peer,Maps,*Reason);
        Signal(Success ? Peer+TEXT(".pass") : TEXT("failed"));
        bDone=true;
        if (bHost && EarnThrough) { NativeWadLogicalCampaignViewport::Stop(); }
        FPlatformMisc::RequestExit(false);
    }
    void ObserveRoute(ANativeWadPlayer& P,ANativeWadPlayer* Guest,bool bTown,double Now)
    {
        auto& Q=P.GetCoopState()->Quest;
        auto* W=P.GetWorld();
        if (!bHost && P.IsDefeated() && Now>NextRevive) { P.JumpOrRevive(); NextRevive=Now+1.; }
        if (!bTown)
        {
            if (!P.NativeLevel.IsValid() || Q.Active<0) { return; }
            const int32 Map=NativeWadTown::MapNumber(Stage);
            const auto File=Peer+TEXT("-earned-")+LexToString(EarnedReturns)+TEXT("-")+Stage;
            if (CountedMap.Get()!=W)
            {
                CountedMap=W;
                Itinerary.Add(Map);
                Signal(File);
                ++Maps;
                UE_LOG(LogTemp,Display,TEXT("WAD REVIEW earned map %s quest=%d xp=%d"),*Stage,Q.Active,P.GetExperience());
            }
            return;
        }
        if (Itinerary.IsEmpty()) { return; }
        const FString Visit=LexToString(EarnedReturns);
        if (!bHost)
        {
            Signal(Peer+TEXT("-back-")+Visit);
            Itinerary.Reset();
            ++EarnedReturns;
            return;
        }
        if (!Q.bShowResult || !Guest || !Seen(TEXT("Guest-back-")+Visit)) { return; }
        const auto* Data=NativeWadTown::FindContent(*W);
        const int32 Index=Q.ResultQuest;
        if (!Data || !Data->Quests.IsValidIndex(Index) || !Q.bSucceeded || Q.Selected!=Index ||
            (Index!=Progress && !(Index==1 && Progress>1)) || Data->Quests[Index].Maps!=Itinerary)
        { Finish(false,TEXT("earned itinerary or quest result mismatch"));return; }
        for (const int32 Map:Itinerary)
        {
            if (!Seen(TEXT("Guest-earned-")+Visit+TEXT("-L")+LexToString(Map)))
            { Finish(false,TEXT("guest missed a campaign level")); return; }
        }
        if (!P.SaveCoopCampaign()) { Finish(false,TEXT("earned checkpoint failed"));return; }
        // Keep the genuine Town save and both receipts before spending any
        // money on the next quest. A later diagnostic can start from a copy.
        const FString CopyDir=Dir/(TEXT("Return-")+Visit);
        const auto* Session=P.GetGameInstance()->GetSubsystem<UNativeWadCoopSession>();
        const FString SaveFile=Session->Slot+TEXT(".sav");
        if (!IFileManager::Get().MakeDirectory(*CopyDir,true) ||
            IFileManager::Get().Copy(*(CopyDir/SaveFile),*(FPaths::ProjectSavedDir()/TEXT("SaveGames")/SaveFile))!=COPY_OK ||
            !FFileHelper::SaveStringToFile(Receipt(P),*(CopyDir/TEXT("Host.expected"))) ||
            !FFileHelper::SaveStringToFile(Receipt(*Guest),*(CopyDir/TEXT("Guest.expected"))))
        { Finish(false,TEXT("could not retain earned Town save and receipts"));return; }
        UE_LOG(LogTemp,Display,TEXT("WAD REVIEW earned return %d hostXP=%d guestXP=%d"),Index,P.GetExperience(),Guest->GetExperience());
        Signal(TEXT("Host-back-")+Visit);
        if (Index==Progress) { ++Progress; }
        ++EarnedReturns;
        Itinerary.Reset();
    }
    // Both late joiners contend for the very same replicated actor. Use a
    // following reliable RPC from each as evidence the server has consumed
    // both requests before checking the inventory totals.
    bool CheckClaim(ANativeWadPlayer& P)
    {
        if (Seen(TEXT("claimed"))) { return true; }
        if (bGuest) { return false; }
        if (bHost)
        {
            int32 Owned=0,Received=0;
            ANativeWadPlayer* Scout=nullptr;
            for (TActorIterator<ANativeWadPlayer> It(P.GetWorld()); It; ++It)
            {
                if (!It->IsCoopParticipant() || (It->CoopLabel!=TEXT("Scout") && It->CoopLabel!=TEXT("Knight"))) { continue; }
                if (It->CoopLabel==TEXT("Scout")) { Scout=*It; }
                Owned+=It->GetItemCount(801);
                if (It->GetCoopState()->PlayerNotes==TEXT("Claim sent")) { ++Received; }
            }
            if (!Scout) { return false; }
            if (PartyPotions==INDEX_NONE)
            {
                PartyPotions=Owned;
                TestDrop=ANativeWadPickup::SpawnDropped(*P.NativeLevel,801,Scout->GetActorLocation());
                if (!TestDrop.IsValid()) { Finish(false,TEXT("cannot spawn shared test pickup")); }
                return false;
            }
            if (Received<2) { return false; }
            if (TestDrop.IsValid() || Owned!=PartyPotions+1)
            { Finish(false,TEXT("contended pickup count mismatch")); return false; }
            UE_LOG(LogTemp,Display,TEXT("WAD REVIEW two clients claimed the same drop, one item granted"));
            Signal(TEXT("claimed"));
            return true;
        }
        if (bClaimSent) { return false; }
        if (!TestDrop.IsValid())
        {
            for (TActorIterator<ANativeWadPickup> It(P.GetWorld()); It; ++It)
            {
                if (It->IsDropped() && It->GetItemType()==801)
                { TestDrop=*It; Signal(Peer+TEXT("-saw-drop")); break; }
            }
        }
        if (Seen(TEXT("Scout-saw-drop")) && Seen(TEXT("Knight-saw-drop")))
        {
            if (!TestDrop.IsValid() || !P.RequestInventoryAction(ANativeWadPlayer::EInventoryAction::Pickup,
                INDEX_NONE,FVector2D::ZeroVector,TestDrop.Get()))
            { Finish(false,TEXT("could not send remote claim"));return false; }
            P.GetCoopState()->PlayerNotes=TEXT("Claim sent");
            P.SyncCoopNotes(TEXT("Claim sent"));
            bClaimSent=true;
        }
        return false;
    }
    bool Captured(const FString& View)
    {
        if (!bRendered) { return true; }
        const FString File=Dir/(Peer+TEXT("-")+View+TEXT(".png"));
        if (IFileManager::Get().FileSize(*File)>0) { return true; }
        if (PendingImage!=File) { PendingImage=File; ImageFrames=0; }
        if (++ImageFrames==10) { FScreenshotRequest::RequestScreenshot(File,false,false); }
        if (ImageFrames>300) { Finish(false,TEXT("missing rendered view ")+View); }
        return false;
    }
    void Tick(ANativeWadPlayer& P)
    {
        if (bDone) { return; }
        UWorld* W=P.GetWorld();
        auto* PC=P.GetController<APlayerController>();
        if (!PC) { return; }
        auto* HUD=PC->GetHUD<ANativeWadTownHUD>();
        const double Now=FPlatformTime::Seconds();
        if (Last.Get()!=&P)
        {
            Last=&P;
            Began=Now;
            NextLog=0;
            Stage=W->RemovePIEPrefix(W->GetMapName());
            MoveOrigin.Reset();
        }
        const double Age=Now-Began;
        const bool Town=Stage==TEXT("WadTown");
        if (Seen(TEXT("failed")) || Age>(EarnThrough?900.:100.)) { Finish(false,TEXT("timeout or peer failed in ")+Stage); return; }
        if (Seen(TEXT("done")))
        {
            if (bHost && !AllGuests(TEXT(".pass"))) { return; }
            // Wait for real disconnects, not just the peer's final assertion.
            if (bHost && W->GetNumPlayerControllers()>1) { return; }
            if (!bReload && !FFileHelper::SaveStringToFile(Receipt(P),*(Dir/(Peer+TEXT(".expected")))))
            { Finish(false,TEXT("could not write hero receipt"));return; }
            Finish(true,TEXT("session complete"));
            return;
        }
        auto* S=P.GetGameInstance()->GetSubsystem<UNativeWadCoopSession>();
        auto* Travel=P.GetCoopState();
        auto& Q=Travel->Quest;
        ANativeWadPlayer* Guest=nullptr;
        int32 Count=0;
        for (TActorIterator<ANativeWadPlayer> It(W);It;++It)
        {
            if (!It->bCoopReady) { continue; }
            Count++;
            if (It->CoopLabel==TEXT("Guest")) { Guest=*It; }
        }
        if (Now>=NextLog)
        {
            UE_LOG(LogTemp,Display,TEXT("WAD REVIEW %s %s mode=%d ready=%d owner=%d count=%d quest=%d wallet=%lld bank=%lld age=%.1f %s"),
                *Peer,*Stage,int32(P.GetNetMode()),P.bCoopReady,P.bReceivedCoopState,Count,Q.Active,Q.GetWalletCopper(),Q.BankCopper,Age,*S->Error);
            if (bHost && Guest && !Town && !EarnThrough && Maps==0)
            {
                UE_LOG(LogTemp,Display,TEXT("WAD REVIEW host sees guest displacement %.1f, attack %d, arrivals %d"),
                    FVector::Dist2D(Guest->GetActorLocation(),Guest->ReviveTransform.GetLocation()),
                    Guest->NextMeleeTime>0,AllGuests(LexToString(Q.Active)+TEXT("-")+Stage));
            }
            NextLog=Now+(EarnThrough?30.:5.);
        }
        if (P.GetNetMode()==NM_Standalone)
        {
            if (EarnThrough && Age>2. && !S->bConnecting && Seen(TEXT("departed")))
            { Finish(false,TEXT("lost the cooperative session during gameplay")); return; }
            if (bSubmitted && bProbeName && !bRetried && S->bLeaving)
            {
                UE_LOG(LogTemp,Display,TEXT("WAD REVIEW rejected duplicate guest"));
                bRetried=true;
                bSubmitted=false;
            }
            if (bSubmitted || Age<0.3 || !HUD) { return; }
            if (!bHost && !Seen(TEXT("listening"))) { return; }
            if (!bHost && !bGuest && !bReload && !Seen(TEXT("late"))) { return; }
            if (!bFormReady)
            {
                HUD->OpenCharacterRoster();
                HUD->CharacterKey(bHost?EKeys::H:EKeys::J,true);
                bProbeName=Peer==TEXT("Scout") && !bReload && !bRetried;
                const FString Hero=bProbeName?TEXT("Guest"):Peer;
                for (TCHAR C:Hero) { HUD->CharacterChar(C); }
                const int32 Index=bHost?NativeWadRules::PriestClass:bGuest?NativeWadRules::PaladinClass:
                    Peer==TEXT("Knight")?NativeWadRules::KnightClass:NativeWadRules::MageClass;
                for (int32 I=0;I<Index;++I) { HUD->CharacterKey(EKeys::Down); }
                if (!bHost)
                {
                    HUD->CharacterKey(EKeys::Tab);
                    for (TCHAR C:Endpoint) { HUD->CharacterChar(C); }
                }
                bFormReady=true;
            }
            if (!Captured(TEXT("Setup"))) { return; }
            bFormReady=false;
            HUD->CharacterKey(EKeys::Enter);
            bSubmitted=true;
            UE_LOG(LogTemp,Display,TEXT("WAD REVIEW submitted %s frontend=%s"),*Peer,*HUD->GetCharacterFrontendPage());
            return;
        }
        if (!P.IsCoopReadyForInput() || !P.GetController() || Age<0.35 || S->bDeparting || S->bLeaving) { return; }
        if (P.CharacterName!=Peer || (Town && !bReload && Quest<0 && P.CarriedItems.IsEmpty() && !bGuest) || Travel->JournalPages.Num()<23)
        { Finish(false,TEXT("wrong character, items or journal")); return; }
        if (Stage==TEXT("L32") && !Seen(Peer+TEXT("-briefing")))
        {
            const auto Page=Travel->JournalPages.FindRef(603).ToSoftObjectPath();
            if (Page!=FSoftObjectPath(TEXT("/Game/Maps/L32_Assets/Journal/T_NOTE0603.T_NOTE0603")))
            { Finish(false,TEXT("missing map-local L32 briefing: ")+Page.ToString()); return; }
            UE_LOG(LogTemp,Display,TEXT("WAD REVIEW %s received L32 journal page 603"),*Peer);
            Signal(Peer+TEXT("-briefing"));
        }
        if (bHost) { Signal(TEXT("listening")); }
        if (bReload)
        {
            if (bDungeon)
            {
                if (Stage!=TEXT("L30") || Q.Active!=0)
                { Finish(false,TEXT("dungeon checkpoint lost its map or quest")); return; }
                if (!P.NativeLevel.IsValid() || !NativeWadSharedWorldReview::Check(*P.NativeLevel,false)) { return; }
                if (bHost)
                {
                    if (!Guest || !Seen(TEXT("Guest.loaded"))) { return; }
                    FString SavedPosition;
                    FVector ExpectedPosition;
                    if (!FFileHelper::LoadFileToString(SavedPosition,*(FPaths::GetPath(Dir)/TEXT("Guest.position"))) ||
                        !ExpectedPosition.InitFromString(SavedPosition) || !ExpectedPosition.Equals(Guest->GetActorLocation(),3.))
                    { Finish(false,TEXT("guest location mismatch: ")+Guest->GetActorLocation().ToString()+TEXT(" vs ")+SavedPosition); return; }
                    UE_LOG(LogTemp,Display,TEXT("WAD REVIEW restored guest position %s with saved geometry and lighting"),*SavedPosition);
                }
            }
            if ((!bDungeon && !Town) || (bHost && !P.HasRestoredWadCheckpoint()) || (bGuest && Q.BankCopper!=400) || (!bGuest && Q.BankCopper!=0))
            { Finish(false,TEXT("saved party state mismatch")); return; }
            FString Expected;
            const FString Restored=Receipt(P);
            if (!FFileHelper::LoadFileToString(Expected,*(FPaths::GetPath(Dir)/(Peer+TEXT(".expected")))) || Restored!=Expected)
            { Finish(false,TEXT("cold reload mismatch ")+Restored);return; }
            UE_LOG(LogTemp,Display,TEXT("WAD REVIEW restored %s"),*Restored);
            Signal(Peer+TEXT(".loaded"));
            if (bHost && AllGuests(TEXT(".loaded"))) { Signal(TEXT("done")); }
            return;
        }
        if (AfterQuest && !Seen(TEXT("departed")))
        {
            if (!Seen(Peer+TEXT(".restored")))
            {
                FString Expected;
                if (!Town || (bHost && !P.HasRestoredWadCheckpoint()) || Q.ShopTier!=AfterQuest ||
                    !FFileHelper::LoadFileToString(Expected,*(Dir/(Peer+TEXT(".initial")))) || Receipt(P)!=Expected)
                { Finish(false,TEXT("continuation requires both earned heroes at the expected shop tier: ")+Receipt(P));return; }
                Signal(Peer+TEXT(".restored"));
            }
            if (bHost && Guest && HUD && Seen(TEXT("Guest.restored")))
            {
                Signal(TEXT("departed"));
                if (!StartNativeWadExtensionReview(W,Dir/TEXT("Route/Cooperative.png"),512,TEXT("namedcampaignchain")))
                { Finish(false,TEXT("could not resume the input driver from Town")); }
            }
            return;
        }
        if (EarnThrough && Seen(TEXT("departed")))
        {
            ObserveRoute(P,Guest,Town,Now);
            return;
        }
        if (Town && !Seen(TEXT("departed")))
        {
            if (bGuest)
            {
                if (!bDeposit)
                {
                    if (Q.GetWalletCopper()!=400 || Q.BankCopper) { Finish(false,TEXT("starter money")); return; }
                    P.SyncCoopNotes(TEXT("guest notes"));
                    P.TransferWadBankCoin(1,false);
                    bDeposit=true;
                    return;
                }
                if (Q.BankCopper!=400 || Q.GetWalletCopper()!=0) { return; }
                if (!bRejoining)
                {
                    bRejoining=true;
                    bSubmitted=false;
                    NativeWadCoop::Leave(P);
                    return;
                }
                if (Travel->PlayerNotes!=TEXT("guest notes")) { Finish(false,TEXT("guest notes lost"));return; }
                if (!Captured(TEXT("Town"))) { return; }
                if (!bChat)
                {
                    NativeWadCoop::Chat(P,TEXT("Party ready"),0);
                    bChat=true;
                    Signal(TEXT("bank"));
                }
                return;
            }
            if (bHost && Guest && HUD && Seen(TEXT("bank")) && P.GetInteractionMessage().Contains(TEXT("Party ready")))
            {
                if (!Captured(TEXT("Town"))) { return; }
                if (Q.GetWalletCopper()!=400 || Q.BankCopper || !Travel->PlayerNotes.IsEmpty() || Guest->GetCoopState()->Quest.BankCopper!=400 || !P.SaveCoopCampaign())
                { Finish(false,TEXT("isolated bank checkpoint")); return; }
                Signal(TEXT("departed"));
                if (EarnThrough)
                {
                    if (!StartNativeWadExtensionReview(W,Dir/TEXT("Route/Cooperative.png"),512,TEXT("namedcampaignchain")))
                    { Finish(false,TEXT("could not start normal campaign input driver")); }
                    else { UE_LOG(LogTemp,Display,TEXT("WAD REVIEW started normal campaign inputs")); }
                    return;
                }
                Quest=0;
                Q.Selected=Quest;
                HUD->OpenQuest();
                HUD->ConfirmAction();
            }
            return;
        }
        if (Town)
        {
            if (bHost && !Q.bShowResult) { return; }
            const FString At=TEXT("return-")+LexToString(Q.Selected);
            if (bGuest && Q.BankCopper!=400) { Finish(false,TEXT("bank changed"));return; }
            if (!bHost)
            {
                // The host can signal departure before this client has
                // unloaded Town. Only a recorded dungeon visit can return.
                if (!bAwaitingReturn || Seen(Peer+At) || !HUD) { return; }
                if (!Seen(Peer+At+TEXT("-read")))
                {
                    if (!Q.bShowResult || Q.ResultQuest!=Q.Selected || !Q.bSucceeded)
                    { Finish(false,TEXT("returning guest did not see the correct quest result")); return; }
                    for (int32 Page=0;Page<6 && Q.bShowResult;++Page) { HUD->ConfirmAction(); }
                    if (Q.bShowResult) { Finish(false,TEXT("guest could not dismiss the reward pages"));return; }
                    UE_LOG(LogTemp,Display,TEXT("WAD REVIEW read personal quest result %d"),Q.ResultQuest);
                    Signal(Peer+At+TEXT("-read"));
                }
                if (Q.bShowResult) { Finish(false,TEXT("a new snapshot reopened a dismissed result"));return; }
                if (Peer==TEXT("Scout") && Q.Selected==0 && ShopStage<3)
                {
                    // Two requests leave the client against the same ownership
                    // stamp. Only one can change a bag or charge for an item.
                    if (ShopStage==0)
                    {
                        CashBefore=Q.GetWalletCopper();
                        PotionsBefore=P.GetItemCount(801);
                        if (P.GetMouseHandItem() || !P.TradeWadTownItem(801,false,false) || !P.TradeWadTownItem(801,false,false))
                        { Finish(false,TEXT("could not request guest purchase"));return; }
                        ++ShopStage;
                        return;
                    }
                    if (ShopStage==1)
                    {
                        if (Q.GetWalletCopper()==CashBefore) { return; }
                        if (P.GetMouseHandItem()!=801 || P.GetItemCount(801)!=PotionsBefore+1 ||
                            Q.GetWalletCopper()!=CashBefore-300 || !P.TradeWadTownItem(P.GetMouseHandSlot(),true,false))
                        { Finish(false,TEXT("wrong guest purchase count or amount"));return; }
                        ++ShopStage;
                        return;
                    }
                    if (Q.GetWalletCopper()==CashBefore-300) { return; }
                    if (Q.GetWalletCopper()!=CashBefore-200 || P.GetMouseHandItem() || P.GetItemCount(801)!=PotionsBefore)
                    { Finish(false,TEXT("wrong guest resale amount or quantity"));return; }
                    ++ShopStage;
                    UE_LOG(LogTemp,Display,TEXT("WAD REVIEW simultaneous guest requests bought one potion, sold it back for 100 copper"));
                }
                bAwaitingReturn=false;
                Signal(Peer+At);
                return;
            }
            if (DepartureHour>=0.)
            {
                const double Arrival=FCString::Atod(W->URL.GetOption(TEXT("WadHour="),TEXT("-1")));
                if (!FMath::IsNearlyEqual(DepartureHour,Arrival,.02)) { Finish(false,TEXT("town handoff clock mismatch"));return; }
                UE_LOG(LogTemp,Display,TEXT("WAD REVIEW town clock %.6f to %.6f"),DepartureHour,Arrival);
                DepartureHour=-1.;
            }
            if (!Guest || !HUD || !AllGuests(At)) { return; }
            if (Guest->GetCoopState()->Quest.GetWalletCopper()!=LastGold || Guest->Experience!=LastXP)
            { Finish(false,TEXT("missing or duplicate reward"));return; }
            if (!Q.bSucceeded || !P.SaveCoopCampaign()) { Finish(false,TEXT("quest turn-in or save")); return; }
            UE_LOG(LogTemp,Display,TEXT("WAD REVIEW reward %d hostXP=%d guestXP=%d"),Quest,P.Experience,Guest->Experience);
            if (!bCircuit || ++Quest>=7) { Signal(TEXT("done"));return; }
            for (int32 I=0;I<6 && Q.bShowResult;++I) { HUD->ConfirmAction(); }
            Q.Selected=Quest;
            HUD->OpenQuest();
            HUD->ConfirmAction();
            return;
        }
        if (!P.NativeLevel.IsValid() || Q.Active==INDEX_NONE) { return; }
        const FString At=LexToString(Q.Active)+TEXT("-")+Stage;
        if (bHost && Stage==TEXT("L31") && !bReturned)
        {
            FVector2D Z;
            if (!P.NativeLevel->GetSectorSurfaceHeights(136,Z)) { Finish(false,TEXT("missing L31 lift"));return; }
            if ((!bTop && Z.X==188.) || (bTop && Z.X==88.))
            {
                const double Expected=bTop?9.:3.;
                UE_LOG(LogTemp,Display,TEXT("WAD REVIEW L31 lift %.0f after %.3fs"),Z.X,W->GetTimeSeconds());
                if (!FMath::IsNearlyEqual(double(W->GetTimeSeconds()),Expected,.15))
                { Finish(false,TEXT("L31 lift clock mismatch"));return; }
                bReturned=bTop;
                bTop=true;
            }
            if (!bReturned) { return; }
        }
        if (!NativeWadSharedWorldReview::Check(*P.NativeLevel)) { return; }
        if (bGuest && P.IsDefeated() && !bSentRevive)
        {
            bSentRevive=true;
            P.JumpOrRevive();
            UE_LOG(LogTemp,Display,TEXT("WAD REVIEW observed defeat, requested revive"));
        }
        if (Seen(Peer+At)) { return; }
        if (Maps==0)
        {
            if (bHost) { Signal(TEXT("late")); }
            if (Count<Guests.Num()+1) { return; }
            if (Guests.Num()==3 && !CheckClaim(P)) { return; }
            if (bGuest && !bMoved)
            {
                // Late joins and initial spawn corrections can move the pawn before
                // its first input. Measure only the deliberate walk after arrival.
                if (!MoveOrigin) { MoveOrigin=P.GetActorLocation(); }
                P.AddMovementInput(P.GetActorForwardVector(),1.f);
                if (FVector::Dist2D(P.GetActorLocation(),MoveOrigin.GetValue())<(bRendered||bDungeon?125.:25.)) { return; }
                P.UseReadyHand();
                P.Use();
                bMoved=true;
            }
            if (bDungeon && bGuest)
            {
                // Pay for the Paladin's original Pull runes. Wait for the
                // returned owner state before casting. A normal fizzle can
                // be retried while the character can still afford the cast.
                if (GuestManaBefore<0)
                {
                    if (!P.HasRune(2) || !P.HasRune(3)) { Finish(false,TEXT("missing starting Pull runes")); return; }
                    GuestManaBefore=P.GetMana();
                    P.EnterRune(2);
                    P.EnterRune(3);
                    return;
                }
                if (P.GetRunes()!=TEXT("23")) { return; }
                if (!Seen(TEXT("pull-cast")))
                {
                    if (Now>=NextGuestCast && P.GetMana()>200)
                    {
                        P.CastRejuvenate();
                        NextGuestCast=Now+1.;
                    }
                    return;
                }
                if (P.GetMana()>GuestManaBefore-200) { return; }
                UE_LOG(LogTemp,Display,TEXT("WAD REVIEW guest Pull confirmed mana %d to %d"),GuestManaBefore,P.GetMana());
            }
            if (bDungeon && bHost && Guest && Guest->GetSuccessfulCasts()>0)
            {
                if (Guest->GetRunes()!=TEXT("23") || P.GetSuccessfulCasts()!=0 || !P.GetRunes().IsEmpty())
                { Finish(false,TEXT("guest spell ownership changed")); return; }
                Signal(TEXT("pull-cast"));
            }
            if (bRendered)
            {
                if (bGuest) { Signal(TEXT("guest-moved")); }
                if (!Seen(TEXT("guest-moved"))) { return; }
                ANativeWadPlayer* Other=nullptr;
                for (TActorIterator<ANativeWadPlayer> It(W);It;++It)
                {
                    if (*It!=&P && It->IsCoopParticipant() && !It->CoopSprites.IsEmpty()) { Other=*It;break; }
                }
                if (!Other) { return; }
                if (Age<3.) { return; }
                PC->SetControlRotation((Other->GetActorLocation()-P.GetPawnViewLocation()).Rotation());
                if (!Captured(TEXT("L30"))) { return; }
            }
        }
        if (!bHost)
        {
            if (Age<0.8 || Count<Guests.Num()+1) { return; }
            int32 Bodies=0;
            for (TActorIterator<ANativeWadPlayer> It(W);It;++It)
            {
                if (*It!=&P && It->bCoopReady && !It->CoopSprites.IsEmpty()) { ++Bodies; }
            }
            if (Bodies<Guests.Num()) { return; }
            bAwaitingReturn=true;
            Signal(Peer+At);
            ++Maps;
            UE_LOG(LogTemp,Display,TEXT("WAD REVIEW arrived %s party=%d bodies=%d"),*At,Count,Bodies);
            return;
        }
        if (!Guest || !AllGuests(At) || Age<1.2) { return; }
        if (Maps==0 && !bKilled)
        {
            if (Guest->NextMeleeTime<=0 || FVector::Dist2D(Guest->GetActorLocation(),Guest->ReviveTransform.GetLocation())<4.) { return; }
            if (bDungeon)
            {
                if (!Guest->GetCharacterMovement()->IsMovingOnGround() || Guest->GetVelocity().SizeSquared()>1.) { return; }
                if (!P.SaveCoopCampaign() || !FFileHelper::SaveStringToFile(Guest->GetActorLocation().ToString(),*(Dir/TEXT("Guest.position"))))
                { Finish(false,TEXT("in-level party checkpoint failed"));return; }
                ++Maps;
                Signal(TEXT("done"));
                return;
            }
            bKilled=true;
            Guest->ReceiveEncounterHit(Guest->GetHealth());
            if (!Guest->IsDefeated()) { Finish(false,TEXT("defeat fixture failed")); }
            return;
        }
        if (Guest->IsDefeated()) { return; }
        const auto* Data=LoadObject<UNativeWadTownData>(nullptr,TEXT("/Game/Maps/WadTown_Assets/Town/TownData.TownData"));
        if (!Data || !Data->Quests.IsValidIndex(Q.Active)) { Finish(false,TEXT("quest catalog")); return; }
        const auto& Entry=Data->Quests[Q.Active];
        const int32 Index=Entry.Maps.IndexOfByKey(NativeWadTown::MapNumber(W->GetOutermost()->GetName()));
        if (Index==INDEX_NONE) { Finish(false,TEXT("unexpected campaign map ")+Stage); return; }
        Signal(Peer+At);
        ++Maps;
        UE_LOG(LogTemp,Display,TEXT("WAD REVIEW arrived %s party=%d guestHealth=%d"),*At,Count,Guest->Health);
        // Circuit fixture skips dungeon puzzles/combat and supplies the quest
        // object to a guest. Travel, item consumption and rewards are genuine.
        if (bCircuit && Entry.Maps.IsValidIndex(Index+1))
        {
            const FString Next=NativeWadTown::MapPackage(Entry.Maps[Index+1]);
            P.TravelToWadLevel(TSoftObjectPtr<UWorld>(FSoftObjectPath(Next+TEXT(".")+FPackageName::GetShortName(Next))));
        }
        else
        {
            LastGold=Guest->GetCoopState()->Quest.GetWalletCopper()+100LL*Entry.Gold;
            LastXP=Guest->GetExperience()+Entry.Experience;
            if (Entry.QuestItem && !Guest->CollectItem(Entry.QuestItem)) { Finish(false,TEXT("quest fixture item"));return; }
            DepartureHour=P.NativeLevel->HasDaySky()?P.NativeLevel->GetTimeOfDayHours():P.TravelHour.Get(-1.);
            if (!P.OpenWadTown()) { Finish(false,TEXT("town exit")); }
        }
    }
};

void NativeWadCoop::ReviewTick(ANativeWadPlayer& P)
{
    static FWadCoopReview Review;
    Review.Tick(P);
}
#endif
