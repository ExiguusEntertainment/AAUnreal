#include "NativeWadQuestReturnReview.h"
#include "NativeWadCheckpoint.h"
#include "NativeWadCharacters.h"
#include "NativeWadPlayer.h"
#include "NativeWadTown.h"
#include "NativeWadPlayerEffects.h"
#include "Containers/Ticker.h"
#include "Dom/JsonObject.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/Guid.h"
#include "HAL/FileManager.h"
#include "Serialization/JsonSerializer.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UnrealType.h"
#include "UnrealClient.h"

namespace
{
    bool SameProperty(const UObject& A,const UObject& B,const TCHAR* Name)
    {
        const auto* P=FindFProperty<FProperty>(A.GetClass(),Name);
        const auto* Q=FindFProperty<FProperty>(B.GetClass(),Name);
        return P&&Q&&P->SameType(Q)&&P->Identical(P->ContainerPtrToValuePtr<void>(&A),Q->ContainerPtrToValuePtr<void>(&B));
    }
    bool SameTravelProperty(const UNativeWadCheckpoint& A,const UNativeWadTravelState& B,const TCHAR* Name)
    {
        const auto* P=FindFProperty<FProperty>(A.GetClass(),Name);if(!P) { return false; }
        const void* Live=nullptr;
        if(FCString::Strcmp(Name,TEXT("VisitedLevels"))==0) { Live=&B.VisitedLevels; }
        else if(FCString::Strcmp(Name,TEXT("CompletedLevels"))==0) { Live=&B.CompletedLevels; }
        else if(FCString::Strcmp(Name,TEXT("JournalPages"))==0) { Live=&B.JournalPages; }
        else if(FCString::Strcmp(Name,TEXT("PlayerNotes"))==0) { Live=&B.PlayerNotes; }
        else if(FCString::Strcmp(Name,TEXT("IdentifiedItemTypes"))==0) { Live=&B.IdentifiedItemTypes; }
        else if(FCString::Strcmp(Name,TEXT("bItemIdentificationRecorded"))==0) { Live=&B.bItemIdentificationRecorded; }
        return Live&&P->Identical(P->ContainerPtrToValuePtr<void>(&A),Live);
    }
    bool SameQuest(const FWadQuestProgress& A,const FWadQuestProgress& B)
    {
        for(TFieldIterator<FProperty> It(FWadQuestProgress::StaticStruct());It;++It)
        { if(It->GetFName()!=TEXT("bShowResult")&&!It->Identical_InContainer(&A,&B)) { return false; } }
        return true;
    }
    TMap<FString,FString> Options(const FString& Text)
    {
        FURL URL(nullptr,*(TEXT("/Game/Maps/WadTown?")+Text),TRAVEL_Absolute);TMap<FString,FString> Result;
        for(const auto& Entry:URL.Op) { FString Key,Value;if(Entry.Split(TEXT("="),&Key,&Value)) { Result.Add(Key,Value); } }
        return Result;
    }
    bool ElapsedField(const FString& Key)
    {
        return Key==TEXT("WadHealth")||Key==TEXT("WadMana")||Key==TEXT("WadFood")||Key==TEXT("WadWater")
            ||Key==TEXT("WadPoison")||Key==TEXT("WadFlight")||Key==TEXT("WadWaterWalk")||Key==TEXT("WadFeatherfall")
            ||Key==TEXT("WadParalysis")||Key==TEXT("WadOwnedEffects")||Key.StartsWith(TEXT("WadShield"))||Key.StartsWith(TEXT("WadEffect"));
    }
    bool SameStableOptions(const FString& A,const FString& B,FString& Error)
    {
        const auto Before=Options(A),After=Options(B);
        for(const auto& Pair:Before)
        { if(!ElapsedField(Pair.Key)&&After.FindRef(Pair.Key)!=Pair.Value) { Error=TEXT("Changed stable player option: ")+Pair.Key;return false; } }
        for(const auto& Pair:After)
        { if(!ElapsedField(Pair.Key)&&!Before.Contains(Pair.Key)&&!(Pair.Key==TEXT("WadDeathTiming")&&Pair.Value==TEXT("1"))) { Error=TEXT("New stable player option: ")+Pair.Key;return false; } }
        FWadPlayerEffects OldEffects,NewEffects;
        if(!OldEffects.Decode(*Before.FindRef(TEXT("WadOwnedEffects")))||!NewEffects.Decode(*After.FindRef(TEXT("WadOwnedEffects"))))
        { Error=TEXT("Invalid saved effect owner payload");return false; }
        for(const auto& Current:NewEffects.GetEffects())
        {
            const auto* Prior=OldEffects.GetEffects().FindByPredicate([&](const auto& E){return E.Owner==Current.Owner;});
            if(!Prior||Prior->Kind!=Current.Kind||Prior->Status!=Current.Status||Prior->Power!=Current.Power
                ||Current.Seconds>Prior->Seconds+.1||Prior->Seconds-Current.Seconds>30)
            { Error=TEXT("Changed effect identity/power or unbounded elapsed duration");return false; }
        }
        for(const auto& Prior:OldEffects.GetEffects())
        { if(!NewEffects.GetEffects().ContainsByPredicate([&](const auto& E){return E.Owner==Prior.Owner;})&&Prior.Seconds>30)
          { Error=TEXT("A non-expiring effect owner disappeared");return false; } }
        return true;
    }
}

