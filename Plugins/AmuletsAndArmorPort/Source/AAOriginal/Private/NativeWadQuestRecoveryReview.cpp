#include "NativeWadQuestRecoveryReview.h"
#include "NativeWadPlayer.h"
#include "NativeWadLevel.h"
#include "NativeWadEncounter.h"
#include "NativeWadCheckpoint.h"
#include "NativeWadTown.h"
#include "NativeWadInventoryView.h"
#include "Components/CapsuleComponent.h"
#include "Containers/Ticker.h"
#include "Dom/JsonObject.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "HAL/FileManager.h"
#include "InputCoreTypes.h"
#include "InputKeyEventArgs.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/SecureHash.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "UnrealClient.h"
#if WITH_EDITOR
#include "AssetCompilingManager.h"
#include "ShaderCompiler.h"
#endif

namespace WadQuestRecoveryReview
{
    enum class EAction:uint8{Walk,Door,Plate,Exit};
    struct FStep{FVector Target;EAction Action=EAction::Walk;int32 Sector=INDEX_NONE;};
    // Original earned Loop9 return path after the actual book pickup, including
    // authored door and exit-plate actions. No placement or state setters.
    const FStep Route[]={
        {{-1816,2048,0}},{{-1776,2112,0}},{{-1776,2352,0}},{{-1776,2360,0}},{{-1824,2384,0}},
        {{-1860,2384,249},EAction::Door,107},{{-1912,2384,0}},{{-1928,2400,0}},{{-1936,2416,0}},{{-1936,2440,0}},
        {{-1856,2480,0}},{{-1824,2480,289},EAction::Door,103},{{-1736,2480,0}},{{-1656,2448,0}},{{-1632,2448,0}},
        {{-1632,2432,329},EAction::Door,101},{{-1632,2400,0}},{{-1592,2384,0}},{{-1352,2368,0}},{{-1344,2360,0}},
        {{-1336,2352,0}},{{-1312,2304,0}},{{-1296,2024,0}},{{-1264,2008,0}},{{-1128,2016,0}},
        {{-1056,2080,0}},{{-1056,2096,57},EAction::Door,16},{{-1056,2120,0}},{{-968,2176,0}},{{-920,2176,0}},
        {{-896,2128,0}},{{-912,1976,0}},{{-1336,1680,0}},{{-1376,1624,0}},{{-1360,1576,0}},{{-1392,1552,0}},
        {{-1408,1488,0},EAction::Plate,193},{{-1256,1760,0}},{{-912,1976,0}},{{-912,2168,0}},{{-928,2176,0}},
        {{-976,2168,0}},{{-1056,2120,0}},{{-1056,2112,57},EAction::Door,16},{{-1056,2088,0}},{{-1136,2008,0}},
        {{-1288,2016,0}},{{-1312,2064,0}},{{-1328,2344,0}},{{-1336,2352,0}},{{-1344,2360,0}},{{-1392,2384,0}},
        {{-1608,2400,0}},{{-1624,2404,0}},{{-1624,2416,345},EAction::Door,101},{{-1624,2464,0}},{{-1584,2500,0}},
        {{-1584,2580,0}},{{-1620,2710,0}},{{-1620,2832,0},EAction::Exit}
    };

