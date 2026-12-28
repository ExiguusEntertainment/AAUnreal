#include "NativeWadCoop.h"
#if WITH_EDITOR
#include "NativeWadPlayer.h"
#include "NativeWadCheckpoint.h"
#include "NativeWadTown.h"
#include "NativeWadLevel.h"
#include "NativeWadEncounter.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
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
#include "Misc/PackageName.h"
#include "Misc/Paths.h"

// One instance per -game process. Files are barriers only. Inventory, chat,
// movement, world snapshots and map changes still go over the real net driver.
struct FWadCoopReview
{
    FString Peer,Dir,Endpoint;
    bool bHost=false,bGuest=false,bCircuit=false,bReload=false,bThree=false,bDone=false;
    bool bSubmitted=false,bDeposit=false,bRejoining=false,bChat=false,bMoved=false;
    bool bProbeName=false,bSentRevive=false,bKilled=false,bRetried=false;
    bool bTop=false,bReturned=false;
    int32 Quest=-1,Maps=0;
    int64 LastGold=-1;
    int32 LastXP=-1;
    FString Stage;
    int32 EarnThrough=0;
    int32 EarnedReturns=0;
    TArray<int32> Itinerary;
    double NextRevive=0.;
    double DepartureHour=-1.;
    double Began=0,NextLog=0;
    FVector Origin=FVector::ZeroVector;
    TWeakObjectPtr<ANativeWadPlayer> Last;
    FWadCoopReview()
    {
        const TCHAR* Line=FCommandLine::Get();
        if (!FApp::IsUnattended() || !FParse::Value(Line,TEXT("WadCoopReview="),Peer)) { bDone=true; return; }
        bHost=Peer==TEXT("Host");
        FParse::Value(Line,TEXT("WadCoopEarnThrough="),EarnThrough);
        bGuest=Peer==TEXT("Guest");
        bThree=FParse::Param(Line,TEXT("WadCoopThree"));
        bReload=FParse::Param(Line,TEXT("WadCoopReload"));
        bCircuit=FParse::Param(Line,TEXT("WadCoopCircuit"));
        FString Profile=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir());
        FPaths::NormalizeDirectoryName(Profile);
        if ((!bHost && !bGuest && Peer!=TEXT("Scout")) ||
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
            const auto File=Peer+TEXT("-earned-")+LexToString(Q.Active)+TEXT("-")+Stage;
            if (!Seen(File))
            {
                Itinerary.Add(Map);
                Signal(File);
                ++Maps;
                UE_LOG(LogTemp,Display,TEXT("WAD REVIEW earned map %s quest=%d xp=%d"),*Stage,Q.Active,P.GetExperience());
            }
            return;
        }
        if (Itinerary.IsEmpty()) { return; }
        if (!bHost) { Signal(Peer+TEXT("-back-")+LexToString(Q.Selected)); Itinerary.Reset(); return; }
        if (!Q.bShowResult || !Guest || !Seen(TEXT("Guest-back-")+LexToString(Q.Selected))) { return; }
        const auto* Data=NativeWadTown::FindContent(*W);
        if (!Data || !Data->Quests.IsValidIndex(Q.Selected) || !Q.bSucceeded ||
            Data->Quests[Q.Selected].Maps!=Itinerary || !P.SaveCoopCampaign())
        { Finish(false,TEXT("earned itinerary, quest result or save mismatch"));return; }
        ++EarnedReturns;
        UE_LOG(LogTemp,Display,TEXT("WAD REVIEW earned return %d hostXP=%d guestXP=%d"),Q.Selected,P.GetExperience(),Guest->GetExperience());
        Itinerary.Reset();
        if (EarnedReturns==EarnThrough) { Signal(TEXT("done")); }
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
            Origin=P.GetActorLocation();
        }
        const double Age=Now-Began;
        const bool Town=Stage==TEXT("WadTown");
        if (Seen(TEXT("failed")) || Age>(EarnThrough?900.:100.)) { Finish(false,TEXT("timeout or peer failed in ")+Stage); return; }
        if (Seen(TEXT("done")))
        {
            if (bHost && (!Seen(TEXT("Guest.pass")) || (bThree && !Seen(TEXT("Scout.pass"))))) { return; }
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
            NextLog=Now+(EarnThrough?30.:5.);
        }
        if (P.GetNetMode()==NM_Standalone)
        {
            if (bSubmitted && bProbeName && !bRetried && S->bLeaving)
            {
                UE_LOG(LogTemp,Display,TEXT("WAD REVIEW rejected duplicate guest"));
                bRetried=true;
                bSubmitted=false;
            }
            if (bSubmitted || Age<0.3 || !HUD) { return; }
            if (!bHost && !Seen(TEXT("listening"))) { return; }
            if (!bHost && !bGuest && !bReload && !Seen(TEXT("late"))) { return; }
            HUD->OpenCharacterRoster();
            HUD->CharacterKey(bHost?EKeys::H:EKeys::J,true);
            bProbeName=!bHost && !bGuest && !bReload && !bRetried;
            const FString Hero=bProbeName?TEXT("Guest"):Peer;
            for (TCHAR C:Hero) { HUD->CharacterChar(C); }
            const int32 Index=bHost?NativeWadRules::PriestClass:bGuest?NativeWadRules::PaladinClass:NativeWadRules::MageClass;
            for (int32 I=0;I<Index;++I) { HUD->CharacterKey(EKeys::Down); }
            if (!bHost)
            {
                HUD->CharacterKey(EKeys::Tab);
                for (TCHAR C:Endpoint) { HUD->CharacterChar(C); }
            }
            HUD->CharacterKey(EKeys::Enter);
            bSubmitted=true;
            UE_LOG(LogTemp,Display,TEXT("WAD REVIEW submitted %s frontend=%s"),*Peer,*HUD->GetCharacterFrontendPage());
            return;
        }
        if (!P.IsCoopReadyForInput() || !P.GetController() || Age<0.35 || S->bDeparting || S->bLeaving) { return; }
        if (P.CharacterName!=Peer || (Town && !bReload && Quest<0 && P.CarriedItems.IsEmpty() && !bGuest) || Travel->JournalPages.Num()<23)
        { Finish(false,TEXT("wrong character, items or journal")); return; }
        if (bHost) { Signal(TEXT("listening")); }
        if (bReload)
        {
            if (!Town || (bHost && !P.HasRestoredWadCheckpoint()) || (bGuest && Q.BankCopper!=400) || (!bGuest && Q.BankCopper!=0))
            { Finish(false,TEXT("saved party state mismatch")); return; }
            FString Expected;
            const FString Restored=Receipt(P);
            if (!FFileHelper::LoadFileToString(Expected,*(FPaths::GetPath(Dir)/(Peer+TEXT(".expected")))) || Restored!=Expected)
            { Finish(false,TEXT("cold reload mismatch ")+Restored);return; }
            UE_LOG(LogTemp,Display,TEXT("WAD REVIEW restored %s"),*Restored);
            Signal(Peer+TEXT(".loaded"));
            if (bHost && Seen(TEXT("Guest.loaded")) && (!bThree || Seen(TEXT("Scout.loaded")))) { Signal(TEXT("done")); }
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
            if (!bHost) { Signal(Peer+At); return; }
            if (DepartureHour>=0.)
            {
                const double Arrival=FCString::Atod(W->URL.GetOption(TEXT("WadHour="),TEXT("-1")));
                if (!FMath::IsNearlyEqual(DepartureHour,Arrival,.02)) { Finish(false,TEXT("town handoff clock mismatch"));return; }
                UE_LOG(LogTemp,Display,TEXT("WAD REVIEW town clock %.6f to %.6f"),DepartureHour,Arrival);
                DepartureHour=-1.;
            }
            if (!Guest || !HUD || !Seen(TEXT("Guest")+At) || (bThree && !Seen(TEXT("Scout")+At))) { return; }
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
            if (Count<(bThree?3:2)) { return; }
            if (bGuest && !bMoved)
            {
                P.AddMovementInput(P.GetActorForwardVector(),1.f);
                if (FVector::Dist2D(P.GetActorLocation(),Origin)<7.) { return; }
                P.UseReadyHand();
                P.Use();
                bMoved=true;
            }
        }
        if (!bHost)
        {
            if (Age<0.8 || Count<(bThree?3:2)) { return; }
            int32 Bodies=0;
            for (TActorIterator<ANativeWadPlayer> It(W);It;++It)
            {
                if (*It!=&P && It->bCoopReady && !It->CoopSprites.IsEmpty()) { ++Bodies; }
            }
            if (Bodies<(bThree?2:1)) { return; }
            Signal(Peer+At);
            ++Maps;
            UE_LOG(LogTemp,Display,TEXT("WAD REVIEW arrived %s party=%d bodies=%d"),*At,Count,Bodies);
            return;
        }
        if (!Guest || !Seen(TEXT("Guest")+At) || (bThree && !Seen(TEXT("Scout")+At)) || Age<1.2) { return; }
        if (Maps==0 && !bKilled)
        {
            if (Guest->NextMeleeTime<=0 || FVector::Dist2D(Guest->GetActorLocation(),Guest->ReviveTransform.GetLocation())<4.) { return; }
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