struct FNativeWadQuestReturnReview
{
    FName Context;FString Output,BaselineSlot,Alias;
    TStrongObjectPtr<UNativeWadCheckpoint> Baseline;
    TArray<uint8> BaselineBytes;
    TSharedPtr<FJsonObject> Proof=MakeShared<FJsonObject>();
    double Started=FPlatformTime::Seconds();int32 Stage=0,Frames=0,Clicks=0;
    bool Finish(const FString& Error=FString())
    {
        Proof->SetBoolField(TEXT("passed"),Error.IsEmpty());Proof->SetBoolField(TEXT("complete"),Error.IsEmpty());Proof->SetStringField(TEXT("error"),Error);
        Proof->SetStringField(TEXT("scope"),TEXT("Independent reload of actual earned L12 quest return; no new campaign, supplies or positions granted. Public save writes only this isolated clone's canonical and new verification alias."));
        FString Text;const bool Wrote=FJsonSerializer::Serialize(Proof.ToSharedRef(),TJsonWriterFactory<>::Create(&Text))&&FFileHelper::SaveStringToFile(Text,*FPaths::ChangeExtension(Output,TEXT("json")));
        if(!Wrote) { UE_LOG(LogTemp,Error,TEXT("Quest return proof write failed")); }
        if(!Error.IsEmpty()) { UE_LOG(LogTemp,Error,TEXT("Quest return reload failed: %s"),*Error); }
        UE_LOG(LogTemp,Display,TEXT("Native WAD port review finished"));return false;
    }
    bool Tick()
    {
        if(FPlatformTime::Seconds()-Started>90) { return Finish(TEXT("Bounded quest return reload timeout")); }
        UWorld* W=nullptr;for(const auto& C:GEngine->GetWorldContexts()) { if(C.ContextHandle==Context) { W=C.World(); } }
        auto* P=W?Cast<ANativeWadPlayer>(UGameplayStatics::GetPlayerPawn(W,0)):nullptr;
        auto* PC=P?P->GetController<APlayerController>():nullptr;
        if(!P||!PC||!P->HasRestoredWadCheckpoint()) { return true; }
        auto* T=W->GetGameInstance()->GetSubsystem<UNativeWadTravelState>();auto* Hud=PC->GetHUD<ANativeWadTownHUD>();
        if(!T||!Hud||!W->GetMapName().EndsWith(TEXT("WadTown"))||P->IsDefeated()) { return Finish(TEXT("Missing restored living Town character")); }
        const FString BaselinePath=FPaths::ProjectSavedDir()/TEXT("SaveGames")/(BaselineSlot+TEXT(".sav"));
        if(Stage==0)
        {
            if(++Frames<60) { return true; }
            if(Baseline->Quest.ResultQuest!=3||!Baseline->Quest.bSucceeded||Baseline->Quest.Gold!=68)
            { return Finish(TEXT("Baseline is not the actual successful L12 return with 68 earned gold")); }
            if(!SameQuest(Baseline->Quest,T->Quest)) { return Finish(TEXT("Live restored quest/wealth differs from completed witness")); }
            if(UGameplayStatics::DoesSaveGameExist(Alias,0)||!P->SaveWadCheckpoint(Alias)) { return Finish(TEXT("Could not write a new immutable verification alias")); }
            TStrongObjectPtr<UNativeWadCheckpoint> Snapshot(NativeWadCharacters::ReadValidatedCheckpoint(Alias));
            if(!Snapshot.IsValid()) { return Finish(TEXT("New alias failed production checkpoint validation")); }
            FString Error;if(!SameStableOptions(Baseline->PlayerOptions,Snapshot->PlayerOptions,Error)) { return Finish(Error); }
            for(const TCHAR* Field:{TEXT("VisitedLevels"),TEXT("CompletedLevels"),TEXT("JournalPages"),TEXT("PlayerNotes"),TEXT("IdentifiedItemTypes"),TEXT("bItemIdentificationRecorded")})
            { if(!SameProperty(*Baseline,*Snapshot,Field)||!SameTravelProperty(*Baseline,*T,Field)) { return Finish(FString(TEXT("Deep saved/live field mismatch: "))+Field); } }
            if(!SameQuest(Baseline->Quest,Snapshot->Quest)) { return Finish(TEXT("Saved alias changed quest/wealth")); }
            Proof->SetBoolField(TEXT("stable_player_options_equal"),true);Proof->SetBoolField(TEXT("all_visited_worlds_deep_equal"),true);
            Proof->SetNumberField(TEXT("visited_worlds"),Baseline->VisitedLevels.Num());Proof->SetNumberField(TEXT("completed_levels"),Baseline->CompletedLevels.Num());
            Proof->SetStringField(TEXT("verification_alias"),Alias);Proof->SetStringField(TEXT("baseline_slot"),BaselineSlot);
            Proof->SetBoolField(TEXT("journal_knowledge_ownership_equal"),true);Stage=1;Frames=0;return true;
        }
        if(Stage==1)
        {
            if(!SameQuest(Baseline->Quest,T->Quest)) { return Finish(TEXT("Result UI changed quest/wealth/advancement")); }
            const auto Prior=Options(Baseline->PlayerOptions);
            const FString Attributes=FString::JoinBy(P->GetAttributes(),TEXT(","),[](int32 Value){return LexToString(Value);});
            if(P->GetExperience()!=FCString::Atoi(*Prior.FindRef(TEXT("WadXP")))||P->GetCharacterLevel()!=FCString::Atoi(*Prior.FindRef(TEXT("WadLevel")))
                ||Attributes!=Prior.FindRef(TEXT("WadAttributes"))) { return Finish(TEXT("Normal result UI changed earned XP, level or attributes")); }
            if(T->Quest.bShowResult)
            {
                if(++Clicks>8) { return Finish(TEXT("Normal result buttons did not dismiss completed result")); }
                int32 Width,Height;PC->GetViewportSize(Width,Height);const double Scale=FMath::Min(Width/320.0,Height/200.0);
                if(Scale<=0) { return Finish(TEXT("Normal Town result review needs a viewport")); }
                Hud->ClickAction((FVector2D(Width,Height)-FVector2D(320,200)*Scale)*.5+FVector2D(139,134)*Scale);return true;
            }
            TArray<uint8> Bytes;if(!FFileHelper::LoadFileToArray(Bytes,*BaselinePath)||Bytes!=BaselineBytes) { return Finish(TEXT("Immutable completed return witness changed")); }
            Proof->SetNumberField(TEXT("normal_result_ok_clicks"),Clicks);Proof->SetBoolField(TEXT("result_visible_in_completed_witness"),Baseline->Quest.bShowResult);
            Proof->SetBoolField(TEXT("normal_result_dismissal_no_extra_reward"),true);Proof->SetBoolField(TEXT("baseline_bytes_unchanged"),true);
            Proof->SetNumberField(TEXT("wallet_copper"),T->Quest.GetWalletCopper());Proof->SetNumberField(TEXT("bank_copper"),double(T->Quest.BankCopper));Proof->SetNumberField(TEXT("experience"),P->GetExperience());Proof->SetNumberField(TEXT("character_level"),P->GetCharacterLevel());
            FScreenshotRequest::RequestScreenshot(Output,true,false);Stage=2;Frames=0;return true;
        }
        if(++Frames<30||!IFileManager::Get().FileExists(*Output)) { return true; }
        return Finish();
    }
};

