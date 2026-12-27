#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "NativeWadPlayer.h"
#include "NativeWadRules.h"
#include "UObject/Package.h"
#include "../../AAOriginal/Private/NativeWadCharacters.h"
#include "../../AAOriginal/Private/NativeWadCheckpoint.h"
#include "../../AAOriginal/Private/NativeWadHudData.h"

namespace
{
    struct FCharacterStoreFixture
    {
        UGameInstance* Instance=nullptr;
        UWorld* World=nullptr;
        ANativeWadPlayer* Player=nullptr;
        explicit FCharacterStoreFixture(const TCHAR* SavedOptions=nullptr)
        {
            Instance=NewObject<UGameInstance>(GEngine);Instance->InitializeStandalone();World=Instance->GetWorld();
            if(!World){return;}
            World->URL=FURL(nullptr,SavedOptions?SavedOptions:
                TEXT("/Game/Maps/WadTown?WadClass=0?WadCreated=0?WadRuneRules=1?WadLevel=1?WadXP=0?WadNextXP=2000?WadItems=?WadReady=-1"),TRAVEL_Absolute);
            const FURL Town(nullptr,TEXT("/Game/Maps/WadTown?game=/Script/AAOriginal.NativeWadTownGameMode"),TRAVEL_Absolute);
            if(!World->SetGameMode(Town)){return;}
            Player=World->SpawnActor<ANativeWadPlayer>();
            auto* Controller=World->SpawnActor<APlayerController>();
            if(!Player||!Controller){return;}
            World->AddController(Controller);Controller->Possess(Player);Player->DispatchBeginPlay();
        }
        ~FCharacterStoreFixture()
        {
            if(Instance){Instance->Shutdown();}
            if(World){GEngine->DestroyWorldContext(World);World->DestroyWorld(false);}
        }
        bool Valid()const{return World&&Player;}
        UNativeWadTravelState* Travel()const{return Instance?Instance->GetSubsystem<UNativeWadTravelState>():nullptr;}
    };