    struct FReview
    {
        FName Context;FString Output;bool bFailure=false,bReload=false;
        int32 Stage=0,Point=0,Frames=0,StableFrames=0,PageAttempts=0;
        bool bDoorPressed=false,bDropped=false,bImageFailed=false;
        bool bProtectionPrepared=false;
        int32 ProtectionAttempts=0;
        double ProtectionCastAt=0,RestLogAt=0;
        double ConfuseCastAt=0;
        int32 ConfuseAttempts=0;
        double Started=FPlatformTime::Seconds(),Progress=Started;
        TSet<FKey> Pulsed;bool bWalking=false;
        TSharedPtr<FJsonObject> Proof=MakeShared<FJsonObject>();
        FString Branch()const{return bFailure?TEXT("Failure"):TEXT("Success");}
        FString Slot()const{return TEXT("NativeWadQuestRecovery")+Branch();}
        FString BaselineSlot()const{return Slot()+TEXT("Baseline");}
        UWorld* World()const{if(GEngine){for(const auto& Entry:GEngine->GetWorldContexts()){if(Entry.ContextHandle==Context){return Entry.World();}}}return nullptr;}
        void Event(APlayerController& PC,FKey Key,EInputEvent Type)
        {PC.InputKey(FInputKeyEventArgs(nullptr,IPlatformInputDeviceMapper::Get().GetDefaultInputDevice(),Key,Type,FPlatformTime::Cycles64()));}
        void Pulse(APlayerController& PC,FKey Key){Event(PC,Key,IE_Pressed);Pulsed.Add(Key);}
        void Stop(ANativeWadPlayer& P,APlayerController& PC)
        {if(bWalking){Event(PC,EKeys::W,IE_Released);bWalking=false;}P.GetCharacterMovement()->StopMovementImmediately();}
        bool Walk(ANativeWadPlayer& P,APlayerController& PC,FVector2D Target)
        {
            const FVector2D Delta=Target-FVector2D(P.GetActorLocation());
            if(Delta.Size()<5){Stop(P,PC);return true;}
            PC.SetControlRotation(FVector(Delta,0).Rotation());
            if(!bWalking){Event(PC,EKeys::W,IE_Pressed);bWalking=true;}return false;
        }
        FVector2D Pixel(APlayerController& PC,FVector2D Source)const
        {int32 W=0,H=0;PC.GetViewportSize(W,H);const double Scale=FMath::Min(W/320.0,H/200.0);return(FVector2D(W,H)-FVector2D(320,200)*Scale)*0.5+Source*Scale;}
        void ClickTown(ANativeWadTownHUD& HUD,APlayerController& PC,FVector2D Source){HUD.ClickAction(Pixel(PC,Source));}
        bool VisibleThreat(const ANativeWadPlayer& P)const
        {
            for(TActorIterator<ANativeWadGuardian> Enemy(P.GetWorld());Enemy;++Enemy)
            {
                const double Range=FMath::Max(500,Enemy->GetEncounterProfile().BoltRange);
                if(!Enemy->IsDefeated()&&!Enemy->IsHidden()&&Enemy->HasAcquiredTarget()&&Enemy->CanSeePlayer(P)
                    &&FVector::DistSquared2D(P.GetActorLocation(),Enemy->GetActorLocation())<FMath::Square(Range)){return true;}
            }
            return false;
        }
        bool PrepareProtection(ANativeWadPlayer& P,APlayerController& PC)
        {
            // The actual earned Priest owns2/5. Original Cleric52 protects from
            // the still-live packed Druid's poison and periodic poison injury.
            // Prepare in the already-cleared book room, never by granting an effect.
            if(P.GetOwnedEffectRemaining(TEXT("spell:81"))>=45.0)
            {
                if(!bProtectionPrepared)
                {UE_LOG(LogTemp,Display,TEXT("Quest recovery verified earned Blood Shield: remaining %.2f seconds, mana %d, poison %d."),
                    P.GetOwnedEffectRemaining(TEXT("spell:81")),P.GetMana(),P.GetPoisonLevel());}
                bProtectionPrepared=true;Proof->SetBoolField(TEXT("earned_blood_shield_verified"),true);return false;
            }
            Stop(P,PC);const double Now=P.GetWorld()->GetTimeSeconds();
            if(P.GetMana()<=1050)
            {
                // All fizzle/payment rules remain active. Wait only for normal
                // regeneration in existing cover; the overall review stays bounded.
                if(Now>=RestLogAt)
                {UE_LOG(LogTemp,Display,TEXT("Quest recovery waits for ordinary mana regeneration in book-room cover: health %d, mana %d, live threat %d."),P.GetHealth(),P.GetMana(),VisibleThreat(P));RestLogAt=Now+15;}
                return true;
            }
            if(P.IsInventoryOpen()){Pulse(PC,EKeys::I);return true;}
            if(P.GetRunes().IsEmpty()){Pulse(PC,EKeys::NumPadFive);}
            else if(P.GetRunes()==TEXT("5")){Pulse(PC,EKeys::NumPadTwo);}
            else if(P.GetRunes()==TEXT("52"))
            {
                if(Now>=ProtectionCastAt)
                {
                    Pulse(PC,EKeys::RightMouseButton);ProtectionCastAt=Now+0.5;++ProtectionAttempts;
                    Proof->SetNumberField(TEXT("blood_shield_cast_attempts"),ProtectionAttempts);
                    UE_LOG(LogTemp,Display,TEXT("Quest recovery normal Blood Shield attempt %d with earned mana %d."),ProtectionAttempts,P.GetMana());
                }
            }
            else{Pulse(PC,EKeys::BackSpace);}
            return true;
        }
        bool ControlCloseThreat(ANativeWadPlayer& P,APlayerController& PC)
        {
            const double Now=P.GetWorld()->GetTimeSeconds();
            if(Now<ConfuseCastAt||P.GetMana()<=175||!P.HasRune(2)||!P.HasRune(5)){return false;}
            ANativeWadGuardian* Threat=nullptr;double Nearest=140.0*140.0;
            for(TActorIterator<ANativeWadGuardian> Enemy(P.GetWorld());Enemy;++Enemy)
            {
                const double Distance=FVector::DistSquared2D(P.GetActorLocation(),Enemy->GetActorLocation());
                if(!Enemy->IsDefeated()&&!Enemy->IsHidden()&&Enemy->HasAcquiredTarget()&&Enemy->CanSeePlayer(P)
                    &&FMath::Abs(Enemy->GetActorLocation().Z-P.GetActorLocation().Z)<96.0&&Distance<Nearest)
                {Nearest=Distance;Threat=*Enemy;}
            }
            if(!Threat){return false;}
            // Original Cleric25 breaks acquisition/heading without damaging the
            // creature. Only normal owned rune and cast events are sent.
            Stop(P,PC);
            if(P.GetRunes().IsEmpty()){Pulse(PC,EKeys::NumPadTwo);}
            else if(P.GetRunes()==TEXT("2")){Pulse(PC,EKeys::NumPadFive);}
            else if(P.GetRunes()==TEXT("25"))
            {
                PC.SetControlRotation((Threat->GetActorLocation()+FVector(0,0,Threat->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()*0.65)-P.GetPawnViewLocation()).Rotation());
                Pulse(PC,EKeys::RightMouseButton);ConfuseCastAt=Now+0.5;++ConfuseAttempts;
                Proof->SetNumberField(TEXT("confuse_cast_attempts"),ConfuseAttempts);
                UE_LOG(LogTemp,Display,TEXT("Quest recovery normal Confuse attempt %d against %s at distance %.1f with earned mana %d."),
                    ConfuseAttempts,*Threat->GetName(),FMath::Sqrt(Nearest),P.GetMana());
            }
            else{Pulse(PC,EKeys::BackSpace);}
            return true;
        }
        bool Capture(const TCHAR* Label)
        {
            if(FParse::Param(FCommandLine::Get(),TEXT("nullrhi"))){Proof->SetBoolField(TEXT("rendered"),false);return true;}
#if WITH_EDITOR
            if((GShaderCompilingManager&&GShaderCompilingManager->IsCompiling())||FAssetCompilingManager::Get().GetNumRemainingAssets())
            {StableFrames=Frames=0;return false;}
#endif
            if(++StableFrames<16){return false;}
            const FString File=FPaths::GetPath(Output)/(FPaths::GetBaseFilename(Output)+TEXT("-")+Label+TEXT(".png"));
            if(Frames++==0){IFileManager::Get().MakeDirectory(*FPaths::GetPath(File),true);IFileManager::Get().Delete(*File);FScreenshotRequest::RequestScreenshot(File,true,false);}
            if(Frames<16){return false;}Frames=StableFrames=0;
            bImageFailed=!IFileManager::Get().FileExists(*File);Proof->SetBoolField(TEXT("rendered"),true);return !bImageFailed;
        }
        bool Finish(ANativeWadPlayer* P,APlayerController* PC,const TCHAR* Error=nullptr)
        {
            if(P&&PC){Stop(*P,*PC);}if(PC){for(FKey Key:Pulsed){Event(*PC,Key,IE_Released);}}Pulsed.Reset();
            Proof->SetBoolField(TEXT("success"),!Error);Proof->SetStringField(TEXT("error"),Error?Error:TEXT(""));
            Proof->SetStringField(TEXT("branch"),Branch());Proof->SetBoolField(TEXT("reload"),bReload);
            Proof->SetNumberField(TEXT("stage"),Stage);Proof->SetNumberField(TEXT("route_point"),Point);
            Proof->SetStringField(TEXT("scope"),TEXT("Two independent isolated copies of the same earned named L22 book checkpoint. Failure proves normal empty-handed return and fresh replay launch; success separately proves original turn-in and restart, not a continuous failed-to-completed replay."));
            if(P){Proof->SetNumberField(TEXT("xp"),P->GetExperience());Proof->SetStringField(TEXT("name"),P->GetCharacterName());
                Proof->SetNumberField(TEXT("health"),P->GetHealth());Proof->SetStringField(TEXT("position"),P->GetActorLocation().ToString());}
            FString Json;FJsonSerializer::Serialize(Proof.ToSharedRef(),TJsonWriterFactory<>::Create(&Json));
            const FString Result=FPaths::GetPath(Output)/(FPaths::GetBaseFilename(Output)+TEXT("-result.json"));
            IFileManager::Get().MakeDirectory(*FPaths::GetPath(Result),true);FFileHelper::SaveStringToFile(Json,*Result);
            if(Error){UE_LOG(LogTemp,Error,TEXT("Quest recovery %s %s failed stage %d point %d: %s"),*Branch(),bReload?TEXT("reload"):TEXT("first"),Stage,Point,Error);}
            else{UE_LOG(LogTemp,Display,TEXT("Quest recovery %s %s passed with original return/replay controls and earned ownership."),*Branch(),bReload?TEXT("reload"):TEXT("first"));}
            UE_LOG(LogTemp,Display,TEXT("Native WAD port review finished"));return false;
        }
        static FString Option(const UNativeWadCheckpoint& Save,const TCHAR* Key)
        {const FURL URL(nullptr,*(Save.LevelPackage+TEXT("?")+Save.PlayerOptions),TRAVEL_Absolute);return URL.GetOption(Key,TEXT(""));}
        bool Preserved(ANativeWadPlayer& P,const UNativeWadCheckpoint& Base,const UNativeWadCheckpoint& Current)
        {
            if(P.GetExperience()!=FCString::Atoi(*Option(Base,TEXT("WadXP=")))){return false;}
            for(const TCHAR* Key:{TEXT("WadClass="),TEXT("WadNameHex="),TEXT("WadCharacterSlot="),TEXT("WadLevel="),TEXT("WadMaxHealth="),TEXT("WadMaxMana="),TEXT("WadAttributes="),TEXT("WadReady="),TEXT("WadWorn="),TEXT("WadJewelry=")})
            {if(Option(Base,Key)!=Option(Current,Key)){return false;}}
            TArray<FString> Items;Option(Base,TEXT("WadItems=")).ParseIntoArray(Items,TEXT(","),false);Items.Remove(TEXT("957"));
            TArray<int32> Expected;for(const auto& Item:Items){Expected.Add(FCString::Atoi(*Item));}
            if(Expected!=P.GetCarriedItems()||Current.JournalPages.Num()!=Base.JournalPages.Num()||Current.PlayerNotes!=Base.PlayerNotes
                ||Current.IdentifiedItemTypes.Num()!=Base.IdentifiedItemTypes.Num()){return false;}
            for(const auto& Page:Base.JournalPages){const auto* Other=Current.JournalPages.Find(Page.Key);if(!Other||*Other!=Page.Value){return false;}}
            for(int32 Type:Base.IdentifiedItemTypes){if(!Current.IdentifiedItemTypes.Contains(Type)){return false;}}
            const int64 Reward=bFailure?0:1000;
            return Current.Quest.GetWalletCopper()==Base.Quest.GetWalletCopper()+Reward&&Current.Quest.BankCopper==Base.Quest.BankCopper
                &&Current.Quest.ShopTier==(bFailure?Base.Quest.ShopTier:FMath::Max(Base.Quest.ShopTier,1));
        }
        bool Tick()
        {
            UWorld* W=World();if(!W){return true;}auto* PC=W->GetFirstPlayerController();auto* P=PC?Cast<ANativeWadPlayer>(PC->GetPawn()):nullptr;
            if(!P||!PC){return true;}for(FKey Key:Pulsed){Event(*PC,Key,IE_Released);}Pulsed.Reset();
            if(P->IsDefeated()){return Finish(P,PC,TEXT("actual earned character was defeated; no revive/grants performed"));}
            if(FPlatformTime::Seconds()-Started>300){return Finish(P,PC,TEXT("review timed out"));}
            auto* Travel=P->GetGameInstance()->GetSubsystem<UNativeWadTravelState>();if(!Travel){return Finish(P,PC,TEXT("missing character travel state"));}
            if(bReload)
            {
                auto* Base=Cast<UNativeWadCheckpoint>(UGameplayStatics::LoadGameFromSlot(BaselineSlot(),0));
                if(!Base){return Finish(P,PC,TEXT("missing independent branch baseline checkpoint"));}
                if(Stage==0)
                {
                    if(!P->HasRestoredWadCheckpoint()||!NativeWadTown::FindContent(*W)){return true;}
                    if(!P->SaveWadCheckpoint(Slot()+TEXT("ReloadWitness"))){return Finish(P,PC,TEXT("could not serialize normal restored Town state"));}
                    auto* Current=Cast<UNativeWadCheckpoint>(UGameplayStatics::LoadGameFromSlot(Slot()+TEXT("ReloadWitness"),0));
                    if(!Current||!Preserved(*P,*Base,*Current)||P->GetItemCount(957)!=0||Travel->Quest.Active!=INDEX_NONE
                        ||Travel->Quest.bSucceeded==bFailure||!Travel->Quest.bShowResult||Travel->ArrivingFromMap!=0)
                    {return Finish(P,PC,TEXT("Town reload changed identity/owned state or replayed/forgot the result"));}
                    Proof->SetBoolField(TEXT("fresh_process_reward_not_replayed"),true);Stage=1;return true;
                }
                if(Stage==1)
                {if(!Capture(TEXT("restored-town-result"))){return bImageFailed?Finish(P,PC,TEXT("Town restart screenshot failed")):true;}
                    if(!bFailure){return Finish(P,PC);}Stage=2;return true;}
                if(Stage==2)
                {if(Travel->Quest.bShowResult){Pulse(*PC,EKeys::Enter);return true;}Stage=3;return true;}
                if(Stage==3)
                {auto* HUD=PC->GetHUD<ANativeWadTownHUD>();if(!HUD){return Finish(P,PC,TEXT("missing normal Town HUD"));}
                    ClickTown(*HUD,*PC,{20,25});Stage=4;return true;}
                if(Stage==4)
                {auto* HUD=PC->GetHUD<ANativeWadTownHUD>();if(!HUD){return Finish(P,PC,TEXT("missing Town briefing HUD"));}
                    ClickTown(*HUD,*PC,{100,170});Stage=5;return true;}
                if(Stage==5&&W->GetMapName().EndsWith(TEXT("L30")))
                {
                    const auto* Town=LoadObject<UNativeWadTownData>(nullptr,TEXT("/Game/Maps/WadTown_Assets/Town/TownData.TownData"));
                    if(!Town||Town->Quests.IsEmpty()||Travel->Quest.Active!=0){return Finish(P,PC,TEXT("normal failed-quest replay did not start source L30"));}
                    for(int32 Map:Town->Quests[0].Maps){if(Travel->VisitedLevels.Contains(NativeWadTown::MapPackage(Map))){return Finish(P,PC,TEXT("replay retained stale snapshots from the failed adventure"));}}
                    if(!P->SaveWadCheckpoint(Slot()+TEXT("Replay"))){return true;}
                    Proof->SetBoolField(TEXT("failure_replay_reaches_original_first_map"),true);return Finish(P,PC);
                }
                return true;
            }
            if(Stage==0)
            {
                if(!P->HasRestoredWadCheckpoint()||!W->GetMapName().EndsWith(TEXT("L22"))){return true;}
                if(P->GetCharacterClass()!=4||P->GetCharacterSlot()!=0||P->GetCharacterName().IsEmpty()||P->GetItemCount(957)!=1||Travel->Quest.Active!=0||P->GetMouseHandItem()!=0)
                {return Finish(P,PC,TEXT("requires unchanged earned named Priest book checkpoint, not an item/state fixture"));}
                if(!P->SaveWadCheckpoint(BaselineSlot())){return true;}
                Proof->SetStringField(TEXT("baseline_slot"),BaselineSlot());Proof->SetStringField(TEXT("source_checkpoint"),TEXT("NativeWadNamedL22JournalReview"));
                UE_LOG(LogTemp,Display,TEXT("Quest recovery earned baseline: health %d / %d, mana %d / %d, XP %d, book count %d."),
                    P->GetHealth(),P->GetMaxHealth(),P->GetMana(),P->GetMaxMana(),P->GetExperience(),P->GetItemCount(957));
                TArray<uint8> SourceBytes;
                if(!FFileHelper::LoadFileToArray(SourceBytes,*(FPaths::ProjectSavedDir()/TEXT("SaveGames/NativeWadNamedL22JournalReview.sav"))))
                {return Finish(P,PC,TEXT("independent earned source checkpoint file is unavailable"));}
                FSHAHash SourceHash;FSHA1::HashBuffer(SourceBytes.GetData(),SourceBytes.Num(),SourceHash.Hash);
                Proof->SetStringField(TEXT("source_checkpoint_sha1"),SourceHash.ToString());
                Stage=bFailure?1:10;Progress=FPlatformTime::Seconds();return true;
            }
            if(Stage==1)
            {if(Walk(*P,*PC,{-1816,2048})){Pulse(*PC,EKeys::I);Stage=2;}return true;}
            if(Stage==2)
            {
                if(!P->IsInventoryOpen()){return true;}auto* HUD=PC->GetHUD<ANativeWadHUD>();const auto* Catalog=UNativeWadHudData::LoadCatalog();
                if(!HUD||!Catalog){return Finish(P,PC,TEXT("missing original bag controls"));}
                const NativeWadInventoryView::FView Bag(*P,*Catalog);const int32 Cell=Bag.CellForSlot(P->GetCarriedItems().Find(957));
                if(!Bag.Cells.IsValidIndex(Cell)){return Finish(P,PC,TEXT("earned book is not in an ordinary bag location"));}
                const int32 Page=Bag.Cells[Cell].Page;
                if(P->GetBagPage()!=Page)
                {if(++PageAttempts>10){return Finish(P,PC,TEXT("original bag page controls did not locate book"));}HUD->ClickHUD(Pixel(*PC,{P->GetBagPage()>Page?271.0:281.0,132}));return true;}
                HUD->ClickHUD(Pixel(*PC,Bag.Box(Cell).GetCenter()));Stage=3;return true;
            }
            if(Stage==3)
            {if(P->GetMouseHandItem()!=957){return Finish(P,PC,TEXT("normal book bag click did not retain actual item"));}Pulse(*PC,EKeys::I);Stage=4;return true;}
            if(Stage==4)
            {if(P->IsInventoryOpen()){return true;}PC->SetControlRotation(FRotator(0,-90,0));Pulse(*PC,EKeys::G);Stage=5;return true;}
            if(Stage==5)
            {
                if(P->GetItemCount(957)!=0||P->GetMouseHandItem()!=0){return Finish(P,PC,TEXT("normal G drop refused; not bypassing collision or deleting book"));}
                bool Found=false;for(TActorIterator<ANativeWadPickup> Item(W);Item;++Item){Found|=Item->GetItemType()==957&&Item->IsDropped()&&Item->IsAvailable();}
                if(!Found){return Finish(P,PC,TEXT("actual dropped book not found in world"));}
                bDropped=true;Proof->SetBoolField(TEXT("normal_g_left_actual_book_in_world"),true);Stage=10;return true;
            }
            if(Stage==10)
            {
                if(NativeWadTown::FindContent(*W)){Stop(*P,*PC);Stage=20;return true;}
                TActorIterator<ANativeWadLevel> Level(W);if(!Level){return true;}
                if(!bProtectionPrepared)
                {
                    if(!P->HasRune(5)||!P->HasRune(2)){return Finish(P,PC,TEXT("earned Priest lacks original Blood Shield runes; no substitutes granted"));}
                    if(PrepareProtection(*P,*PC)){Progress=FPlatformTime::Seconds();return true;}
                }
                if(Point>=UE_ARRAY_COUNT(Route)){return Finish(P,PC,TEXT("source exit never opened Town"));}
                int32 PlatePoint=INDEX_NONE;
                for(int32 I=0;I<UE_ARRAY_COUNT(Route);++I){if(Route[I].Action==EAction::Plate){PlatePoint=I;break;}}
                FVector2D ExitGate;
                if(Point<=PlatePoint&&Level->FindWadSector(FVector2D(P->GetActorLocation()))==163
                    &&Level->GetSectorSurfaceHeights(193,ExitGate)&&ExitGate.Equals({280,380},0.01))
                {
                    // Activity7 triggers upon entering the actual sector, including
                    // its outer rim. Walking deeper toward a Druid is unnecessary
                    // once the authored exit gate has really finished opening.
                    Stop(*P,*PC);Point=PlatePoint+1;bDoorPressed=false;Progress=FPlatformTime::Seconds();
                    Proof->SetBoolField(TEXT("physical_plate_entry_and_open_exit_verified"),true);
                    UE_LOG(LogTemp,Display,TEXT("Quest recovery physically entered source sector 163 and verified gate 193 at 280 / 380; returning from the plate rim at %s."),*P->GetActorLocation().ToString());
                    return true;
                }
                if(ControlCloseThreat(*P,*PC)){Progress=FPlatformTime::Seconds();return true;}
                if(FPlatformTime::Seconds()-Progress>28)
                {UE_LOG(LogTemp,Error,TEXT("Quest recovery stalled point %d target %s position %s sector %d health %d mana %d"),Point,*Route[Point].Target.ToString(),*P->GetActorLocation().ToString(),Level->FindWadSector(FVector2D(P->GetActorLocation())),P->GetHealth(),P->GetMana());
                    return Finish(P,PC,TEXT("normal source return route stopped making progress"));}
                const auto& R=Route[Point];bool Done=false;FVector2D Heights;
                if(R.Action==EAction::Door)
                {
                    // Refresh only in demonstrated existing cover. Do not stop
                    // on the exposed exit plate to cast under an active shooter.
                    if(!bDoorPressed&&P->GetOwnedEffectRemaining(TEXT("spell:81"))<20.0&&!VisibleThreat(*P))
                    {if(PrepareProtection(*P,*PC)){Progress=FPlatformTime::Seconds();return true;}}
                    Stop(*P,*PC);const auto* Door=Level->GetDoors().FindByPredicate([&](const auto& D){return D.Sector==R.Sector;});
                    if(!Door||!Level->GetSectorSurfaceHeights(R.Sector,Heights)){return Finish(P,PC,TEXT("authored return door missing"));}
                    if(!bDoorPressed){PC->SetControlRotation((R.Target-P->GetPawnViewLocation()).Rotation());Pulse(*PC,EKeys::E);bDoorPressed=true;}
                    Done=FMath::IsNearlyEqual(Heights.Y,Door->OpenZ);
                }
                else
                {
                    Done=Walk(*P,*PC,FVector2D(R.Target));
                    if(R.Action==EAction::Plate){Done=Done&&Level->FindWadSector(FVector2D(P->GetActorLocation()))==163
                        &&Level->GetSectorSurfaceHeights(193,Heights)&&Heights.Equals({280,380},0.01);}
                    if(R.Action==EAction::Exit){Done=false;}
                }
                if(Done){++Point;bDoorPressed=false;Progress=FPlatformTime::Seconds();}
                return true;
            }
            if(Stage==20)
            {
                auto* Base=Cast<UNativeWadCheckpoint>(UGameplayStatics::LoadGameFromSlot(BaselineSlot(),0));
                if(!NativeWadTown::FindContent(*W)||!Base){return Finish(P,PC,TEXT("normal source Town arrival lost its baseline"));}
                if(!P->SaveWadCheckpoint(Slot())){return Finish(P,PC,TEXT("normal Town result save failed"));}
                auto* Current=Cast<UNativeWadCheckpoint>(UGameplayStatics::LoadGameFromSlot(Slot(),0));
                if(!Current||!Preserved(*P,*Base,*Current)||P->GetItemCount(957)!=0||Travel->Quest.Active!=INDEX_NONE
                    ||Travel->Quest.ResultQuest!=0||Travel->Quest.bSucceeded==bFailure||!Travel->Quest.bShowResult||Travel->Quest.ResumeMaps.Contains(0))
                {return Finish(P,PC,TEXT("Town outcome/reward/consumption/preserved character state mismatch"));}
                Proof->SetNumberField(TEXT("wallet"),Travel->Quest.GetWalletCopper());Proof->SetNumberField(TEXT("bank"),Travel->Quest.BankCopper);
                Proof->SetNumberField(TEXT("shop_tier"),Travel->Quest.ShopTier);Proof->SetBoolField(TEXT("source_result_success"),Travel->Quest.bSucceeded);
                Proof->SetBoolField(TEXT("identity_journal_inventory_bank_preserved"),true);Stage=21;return true;
            }
            if(Stage==21)
            {if(!Capture(TEXT("source-town-result"))){return bImageFailed?Finish(P,PC,TEXT("Town result screenshot failed")):true;}return Finish(P,PC);}
            return true;
        }
    };
}

