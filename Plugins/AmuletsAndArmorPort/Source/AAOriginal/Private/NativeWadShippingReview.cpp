#include "NativeWadShippingReview.h"
#include "NativeWadReview.h"
#include "NativeWadReservedPaletteReview.h"
#include "NativeWadImpactReview.h"
#include "NativeWadSourcePickingReview.h"
#include "NativeWadPlayer.h"
#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "HAL/PlatformMisc.h"
#include "Json.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
bool StartNativeWadCampaignVerification(UWorld*, const FString&, const FString&);

namespace NativeWadShippingReview
{
    namespace
    {
        FTSTicker::FDelegateHandle Handle;
        FString Mode;
        bool Active = false;
        bool Started = false;
        double Deadline = 0;
    }
    bool IsActive() { return Active; }
    void Complete(ANativeWadPlayer* Player, const TCHAR* Failure)
    {
        if (!Active) { return; }
        Active = false;
        const auto Report = MakeShared<FJsonObject>();
        Report->SetStringField(TEXT("mode"), Mode);
        Report->SetBoolField(TEXT("passed"), Failure == nullptr);
        Report->SetStringField(TEXT("failure"), Failure ? Failure : TEXT(""));
        Report->SetStringField(TEXT("configuration"),
#if UE_BUILD_SHIPPING
            TEXT("Shipping")
#else
            TEXT("Development")
#endif
        );
        Report->SetBoolField(TEXT("used_startup_console_commands"), false);
        Report->SetBoolField(TEXT("injected_advancement"), false);
        if (Player)
        {
            Report->SetStringField(TEXT("map"), Player->GetWorld()->GetMapName());
            Report->SetNumberField(TEXT("class"), Player->GetCharacterClass());
            Report->SetNumberField(TEXT("level"), Player->GetCharacterLevel());
            Report->SetNumberField(TEXT("health"), Player->GetHealth());
            Report->SetBoolField(TEXT("restored_checkpoint"), Player->HasRestoredWadCheckpoint());
        }
        FString Json;
        FJsonSerializer::Serialize(Report, TJsonWriterFactory<>::Create(&Json));
        const bool Saved = FFileHelper::SaveStringToFile(Json, *(FPaths::ProjectSavedDir()/TEXT("ShippingRehearsal.json")));
        FPlatformMisc::RequestExitWithStatus(false, Saved && !Failure ? 0 : 1);
    }
    void Start()
    {
        if (!FParse::Value(FCommandLine::Get(), TEXT("WadShippingRehearsal="), Mode)) { return; }
        FString UserDir;
        FParse::Value(FCommandLine::Get(), TEXT("UserDir="), UserDir);
        FPaths::NormalizeDirectoryName(UserDir);
        // No arbitrary console execution, no ordinary player profiles, and no
        // scenario URLs that supply character advancement or inventory.
        if (!FPaths::GetCleanFilename(UserDir).Contains(TEXT("ShippingRehearsal"))
            || !(Mode == TEXT("characterpath") || Mode == TEXT("characterreload") || Mode == TEXT("loop13reload")
                || Mode==TEXT("reservedpalette") || Mode==TEXT("wandimpacts") || Mode==TEXT("sourcepicking")))
        {
            FPlatformMisc::RequestExitWithStatus(false, 2);
            return;
        }
        Active = true;
        Started = false;
        Deadline = FPlatformTime::Seconds() + 240;
        Handle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([](float)
        {
            if (!Active) { return false; }
            if (FPlatformTime::Seconds() > Deadline)
            {
                Complete(nullptr, TEXT("bounded Shipping rehearsal timed out"));
                return false;
            }
            if (Started || !GEngine) { return true; }
            for (const FWorldContext& Context : GEngine->GetWorldContexts())
            {
                UWorld* World = Context.World();
                if (!World || !World->IsGameWorld() || !World->HasBegunPlay()) { continue; }
                auto* Player = Cast<ANativeWadPlayer>(UGameplayStatics::GetPlayerPawn(World, 0));
                if (!Player || !Player->GetController()) { continue; }
                if (Mode == TEXT("characterpath") && (World->URL.HasOption(TEXT("WadXP=")) || World->URL.HasOption(TEXT("WadItems=")) || World->URL.HasOption(TEXT("WadLoad="))))
                {
                    Complete(Player, TEXT("character creation rehearsal refuses supplied advancement/inventory/checkpoints"));
                    return false;
                }
                const FString Folder = FPaths::ProjectSavedDir()/TEXT("ShippingRehearsal");
                IFileManager::Get().MakeDirectory(*Folder, true);
                if(Mode==TEXT("loop13reload")) {Started=StartNativeWadCampaignVerification(World,Folder/TEXT("Review.png"),TEXT("reload"));}
                else if(Mode==TEXT("reservedpalette")) {Started=StartNativeWadReservedPaletteReview(World,Folder/TEXT("Review.png"));}
                else if(Mode==TEXT("wandimpacts")) {Started=StartNativeWadImpactReview(World,Folder/TEXT("Review.png"),512);}
                else if(Mode==TEXT("sourcepicking")) {Started=StartNativeWadSourcePickingReview(World,Folder/TEXT("Review.png"));}
                else {Started=StartNativeWadExtensionReview(World,Folder/TEXT("Review.png"),512,Mode);}
                if (!Started) { Complete(Player, TEXT("native Shipping rehearsal could not start")); }
                break;
            }
            return Active;
        }));
    }
    void Stop()
    {
        FTSTicker::GetCoreTicker().RemoveTicker(Handle);
        Active = false;
    }
}
