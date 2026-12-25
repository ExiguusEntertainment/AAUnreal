#include "NativeWadCheckpoint.h"
#include "NativeWadPlayer.h"
#include "NativeWadTown.h"

#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "InputKeyEventArgs.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "Misc/Parse.h"

namespace
{
    struct FQuestAbortReview
    {
        FName Context;
        double Started = FPlatformTime::Seconds();
        double PauseGameTime = 0;
        int32 Phase = 0;
        int32 BeforeXP = 0;
        int32 BeforeStock = 0;
        int64 BeforeWallet = 0;
        int64 BeforeBank = 0;
        TArray<int32> BeforeItems;
        bool bBeforeMouseLook = false;

        bool Finish(const TCHAR* Error = nullptr)
        {
            if (Error) { UE_LOG(LogTemp, Error, TEXT("Quest abort review failed at phase %d: %s"), Phase, Error); }
            else { UE_LOG(LogTemp, Display, TEXT("Quest abort review passed")); }
            UE_LOG(LogTemp, Display, TEXT("Native WAD port review finished"));
            return false;
        }

        bool Tick()
        {
            if (FPlatformTime::Seconds() - Started > 180) { return Finish(TEXT("timed out")); }
            const auto* WorldContext = GEngine->GetWorldContextFromHandle(Context);
            UWorld* World = WorldContext ? WorldContext->World() : nullptr;
            APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
            auto* Player = Controller ? Cast<ANativeWadPlayer>(Controller->GetPawn()) : nullptr;
            if (!Player) { return true; }
            auto* Travel = Player->GetGameInstance()->GetSubsystem<UNativeWadTravelState>();
            auto* TownHUD = Controller->GetHUD<ANativeWadTownHUD>();
            auto* HUD = Controller->GetHUD<ANativeWadHUD>();
            const auto Key = [Controller](FKey Value)
            {
                const auto Device = IPlatformInputDeviceMapper::Get().GetDefaultInputDevice();
                for (const auto Event : {IE_Pressed, IE_Released})
                {
                    Controller->InputKey(FInputKeyEventArgs(nullptr, Device, Value, Event, FPlatformTime::Cycles64()));
                }
            };
            const auto Click = [Controller, HUD](FVector2D Point)
            {
                int32 W, H;
                Controller->GetViewportSize(W, H);
                const double Scale = FMath::Min(W / 320.0, H / 200.0);
                HUD->ClickHUD((FVector2D(W, H) - FVector2D(320, 200) * Scale) * 0.5 + Point * Scale);
            };
            switch (Phase)
            {
            case 0:
                if (!TownHUD || !Player->HasRestoredWadCheckpoint()) { return true; }
                if (TownHUD->IsCharacterFrontendOpen()) { return Finish(TEXT("fixture must have an active Town character")); }
                while (Travel->Quest.bShowResult) { TownHUD->ConfirmAction(); }
                while (Travel->Quest.Selected > 0) { TownHUD->SelectQuest(-1); }
                BeforeXP = Player->GetExperience();
                BeforeWallet = Travel->Quest.GetWalletCopper();
                BeforeBank = Travel->Quest.BankCopper;
                BeforeStock = Travel->Quest.ShopTier;
                BeforeItems = Player->GetCarriedItems();
                TownHUD->OpenQuest();
                TownHUD->ConfirmAction();
                break;
            case 1:
                if (!HUD || !Player->GetCharacterMovement()->IsMovingOnGround()) { return true; }
                if (Travel->Quest.Active != 0 || Travel->QuestStartCheckpoint.IsEmpty())
                { return Finish(TEXT("normal Town launch did not record quest start")); }
                Player->CollectItem(NativeWadRules::Berry);
                Player->AwardExperience(17);
                Travel->Quest.SetWalletCopper(BeforeWallet + 31);
                if (!Player->SaveWadCheckpoint(TEXT("NativeWadMidQuestAbortReview")))
                { return Finish(TEXT("could not save field progress")); }
                bBeforeMouseLook = Player->IsMouseLook();
                Key(EKeys::Escape);
                break;
            case 2:
                if (!World->IsPaused() || Player->IsMouseLook()) { return Finish(TEXT("Escape did not pause and release the cursor")); }
                PauseGameTime = World->GetTimeSeconds();
                Click({30, 63});
                break;
            case 3:
                if (World->GetTimeSeconds() != PauseGameTime) { return Finish(TEXT("pause advanced the world clock")); }
                Click({25, 141});
                Click({30, 30});
                break;
            case 4:
                if (!HUD || World->IsPaused() || Player->IsMouseLook() != bBeforeMouseLook
                    || Player->GetExperience() != BeforeXP + 17 || Travel->Quest.GetWalletCopper() != BeforeWallet + 31
                    || Player->GetCarriedItems() == BeforeItems)
                { return Finish(TEXT("cancel/resume changed the field attempt or failed to restore control")); }
                Key(EKeys::F9);
                break;
            case 5:
                if (!HUD || !Player->HasRestoredWadCheckpoint()) { return true; }
                if (Travel->QuestStartCheckpoint.IsEmpty() || Player->GetExperience() != BeforeXP + 17)
                { return Finish(TEXT("field save lost the rollback baseline or current XP")); }
                Key(EKeys::Escape);
                break;
            case 6:
                if (!World->IsPaused()) { return Finish(TEXT("Escape did not pause after reloading")); }
                Click({30, 63});
                Click({280, 141});
                break;
            case 7:
                if (!TownHUD || !Player->HasRestoredWadCheckpoint()) { return true; }
                if (Travel->Quest.Active != INDEX_NONE || Travel->Quest.ResumeMaps.Contains(0) || Travel->Quest.bShowResult
                    || !Travel->QuestStartCheckpoint.IsEmpty() || Player->GetExperience() != BeforeXP
                    || Travel->Quest.GetWalletCopper() != BeforeWallet || Travel->Quest.BankCopper != BeforeBank
                    || Travel->Quest.ShopTier != BeforeStock || Player->GetCarriedItems() != BeforeItems)
                { return Finish(TEXT("abort did not restore the pre-quest Town state")); }
                TownHUD->OpenQuest();
                TownHUD->ConfirmAction();
                break;
            case 8:
                if (!HUD) { return true; }
                if (Travel->Quest.Active != 0 || Travel->QuestStartCheckpoint.IsEmpty() || Player->GetCarriedItems() != BeforeItems)
                { return Finish(TEXT("replaying the aborted quest did not start with the restored inventory")); }
                return Finish();
            }
            ++Phase;
            return true;
        }
    };
}

bool StartNativeWadQuestAbortReview(UWorld* World)
{
    const FWorldContext* Context = World ? GEngine->GetWorldContextFromWorld(World) : nullptr;
    FString Profile;
    FParse::Value(FCommandLine::Get(), TEXT("UserDir="), Profile);
    if (!Context || !World->GetMapName().EndsWith(TEXT("WadTown"))
        || !FPaths::GetCleanFilename(Profile).StartsWith(TEXT("QuestAbortReview-")))
    {
        return false;
    }
    const TSharedRef<FQuestAbortReview> Review = MakeShared<FQuestAbortReview>();
    Review->Context = Context->ContextHandle;
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Review](float) { return Review->Tick(); }));
    return true;
}
