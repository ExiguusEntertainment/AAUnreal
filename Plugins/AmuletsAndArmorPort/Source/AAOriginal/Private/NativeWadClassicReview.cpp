// Explicit, editor-only rendered exercise of the real classic UI. Use a new
// -UserDir=.../ClassicUI-* and WadTown?WadTitlePreview with -unattended.
#include "NativeWadTown.h"

#if WITH_EDITOR
#include "Containers/Ticker.h"
#include "NativeWadHudData.h"
#include "Engine/GameInstance.h"
#include "NativeWadCheckpoint.h"
#include "NativeWadNotes.h"
#include "Widgets/SWidget.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

namespace WadClassicReview
{
    struct FSession
    {
        FName Context;
        FString Output;
        int32 Step = 0;
        int32 WaitFrames = 8;
        int32 Mana = 0;
        int32 IntroShot = 0;
        int32 StockShot = 0;
        TSharedPtr<SWidget> NotesDriver;
        double NextShot = 0.;
        double Started = FPlatformTime::Seconds();
        FString PendingImage;

        bool Finish(const TCHAR* Error = nullptr) const
        {
            if (Error) { UE_LOG(LogTemp, Error, TEXT("Classic UI review step %d failed: %s"), Step, Error); }
            else { UE_LOG(LogTemp, Display, TEXT("Classic UI review passed, captures in %s"), *Output); }
            FPlatformMisc::RequestExit(false);
            return false;
        }

