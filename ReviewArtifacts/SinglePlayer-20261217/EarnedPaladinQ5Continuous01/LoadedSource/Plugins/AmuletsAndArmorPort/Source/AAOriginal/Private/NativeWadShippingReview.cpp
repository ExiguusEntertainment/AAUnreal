#include "NativeWadLogicalCampaignViewport.h"
#include "NativeWadShippingReview.h"
#include "NativeWadReview.h"
#include "NativeWadReservedPaletteReview.h"
#include "NativeWadImpactReview.h"
#include "NativeWadTransitionReview.h"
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
        bool TravelRequested = false;
        bool PendingCampaignComplete = false;
        TWeakObjectPtr<ANativeWadPlayer> PendingPlayer;
        double Deadline = 0;
        bool CampaignObserved()
        {
            FString Text;TSharedPtr<FJsonObject> Data;
            const FString Path=FPaths::ProjectSavedDir()/TEXT("ShippingRehearsal/Loop13-campaign-state.json");
            if(!FFileHelper::LoadFileToString(Text,*Path)
                ||!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text),Data)||!Data){return false;}
            bool Passed=false,Complete=false;
            return Data->TryGetBoolField(TEXT("passed"),Passed)&&Passed
                &&Data->TryGetBoolField(TEXT("complete"),Complete)&&Complete;
        }
    }
    bool IsActive() { return Active; }
    void Complete(ANativeWadPlayer* Player, const TCHAR* Failure, int32 DriverStage, int32 DriverPoint, int32 DriverAction)
    {
        if (!Active) { return; }
        // The input driver and independent economy/map observer finish on
        // separate ticker callbacks. Require both; never exit on a merely
        // successful route before its final provenance has been committed.
        if(!Failure&&Mode==TEXT("campaign")&&!CampaignObserved())
        {PendingCampaignComplete=true;PendingPlayer=Player;return;}
        NativeWadLogicalCampaignViewport::Stop();
        Active = false;
        const auto Report = MakeShared<FJsonObject>();
        Report->SetStringField(TEXT("mode"), Mode);
        Report->SetBoolField(TEXT("passed"), Failure == nullptr);
        Report->SetStringField(TEXT("failure"), Failure ? Failure : TEXT(""));
        Report->SetBoolField(TEXT("has_driver_context"),DriverStage!=INDEX_NONE);
        Report->SetNumberField(TEXT("driver_stage"),DriverStage);
        Report->SetNumberField(TEXT("driver_point"),DriverPoint);
        Report->SetNumberField(TEXT("driver_slice_action"),DriverAction);
        Report->SetStringField(TEXT("configuration"),
#if UE_BUILD_SHIPPING
            TEXT("Shipping")
#else
            TEXT("Development")
#endif
        );
        Report->SetBoolField(TEXT("used_startup_console_commands"), false);
        Report->SetBoolField(TEXT("injected_advancement"), false);
        if(Mode==TEXT("campaign"))
        {
            Report->SetBoolField(TEXT("route_driver_completed"),Failure==nullptr);
            Report->SetBoolField(TEXT("independent_observer_completed"),CampaignObserved());
        }
        if (Player)
        {
            Report->SetStringField(TEXT("map"), Player->GetWorld()->GetMapName());
            Report->SetNumberField(TEXT("class"), Player->GetCharacterClass());
            Report->SetNumberField(TEXT("level"), Player->GetCharacterLevel());
            Report->SetNumberField(TEXT("health"), Player->GetHealth());
            Report->SetNumberField(TEXT("max_health"),Player->GetMaxHealth());
            Report->SetNumberField(TEXT("mana"),Player->GetMana());
            Report->SetNumberField(TEXT("xp"),Player->GetExperience());
            Report->SetNumberField(TEXT("successful_casts"),Player->GetSuccessfulCasts());
            const auto Position=MakeShared<FJsonObject>();const FVector P=Player->GetActorLocation();
            Position->SetNumberField(TEXT("x"),P.X);Position->SetNumberField(TEXT("y"),P.Y);Position->SetNumberField(TEXT("z"),P.Z);
            Report->SetObjectField(TEXT("position"),Position);
            const auto View=MakeShared<FJsonObject>();const FRotator R=Player->GetViewRotation();
            View->SetNumberField(TEXT("yaw"),R.Yaw);View->SetNumberField(TEXT("pitch"),R.Pitch);View->SetNumberField(TEXT("roll"),R.Roll);
            Report->SetObjectField(TEXT("view_rotation"),View);
            Report->SetBoolField(TEXT("restored_checkpoint"), Player->HasRestoredWadCheckpoint());
            Report->SetStringField(TEXT("world_url"),Player->GetWorld()->URL.ToString());
        }
        Report->SetBoolField(TEXT("explicit_review_travel"),TravelRequested);
        FString Json;
        FJsonSerializer::Serialize(Report, TJsonWriterFactory<>::Create(&Json));
        const bool Saved = FFileHelper::SaveStringToFile(Json, *(FPaths::ProjectSavedDir()/TEXT("ShippingRehearsal.json")));
        FPlatformMisc::RequestExitWithStatus(false, Saved && !Failure ? 0 : 1);
    }
    void Start()
    {
        if (!FParse::Value(FCommandLine::Get(), TEXT("WadShippingRehearsal="), Mode)) { return; }
        FString StartupCommands;
        if(FParse::Value(FCommandLine::Get(),TEXT("ExecCmds="),StartupCommands))
        {FPlatformMisc::RequestExitWithStatus(false,2);return;}
        FString UserDir;
        FParse::Value(FCommandLine::Get(), TEXT("UserDir="), UserDir);
        FPaths::NormalizeDirectoryName(UserDir);
        // No arbitrary console execution, no ordinary player profiles, and no
        // scenario URLs that supply character advancement or inventory.
        if (!FPaths::GetCleanFilename(UserDir).Contains(TEXT("ShippingRehearsal"))
            || !(Mode == TEXT("characterpath") || Mode == TEXT("characterreload") || Mode == TEXT("loop13reload")
                || Mode==TEXT("reservedpalette") || Mode==TEXT("wandimpacts") || Mode==TEXT("sourcepicking")||Mode==TEXT("campaign")||Mode==TEXT("transitionmemory")))
        {
            FPlatformMisc::RequestExitWithStatus(false, 2);
            return;
        }
        Active = true;
        Started = false;
        TravelRequested = false;
        PendingCampaignComplete=false;PendingPlayer.Reset();
        if(Mode==TEXT("campaign"))
        {
            TArray<FString> Existing;
            IFileManager::Get().FindFilesRecursive(Existing,*(FPaths::ProjectSavedDir()/TEXT("SaveGames")),TEXT("*.sav"),true,false);
            if(!Existing.IsEmpty()||!FPaths::GetCleanFilename(UserDir).StartsWith(TEXT("Loop13-")))
            {Complete(nullptr,TEXT("fresh Shipping campaign requires an empty isolated Loop13 profile"));return;}
        }
        Deadline = FPlatformTime::Seconds() + (Mode==TEXT("campaign")
            ?(FParse::Param(FCommandLine::Get(),TEXT("WadReviewPaladin"))?11040.0:3840.0):Mode==TEXT("transitionmemory")?660.0:240.0);
        Handle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([](float)
        {
            if (!Active) { return false; }
            if (FPlatformTime::Seconds() > Deadline)
            {
                Complete(nullptr, TEXT("bounded Shipping rehearsal timed out"));
                return false;
            }
            if(PendingCampaignComplete&&CampaignObserved())
            {Complete(PendingPlayer.Get(),nullptr);return false;}
            if (Started || !GEngine) { return true; }
            for (const FWorldContext& Context : GEngine->GetWorldContexts())
            {
                UWorld* World = Context.World();
                if (!World || !World->IsGameWorld() || !World->HasBegunPlay()) { continue; }
                auto* Player = Cast<ANativeWadPlayer>(UGameplayStatics::GetPlayerPawn(World, 0));
                if (!Player || !Player->GetController()) { continue; }
                if(!NativeWadLogicalCampaignViewport::Begin(*World,Mode)){Complete(Player,TEXT("logical campaign viewport setup failed"));return false;}
                // Shipping intentionally ignores a positional startup URL.
                // Route only these fixed, isolated rehearsal scenarios through
                // the same OpenLevel API used by ordinary quest/save travel.
                if(Mode!=TEXT("characterpath")&&!World->URL.HasOption(TEXT("WadShippingRouted")))
                {
                    if(!TravelRequested)
                    {
                        FString Map=TEXT("/Game/Maps/L30"),Options;
                        if(Mode==TEXT("characterreload")){Options=TEXT("WadLoad=NativeWadCharacterReview");}
                        else if(Mode==TEXT("loop13reload"))
                        {Map=TEXT("/Game/Maps/WadTown");Options=TEXT("WadLoad=NativeWadCampaignTown6Review?WadCampaignVerification");}
                        else if(Mode==TEXT("campaign"))
                        {Map=TEXT("/Game/Maps/WadTown");Options=TEXT("WadCampaignVerification");}
                        else if(Mode==TEXT("transitionmemory")){Options=TEXT("WadTransitionMemoryReview");}
                        else if(Mode==TEXT("reservedpalette"))
                        {
                            Options=TEXT("WadReservedPaletteFixture");
                            if(FParse::Param(FCommandLine::Get(),TEXT("WadShippingSurface"))){Options+=TEXT("?WadReservedPaletteSurface");}
                            if(FParse::Param(FCommandLine::Get(),TEXT("WadShippingPerspective"))){Options+=TEXT("?WadReservedPalettePerspective");}
                        }
                        else if(Mode==TEXT("sourcepicking"))
                        {Options=TEXT("WadPickingFixture?WadPickingFrontType=32968?WadClass=8?WadItems=?WadReady=-1?WadCreated=1?WadRuneRules=1");}
                        if(!Options.IsEmpty()){Options+=TEXT("?");}Options+=TEXT("WadShippingRouted");
                        TravelRequested=true;UGameplayStatics::OpenLevel(World,*Map,true,Options);
                    }
                    return true;
                }
                if ((Mode == TEXT("characterpath")||Mode==TEXT("campaign")) && (World->URL.HasOption(TEXT("WadXP=")) || World->URL.HasOption(TEXT("WadItems=")) || World->URL.HasOption(TEXT("WadLoad="))))
                {
                    Complete(Player, TEXT("character creation rehearsal refuses supplied advancement/inventory/checkpoints"));
                    return false;
                }
                const FString Folder = FPaths::ProjectSavedDir()/TEXT("ShippingRehearsal");
                IFileManager::Get().MakeDirectory(*Folder, true);
                if(Mode==TEXT("loop13reload")) {Started=StartNativeWadCampaignVerification(World,Folder/TEXT("Review.png"),TEXT("reload"));}
                else if(Mode==TEXT("campaign"))
                {
                    Started=StartNativeWadCampaignVerification(World,Folder/TEXT("Review.png"),TEXT("observe"));
                    if(Started){Started=StartNativeWadExtensionReview(World,Folder/TEXT("Review.png"),512,TEXT("namedcampaignchain"));}
                }
                else if(Mode==TEXT("reservedpalette")) {Started=StartNativeWadReservedPaletteReview(World,Folder/TEXT("Review.png"));}
                else if(Mode==TEXT("wandimpacts")) {Started=StartNativeWadImpactReview(World,Folder/TEXT("Review.png"),512);}
                else if(Mode==TEXT("transitionmemory")){Started=StartNativeWadTransitionMemoryReview(World,Folder/TEXT("Review.png"));}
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
        NativeWadLogicalCampaignViewport::Stop();
        FTSTicker::GetCoreTicker().RemoveTicker(Handle);
        Active = false;
    }
}
