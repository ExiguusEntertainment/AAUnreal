#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "NativeWadPlayer.h"
#include "NativeWadRules.h"
#include "../../AAOriginal/Private/NativeWadCharacters.h"
#include "../../AAOriginal/Private/NativeWadCheckpoint.h"
#include "../../AAOriginal/Private/NativeWadTown.h"
#include "../../AAOriginal/Private/NativeWadOnline.h"

namespace WadCharacterFrontendTests
{
    struct FFixture
    {
        UGameInstance* Instance=nullptr;
        UWorld* World=nullptr;
        ANativeWadPlayer* Player=nullptr;
        ANativeWadTownHUD* HUD=nullptr;
        explicit FFixture(bool bOpenRoster=true)
        {
            Instance=NewObject<UGameInstance>(GEngine);Instance->InitializeStandalone();World=Instance->GetWorld();
            if(!World){return;}
            World->URL=FURL(nullptr,TEXT("/Game/Maps/WadTown?WadClass=0?WadCreated=0?WadRuneRules=1?WadLevel=1?WadXP=0?WadNextXP=2000?WadItems=?WadReady=-1?WadReview"),TRAVEL_Absolute);
            const FURL Town(nullptr,TEXT("/Game/Maps/WadTown?game=/Script/AAOriginal.NativeWadTownGameMode"),TRAVEL_Absolute);
            if(!World->SetGameMode(Town)){return;}
            Player=World->SpawnActor<ANativeWadPlayer>();auto* PC=World->SpawnActor<APlayerController>();
            if(!Player||!PC){return;}
            World->AddController(PC);PC->Possess(Player);Player->DispatchBeginPlay();
            // Runtime class lookup avoids a private generated UCLASS export;
            // the actual original HUD and actual canonical backend are used.
            UClass* Class=FindObject<UClass>(nullptr,TEXT("/Script/AAOriginal.NativeWadTownHUD"));
            if(!Class){return;}
            FActorSpawnParameters Params;Params.Owner=PC;
            HUD=static_cast<ANativeWadTownHUD*>(World->SpawnActor<AHUD>(Class,FTransform::Identity,Params));
            if(HUD){HUD->PostInitializeComponents();if(bOpenRoster){HUD->OpenCharacterRoster();}}
        }
        ~FFixture()
        {
            if(Instance){Instance->Shutdown();}
            if(World){GEngine->DestroyWorldContext(World);World->DestroyWorld(false);}
        }
        bool Valid()const{return World&&Player&&HUD;}
        void Type(const TCHAR* Text)const{for(;*Text;++Text){HUD->CharacterChar(*Text);}}
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWadOnlineRoster,"AAOriginal.WAD.Network.Epic.Roster",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FWadOnlineRoster::RunTest(const FString&)
{
    using namespace NativeWadOnline;
    NativeWadCharacters::FScopedTestStorage Storage;
    FTestBrowser Browser;
    TGuardValue<FTestBrowser*> Guard(TestBrowser,&Browser);
    WadCharacterFrontendTests::FFixture F;
    if (!F.Valid()) { return false; }
    auto Key = [&](FKey K, bool bAlt=false) { F.HUD->CharacterKey(K,bAlt); };
    auto Page = [&]() { return F.HUD->GetCharacterFrontendPage(); };
    Key(EKeys::H,true);
    F.Type(TEXT("Leader"));
    Key(EKeys::Enter);
    TestEqual(TEXT("Missing profile prevents hosting"),Page(),FString(TEXT("ConnectionError")));
    Key(EKeys::Escape);
    Key(EKeys::Escape);
    Key(EKeys::J,true);
    F.Type(TEXT("Guest"));
    Key(EKeys::Tab);
    F.Type(TEXT(" Two"));
    TestEqual(TEXT("Online Join keeps the name field"),F.HUD->GetCharacterDraftName(),FString(TEXT("Guest Two")));
    TestTrue(TEXT("No host address needed"),F.HUD->GetCoopDraftAddress().IsEmpty());
    Key(EKeys::Enter);
    TestEqual(TEXT("Missing profile prevents joining"),Page(),FString(TEXT("ConnectionError")));
    Key(EKeys::Escape);
    Browser.bConfigured=true;
    Key(EKeys::Enter);
    Key(EKeys::Enter);
    TestEqual(TEXT("Empty results cannot join"),Browser.Selection,INDEX_NONE);
    for (int32 I=0;I<10;++I) { Browser.Rows.Add(FString::Printf(TEXT("Host %d"),I)); }
    Key(EKeys::F5);
    TestEqual(TEXT("Refresh after an empty result"),Browser.Searches,2);
    Key(EKeys::PageDown);
    Key(EKeys::Down);
    Key(EKeys::Down);
    Key(EKeys::Enter);
    TestEqual(TEXT("Selection clamps on the last partial page"),Browser.Selection,9);
    Key(EKeys::PageUp);
    Key(EKeys::Enter);
    TestEqual(TEXT("Selection returns to the first page"),Browser.Selection,1);
    Key(EKeys::R);
    Key(EKeys::Enter);
    TestEqual(TEXT("Refresh resets selection"),Browser.Selection,0);
    Key(EKeys::Escape);
    TestEqual(TEXT("Back restores draft"),Page(),FString(TEXT("Join")));
    TestEqual(TEXT("Guest name retained"),F.HUD->GetCharacterDraftName(),FString(TEXT("Guest Two")));
    TestTrue(TEXT("No live connection queued"),GEngine->GetWorldContextFromWorldChecked(F.World).TravelURL.IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalCharacterFrontendCoop,"AAOriginal.WAD.Gameplay.CharacterFrontendCoop",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalCharacterFrontendCoop::RunTest(const FString&)
{
    using namespace WadCharacterFrontendTests;
    using namespace NativeWadCharacters;
    FScopedTestStorage Storage;
    FFixture F;
    if (!F.Valid()) { return false; }
    auto* Data = static_cast<UNativeWadTownData*>(LoadObject<UObject>(nullptr,
        TEXT("/Game/Maps/WadTown_Assets/Town/TownData.TownData")));
    auto* ContentClass = FindObject<UClass>(nullptr, TEXT("/Script/AAOriginal.NativeWadTownContent"));
    if (!Data || !ContentClass) { return false; }
    auto* Content = static_cast<ANativeWadTownContent*>(F.World->SpawnActor(ContentClass));
    if (!Content) { return false; }
    Content->Data = Data;
    auto Key = [&](FKey K, bool bAlt = false) { F.HUD->CharacterKey(K, bAlt); };
    auto Click = [&](int32 X, int32 Y) { F.HUD->ClickCharacterPoint(FVector2D(X, Y)); };
    auto Page = [&]() { return F.HUD->GetCharacterFrontendPage(); };

    // Select an occupied local slot. Host and Join must not reuse its name,
    // overwrite its contents, or require a free single-player slot.
    Key(EKeys::C,true);
    F.Type(TEXT("Local hero"));
    Key(EKeys::Enter);
    if (!TestEqual(TEXT("Fixture creates a real solo hero"), Page(), FString(TEXT("Preview")))) { return false; }
    Key(EKeys::Escape);
    TArray<uint8> Before, After;
    if (!UGameplayStatics::LoadDataFromSlot(Before, CanonicalSlot(0), 0)) { return false; }
    Key(EKeys::H,true);
    TestEqual(TEXT("Alt+H opens the host form"), Page(), FString(TEXT("Host")));
    TestTrue(TEXT("Host uses a separate name"), F.HUD->GetCharacterDraftName().IsEmpty());
    Key(EKeys::Enter);
    TestEqual(TEXT("Empty host names are rejected"), Page(), FString(TEXT("ConnectionError")));
    Click(158,119);
    TestEqual(TEXT("Mouse OK returns to host setup"), Page(), FString(TEXT("Host")));
    F.Type(TEXT("My Host"));
    Key(EKeys::Up);
    TestEqual(TEXT("Previous class wraps around"), F.HUD->GetCharacterDraftClass(),
        int32(NativeWadRules::CharacterClassCount)-1);
    Click(116,126);
    TestEqual(TEXT("Original next button wraps back"), F.HUD->GetCharacterDraftClass(), int32(NativeWadRules::CitizenClass));
    Click(280,187);
    TestEqual(TEXT("Original Cancel returns to the occupied roster"), Page(), FString(TEXT("Roster")));

    Click(270,68);
    TestEqual(TEXT("Join button opens address setup"), Page(), FString(TEXT("Join")));
    F.Type(TEXT("Guest"));
    Key(EKeys::Enter);
    F.Type(TEXT("localhost?WadXP=999"));
    TestEqual(TEXT("Enter advances to the address field"), F.HUD->GetCoopDraftAddress(), FString(TEXT("localhost?WadXP=999")));
    Key(EKeys::Down);
    Click(178,187);
    TestEqual(TEXT("Address with travel options cannot join"), Page(), FString(TEXT("ConnectionError")));
    Key(EKeys::Escape);
    TestEqual(TEXT("Returning preserves the guest name"), F.HUD->GetCharacterDraftName(), FString(TEXT("Guest")));
    TestEqual(TEXT("Returning preserves the guest class"), F.HUD->GetCharacterDraftClass(), 1);
    Key(EKeys::Tab);
    F.Type(TEXT(" Two"));
    TestEqual(TEXT("Tab restores name editing"), F.HUD->GetCharacterDraftName(), FString(TEXT("Guest Two")));
    Key(EKeys::Escape);
    Click(193,68);
    TestEqual(TEXT("Host button is clickable"), Page(), FString(TEXT("Host")));
    Key(EKeys::Escape);
    Key(EKeys::J,true);
    TestEqual(TEXT("Alt+J opens the join form"), Page(), FString(TEXT("Join")));
    Click(207,65);
    F.Type(TEXT("192.168.1.8:7778"));
    Key(EKeys::BackSpace);
    F.Type(TEXT("7"));
    Click(221,23);
    F.Type(TEXT("New guest"));
    TestEqual(TEXT("Mouse selects the direct address field"), F.HUD->GetCoopDraftAddress(), FString(TEXT("192.168.1.8:7777")));
    TestEqual(TEXT("Mouse returns to hero name"), F.HUD->GetCharacterDraftName(), FString(TEXT("New guest")));
    Key(EKeys::Escape);
    TestTrue(TEXT("No failed or canceled setup modifies the current solo hero"),
        F.Player->GetCharacterName()==TEXT("Local hero") && UGameplayStatics::LoadDataFromSlot(After,CanonicalSlot(0),0) && Before==After);
    TestTrue(TEXT("Canceled setup never queued travel"), GEngine->GetWorldContextFromWorldChecked(F.World).TravelURL.IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalCharacterFrontendEmptyBag,"AAOriginal.WAD.Gameplay.CharacterFrontendEmptyBag",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalCharacterFrontendEmptyBag::RunTest(const FString&)
{
    using namespace WadCharacterFrontendTests;
    using namespace NativeWadCharacters;
    FScopedTestStorage Storage;
    FFixture F(false);
    if (!F.Valid() || !F.Player->SaveWadCheckpoint()) { return false; }
    auto* Legacy = ReadValidatedCheckpoint(LegacySlot());
    if (!TestNotNull(TEXT("Isolated empty legacy checkpoint"), Legacy)) { return false; }
    // Keep the real empty-inventory serialization. Resolve the fixture's transient
    // package to the Town destination so Begin can queue an ordinary load.
    Legacy->LevelPackage = TEXT("/Game/Maps/WadTown");
    Legacy->Version = 4;
    TestTrue(TEXT("Writer omits all three lists for an empty player"),
        !Legacy->PlayerOptions.Contains(TEXT("WadItems=")) && !Legacy->PlayerOptions.Contains(TEXT("WadWorn="))
        && !Legacy->PlayerOptions.Contains(TEXT("WadJewelry=")));
    if (!UGameplayStatics::SaveGameToSlot(Legacy, LegacySlot(), 0)) { return false; }
    F.HUD->OpenCharacterRoster();
    TArray<uint8> Before, After;
    if (!UGameplayStatics::LoadDataFromSlot(Before, CanonicalSlot(0), 0)) { return false; }
    F.HUD->CharacterKey(EKeys::L, true);
    TestEqual(TEXT("Load opens Adventurer instead of an unavailable message"),
        F.HUD->GetCharacterFrontendPage(), FString(TEXT("Preview")));
    FNativeWadCharacterPreview Preview;
    FString Error;
    if (!TestTrue(TEXT("Empty-bag preview succeeds"), ReadPreview(0, Preview, Error))) { return false; }
    TestEqual(TEXT("Adopted character keeps the fallback name"), Preview.Name, FString(TEXT("Adventurer")));
    TestTrue(TEXT("No equipment, runes or starter kit are invented"),
        Preview.CarriedItems.IsEmpty() && Preview.ReadySlot == INDEX_NONE
        && Preview.WornSlots.Num() == NativeWadRules::EquipmentSlotCount
        && !Preview.WornSlots.ContainsByPredicate([](int32 Slot) { return Slot != INDEX_NONE; }));
    F.HUD->CharacterKey(EKeys::Enter);
    auto& Context = GEngine->GetWorldContextFromWorldChecked(F.World);
    const FURL Destination(nullptr, *Context.TravelURL, TRAVEL_Absolute);
    Context.TravelURL.Reset();
    TestEqual(TEXT("Begin sends the empty character to Town"), Destination.Map, FString(TEXT("/Game/Maps/WadTown")));
    TestEqual(TEXT("Begin selects the adopted save"), FString(Destination.GetOption(TEXT("WadLoad="),TEXT(""))), CanonicalSlot(0));
    TestTrue(TEXT("Preview and Begin preserve the original canonical bytes"),
        UGameplayStatics::LoadDataFromSlot(After, CanonicalSlot(0), 0) && Before == After);
    auto* Invalid = LoadPreview(0, Error);
    if (!Invalid) { return false; }
    Invalid->PlayerOptions += TEXT("?WadWorn=-1");
    if (!UGameplayStatics::SaveGameToSlot(Invalid, CanonicalSlot(0), 0)) { return false; }
    TestFalse(TEXT("An explicitly truncated equipment list still fails"), ReadPreview(0, Preview, Error));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalCharacterFrontendTitle,"AAOriginal.WAD.Gameplay.CharacterFrontendTitle",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalCharacterFrontendTitle::RunTest(const FString&)
{
    using namespace WadCharacterFrontendTests;
    NativeWadCharacters::FScopedTestStorage Storage;
    for (const auto& SkipKey : {EKeys::Enter, EKeys::LeftMouseButton, EKeys::Escape})
    {
        FFixture F(false);
        if (!F.Valid()) { return false; }
        F.World->URL = FURL(nullptr,TEXT("/Game/Maps/WadTown?WadTitlePreview"),TRAVEL_Absolute);
        F.HUD->OpenCharacterRoster(true);
        TestEqual(TEXT("Opt-in startup shows the title first"), F.HUD->GetCharacterFrontendPage(), FString(TEXT("Title")));
        F.HUD->CharacterKey(SkipKey);
        TestEqual(TEXT("Skip is consumed without activating the roster"), F.HUD->GetCharacterFrontendPage(), FString(TEXT("Roster")));
        F.HUD->OpenCharacterRoster();
        TestEqual(TEXT("Reopening the roster does not replay the title"), F.HUD->GetCharacterFrontendPage(), FString(TEXT("Roster")));
        F.HUD->CharacterKey(EKeys::C, true);
        TestEqual(TEXT("First post-skip command reaches the roster"), F.HUD->GetCharacterFrontendPage(), FString(TEXT("Create")));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalCharacterFrontendEdit,"AAOriginal.WAD.Gameplay.CharacterFrontendEdit",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalCharacterFrontendEdit::RunTest(const FString&)
{
    using namespace WadCharacterFrontendTests;
    using namespace NativeWadCharacters;
    FScopedTestStorage Storage;FFixture F;
    if(!F.Valid()){return false;}
    TestEqual(TEXT("Original frontend begins with the five-slot roster"),F.HUD->GetCharacterFrontendPage(),FString(TEXT("Roster")));
    TestEqual(TEXT("Fresh original roster selects slot zero"),F.HUD->GetSelectedCharacterSlot(),0);
    F.HUD->CharacterKey(EKeys::C,true);
    TestEqual(TEXT("Original Alt+C enters source creation"),F.HUD->GetCharacterFrontendPage(),FString(TEXT("Create")));
    F.Type(TEXT("ABCDEFGHIJKLMNOPQRSTUVWXYZ"));
    TestEqual(TEXT("Normal text handler enforces the original24-character field"),F.HUD->GetCharacterDraftName(),FString(TEXT("ABCDEFGHIJKLMNOPQRSTUVWX")));
    F.HUD->CharacterKey(EKeys::Home);F.HUD->CharacterKey(EKeys::Delete);F.HUD->CharacterKey(EKeys::End);F.HUD->CharacterKey(EKeys::BackSpace);
    TestEqual(TEXT("Name Home/Delete/End/Backspace edit actual source field content"),F.HUD->GetCharacterDraftName(),FString(TEXT("BCDEFGHIJKLMNOPQRSTUVW")));
    F.HUD->CharacterKey(EKeys::Escape);
    FString Error;auto* Roster=LoadRoster(Error);
    TestTrue(TEXT("Cancel creates no character or starter inventory"),Roster&&!Roster->Slots[0].bOccupied&&F.Player->GetCharacterSlot()==INDEX_NONE);
    F.HUD->CharacterKey(EKeys::Up);
    TestEqual(TEXT("Roster keyboard wraps within exactly five slots"),F.HUD->GetSelectedCharacterSlot(),4);
    F.HUD->CharacterKey(EKeys::Down);F.HUD->CharacterKey(EKeys::C,true);
    for(int32 I=0;I<4;++I){F.HUD->CharacterKey(EKeys::Right);}
    F.Type(TEXT("Frontend?Priest"));F.HUD->CharacterKey(EKeys::Enter);
    TestEqual(TEXT("Normal accept saves and opens original load-preview screen"),F.HUD->GetCharacterFrontendPage(),FString(TEXT("Preview")));
    TestEqual(TEXT("Original defaultCitizen plus four Right presses selectsPriest"),F.Player->GetCharacterClass(),int32(NativeWadRules::PriestClass));
    TestEqual(TEXT("Normal creation preserves punctuation and identity"),F.Player->GetCharacterName(),FString(TEXT("Frontend?Priest")));
    FNativeWadCharacterPreview Preview;
    TestTrue(TEXT("The frontend used real disk canonical creation, not a UI-only kit"),ReadPreview(0,Preview,Error));
    TestEqual(TEXT("Detached preview restores selected class"),Preview.Class,int32(NativeWadRules::PriestClass));
    TestEqual(TEXT("Character creation awards no campaign experience"),Preview.Experience,0);
    const TArray<int32> EarnedItems=F.Player->GetCarriedItems();
    F.Player->AwardExperience(123);
    F.HUD->OpenCharacterRoster();
    if(!TestTrue(TEXT("Opening the roster refreshes the actual active named checkpoint"),ReadPreview(0,Preview,Error))){return false;}
    TestEqual(TEXT("The roster previews live earned XP rather than the prior canonical snapshot"),Preview.Experience,123);
    TestEqual(TEXT("Opening the roster awards no additional XP"),F.Player->GetExperience(),123);
    TestTrue(TEXT("Opening the roster never grants a second starter kit"),F.Player->GetCarriedItems()==EarnedItems);
    F.HUD->CharacterKey(EKeys::L,true);
    TestEqual(TEXT("Normal Load presents the freshly saved active character"),F.HUD->GetCharacterFrontendPage(),FString(TEXT("Preview")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalCharacterFrontendDelete,"AAOriginal.WAD.Gameplay.CharacterFrontendDelete",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalCharacterFrontendDelete::RunTest(const FString&)
{
    using namespace WadCharacterFrontendTests;
    using namespace NativeWadCharacters;
    FScopedTestStorage Storage;FFixture F;
    if(!F.Valid()){return false;}
    F.HUD->CharacterKey(EKeys::C,true);F.Type(TEXT("Delete Test"));F.HUD->CharacterKey(EKeys::Enter);
    if(!TestEqual(TEXT("Character exists before password UI"),F.HUD->GetCharacterFrontendPage(),FString(TEXT("Preview")))){return false;}
    F.HUD->CharacterKey(EKeys::S,true);
    TestEqual(TEXT("Original Alt+S enters optional new-password prompt"),F.HUD->GetCharacterFrontendPage(),FString(TEXT("NewPassword")));
    F.Type(TEXT("Secret"));F.HUD->CharacterKey(EKeys::Enter);F.HUD->CharacterKey(EKeys::Enter);
    FString Error;
    TestTrue(TEXT("Normal password prompt writes the actual case-insensitive local gate"),CheckPassword(0,TEXT("sECRET"),Error));
    F.HUD->CharacterKey(EKeys::Escape);F.HUD->CharacterKey(EKeys::D,true);
    TestEqual(TEXT("Protected delete requires original password prompt first"),F.HUD->GetCharacterFrontendPage(),FString(TEXT("DeletePassword")));
    F.Type(TEXT("wrong"));F.HUD->CharacterKey(EKeys::Enter);F.HUD->CharacterKey(EKeys::Enter);
    TestNotNull(TEXT("Incorrect delete password leaves canonical character intact"),LoadPreview(0,Error));
    F.HUD->CharacterKey(EKeys::D,true);F.Type(TEXT("SECRET"));F.HUD->CharacterKey(EKeys::Enter);
    TestEqual(TEXT("Correct password still requires explicit destructive confirmation"),F.HUD->GetCharacterFrontendPage(),FString(TEXT("DeleteConfirm")));
    F.HUD->CharacterKey(EKeys::Escape);F.HUD->CharacterKey(EKeys::Enter);
    TestNotNull(TEXT("Original No/cancel confirmation preserves actual character"),LoadPreview(0,Error));
    F.HUD->CharacterKey(EKeys::D,true);F.Type(TEXT("secret"));F.HUD->CharacterKey(EKeys::Enter);F.HUD->CharacterKey(EKeys::Enter);
    TestNull(TEXT("Confirmed normal UI delete removes actual canonical checkpoint"),LoadPreview(0,Error));
    TestEqual(TEXT("Deleting the active slot invalidates runtime identity"),F.Player->GetCharacterSlot(),INDEX_NONE);
    F.HUD->CharacterKey(EKeys::Enter);F.HUD->CharacterKey(EKeys::Escape);
    TestEqual(TEXT("A deleted active character cannot cancel back into gameplay"),F.HUD->GetCharacterFrontendPage(),FString(TEXT("Roster")));
    TestNull(TEXT("Leaving the prompt cannot resurrect the deleted character"),LoadPreview(0,Error));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalCharacterFrontendLegacy,"AAOriginal.WAD.Gameplay.CharacterFrontendLegacy",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalCharacterFrontendLegacy::RunTest(const FString&)
{
    using namespace WadCharacterFrontendTests;
    using namespace NativeWadCharacters;
    FScopedTestStorage Storage;
    int32 Carried=0;
    {
        // Real old unnumbered save in isolated storage, before any roster exists.
        FFixture Legacy(false);
        if(!Legacy.Valid()||!Legacy.Player->ChooseWadClass(NativeWadRules::PriestClass)
            ||!Legacy.Player->CollectItem(435)){return false;}
        Legacy.Player->AwardExperience(321);Carried=Legacy.Player->GetCarriedItems().Num();
        if(!TestTrue(TEXT("The compatible old hero exists on disk"),Legacy.Player->SaveWadCheckpoint())){return false;}
    }
    TArray<uint8> LegacyBefore,LegacyAfter;
    if(!UGameplayStatics::LoadDataFromSlot(LegacyBefore,LegacySlot(),0)){return false;}
    FFixture Fresh(false);
    if(!Fresh.Valid()){return false;}
    TestEqual(TEXT("Fresh frontend avatar starts with no old hero inventory"),Fresh.Player->GetCarriedItems().Num(),0);
    Fresh.HUD->OpenCharacterRoster();
    if(!UGameplayStatics::LoadDataFromSlot(LegacyAfter,LegacySlot(),0)){return false;}
    TestTrue(TEXT("Browsing the legacy roster leaves the original unnumbered file byte-for-byte unchanged"),LegacyBefore==LegacyAfter);
    TestEqual(TEXT("Opening the original roster adopts compatible legacy into visible slot zero"),Fresh.HUD->GetSelectedCharacterSlot(),0);
    Fresh.HUD->CharacterKey(EKeys::L,true);
    TestEqual(TEXT("Ordinary original Load reaches the adopted hero preview"),Fresh.HUD->GetCharacterFrontendPage(),FString(TEXT("Preview")));
    FString Error;FNativeWadCharacterPreview P;
    if(!TestTrue(TEXT("The normal frontend exposes a genuine canonical copy"),ReadPreview(0,P,Error))){return false;}
    TestEqual(TEXT("Legacy fallback name is shown without recreating the class"),P.Name,FString(TEXT("Adventurer")));
    TestEqual(TEXT("Legacy class survives frontend adoption"),P.Class,int32(NativeWadRules::PriestClass));
    TestEqual(TEXT("Legacy earned experience survives frontend adoption"),P.Experience,321);
    TestEqual(TEXT("Legacy inventory count is copied exactly, with no second kit"),P.CarriedItems.Num(),Carried);
    TestTrue(TEXT("Previously owned nonstarter jewelry remains in the detached preview"),P.CarriedItems.Contains(435));
    TestEqual(TEXT("Opening a detached preview grants nothing to the fresh active avatar"),Fresh.Player->GetCarriedItems().Num(),0);
    Fresh.HUD->CharacterKey(EKeys::Escape);Fresh.HUD->CharacterKey(EKeys::D,true);
    Fresh.HUD->CharacterKey(EKeys::Enter);Fresh.HUD->CharacterKey(EKeys::Enter);
    Fresh.HUD->OpenCharacterRoster();Fresh.HUD->CharacterKey(EKeys::L,true);
    TestEqual(TEXT("Existing empty roster does not silently re-adopt a deliberately deleted legacy copy"),Fresh.HUD->GetCharacterFrontendPage(),FString(TEXT("Message")));
    TestNull(TEXT("Reopening the frontend cannot resurrect the deleted canonical"),LoadPreview(0,Error));
    return true;
}