        bool Tick()
        {
            if (FPlatformTime::Seconds() - Started > 100) { return Finish(TEXT("timeout")); }
            if (WaitFrames-- > 0 || FScreenshotRequest::IsScreenshotRequested() || FPlatformTime::Seconds() < NextShot) { return true; }
            if (!PendingImage.IsEmpty())
            {
                if (IFileManager::Get().FileSize(*PendingImage) <= 0) { return Finish(TEXT("missing screenshot")); }
                PendingImage.Reset();
            }
            UWorld* World = nullptr;
            for (const auto& Entry : GEngine->GetWorldContexts())
            {
                if (Entry.ContextHandle == Context) { World = Entry.World(); break; }
            }
            auto* PC = World ? World->GetFirstPlayerController() : nullptr;
            auto* Player = PC ? Cast<ANativeWadPlayer>(PC->GetPawn()) : nullptr;
            auto* HUD = PC ? PC->GetHUD<ANativeWadTownHUD>() : nullptr;
            if (!HUD || !Player) { return true; }
            int32 W = 0, H = 0;
            PC->GetViewportSize(W,H);
            const double Scale = FMath::Min(W / 320., H / 200.);
            if (Scale <= 0.) { return true; }
            const auto Pixel = [&](double X, double Y)
            {
                return (FVector2D(W,H) - FVector2D(320,200)*Scale)*0.5 + FVector2D(X,Y)*Scale;
            };
            const auto Click = [&](double X, double Y)
            {
                HUD->PressPointer(Pixel(X,Y));
                HUD->ReleasePointer(Pixel(X,Y));
            };
            const auto Capture = [&](const TCHAR* Name)
            {
                PendingImage = Output / FString::Printf(TEXT("%02d-%s.png"),Step,Name);
                FScreenshotRequest::RequestScreenshot(PendingImage, false, false);
            };
            WaitFrames = 4;
            switch (Step)
            {
            case 0:
                if (HUD->GetCharacterFrontendPage()!=TEXT("Title")) { return Finish(TEXT("missing intro")); }
                Capture(TEXT("Intro")); break;
            case 1:
                // Exercise natural completion as well as the separate skip tests.
                if (HUD->GetCharacterFrontendPage()==TEXT("Title"))
                {
                    if (IntroShot == 0 && World->GetRealTimeSeconds() >= 7.)
                    {
                        Capture(TEXT("Presents"));
                        ++IntroShot;
                    }
                    else if (IntroShot == 1 && World->GetRealTimeSeconds() >= 13.)
                    {
                        Capture(TEXT("Title"));
                        ++IntroShot;
                    }
                    else if (IntroShot == 2 && World->GetRealTimeSeconds() >= 26.)
                    {
                        Capture(TEXT("Story"));
                        ++IntroShot;
                    }
                    return true;
                }
                if (IntroShot != 3) { return Finish(TEXT("intro did not reach the title")); }
                break;
            case 2:
                if (HUD->GetCharacterFrontendPage()!=TEXT("Roster")) { return Finish(TEXT("roster after title")); }
                Capture(TEXT("Roster")); break;
            case 3: HUD->PressPointer(Pixel(216,54)); break;
            case 4:
                if (HUD->GetCharacterFrontendPage()!=TEXT("Roster")) { return Finish(TEXT("premature Create")); }
                Capture(TEXT("CreatePressed")); break;
            case 5: HUD->ReleasePointer(Pixel(216,54)); break;
            case 6:
                if (HUD->GetCharacterFrontendPage()!=TEXT("Create")) { return Finish(TEXT("creation button release")); }
                for (int32 I=0; I<NativeWadRules::PriestClass; ++I) { HUD->CharacterKey(EKeys::Right); }
                for (TCHAR C : FString(TEXT("Review"))) { HUD->CharacterChar(C); }
                HUD->CharacterKey(EKeys::Enter);
                break;
            case 7:
                if (HUD->GetCharacterFrontendPage()!=TEXT("Preview")) { return Finish(TEXT("character preview")); }
                HUD->CharacterKey(EKeys::Enter);
                break;
            case 8:
                if (!Player->HasRestoredWadCheckpoint()) { return true; }
                if (HUD->GetJournalPageId()!=0 || HUD->GetOpenBanner()!=TEXT("Journal")) { return Finish(TEXT("initial help")); }
                Capture(TEXT("Help")); break;
            case 9: Click(70,22); break;
            case 10:
                if (!Player->GetInteractionMessage().Contains(TEXT("inn"))) { return Finish(TEXT("Inn")); }
                Capture(TEXT("Inn")); break;
            case 11:
                Mana = Player->GetMana();
                Click(272,175); Click(289,175);
                if (Player->GetRunes()!=TEXT("45")) { return Finish(TEXT("Inn runes")); }
                Capture(TEXT("Runes")); break;
            case 12:
                Click(249,188);
                if (Player->GetMana() >= Mana-50) { return Finish(TEXT("Inn cast")); }
                Capture(TEXT("Cast"));
                // The healing flash affects the entire screen. Let it expire before
                // comparing any individual animated jewelry pixels.
                NextShot = FPlatformTime::Seconds() + 1.5;
                break;
            case 13: Click(201,10); break;
            case 14: Click(173,23); break;
            case 15:
                if (HUD->GetOpenBanner()!=TEXT("Inventory") || !Player->GetInteractionMessage().Contains(TEXT("bank"))) { return Finish(TEXT("Bank")); }
                Capture(TEXT("Bank")); NextShot = FPlatformTime::Seconds() + 0.45; break;
            case 16: Capture(TEXT("BankGlow")); break;
            case 17:
            {
                const auto Ring = HUD->ServiceStockItemCenter(400);
                const auto Before = Player->GetInteractionMessage();
                HUD->BeginPointerLook();
                if (!HUD->IsPointerLookHeld() || Player->GetInteractionMessage()!=Before) { return Finish(TEXT("eye press")); }
                HUD->EndPointerLook(Pixel(Ring.X,Ring.Y));
                if (HUD->IsPointerLookHeld() || Player->GetInteractionMessage()==Before || Player->GetMouseHandItem()!=0)
                { return Finish(TEXT("eye release on ring")); }
                Capture(TEXT("BankInspect")); break;
            }
            case 18: Click(29,161); break;
            case 19:
                if (HUD->GetOpenBanner()!=TEXT("Equipment")) { return Finish(TEXT("equipment")); }
                Capture(TEXT("Equipment")); break;
            case 20: Click(201,10); break;
            case 21: Click(123,22); break;
            case 22:
                if (!Player->GetInteractionMessage().Contains(TEXT("store"))) { return Finish(TEXT("Store")); }
                Capture(TEXT("Store")); break;
            case 23:
            {
                auto* Travel = World->GetGameInstance()->GetSubsystem<UNativeWadTravelState>();
                if (!Travel) { return Finish(TEXT("no Town state")); }
                if (StockShot == 0)
                {
                    const int32 Page = HUD->ServiceStockItemPage(707);
                    if (Page < 0 || Travel->Quest.ShopTier != 0) { return Finish(TEXT("starting store stock")); }
                    HUD->Scroll(Page - HUD->GetServiceStockPage());
                    ++StockShot;
                    return true;
                }
                if (StockShot == 1)
                {
                    if (HUD->ServiceStockItemCenter(707).X < 0) { return Finish(TEXT("missing chain leggings")); }
                    Capture(TEXT("Leggings"));
                    ++StockShot;
                    return true;
                }
                // Art fixture only. The opening Store has no enchanted stock.
                // Preview the next tier without buying or saving anything.
                if (StockShot == 2)
                {
                    Travel->Quest.ShopTier = 1;
                    const int32 Page = HUD->ServiceStockItemPage(900);
                    if (Page < 0) { return Finish(TEXT("missing tier-one stock")); }
                    HUD->Scroll(Page - HUD->GetServiceStockPage());
                    ++StockShot;
                    return true;
                }
                if (StockShot == 3 || StockShot == 4)
                {
                    if (HUD->ServiceStockItemCenter(900).X < 0) { return Finish(TEXT("missing wand")); }
                    Capture(StockShot == 3 ? TEXT("Wands") : TEXT("WandsGlow"));
                    NextShot = FPlatformTime::Seconds() + 0.45;
                    ++StockShot;
                    return true;
                }
                Travel->Quest.ShopTier = 0;
                Click(201,10);
                break;
            }
            case 24: Click(24,22); break;
            case 25:
                if (HUD->AllowsBannerInput()) { return Finish(TEXT("quest dialog is not modal")); }
                Capture(TEXT("Quest")); break;
            case 26: Click(188,169); break; // Cancel quest
            case 27: Click(172,22); break;
            case 28:
                if (!Player->GetInteractionMessage().Contains(TEXT("bank"))) { return Finish(TEXT("reopen Bank")); }
                Click(123,47); // Gold deposit
                break;
            case 29:
                if (!Player->GetInteractionMessage().Contains(TEXT("Deposited"))) { return Finish(TEXT("deposit gold")); }
                Capture(TEXT("Deposit")); break;
            case 30: Click(135,58); break; // Make change for silver
            case 31:
                if (!Player->GetInteractionMessage().Contains(TEXT("Withdrew"))) { return Finish(TEXT("withdraw silver")); }
                Capture(TEXT("Withdraw")); break;
            case 32: Click(46,175); break;
            case 33:
                if (HUD->GetOpenBanner()!=TEXT("Finances")) { return Finish(TEXT("Finances")); }
                Capture(TEXT("Finances")); break;
            case 34: Click(12,189); break;
            case 35:
                if (HUD->GetOpenBanner()!=TEXT("Ammo")) { return Finish(TEXT("Ammo")); }
                Capture(TEXT("Ammo")); break;
            case 36: Click(30,175); break;
            case 37:
                if (!HUD->IsComOpen()) { return Finish(TEXT("COM")); }
                Click(232,17 + 2 * UNativeWadHudData::LoadCatalog()->Tiny.Height + 1);
                break;
            case 38: Click(254,101); break;
            case 39:
                if (!Player->GetInteractionMessage().Contains(TEXT("Greetings"))) { return Finish(TEXT("COM Say")); }
                Capture(TEXT("COM")); break;
            case 40:
                for (TCHAR C : FString(TEXT("Testing COM"))) { HUD->HandleNotesCharacter(C); }
                HUD->HandleNotesKey(EKeys::Enter);
                if (Player->GetInteractionMessage()!=TEXT("Testing COM")) { return Finish(TEXT("local COM text")); }
                Click(308,9);
                break;
            case 41: Click(201,10); break;
            case 42:
                if (HUD->IsCharacterFrontendOpen() || HUD->InspectStock({15,87}) != INDEX_NONE) { return Finish(TEXT("Bank X")); }
                Capture(TEXT("Town")); break;
            case 43: Click(30,189); break;
            case 44:
                if (!HUD->IsNotesOpen()) { return Finish(TEXT("Notes")); }
                for (int32 I=1; I<=36; ++I)
                {
                    for (TCHAR C : FString::Printf(TEXT("Line %d\n"),I)) { HUD->HandleNotesCharacter(C); }
                }
                HUD->HandleNotesKey(EKeys::Home,true);
                break;
            case 45:
            case 46:
            {
                // Deliver Slate events with left held across a real redraw.
                // Exercise the widget's DPI conversion at half viewport size.
                const auto Geometry = FGeometry::MakeRoot(FVector2D(W,H) * 0.5,FSlateLayoutTransform(2.f));
                const auto Start = Pixel(311,33);
                const auto End = Pixel(295,115); // cross the edge of the captured track
                const TSet<FKey> Held{EKeys::LeftMouseButton}, Released;
                if (Step == 45)
                {
                    if (HUD->GetNotesScroll()!=0) { return Finish(TEXT("Notes start")); }
                    NotesDriver = MakeNativeWadNotesInput(*HUD);
                    const auto Down = NotesDriver->OnMouseButtonDown(Geometry,
                        FPointerEvent(0,Start,Start,Held,EKeys::LeftMouseButton,0,FModifierKeysState()));
                    if (Down.GetMouseCaptor()!=NotesDriver || !HUD->IsDraggingScrollbar()) { return Finish(TEXT("Notes capture")); }
                    Capture(TEXT("NotesTop"));
                    break;
                }
                if (!HUD->IsDraggingScrollbar()) { return Finish(TEXT("Notes lost capture across redraw")); }
                NotesDriver->OnMouseMove(Geometry,FPointerEvent(0,End,Start,Held,EKeys::Invalid,0,FModifierKeysState()));
                if (HUD->GetNotesScroll()<=0) { return Finish(TEXT("Notes drag")); }
                NotesDriver->OnMouseButtonUp(Geometry,
                    FPointerEvent(0,End,End,Released,EKeys::LeftMouseButton,0,FModifierKeysState()));
                if (HUD->IsDraggingScrollbar()) { return Finish(TEXT("Notes release")); }
                NotesDriver.Reset();
                Capture(TEXT("NotesBottom")); break;
            }
            case 47: Click(308,9); break;
            case 48: Click(201,10); break;
            case 49:
                if (HUD->GetCharacterFrontendPage()!=TEXT("Roster")) { return Finish(TEXT("Town Hall X")); }
                Capture(TEXT("TownExit")); break;
            default: return Finish();
            }
            ++Step;
            return true;
        }
    };

