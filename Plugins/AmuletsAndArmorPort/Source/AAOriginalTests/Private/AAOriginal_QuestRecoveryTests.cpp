#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "Kismet/GameplayStatics.h"
#include "NativeWadPlayer.h"
#include "../../AAOriginal/Private/NativeWadCheckpoint.h"
#include "../../AAOriginal/Private/NativeWadTown.h"

namespace AAQuestRecoveryTests
{
    struct FFixture
    {
        UGameInstance* Instance=nullptr;UWorld* World=nullptr;ANativeWadPlayer* Player=nullptr;
        UNativeWadTravelState* Travel=nullptr;UNativeWadTownData* Data=nullptr;
        explicit FFixture(bool bBook)
        {
            Instance=NewObject<UGameInstance>(GEngine);Instance->InitializeStandalone();World=Instance->GetWorld();if(!World){return;}
            World->URL=FURL(nullptr,bBook?TEXT("/Game/Maps/WadTown?game=/Script/AAOriginal.NativeWadTownGameMode?WadCreated=1?WadRuneRules=1?WadClass=4?WadNameHex=5265636F76657279?WadXP=1234?WadItems=201,957")
                :TEXT("/Game/Maps/WadTown?game=/Script/AAOriginal.NativeWadTownGameMode?WadCreated=1?WadRuneRules=1?WadClass=4?WadNameHex=5265636F76657279?WadXP=1234?WadItems=201"),TRAVEL_Absolute);
            if(!World->SetGameMode(World->URL)){return;}
            Player=World->SpawnActor<ANativeWadPlayer>();if(!Player){return;}Player->DispatchBeginPlay();
            Travel=Instance->GetSubsystem<UNativeWadTravelState>();
            Data=static_cast<UNativeWadTownData*>(LoadObject<UObject>(nullptr,TEXT("/Game/Maps/WadTown_Assets/Town/TownData.TownData")));
            UClass* ContentClass=FindObject<UClass>(nullptr,TEXT("/Script/AAOriginal.NativeWadTownContent"));
            if(!Data||!ContentClass||!Travel){return;}
            auto* Content=static_cast<ANativeWadTownContent*>(World->SpawnActor(ContentClass));if(!Content){return;}Content->Data=Data;
            // Explicit unit fixture balances, not earned runtime progression.
            Travel->Quest.Active=0;Travel->Quest.Selected=0;Travel->Quest.ResumeMaps.Add(0,22);
            Travel->Quest.SetWalletCopper(731);Travel->Quest.BankCopper=9876;Travel->Quest.ShopTier=0;
            Travel->ArrivingFromMap=22;Travel->VisitedLevels.Add(TEXT("/Game/Maps/L30"),FWadLevelCheckpoint{});
            Travel->JournalPages.Add(403,TSoftObjectPtr<UTexture2D>(FSoftObjectPath(TEXT("/Game/Fixture/Note403.Note403"))));
            Travel->PlayerNotes=TEXT("Retained character notes");
        }
        bool Valid()const{return Player&&Travel&&Data&&World->GetAuthGameMode()
            &&World->GetAuthGameMode()->GetClass()->GetFName()==FName(TEXT("NativeWadTownGameMode"));}
        ~FFixture(){if(Instance){Instance->Shutdown();}if(World){GEngine->DestroyWorldContext(World);World->DestroyWorld(false);}}
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalQuestRecoveryFailure,"AAOriginal.WAD.Campaign.QuestFailureRecovery",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalQuestRecoveryFailure::RunTest(const FString&)
{
    AAQuestRecoveryTests::FFixture F(false);if(!TestTrue(TEXT("Explicit isolated Town-arrival unit fixture"),F.Valid())){return false;}
    const auto Name=F.Player->GetCharacterName();const int32 XP=F.Player->GetExperience();const auto Journal=F.Travel->JournalPages;
    F.Player->Tick(0.0f);
    TestEqual(TEXT("Arrival dispatch consumed once"),F.Travel->ArrivingFromMap,0);
    TestEqual(TEXT("Empty return awards no money"),F.Travel->Quest.GetWalletCopper(),int64(731));
    TestEqual(TEXT("Failure leaves XP unchanged"),F.Player->GetExperience(),XP);
    TestFalse(TEXT("Source failure result selected"),F.Travel->Quest.bSucceeded);
    TestTrue(TEXT("Failure bulletin remains visible"),F.Travel->Quest.bShowResult);
    TestEqual(TEXT("Original quest remains selected for replay"),F.Travel->Quest.Selected,0);
    TestEqual(TEXT("Adventure ends rather than keeping a stale active quest"),F.Travel->Quest.Active,INDEX_NONE);
    TestFalse(TEXT("Failure clears later-map resume, so replay starts at first map"),F.Travel->Quest.ResumeMaps.Contains(0));
    TestEqual(TEXT("Failure does not unlock later stock"),F.Travel->Quest.ShopTier,0);
    TestEqual(TEXT("Positive bank balance preserved"),F.Travel->Quest.BankCopper,int64(9876));
    TestEqual(TEXT("Named identity preserved"),F.Player->GetCharacterName(),Name);
    TestTrue(TEXT("Arrival does not discard visited geometry or journal"),F.Travel->VisitedLevels.Contains(TEXT("/Game/Maps/L30"))
        &&F.Travel->JournalPages.Num()==Journal.Num()&&F.Travel->JournalPages.FindRef(403)==Journal.FindRef(403));
    F.Player->Tick(0.0f);TestEqual(TEXT("Another Tick/arrival check cannot grant rewards"),F.Travel->Quest.GetWalletCopper(),int64(731));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalQuestRecoverySuccess,"AAOriginal.WAD.Campaign.QuestRewardSingleArrival",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalQuestRecoverySuccess::RunTest(const FString&)
{
    AAQuestRecoveryTests::FFixture F(true);if(!TestTrue(TEXT("Explicit success-arrival unit fixture"),F.Valid())){return false;}
    if(!TestTrue(TEXT("Saved source quest requires book957, pays10gold/noXP and takes book"),F.Data->Quests.IsValidIndex(0)
        &&F.Data->Quests[0].QuestItem==957&&F.Data->Quests[0].Gold==10&&F.Data->Quests[0].Experience==0&&!F.Data->Quests[0].bKeepItem)){return false;}
    FString Source;const FString File=FPaths::ProjectDir()/TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Exe/MAPDESC/QUEST0.INI");
    if(!TestTrue(TEXT("Original quest INI available for independent source contract"),FFileHelper::LoadFileToString(Source,*File))){return false;}
    TestTrue(TEXT("Original INI independently confirms reward and removal"),Source.Contains(TEXT("gold = 10"))&&Source.Contains(TEXT("questobj = 957"))&&Source.Contains(TEXT("keepobj = FALSE")));
    const int32 XP=F.Player->GetExperience();F.Player->Tick(0.0f);
    TestTrue(TEXT("Actual production success result"),F.Travel->Quest.bSucceeded&&F.Travel->Quest.bShowResult);
    TestEqual(TEXT("Ten source gold added once retaining copper remainder"),F.Travel->Quest.GetWalletCopper(),int64(1731));
    TestEqual(TEXT("Actual quest item consumed"),F.Player->GetItemCount(957),0);
    TestEqual(TEXT("Other carried object preserved"),F.Player->GetItemCount(201),1);
    TestEqual(TEXT("Source zero-XP reward preserved"),F.Player->GetExperience(),XP);
    TestEqual(TEXT("Next stock tier unlocks once"),F.Travel->Quest.ShopTier,1);
    TestEqual(TEXT("Bank preserved"),F.Travel->Quest.BankCopper,int64(9876));
    F.Player->Tick(0.0f);TestEqual(TEXT("Repeated arrival check cannot pay twice"),F.Travel->Quest.GetWalletCopper(),int64(1731));
    // Round-trip the actual result schema. The separate rendered reviewer covers
    // production file writer/reader and new-process character/map restoration.
    UClass* SaveClass=FindObject<UClass>(nullptr,TEXT("/Script/AAOriginal.NativeWadCheckpoint"));
    if(!TestNotNull(TEXT("Checkpoint class registered"),SaveClass)){return false;}
    auto* Save=static_cast<UNativeWadCheckpoint*>(NewObject<UObject>(GetTransientPackage(),SaveClass));
    Save->Version=UNativeWadCheckpoint::CurrentVersion;Save->Quest=F.Travel->Quest;Save->bTown=true;
    Save->JournalPages=F.Travel->JournalPages;Save->PlayerNotes=F.Travel->PlayerNotes;
    TArray<uint8> Bytes;if(!TestTrue(TEXT("Real SaveGame result serializes"),UGameplayStatics::SaveGameToMemory(Save,Bytes))){return false;}
    auto* Raw=UGameplayStatics::LoadGameFromMemory(Bytes);
    if(!TestTrue(TEXT("Result restores expected checkpoint class"),Raw&&Raw->GetClass()==SaveClass)){return false;}
    auto* Restored=static_cast<UNativeWadCheckpoint*>(Raw);
    TestTrue(TEXT("Saved successful result retains paid ledger and bulletin"),Restored->Quest.GetWalletCopper()==1731&&Restored->Quest.BankCopper==9876
        &&Restored->Quest.bSucceeded&&Restored->Quest.bShowResult&&Restored->Quest.Active==INDEX_NONE&&Restored->Quest.ShopTier==1);
    TestTrue(TEXT("Journal and editable notes survive result serialization"),Restored->JournalPages.FindRef(403)==Save->JournalPages.FindRef(403)&&Restored->PlayerNotes==Save->PlayerNotes);
    AAQuestRecoveryTests::FFixture Restart(false);if(!Restart.Valid()){return false;}
    Restart.Travel->Quest=Restored->Quest;Restart.Travel->ArrivingFromMap=0;Restart.Player->Tick(0.0f);
    TestEqual(TEXT("Restored result without new departure cannot pay again"),Restart.Travel->Quest.GetWalletCopper(),int64(1731));
    return true;
}