bool StartNativeWadQuestReturnReview(UWorld* World,const FString& Output)
{
    if(!World||!World->IsGameWorld()||!World->URL.HasOption(TEXT("WadParityReturn"))
        ||!FPaths::ProjectSavedDir().Contains(TEXT("Loop13-ParityNext"))) { return false; }
    const FString Requested=World->URL.GetOption(TEXT("WadLoad="),TEXT(""));
    if(Requested!=TEXT("NativeWadParityL12Completed")) { return false; }
    const auto* Context=GEngine->GetWorldContextFromWorld(World);if(!Context) { return false; }
    auto Review=MakeShared<FNativeWadQuestReturnReview>();Review->Context=Context->ContextHandle;Review->Output=Output;Review->BaselineSlot=Requested;
    Review->Alias=TEXT("NativeWadParityReturnVerified_")+FGuid::NewGuid().ToString(EGuidFormats::Digits);
    Review->Baseline.Reset(NativeWadCharacters::ReadValidatedCheckpoint(Requested));
    if(!Review->Baseline.IsValid()||!FFileHelper::LoadFileToArray(Review->BaselineBytes,*(FPaths::ProjectSavedDir()/TEXT("SaveGames")/(Requested+TEXT(".sav"))))) { return false; }
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Output),true);
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Review](float){return Review->Tick();}));return true;
}