    static FAutoConsoleCommandWithWorld Run(TEXT("aa.ReviewClassicUI"),
        TEXT("Capture the classic interface on an isolated, empty Town profile."),
        FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
        {
            FString Profile;
            FParse::Value(FCommandLine::Get(), TEXT("UserDir="), Profile);
            FPaths::NormalizeDirectoryName(Profile);
            const auto* Context = World ? GEngine->GetWorldContextFromWorld(World) : nullptr;
            if (!Context || !World->IsGameWorld() || !World->URL.HasOption(TEXT("WadTitlePreview"))
                || !FParse::Param(FCommandLine::Get(),TEXT("unattended"))
                || !FPaths::GetCleanFilename(Profile).StartsWith(TEXT("ClassicUI-"))
                || !FPaths::IsUnderDirectory(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()), Profile)
                || IFileManager::Get().DirectoryExists(*(FPaths::ProjectSavedDir()/TEXT("SaveGames"))))
            {
                UE_LOG(LogTemp, Error, TEXT("Classic UI review requires a fresh isolated profile."));
                return;
            }
            auto Session = MakeShared<FSession>();
            Session->Context = Context->ContextHandle;
            Session->Output = Profile / TEXT("Screens");
            IFileManager::Get().MakeDirectory(*Session->Output, true);
            FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Session](float){ return Session->Tick(); }));
        }));
}
#endif