bool StartNativeWadQuestRecoveryReview(UWorld* World,const FString& Output,const FString& Mode)
{
    if(!World||!World->IsGameWorld()||!World->URL.HasOption(TEXT("WadQuestRecovery")))
    {UE_LOG(LogTemp,Error,TEXT("Quest recovery requires an explicit ?WadQuestRecovery isolated earned profile."));return false;}
    const auto* Context=GEngine?GEngine->GetWorldContextFromWorld(World):nullptr;if(!Context){return false;}
    FString UserDir;FParse::Value(FCommandLine::Get(),TEXT("UserDir="),UserDir);FPaths::NormalizeDirectoryName(UserDir);
    const FString Profile=FPaths::GetCleanFilename(UserDir);
    if(UserDir.IsEmpty()||!Profile.StartsWith(TEXT("Loop12"))||!Profile.Contains(TEXT("Recovery")))
    {UE_LOG(LogTemp,Error,TEXT("Quest recovery only writes in an explicit isolated -UserDir whose leaf starts Loop12 and contains Recovery; original earned profiles must stay unchanged."));return false;}
    auto Review=MakeShared<WadQuestRecoveryReview::FReview>();Review->Context=Context->ContextHandle;Review->Output=Output;
    Review->bFailure=Mode.Contains(TEXT("failure"),ESearchCase::IgnoreCase);Review->bReload=Mode.Contains(TEXT("reload"),ESearchCase::IgnoreCase);
    const FString Required=Review->bReload?Review->Slot():TEXT("NativeWadNamedL22JournalReview");
    if(FString(World->URL.GetOption(TEXT("WadLoad="),TEXT("")))!=Required)
    {UE_LOG(LogTemp,Error,TEXT("Quest recovery requires the declared source checkpoint %s."),*Required);return false;}
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Review](float){return Review->Tick();}));return true;
}