    FString OptionsFor(const UNativeWadCheckpoint& Save){return Save.LevelPackage+TEXT("?")+Save.PlayerOptions;}
    FString ItemOptions(const UNativeWadCheckpoint& Save)
    {
        const FURL URL(nullptr,*OptionsFor(Save),TRAVEL_Absolute);
        return URL.GetOption(TEXT("WadItems="),TEXT(""));
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalCharacterRosterRules,"AAOriginal.WAD.Gameplay.CharacterRosterRules",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)

bool FAAOriginalCharacterRosterRules::RunTest(const FString& Parameters)
{
    using namespace NativeWadCharacters;
    FScopedTestStorage Storage;
    FString Error;
    auto* Roster=LoadRoster(Error);
    if(!TestNotNull(TEXT("An isolated new profile has a source-sized roster"),Roster)){return false;}
    TestEqual(TEXT("There are exactly five character slots"),Roster->Slots.Num(),5);
    TestFalse(TEXT("New name cannot be empty"),ValidateName(TEXT(""),Error));
    TestTrue(TEXT("Source punctuation remains legal and can be safely serialized"),ValidateName(TEXT("Mage?One"),Error));
    TestTrue(TEXT("Exactly24 visible name characters fit the source field"),ValidateName(FString::ChrN(24,TCHAR('A')),Error));
    TestFalse(TEXT("The UI name cannot overflow its original24-character field"),ValidateName(FString::ChrN(25,TCHAR('A')),Error));
    TestFalse(TEXT("Control characters cannot enter a source name"),ValidateName(TEXT("Bad\nName"),Error));
    TestFalse(TEXT("Slot five is outside the five source entries"),IsValidSlot(5));
    TestNull(TEXT("An empty slot cannot be previewed"),LoadPreview(0,Error));
    FCharacterStoreFixture Fixture;
    if(!Fixture.Valid()){return false;}
    if(!TestTrue(TEXT("Normal named creation initializes one real source Mage kit"),Fixture.Player->CreateNamedWadCharacter(0,NativeWadRules::MageClass,TEXT("Mage?One")))){return false;}
    TestEqual(TEXT("Creation assigns the selected numeric identity"),Fixture.Player->GetCharacterSlot(),0);
    TestEqual(TEXT("The original punctuation survives identity options"),Fixture.Player->GetCharacterName(),FString(TEXT("Mage?One")));
    FNativeWadCharacterPreview Preview;
    if(!TestTrue(TEXT("The new canonical checkpoint provides a detached preview"),ReadPreview(0,Preview,Error))){return false;}
    TestEqual(TEXT("Preview restores the exact editable name"),Preview.Name,FString(TEXT("Mage?One")));
    TestEqual(TEXT("Preview uses the selected source class"),Preview.Class,int32(NativeWadRules::MageClass));
    TestEqual(TEXT("Preview starts at source level one"),Preview.Level,1);
    TestEqual(TEXT("Creation grants no experience"),Preview.Experience,0);
    TestEqual(TEXT("Preview includes all six real worn indices"),Preview.WornSlots.Num(),6);
    TestTrue(TEXT("The preview supplies saved source item identities for the miniature"),Preview.CarriedItems.Num()>0);
    TestFalse(TEXT("Create cannot overwrite an occupied source slot"),Fixture.Player->CreateNamedWadCharacter(0,NativeWadRules::KnightClass,TEXT("Replacement")));
    TestEqual(TEXT("Rejected overwrite leaves the current class intact"),Fixture.Player->GetCharacterClass(),int32(NativeWadRules::MageClass));
    TestTrue(TEXT("New characters have no required local password"),CheckPassword(0,TEXT(""),Error));
    TestTrue(TEXT("The original optional password can be set locally"),ChangePassword(0,TEXT(""),TEXT("S3cret"),Error));
    TestTrue(TEXT("Source password comparison ignores case"),CheckPassword(0,TEXT("s3CRET"),Error));
    TestFalse(TEXT("A wrong password cannot pass the local gate"),CheckPassword(0,TEXT("wrong"),Error));
    TestFalse(TEXT("Password input remains bounded to the source12 characters"),ChangePassword(0,TEXT("S3cret"),FString::ChrN(13,TCHAR('X')),Error));
    Roster=LoadRoster(Error);
    if(!Roster){return false;}
    TestTrue(TEXT("Only a salted digest is stored for the optional password"),Roster->Slots[0].HasPassword()
        &&Roster->Slots[0].PasswordHash!=TEXT("S3cret")&&Roster->Slots[0].PasswordSalt.Len()==32);
    TestTrue(TEXT("A password can be cleared after the correct old password"),ChangePassword(0,TEXT("s3cret"),TEXT(""),Error));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalCharacterSlotIsolation,"AAOriginal.WAD.Gameplay.CharacterSlotIsolation",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)

bool FAAOriginalCharacterSlotIsolation::RunTest(const FString& Parameters)
{
    using namespace NativeWadCharacters;
    FScopedTestStorage Storage;
    FCharacterStoreFixture Fixture;
    if(!Fixture.Valid()||!Fixture.Player->CreateNamedWadCharacter(0,NativeWadRules::PriestClass,TEXT("First"))){return false;}
    auto* Travel=Fixture.Travel();
    if(!Travel){return false;}
    Travel->Quest.SetWalletCopper(5678);Travel->Quest.BankCopper=12345;Travel->Quest.ShopTier=6;
    Travel->Quest.Active=1;Travel->Quest.ResumeMaps.Add(1,25);
    Travel->PlayerNotes=TEXT("First character notes");Travel->CompletedLevels.Add(TEXT("/Game/Maps/L22"));
    Travel->VisitedLevels.Add(TEXT("/Game/Maps/L30"),FWadLevelCheckpoint());
    const auto* Catalog=static_cast<const UNativeWadHudData*>(LoadObject<UObject>(nullptr,UNativeWadHudData::ObjectPath));
    if(!Catalog){return false;}
    Travel->JournalPages.Add(407,Catalog->JournalPageCatalog.FindRef(407).Get());
    Fixture.Player->AwardExperience(2500);
    Fixture.Player->ReceiveTrapParalysis();
    TestTrue(TEXT("The old avatar has a real incoming paralysis owner before Slow replaces it"),Fixture.Player->IsParalyzed());
    Fixture.Player->ReceiveTypedHit(1,NativeWadRules::SpecialDamageFlag(NativeWadRules::ESpecialDamage::Slow));
    TestFalse(TEXT("The next incoming control effect replaces paralysis rather than stacking owners"),Fixture.Player->IsParalyzed());
    TestTrue(TEXT("The old avatar has a real negative speed status before switching"),Fixture.Player->GetStatusPower(NativeWadRules::SpeedStatus)<0);
    const TArray<int32> FirstItems(Fixture.Player->GetCarriedItems());
    if(!TestTrue(TEXT("Creating another slot first saves the current earned state"),
        Fixture.Player->CreateNamedWadCharacter(1,NativeWadRules::RogueClass,TEXT("Second")))){return false;}
    TestEqual(TEXT("The new slot is the active identity"),Fixture.Player->GetCharacterSlot(),1);
    TestEqual(TEXT("New class creation has no inherited XP"),Fixture.Player->GetExperience(),0);
    TestEqual(TEXT("New class creation resets the earned level"),Fixture.Player->GetCharacterLevel(),1);
    TestFalse(TEXT("Incoming paralysis cannot bleed into a newly created character"),Fixture.Player->IsParalyzed());
    TestEqual(TEXT("A new character clears the old timed speed-power cache"),Fixture.Player->GetStatusPower(NativeWadRules::SpeedStatus),0);
    TestEqual(TEXT("New source creation grants only its common four gold"),Travel->Quest.GetWalletCopper(),int64(400));
    TestEqual(TEXT("Bank wealth belongs to the earlier character"),Travel->Quest.BankCopper,int64(0));
    TestTrue(TEXT("Notes do not cross character slots"),Travel->PlayerNotes.IsEmpty());
    TestTrue(TEXT("Visited levels do not cross character slots"),Travel->VisitedLevels.IsEmpty());
    TestTrue(TEXT("Completed quests do not cross character slots"),Travel->CompletedLevels.IsEmpty());
    // A new journal has the 23 intro pages, index 99 and just this class's
    // starter spells. Verify every page identity so an exchanged page cannot
    // pass an otherwise correct count.
    const auto HasExpectedJournal = [Catalog](const auto& Pages, TArray<int32> Extra)
    {
        for (int32 Id = 0; Id < 23; ++Id) { Extra.Add(Id); }
        Extra.Add(99);
        if (Pages.Num() != Extra.Num()) { return false; }
        for (int32 Id : Extra)
        {
            const auto* Entry = Pages.Find(Id);
            const auto* Image = Catalog->JournalPageCatalog.FindRef(Id).Get();
            if (!Entry || !Image || Entry->Get() != Image) { return false; }
        }
        return true;
    };
    TestTrue(TEXT("The Rogue has only common help and Arcane starter pages"),
        HasExpectedJournal(Travel->JournalPages, {202,204,206,208}));
    TestTrue(TEXT("The Rogue has no inherited Priest journal pages"),
        !Travel->JournalPages.Contains(407) && !Travel->JournalPages.Contains(300));
    FString Error;
    const auto* First=LoadPreview(0,Error);
    if(!TestNotNull(TEXT("The first character has its own complete canonical checkpoint"),First)){return false;}
    TestEqual(TEXT("Its saved Bank balance is preserved"),First->Quest.BankCopper,int64(12345));
    TestEqual(TEXT("Its saved purse is preserved"),First->Quest.GetWalletCopper(),int64(5678));
    TestEqual(TEXT("Its saved notes are preserved"),First->PlayerNotes,FString(TEXT("First character notes")));
    TestTrue(TEXT("Its visited level state is preserved"),First->VisitedLevels.Contains(TEXT("/Game/Maps/L30")));
    TestTrue(TEXT("Its quest completion is preserved"),First->CompletedLevels.Contains(TEXT("/Game/Maps/L22")));
    TestTrue(TEXT("The original Priest slot keeps common help, Cleric spells and its earned page"),
        HasExpectedJournal(First->JournalPages, {300,305,306,307,308,309,407}));
    const auto* NewSlot = LoadPreview(1,Error);
    TestTrue(TEXT("The saved Rogue journal matches the new slot without inherited pages"),
        NewSlot && HasExpectedJournal(NewSlot->JournalPages, {202,204,206,208}));
    const FString FirstOptions=OptionsFor(*First);
    FCharacterStoreFixture Reopened(*FirstOptions);
    if(!Reopened.Valid()){return false;}
    TestEqual(TEXT("A fresh actor reads the correct numeric slot"),Reopened.Player->GetCharacterSlot(),0);
    TestEqual(TEXT("A fresh actor reads the correct name"),Reopened.Player->GetCharacterName(),FString(TEXT("First")));
    TestEqual(TEXT("A fresh actor reads the earned XP"),Reopened.Player->GetExperience(),2500);
    TestFalse(TEXT("Reload retains the original replacement of paralysis by Slow"),Reopened.Player->IsParalyzed());
    TestTrue(TEXT("The previous character retains its own incoming Slow after reload"),Reopened.Player->GetStatusPower(NativeWadRules::SpeedStatus)<0);
    TestTrue(TEXT("A fresh actor reads only that character's inventory"),Reopened.Player->GetCarriedItems()==FirstItems);
    TestEqual(TEXT("F5/F9 target the active character's own canonical"),ResolveCheckpointSlot(*Fixture.Player,FString()),CanonicalSlot(1));
    TestTrue(TEXT("A different character's reserved checkpoint cannot be requested for overwrite"),ResolveCheckpointSlot(*Fixture.Player,CanonicalSlot(0)).IsEmpty());
    TestFalse(TEXT("Production save rejects a cross-character canonical write"),Fixture.Player->SaveWadCheckpoint(CanonicalSlot(0)));
    TestTrue(TEXT("Windows lowercase filename aliases cannot bypass another slot's guard"),ResolveCheckpointSlot(*Fixture.Player,CanonicalSlot(0).ToLower()).IsEmpty());
    TestFalse(TEXT("Actual lowercase cross-slot save refuses before any writes"),Fixture.Player->SaveWadCheckpoint(CanonicalSlot(0).ToLower()));
    TestEqual(TEXT("Allowed lowercase own-slot requests return canonical spelling"),ResolveCheckpointSlot(*Fixture.Player,CanonicalSlot(1).ToLower()),CanonicalSlot(1));
    const FString Prefix=CanonicalSlot(1).LeftChop(FString(TEXT("NativeWadCharacter1")).Len());
    const TArray<FString> RefusedNames={Prefix+RosterSlot,(Prefix+RosterSlot).ToLower(),CanonicalSlot(0)+TEXT("DeletedBackup"),
        (CanonicalSlot(1)+TEXT("DeletedBackup")).ToLower(),TEXT("../")+CanonicalSlot(0),TEXT("folder/../")+CanonicalSlot(0),
        TEXT("folder\\..\\")+CanonicalSlot(0),TEXT("C:")+CanonicalSlot(0),TEXT(".") ,TEXT(".."),CanonicalSlot(0)+TEXT("."),CanonicalSlot(0)+TEXT(" ")};
    for(const auto& Name:RefusedNames)
    {
        TestTrue(TEXT("Reserved roster/backups and filesystem aliases are refused"),ResolveCheckpointSlot(*Fixture.Player,Name).IsEmpty());
        TestFalse(TEXT("Production cannot overwrite a reserved or aliased path"),Fixture.Player->SaveWadCheckpoint(Name));
    }
    TestEqual(TEXT("Existing ordinary explicit review slot remains supported"),ResolveCheckpointSlot(*Fixture.Player,TEXT("NativeWadReviewCompatibility")),FString(TEXT("NativeWadReviewCompatibility")));

    Travel->Quest.BankCopper=777;Travel->PlayerNotes=TEXT("Second notes");
    if(!Fixture.Player->SaveWadCheckpoint()){return false;}
    First=LoadPreview(0,Error);
    const auto* Second=LoadPreview(1,Error);
    if(!First||!Second){return false;}
    TestEqual(TEXT("Saving the second character never replaces the first Bank balance"),First->Quest.BankCopper,int64(12345));
    TestEqual(TEXT("The second character retains its independent Bank balance"),Second->Quest.BankCopper,int64(777));
    auto* WrongIdentity=ReadValidatedCheckpoint(CanonicalSlot(0));
    if(!WrongIdentity){return false;}
    FURL WrongOptions(nullptr,*OptionsFor(*WrongIdentity),TRAVEL_Absolute);
    WrongOptions.AddOption(TEXT("WadCharacterSlot=1"));
    WrongIdentity->PlayerOptions=FString::Join(WrongOptions.Op,TEXT("?"));
    if(!UGameplayStatics::SaveGameToSlot(WrongIdentity,CanonicalSlot(0),0)){return false;}
    TestNull(TEXT("A mismatched saved identity cannot load through another slot"),LoadPreview(0,Error));
    if(!UGameplayStatics::SaveGameToSlot(const_cast<UNativeWadCheckpoint*>(First),CanonicalSlot(0),0)){return false;}
    {
        // Incoming controls share one source owner. Verify paralysis itself in
        // an independent profile where no later Slow has replaced that owner.
        FScopedTestStorage ParalysisStorage;
        FCharacterStoreFixture Paralyzed;
        if(!Paralyzed.Valid()||!Paralyzed.Player->CreateNamedWadCharacter(0,NativeWadRules::PriestClass,TEXT("Paralyzed"))){return false;}
        Paralyzed.Player->ReceiveTrapParalysis();
        TestTrue(TEXT("The independent old character is genuinely paralyzed"),Paralyzed.Player->IsParalyzed());
        if(!Paralyzed.Player->CreateNamedWadCharacter(1,NativeWadRules::RogueClass,TEXT("Unaffected"))){return false;}
        TestFalse(TEXT("A real retained paralysis cannot leak into new character creation"),Paralyzed.Player->IsParalyzed());
        const auto* SavedParalysis=LoadPreview(0,Error);
        if(!SavedParalysis){return false;}
        const FString ParalysisOptions=OptionsFor(*SavedParalysis);
        FCharacterStoreFixture RestoredParalysis(*ParalysisOptions);
        if(!RestoredParalysis.Valid()){return false;}
        TestTrue(TEXT("The separate old character still restores its owned paralysis"),RestoredParalysis.Player->IsParalyzed());
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalCharacterLegacyAndDeletion,"AAOriginal.WAD.Gameplay.CharacterLegacyAndDeletion",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)

bool FAAOriginalCharacterLegacyAndDeletion::RunTest(const FString& Parameters)
{
    using namespace NativeWadCharacters;
    FScopedTestStorage Storage;
    FCharacterStoreFixture Fixture;
    if(!Fixture.Valid()||!Fixture.Player->ChooseWadClass(NativeWadRules::PriestClass)){return false;}
    Fixture.Player->AwardExperience(5000);
    if(!Fixture.Player->SaveWadCheckpoint()){return false;}
    auto* Legacy=ReadValidatedCheckpoint(LegacySlot());
    if(!Legacy){return false;}
    TArray<uint8> Before;
    if(!UGameplayStatics::SaveGameToMemory(Legacy,Before)){return false;}
    FString Error;
    const FString OldName=FString::ChrN(29,TCHAR('L'));
    if(!TestTrue(TEXT("An existing legacy character is copied without running creation"),AdoptLegacy(0,OldName,Error))){return false;}
    const auto* Adopted=LoadPreview(0,Error);
    if(!Adopted){return false;}
    TestEqual(TEXT("Adoption preserves an internal legacy name up to29 characters"),
        FString(FURL(nullptr,*OptionsFor(*Adopted),TRAVEL_Absolute).GetOption(TEXT("WadNameHex="),TEXT(""))).Len(),58);
    TestEqual(TEXT("Adoption retains every owned inventory entry without another kit"),ItemOptions(*Adopted),ItemOptions(*Legacy));
    TestEqual(TEXT("Adoption preserves the purse without another four-gold grant"),Adopted->Quest.GetWalletCopper(),Legacy->Quest.GetWalletCopper());
    Legacy=ReadValidatedCheckpoint(LegacySlot());
    TArray<uint8> After;
    if(!Legacy||!UGameplayStatics::SaveGameToMemory(Legacy,After)){return false;}
    TestTrue(TEXT("The original legacy checkpoint is byte-for-byte unchanged"),Before==After);
    TestFalse(TEXT("Occupied adoption cannot overwrite a character"),AdoptLegacy(0,TEXT("Overwrite"),Error));
    TestFalse(TEXT("Delete requires the caller's explicit confirmation"),Delete(0,TEXT(""),false,Error));
    TestNotNull(TEXT("Canceled deletion leaves the canonical available"),LoadPreview(0,Error));
    TestTrue(TEXT("The confirmed occupied character can be deleted"),Delete(0,TEXT(""),true,Error));
    TestFalse(TEXT("Confirmed deletion removes its active canonical filename"),UGameplayStatics::DoesSaveGameExist(CanonicalSlot(0),0));
    TestTrue(TEXT("Legacy checkpoint survives deleting its adopted copy"),UGameplayStatics::DoesSaveGameExist(LegacySlot(),0));
    TestFalse(TEXT("An empty slot cannot be deleted again"),Delete(0,TEXT(""),true,Error));
    if(!Fixture.Player->CreateNamedWadCharacter(0,NativeWadRules::MageClass,TEXT("Active"))){return false;}
    Fixture.Player->ReceiveTrapParalysis();
    if(!Fixture.Player->SaveWadCheckpoint()){return false;}
    if(!Delete(0,TEXT(""),true,Error)){return false;}
    TestFalse(TEXT("A stale active avatar cannot resurrect a deleted canonical through F5"),Fixture.Player->SaveWadCheckpoint());
    Fixture.Player->ForgetDeletedWadCharacter(0);
    TestEqual(TEXT("The deleted active identity is detached"),Fixture.Player->GetCharacterSlot(),INDEX_NONE);
    TestFalse(TEXT("Detached preview cannot retain the deleted avatar's paralysis"),Fixture.Player->IsParalyzed());
    TestEqual(TEXT("The detached preview retains no deleted inventory"),Fixture.Player->GetCarriedItems().Num(),0);
    TestTrue(TEXT("A new character can occupy the confirmed-deleted slot normally"),Fixture.Player->CreateNamedWadCharacter(0,NativeWadRules::RogueClass,TEXT("New")));
    TestEqual(TEXT("New creation cannot inherit deleted XP"),Fixture.Player->GetExperience(),0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalCharacterLegacyInitialization,"AAOriginal.WAD.Gameplay.CharacterLegacyInitialization",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)

bool FAAOriginalCharacterLegacyInitialization::RunTest(const FString& Parameters)
{
    using namespace NativeWadCharacters;
    FScopedTestStorage Storage;
    FString Error;
    TestTrue(TEXT("No legacy checkpoint is a benign first roster open"),InitializeRosterFromLegacy(Error));
    FCharacterStoreFixture Fixture;
    if(!Fixture.Valid()||!Fixture.Player->ChooseWadClass(NativeWadRules::PriestClass)){return false;}
    Fixture.Player->AwardExperience(321);
    if(!Fixture.Player->SaveWadCheckpoint()){return false;}
    auto* Legacy=ReadValidatedCheckpoint(LegacySlot());
    if(!Legacy){return false;}
    const FString OriginalItems=ItemOptions(*Legacy);
    const int64 OriginalPurse=Legacy->Quest.GetWalletCopper();
    TArray<uint8> OriginalBytes;
    if(!UGameplayStatics::LoadDataFromSlot(OriginalBytes,LegacySlot(),0)){return false;}
    if(!TestTrue(TEXT("The first roster open adopts the actual unnamed legacy save"),InitializeRosterFromLegacy(Error))){return false;}
    FNativeWadCharacterPreview Preview;
    if(!ReadPreview(0,Preview,Error)){return false;}
    TestEqual(TEXT("An unnamed historical character receives the display name Adventurer"),Preview.Name,FString(TEXT("Adventurer")));
    TestEqual(TEXT("The historical class is preserved"),Preview.Class,int32(NativeWadRules::PriestClass));
    TestEqual(TEXT("The historical earned XP is preserved"),Preview.Experience,321);
    auto* Adopted=LoadPreview(0,Error);
    if(!Adopted){return false;}
    TestEqual(TEXT("Automatic adoption grants no second source kit"),ItemOptions(*Adopted),OriginalItems);
    TestEqual(TEXT("Automatic adoption grants no additional creation gold"),Adopted->Quest.GetWalletCopper(),OriginalPurse);
    TArray<uint8> CanonicalBefore,SourceAfter;
    if(!UGameplayStatics::LoadDataFromSlot(CanonicalBefore,CanonicalSlot(0),0)
        ||!UGameplayStatics::LoadDataFromSlot(SourceAfter,LegacySlot(),0)){return false;}
    TestTrue(TEXT("The actual legacy source file bytes are unchanged"),OriginalBytes==SourceAfter);
    TestTrue(TEXT("A second roster open succeeds without another migration"),InitializeRosterFromLegacy(Error));
    TArray<uint8> CanonicalAfter;
    if(!UGameplayStatics::LoadDataFromSlot(CanonicalAfter,CanonicalSlot(0),0)){return false;}
    TestTrue(TEXT("Repeated initialization never rewrites the canonical copy"),CanonicalBefore==CanonicalAfter);
    if(!Delete(0,TEXT(""),true,Error)){return false;}
    TestTrue(TEXT("A roster retained after deletion is already initialized"),InitializeRosterFromLegacy(Error));
    auto* Roster=LoadRoster(Error);
    if(!Roster){return false;}
    TestFalse(TEXT("Deleted adopted characters never reappear from the preserved legacy file"),Roster->Slots[0].bOccupied);
    TestFalse(TEXT("Initialization never resurrects a deleted canonical"),UGameplayStatics::DoesSaveGameExist(CanonicalSlot(0),0));
    if(!UGameplayStatics::LoadDataFromSlot(SourceAfter,LegacySlot(),0)){return false;}
    TestTrue(TEXT("Deletion and repeated initialization still preserve legacy source bytes"),OriginalBytes==SourceAfter);
    {
        FScopedTestStorage NamedStorage;
        FURL Named(nullptr,*OptionsFor(*Legacy),TRAVEL_Absolute);
        Named.AddOption(TEXT("WadNameHex=4F6C643F4865726F"));
        Legacy->PlayerOptions=FString::Join(Named.Op,TEXT("?"));
        if(!UGameplayStatics::SaveGameToSlot(Legacy,LegacySlot(),0)||!InitializeRosterFromLegacy(Error)
            ||!ReadPreview(0,Preview,Error)){return false;}
        TestEqual(TEXT("A valid historical encoded name including punctuation is retained"),Preview.Name,FString(TEXT("Old?Hero")));
    }
    {
        FScopedTestStorage MalformedStorage;
        auto* Incompatible=NewObject<UNativeWadCharacterRoster>();
        if(!UGameplayStatics::SaveGameToSlot(Incompatible,LegacySlot(),0)
            ||!UGameplayStatics::LoadDataFromSlot(OriginalBytes,LegacySlot(),0)){return false;}
        TestFalse(TEXT("An incompatible legacy save is reported instead of adopted"),InitializeRosterFromLegacy(Error));
        TestFalse(TEXT("The incompatibility has an explanatory error"),Error.IsEmpty());
        TestFalse(TEXT("An incompatible source cannot create a canonical copy"),UGameplayStatics::DoesSaveGameExist(CanonicalSlot(0),0));
        if(!UGameplayStatics::LoadDataFromSlot(SourceAfter,LegacySlot(),0)){return false;}
        TestTrue(TEXT("Incompatible source file bytes remain untouched"),OriginalBytes==SourceAfter);
        // Replacing only this test's source with valid data proves the failed
        // attempt did not persist an empty migration marker that blocks retry.
        if(!UGameplayStatics::SaveGameToSlot(Legacy,LegacySlot(),0)){return false;}
        TestTrue(TEXT("A failed attempt does not create a roster or prevent a later valid migration"),InitializeRosterFromLegacy(Error));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalCharacterBeginDestination,"AAOriginal.WAD.Gameplay.CharacterBeginDestination",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalCharacterBeginDestination::RunTest(const FString&)
{
    using namespace NativeWadCharacters;
    FScopedTestStorage Storage;
    FCharacterStoreFixture Fixture;
    if(!Fixture.Valid()){return false;}
    // Give this isolated dummy world's private package a PIE name which the
    // real checkpoint writer resolves to the shipped Town destination. No
    // canonical map UObject or asset is renamed or modified.
    UPackage* Package=Fixture.World->GetOutermost();
    if(!Package||Package==GetTransientPackage()){return false;}
    const FString PrivateName=FString::Printf(TEXT("/Game/Maps/UEDPIE_%u_WadTown"),FGuid::NewGuid().A&0x7fffffffu);
    if(!Package->Rename(*PrivateName,nullptr,REN_DontCreateRedirectors|REN_NonTransactional)){return false;}
    if(!Fixture.Player->CreateNamedWadCharacter(1,NativeWadRules::MageClass,TEXT("Other"))
        ||!Fixture.Player->CreateNamedWadCharacter(0,NativeWadRules::PriestClass,TEXT("Current"))){return false;}
    FString Error;
    auto* Current=LoadPreview(0,Error);auto* Other=LoadPreview(1,Error);
    if(!Current||!Other){return false;}
    TestEqual(TEXT("Actual live fixture checkpoint resolves to Town"),Current->LevelPackage,FString(TEXT("/Game/Maps/WadTown")));
    // Controlled old destinations exercise selection ordering; no engine tick
    // loads these snapshots or treats their synthetic world geometry as proof.
    Current->LevelPackage=Other->LevelPackage=TEXT("/Game/Maps/L30");
    if(!UGameplayStatics::SaveGameToSlot(Current,CanonicalSlot(0),0)
        ||!UGameplayStatics::SaveGameToSlot(Other,CanonicalSlot(1),0)){return false;}
    Fixture.Player->AwardExperience(123);
    if(!TestTrue(TEXT("Beginning the current slot preserves and reloads the latest avatar"),BeginSlot(*Fixture.Player,0,TEXT(""),Error))){return false;}
    const auto* Refreshed=LoadPreview(0,Error);
    if(!Refreshed){return false;}
    TestEqual(TEXT("Presaving current Town replaced the old L30 canonical destination"),Refreshed->LevelPackage,FString(TEXT("/Game/Maps/WadTown")));
    FNativeWadCharacterPreview Stats;
    if(!ReadPreview(0,Stats,Error)){return false;}
    TestEqual(TEXT("Latest unsaved earned XP is retained by the same-slot Begin"),Stats.Experience,123);
    auto& Context=GEngine->GetWorldContextFromWorldChecked(Fixture.World);
    const FURL Same(nullptr,*Context.TravelURL,TRAVEL_Absolute);
    TestEqual(TEXT("Queued same-slot travel uses the refreshed Town, not stale L30"),Same.Map,FString(TEXT("/Game/Maps/WadTown")));
    TestEqual(TEXT("Queued normal restoration names the same canonical slot"),FString(Same.GetOption(TEXT("WadLoad="),TEXT(""))),CanonicalSlot(0));
    Context.TravelURL.Reset();
    if(!TestTrue(TEXT("A different slot remains independently selectable"),BeginSlot(*Fixture.Player,1,TEXT(""),Error))){return false;}
    const FURL Different(nullptr,*Context.TravelURL,TRAVEL_Absolute);
    TestEqual(TEXT("Different-slot Begin keeps that character's actual L30 destination"),Different.Map,FString(TEXT("/Game/Maps/L30")));
    TestEqual(TEXT("Different-slot Begin queues its own canonical identity"),FString(Different.GetOption(TEXT("WadLoad="),TEXT(""))),CanonicalSlot(1));
    const auto* Unchanged=LoadPreview(1,Error);
    if(!Unchanged){return false;}
    TestEqual(TEXT("Preserving current slot cannot rewrite another character's map"),Unchanged->LevelPackage,FString(TEXT("/Game/Maps/L30")));
    Context.TravelURL.Reset(); // Fixture context is destroyed without an engine travel tick.
    return true;
}
