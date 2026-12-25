#include "NativeWadEquipmentJourneyReview.h"
#include "NativeWadPlayer.h"
#include "NativeWadLevel.h"
#include "NativeWadEncounter.h"
#include "NativeWadCheckpoint.h"
#include "NativeWadTown.h"
#include "NativeWadInventoryView.h"
#include "NativeWadNightVision.h"
#include "NativeWadShaderReadiness.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Containers/Ticker.h"
#include "Dom/JsonObject.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Engine/OverlapResult.h"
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
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "UnrealClient.h"
#if WITH_EDITOR
#include "AssetCompilingManager.h"
#include "ShaderCompiler.h"
#endif

namespace NativeWadEquipmentJourneyReview
{
    using namespace NativeWadRules;
    struct FJourney
    {
        FName Context;FString Output,Branch,MapName=TEXT("L25");
        bool bMapping=false,bReload=false,bFailedImage=false;
        int32 DiagnosticBudget=24;
        int32 Step=0,Frames=0,Ring=0,Price=0,OriginalXP=0,OriginalCarrots=0,OriginalCount=0;
        int32 CaptureReadyFrames=0;bool bCaptureSkyChecked=false,bCaptureHadSky=false;
        int32 OriginalCasts=0,PickupThing=59;int64 OriginalWallet=0,OriginalBank=0;
        double Started=FPlatformTime::Seconds(),Until=0,ActionTime=0,JumpPeak=0,BasePeak=0,BoostPeak=0,InitialSpeed=0;
        double ReleaseRatio[2]={0,0};bool bSawAir=false,bApexImage=false;
        FVector Site=FVector::ZeroVector,Direction=FVector::ForwardVector;TOptional<FKey> Held;
        TArray<int32> OriginalItems;TArray<FWadCarriedObjectData> OriginalData;
        TSharedPtr<FJsonObject> Proof=MakeShared<FJsonObject>();
        FString Slot()const{return TEXT("NativeWadEquipmentJourney")+Branch;}
        FString Manifest()const{return FPaths::ProjectSavedDir()/TEXT("ReviewArtifacts")/(TEXT("EquipmentJourney-")+Branch+TEXT(".json"));}
        UWorld* World()const{if(GEngine){for(const auto& W:GEngine->GetWorldContexts()){if(W.ContextHandle==Context){return W.World();}}}return nullptr;}
        void Event(APlayerController& PC,FKey K,EInputEvent E)
        {PC.InputKey(FInputKeyEventArgs(nullptr,IPlatformInputDeviceMapper::Get().GetDefaultInputDevice(),K,E,FPlatformTime::Cycles64()));}
        void Press(APlayerController& PC,FKey K){Event(PC,K,IE_Pressed);Held=K;}
        void Release(APlayerController* PC){if(PC&&Held){Event(*PC,Held.GetValue(),IE_Released);}Held.Reset();}
        bool Finish(APlayerController* PC,const TCHAR* Error=nullptr)
        {
            if (!Proof) { Proof = MakeShared<FJsonObject>(); }
            Release(PC);Proof->SetBoolField(TEXT("success"),Error==nullptr);Proof->SetStringField(TEXT("error"),Error?Error:TEXT(""));
            Proof->SetNumberField(TEXT("stage"),Step);Proof->SetBoolField(TEXT("reload"),bReload);
            Proof->SetStringField(TEXT("branch"),Branch);Proof->SetStringField(TEXT("map"),MapName);
            Proof->SetStringField(TEXT("scope"),TEXT("Independent earned-save branch; original purchases/pickups/use, focused declared terrain positioning, not another continuous campaign."));
            FString Json;FJsonSerializer::Serialize(Proof.ToSharedRef(),TJsonWriterFactory<>::Create(&Json));
            const FString File=FPaths::GetPath(Output)/(FPaths::GetBaseFilename(Output)+TEXT("-result.json"));
            IFileManager::Get().MakeDirectory(*FPaths::GetPath(File),true);if(!FFileHelper::SaveStringToFile(Json,*File)){UE_LOG(LogTemp,Error,TEXT("Equipment journey result could not save."));}
            if(Error){UE_LOG(LogTemp,Error,TEXT("Equipment journey %s failed at%d: %s"),*Branch,Step,Error);}
            else{UE_LOG(LogTemp,Display,TEXT("Equipment journey %s %s passed with earned ownership and original controls; focused terrain positioning declared."),*Branch,bReload?TEXT("restart"):TEXT("first process"));}
            UE_LOG(LogTemp,Display,TEXT("Native WAD port review finished"));return false;
        }
        FVector2D Pixel(APlayerController& PC,FVector2D P)const
        {int32 W=0,H=0;PC.GetViewportSize(W,H);const double S=FMath::Min(W/320.0,H/200.0);return (FVector2D(W,H)-FVector2D(320,200)*S)*0.5+P*S;}
        void Click(ANativeWadHUD& HUD,APlayerController& PC,FVector2D P){HUD.ClickHUD(Pixel(PC,P));}
        void ClickTown(ANativeWadTownHUD& HUD,APlayerController& PC,FVector2D P){HUD.ClickAction(Pixel(PC,P));}
        void OpenBag(ANativeWadPlayer& P,ANativeWadHUD& HUD,APlayerController& PC)
        {Click(HUD,PC,{13,161});if(!P.IsInventoryOpen()){Click(HUD,PC,{13,161});}}
        void BagPage(ANativeWadPlayer& P,ANativeWadHUD& HUD,APlayerController& PC,int32 Page)
        {for(int32 I=0;I<5&&P.GetBagPage()>Page;++I){Click(HUD,PC,{271,132});}for(int32 I=0;I<5&&P.GetBagPage()<Page;++I){Click(HUD,PC,{281,132});}}
        bool Take(ANativeWadPlayer& P,ANativeWadHUD& HUD,APlayerController& PC,int32 Type)
        {
            if(P.GetMouseHandItem()){return P.GetMouseHandItem()==Type;}OpenBag(P,HUD,PC);
            const auto* C=UNativeWadHudData::LoadCatalog();if(!C){return false;}
            const NativeWadInventoryView::FView Bag(P,*C);const int32 Cell=Bag.CellForSlot(P.GetCarriedItems().Find(Type));
            if(!Bag.Cells.IsValidIndex(Cell)){return false;}BagPage(P,HUD,PC,Bag.Cells[Cell].Page);
            Click(HUD,PC,Bag.Box(Cell).GetCenter());return P.GetMouseHandItem()==Type;
        }
        bool Store(ANativeWadPlayer& P,ANativeWadHUD& HUD,APlayerController& PC)
        {
            if(!P.GetMouseHandItem()){return true;}OpenBag(P,HUD,PC);
            for(int32 Page=0;Page<5;++Page)
            {BagPage(P,HUD,PC,Page);for(int32 Cell=0;Cell<48;++Cell)
             {const FVector2D Point(213+(Cell%6)*17+8,16+(Cell/6)*14+7);if(P.BagItemAt(Page,Point)!=INDEX_NONE){continue;}
              Click(HUD,PC,Point);if(!P.GetMouseHandItem()){return true;}}}
            return false;
        }
        bool Wear(ANativeWadPlayer& P,ANativeWadHUD& HUD,APlayerController& PC,int32 Type,int32 Location,bool On)
        {
            if(P.HasEquippedItem(Type)==On){return true;}
            if(On&&!Take(P,HUD,PC,Type)){return false;}OpenBag(P,HUD,PC);Click(HUD,PC,{30,161});
            Click(HUD,PC,NativeWadInventoryView::JewelryBoxes[Location].GetCenter());
            if(P.HasEquippedItem(Type)!=On){return false;}
            if(!On&&!Store(P,HUD,PC)){return false;}Click(HUD,PC,{310,9});return true;
        }
        bool Capture(const TCHAR* Label)
        {
            // Focused render evidence must use the actual authored sky shader,
            // not its temporary compilation fallback. Preparing the material is
            // review-only; the game scene, sky bounds and exposure stay intact.
            if(!bCaptureSkyChecked)
            {
                bCaptureHadSky=false;
                if(auto* Current=World())
                {
                    for(TActorIterator<ANativeWadLevel> Level(Current);Level;++Level)
                    {
                        TInlineComponentArray<UStaticMeshComponent*> Components(*Level);
                        for(auto* Component:Components)
                        {
                            if(Component->GetName()!=TEXT("AuthoredBackdrop")){continue;}
                            auto* Material=Component->GetMaterial(0);
                            if(!Material||(!NativeWadShaderReadiness::IsGameThreadReady(*Material)
                                &&!NativeWadShaderReadiness::Prepare(*Material))
                                ||!NativeWadShaderReadiness::IsReady(*Material)){return false;}
                            bCaptureHadSky=true;
                            UE_LOG(LogTemp,Display,TEXT("Equipment capture sky ready: %s scale%s center%s; exact authored shader, no fallback."),
                                *Material->GetPathName(),*Component->GetComponentScale().ToString(),*Component->GetComponentLocation().ToString());
                        }
                    }
                }
                bCaptureSkyChecked=true;
            }
#if WITH_EDITOR
            if ((GShaderCompilingManager&&GShaderCompilingManager->IsCompiling())
                ||FAssetCompilingManager::Get().GetNumRemainingAssets()!=0)
            {CaptureReadyFrames=0;Frames=0;bCaptureSkyChecked=false;return false;}
#endif
            // Material/asset completion can enqueue render-thread updates. Wait
            // for a stable run of rendered frames before requesting the image.
            if(++CaptureReadyFrames<16){return false;}
            const FString File=FPaths::GetPath(Output)/(FPaths::GetBaseFilename(Output)+TEXT("-")+Label+TEXT(".png"));
            if(Frames++==0){IFileManager::Get().MakeDirectory(*FPaths::GetPath(File),true);IFileManager::Get().Delete(*File);FScreenshotRequest::RequestScreenshot(File,true,false);}
            if(Frames<16){return false;}Frames=0;CaptureReadyFrames=0;bCaptureSkyChecked=false;
            // Reload validation rereads its source proof each tick. Publish the
            // retained render observation only on this final capture tick.
            Proof->SetBoolField(TEXT("capture_contains_authored_sky"),bCaptureHadSky);
            if(bCaptureHadSky){Proof->SetBoolField(TEXT("sky_exact_render_resource_ready"),true);}
            else{Proof->RemoveField(TEXT("sky_exact_render_resource_ready"));}
            Proof->SetNumberField(TEXT("capture_settled_ready_frames"),16);
            if(!IFileManager::Get().FileExists(*File)){bFailedImage=true;}return !bFailedImage;
        }
        bool Spot(ANativeWadLevel& L,ANativeWadPlayer& P,FVector2D XY,FVector& Out,double Headroom=180,bool Verbose=false)
        {
            const int32 Sector=L.FindWadSector(XY);FVector2D Heights;
            const bool HasHeights=L.GetSectorSurfaceHeights(Sector,Heights);
            if(!HasHeights||Heights.Y-L.GetWalkingHeight(Sector)<Headroom)
            {
                if(Verbose&&DiagnosticBudget-->0){UE_LOG(LogTemp,Display,TEXT("Equipment site rejected XY%s sector%d heightsValid%d floor%.3f ceiling%.3f walking%.3f requiredHeadroom%.3f"),
                    *XY.ToString(),Sector,HasHeights,HasHeights?Heights.X:0,HasHeights?Heights.Y:0,L.GetWalkingHeight(Sector),Headroom);}
                return false;
            }
            const auto* Capsule=P.GetCapsuleComponent();
            Out=FVector(XY,L.GetWalkingHeight(Sector)+Capsule->GetScaledCapsuleHalfHeight()+1);
            FCollisionQueryParams Q(SCENE_QUERY_STAT(EquipmentJourneyPosition),false,&P);
            const auto Shape=FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius()+1,Capsule->GetScaledCapsuleHalfHeight());
            // CharacterMovement's query uses the capsule's RESPONSE container.
            // A default all-block response falsely treats the visual liquid
            // surface as solid even though this earned pawn normally ignores it.
            const FCollisionResponseParams Responses(Capsule->GetCollisionResponseToChannels());
            TArray<FOverlapResult> Hits;
            const bool Blocked=L.GetWorld()->OverlapMultiByChannel(Hits,Out,FQuat::Identity,Capsule->GetCollisionObjectType(),Shape,Q,Responses);
            if(Verbose&&DiagnosticBudget-->0)
            {
                const bool DefaultBlocked=L.GetWorld()->OverlapBlockingTestByChannel(Out,FQuat::Identity,ECC_Pawn,Shape,Q);
                UE_LOG(LogTemp,Display,TEXT("Equipment site XY%s sector%d floor%.3f ceiling%.3f walking%.3f headroom%.3f capsule%s actualBlocked%d defaultAllBlock%d friction%d flow%s"),
                    *XY.ToString(),Sector,Heights.X,Heights.Y,L.GetWalkingHeight(Sector),Heights.Y-L.GetWalkingHeight(Sector),*Out.ToString(),Blocked,DefaultBlocked,
                    L.GetSectors()[Sector].SourceFriction,*L.GetSectors()[Sector].FlowImpulse.ToString());
                for(const auto& Hit:Hits){if(Hit.bBlockingHit){UE_LOG(LogTemp,Display,TEXT("Equipment blocking overlap actor%s component%s objectChannel%d pawnResponse%d"),
                    *GetNameSafe(Hit.GetActor()),*GetNameSafe(Hit.GetComponent()),Hit.GetComponent()?int32(Hit.GetComponent()->GetCollisionObjectType()):-1,
                    Hit.GetComponent()?int32(Capsule->GetCollisionResponseToChannel(Hit.GetComponent()->GetCollisionObjectType())):-1);}}
            }
            return !Blocked;
        }
        bool SafeMapView(ANativeWadLevel& L,ANativeWadPlayer& P)
        {
            // Mapping is independent of traction, source friction or a100-unit
            // movement lane. Use existing safe geometry; never modify a sector.
            TArray<FVector2D> Candidates={FVector2D(P.GetActorLocation()),MapName==TEXT("L25")?FVector2D(-272,1208):FVector2D(32,384)};
            for(const auto& Sector:L.GetSectors())
            {FBox2D Bounds(ForceInit);for(FVector2D V:Sector.RepairedBoundaryPoints){Bounds+=V;}if(Bounds.bIsValid){Candidates.Add(Bounds.GetCenter());}}
            for(FVector2D XY:Candidates)
            {
                FVector At;if(!Spot(L,P,XY,At,2*P.GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+8,true)){continue;}
                Site=At;Direction=P.GetActorForwardVector().GetSafeNormal2D();if(Direction.IsNearlyZero()){Direction=FVector::ForwardVector;}
                Proof->SetNumberField(TEXT("view_sector"),L.FindWadSector(XY));
                UE_LOG(LogTemp,Display,TEXT("Earned map safe-view site%s on existing source sector%d; no traction/long-trail prerequisite."),*Site.ToString(),L.FindWadSector(XY));return true;
            }
            return false;
        }
        void TerrainCensus(ANativeWadLevel& L,ANativeWadPlayer& P)
        {
            TMap<int32,int32> Counts;for(const auto& Sector:L.GetSectors()){++Counts.FindOrAdd(Sector.SourceFriction);}
            TArray<int32> Keys;Counts.GetKeys(Keys);Keys.Sort();TArray<FString> Parts;
            for(int32 K:Keys){Parts.Add(FString::Printf(TEXT("%d:%d"),K,Counts[K]));}const FString Census=FString::Join(Parts,TEXT(","));
            const FVector2D Authored=MapName==TEXT("L25")?FVector2D(-272,1208):FVector2D(32,384);
            const int32 S=L.FindWadSector(Authored);
            UE_LOG(LogTemp,Display,TEXT("Equipment saved friction census %s [%s], native sectors%d. Authored%s water1505 expects16 atXY%s -> nativeSector%d. Pawn responses water%d lava%d."),
                *MapName,*Census,L.GetSectors().Num(),MapName==TEXT("L25")?TEXT("Thing36/sector151"):TEXT("Thing98/sector82"),*Authored.ToString(),S,
                int32(P.GetCapsuleComponent()->GetCollisionResponseToChannel(ANativeWadLevel::WaterSurfaceChannel)),int32(P.GetCapsuleComponent()->GetCollisionResponseToChannel(ANativeWadLevel::LavaSurfaceChannel)));
            Proof->SetStringField(TEXT("saved_friction_census"),Census);
            if(L.GetSectors().IsValidIndex(S))
            {const auto& E=L.GetSectors()[S];FVector2D H;L.GetSectorSurfaceHeights(S,H);
             UE_LOG(LogTemp,Display,TEXT("Equipment authored terrain nativeSector%d friction%d depth%d water%d heights%s walking%.3f flow%s visible%s walkingComponent%s"),S,E.SourceFriction,E.FloorDepth,E.bWater,
                *H.ToString(),L.GetWalkingHeight(S),*E.FlowImpulse.ToString(),*GetNameSafe(E.Floor.Get()),*GetNameSafe(E.WalkingFloor.Get()));}
        }
        bool Terrain(ANativeWadLevel& L,ANativeWadPlayer& P)
        {
            const FVector2D Authored=MapName==TEXT("L25")?FVector2D(-272,1208):FVector2D(32,384);
            const FVector2D Offsets[]={{0,0},{32,0},{-32,0},{0,32},{0,-32}};
            for(FVector2D Offset:Offsets)
            {
                FVector Start;if(!Spot(L,P,Authored+Offset,Start,180,true)){continue;}
                const int32 S=L.FindWadSector(FVector2D(Start));
                if(!L.GetSectors().IsValidIndex(S)||L.GetSectors()[S].SourceFriction!=16||!L.GetSectors()[S].FlowImpulse.IsNearlyZero()){continue;}
                for(int32 Angle=0;Angle<8;++Angle)
                {
                    const FVector Axis=FRotator(0,Angle*45.0,0).Vector();bool Valid=true;
                    for(int32 I=1;I<=5;++I)
                    {FVector End;const FVector2D XY(Start+Axis*I*20);const int32 T=L.FindWadSector(XY);
                     if(!Spot(L,P,XY,End)||FMath::Abs(End.Z-Start.Z)>0.1||!L.GetSectors().IsValidIndex(T)
                        ||L.GetSectors()[T].SourceFriction!=16||!L.GetSectors()[T].FlowImpulse.IsNearlyZero()){Valid=false;break;}}
                    FHitResult Hit;FCollisionQueryParams Q(SCENE_QUERY_STAT(EquipmentJourneyTrail),false,&P);
                    if(Valid&&!L.GetWorld()->SweepSingleByChannel(Hit,Start,Start+Axis*100,FQuat::Identity,ECC_Pawn,
                        FCollisionShape::MakeCapsule(P.GetCapsuleComponent()->GetScaledCapsuleRadius()+1,P.GetCapsuleComponent()->GetScaledCapsuleHalfHeight()),Q,
                        FCollisionResponseParams(P.GetCapsuleComponent()->GetCollisionResponseToChannels())))
                    {Site=Start;Direction=Axis;Proof->SetNumberField(TEXT("terrain_sector"),S);UE_LOG(LogTemp,Display,TEXT("Earned traction selected actual source16 trail sector%d start%s axis%s"),S,*Start.ToString(),*Axis.ToString());return true;}
                    if(Valid&&DiagnosticBudget-->0){UE_LOG(LogTemp,Display,TEXT("Equipment trail blocked sector%d axis%d actor%s component%s distance%.3f initialOverlap%d"),S,Angle,*GetNameSafe(Hit.GetActor()),*GetNameSafe(Hit.GetComponent()),Hit.Distance,Hit.bStartPenetrating);}
                }
            }
            return false;
        }
        void Position(ANativeWadPlayer& P,APlayerController& PC)
        {
            P.GetCharacterMovement()->StopMovementImmediately();P.SetActorLocation(Site,false,nullptr,ETeleportType::TeleportPhysics);
            PC.SetControlRotation(Direction.Rotation());P.GetCharacterMovement()->SetMovementMode(MOVE_Falling);
        }
        FString Signature(const ANativeWadPlayer& P)const
        {
            TArray<FString> Parts;for(int32 I=0;I<P.GetCarriedItems().Num();++I)
            {const auto* D=P.GetCarriedObjectData(I);if(!D){return TEXT("INVALID");}Parts.Add(FString::Printf(TEXT("%d:%d:%d"),D->Type,int32(D->bAccessoryDataRecorded),int32(D->AccessoryData)));}
            return FString::Join(Parts,TEXT(","));
        }
        bool SaveProof(ANativeWadPlayer& P,UNativeWadTravelState& T)
        {
            if(P.GetExperience()!=OriginalXP||P.GetSuccessfulCasts()!=OriginalCasts||T.Quest.GetWalletCopper()!=OriginalWallet-Price||T.Quest.BankCopper!=OriginalBank
                ||P.GetItemCount(Ring)!=1||!P.HasEquippedItem(Ring)||P.HasEquippedItem(613)||P.GetMouseHandItem()!=0||!P.HasValidCarriedObjectData()){return false;}
            TArray<int32> Expected=OriginalItems;if(bMapping){Expected.RemoveSingle(244);}Expected.Add(Ring);if(!bMapping){Expected.Add(434);}
            if(Expected!=P.GetCarriedItems()){return false;}
            int32 At=0;
            for(const auto& Old:OriginalData)
            {if(bMapping&&Old.Type==244){continue;}const auto* D=P.GetCarriedObjectData(At++);
             if(!D||D->Type!=Old.Type||D->bAccessoryDataRecorded!=Old.bAccessoryDataRecorded||D->AccessoryData!=Old.AccessoryData){return false;}}
            if(!P.SaveWadCheckpoint(Slot())){return false;}
            Proof->SetStringField(TEXT("signature"),Signature(P));Proof->SetStringField(TEXT("slot"),Slot());
            Proof->SetStringField(TEXT("map"),MapName);Proof->SetNumberField(TEXT("wallet"),double(T.Quest.GetWalletCopper()));Proof->SetNumberField(TEXT("bank"),double(T.Quest.BankCopper));
            Proof->SetNumberField(TEXT("experience"),P.GetExperience());Proof->SetNumberField(TEXT("casts"),P.GetSuccessfulCasts());
            Proof->SetNumberField(TEXT("map_seen_lines"),P.GetMagicMapLines().Num());Proof->SetStringField(TEXT("map_state"),P.GetMagicMap().Encode());
            Proof->SetNumberField(TEXT("night_power"),P.GetNightVisionPower());Proof->SetNumberField(TEXT("night_remaining"),P.GetOwnedEffectRemaining(TEXT("item:244")));
            Proof->SetNumberField(TEXT("base_apex"),BasePeak);Proof->SetNumberField(TEXT("boost_apex"),BoostPeak);
            FString Json;FJsonSerializer::Serialize(Proof.ToSharedRef(),TJsonWriterFactory<>::Create(&Json));IFileManager::Get().MakeDirectory(*FPaths::GetPath(Manifest()),true);
            return FFileHelper::SaveStringToFile(Json,*Manifest());
        }
        bool Tick()
        {
            UWorld* W=World();auto* P=W?Cast<ANativeWadPlayer>(UGameplayStatics::GetPlayerPawn(W,0)):nullptr;
            auto* PC=P?P->GetController<APlayerController>():nullptr;
            if(!P||!PC){return FPlatformTime::Seconds()-Started<30?true:Finish(PC,TEXT("no normal earned player/controller"));}
            if(FPlatformTime::Seconds()-Started>300){return Finish(PC,TEXT("bounded journey timeout"));}
            if(P->IsDefeated()||bFailedImage){return Finish(PC,TEXT("earned player defeated or screenshot failed; no replacement supplied"));}
            if(Held&&Step!=22&&Step!=25){Release(PC);}
            auto* T=W->GetGameInstance()->GetSubsystem<UNativeWadTravelState>();if(!T){return Finish(PC,TEXT("no character travel state"));}
            const double Time=W->GetTimeSeconds();
            if(bReload)
            {
                if(!P->HasRestoredWadCheckpoint()){return true;}
                FString Json;if(!FFileHelper::LoadFileToString(Json,*Manifest())||!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json),Proof)||!Proof){return Finish(PC,TEXT("missing prior-process earned proof manifest"));}
                if(!W->GetMapName().EndsWith(MapName)||Signature(*P)!=Proof->GetStringField(TEXT("signature"))
                    ||T->Quest.GetWalletCopper()!=int64(Proof->GetNumberField(TEXT("wallet")))||T->Quest.BankCopper!=int64(Proof->GetNumberField(TEXT("bank")))
                    ||P->GetExperience()!=int32(Proof->GetNumberField(TEXT("experience")))||P->GetSuccessfulCasts()!=int32(Proof->GetNumberField(TEXT("casts")))
                    ||!P->HasEquippedItem(Ring)||P->HasEquippedItem(613)||P->GetMouseHandItem()!=0){return Finish(PC,TEXT("fresh-process ownership/wallet/equipment mismatch"));}
                if(bMapping)
                {
                    const double Remaining=P->GetOwnedEffectRemaining(TEXT("item:244"));
                    if(P->GetNightVisionPower()!=20||Remaining<=0||Remaining>Proof->GetNumberField(TEXT("night_remaining"))+0.01
                        ||P->GetMagicMap().Tier!=1||!P->GetMagicMap().bOn){return Finish(PC,TEXT("earned carrot/map effect lost across actual restart"));}
                    FWadMagicMap Expected;if(!Expected.Decode(Proof->GetStringField(TEXT("map_state")))){return Finish(PC,TEXT("invalid prior map witness"));}
                    if(P->GetMagicMap().Features!=Expected.Features||P->GetMagicMap().Position!=Expected.Position||P->GetMagicMap().Zoom!=Expected.Zoom||P->GetMagicMap().OwnerCount()!=1){return Finish(PC,TEXT("source map controls/owner count lost across restart"));}
                    const FString N=P->GetMagicMapName();for(int32 I=0;I<P->GetMagicMapLines().Num();++I)
                    {if(Expected.IsSeen(N,I)&&!P->GetMagicMap().IsSeen(N,I)){return Finish(PC,TEXT("purchased map ring lost previously seen source line"));}}
                }
                else if(!P->HasEquippedItem(434)||P->GetStatusPower(StickyFeetStatus)<=0||P->GetWadJumpPower()!=SourceJumpPower(P->GetCharacterClass(),6000))
                {return Finish(PC,TEXT("purchased traction/placed jumping ownership lost at restart"));}
                if(!Capture(TEXT("restored-earned-equipment"))){return true;}return Finish(PC);
            }
            if(Step<4)
            {
                if(!P->HasRestoredWadCheckpoint()){return true;}auto* Town=PC->GetHUD<ANativeWadTownHUD>();if(!Town){return Finish(PC,TEXT("start by loading final earned Priest checkpoint in Town"));}
                switch(Step)
                {
                case 0:
                    if(P->GetCharacterClass()!=PriestClass||T->Quest.GetWalletCopper()!=10000||T->Quest.Active!=INDEX_NONE||P->GetItemCount(244)!=1||!P->HasEquippedItem(613)
                        ||P->GetMouseHandItem()!=0||P->GetItemCount(Ring)||P->GetItemCount(434)||P->GetOwnedEffectRemaining(TEXT("item:244"))>0)
                    {return Finish(PC,TEXT("source final earned save witness mismatch; no funds/items will be granted"));}
                    OriginalXP=P->GetExperience();OriginalCasts=P->GetSuccessfulCasts();OriginalWallet=T->Quest.GetWalletCopper();OriginalBank=T->Quest.BankCopper;
                    OriginalItems=P->GetCarriedItems();OriginalCarrots=P->GetItemCount(244);OriginalCount=OriginalItems.Num();
                    for(int32 I=0;I<OriginalCount;++I){const auto* D=P->GetCarriedObjectData(I);if(!D){return Finish(PC,TEXT("invalid original item payload"));}OriginalData.Add(*D);}
                    {const auto* C=UNativeWadHudData::LoadCatalog();const auto* R=C?C->ItemDetails.Find(Ring):nullptr;if(!R||R->ValueCopper!=Price){return Finish(PC,TEXT("Bank source price changed"));}}
                    Proof->SetNumberField(TEXT("initial_wallet"),double(OriginalWallet));Proof->SetNumberField(TEXT("price"),Price);
                    UE_LOG(LogTemp,Display,TEXT("Earned equipment %s independent branch: final Priest, wallet10000, existing carrot244/613, price%d. No grants/sales; existing NPCs stay active. Focused travel/positioning below is declared, not a continuous campaign replay."),*Branch,Price);
                    Town->OpenService(TEXT("Bank"));++Step;return true;
                case 1:
                    {const int32 Page=Town->ServiceStockItemPage(Ring);if(Page<0||Page>20){return Finish(PC,TEXT("source Bank stock unavailable to earned tier"));}
                     if(Town->GetServiceStockPage()!=Page){ClickTown(*Town,*PC,Town->GetServiceStockPage()<Page?FVector2D(78,131):FVector2D(68,131));return true;}
                     const FVector2D At=Town->ServiceStockItemCenter(Ring);if(At.X<0){return Finish(PC,TEXT("original stock target unavailable"));}ClickTown(*Town,*PC,At);++Step;return true;}
                case 2:
                    if(P->GetMouseHandItem()!=Ring||P->GetItemCount(Ring)!=1||T->Quest.GetWalletCopper()!=OriginalWallet-Price||!P->HasIdentifiedItemType(Ring))
                    {return Finish(PC,TEXT("normal Bank click did not perform exact earned purchase"));}
                    ClickTown(*Town,*PC,{220,145});ClickTown(*Town,*PC,NativeWadInventoryView::JewelryBoxes[Ring1Slot].GetCenter());
                    if(!P->HasEquippedItem(Ring)||P->GetMouseHandItem()!=0){return Finish(PC,TEXT("original Town Equipment ring placement failed"));}++Step;return true;
                case 3:
                    if(!Capture(TEXT("earned-bank-purchase"))){return true;}
                    P->TravelToWadLevel(TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/Maps/")+MapName+TEXT(".")+MapName)));Step=4;Frames=0;return true;
                }
            }
            if(!W->GetMapName().EndsWith(MapName)){return true;}auto* HUD=PC->GetHUD<ANativeWadHUD>();
            ANativeWadLevel* L=nullptr;for(TActorIterator<ANativeWadLevel> It(W);It;++It){if(L){return Finish(PC,TEXT("multiple native levels"));}L=*It;}
            if(!HUD||!L){return true;}auto* M=P->GetCharacterMovement();
            switch(Step)
            {
            case 4:
                if(++Frames<30){return true;}Frames=0;
                if(!P->HasEquippedItem(Ring)||!Wear(*P,*HUD,*PC,613,NeckSlot,false)||P->CanFly()){return Finish(PC,TEXT("remove/store earned613 through original Equipment before grounded physics"));}
                UE_LOG(LogTemp,Display,TEXT("Focused %s arrival: moving camera/player to original terrain/pickup sites only; no NPC, world geometry, item, wallet, attribute or quest changes."),*MapName);
                TerrainCensus(*L,*P);
                if(bMapping)
                {
                    if(!SafeMapView(*L,*P)){return Finish(PC,TEXT("no collision-clear real map view site"));}Position(*P,*PC);Until=Time+4;Step=10;return true;
                }
                else
                {
                    ANativeWadPickup* Pickup=nullptr;const FName Tag(*FString::Printf(TEXT("WAD Item Thing %d"),PickupThing));
                    for(TActorIterator<ANativeWadPickup> It(W);It;++It){if(It->ActorHasTag(Tag)){if(Pickup){return Finish(PC,TEXT("duplicate source jumping pickup identity"));}Pickup=*It;}}
                    if(!Pickup||!Pickup->IsAvailable()||Pickup->IsDropped()||Pickup->GetItemType()!=434){return Finish(PC,TEXT("authored434 unavailable in this earned visited state; do not grant replacement (try declared alternateL31 branch)"));}
                    const FVector2D SourceXY=MapName==TEXT("L25")?FVector2D(1152,-516):FVector2D(2144,2447);
                    if(!FVector2D(Pickup->GetActorLocation()).Equals(SourceXY,1.0)){return Finish(PC,TEXT("source434 authored XY moved"));}
                    bool Placed=false;
                    for(int32 A=0;A<8&&!Placed;++A)
                    {FVector At;if(!Spot(*L,*P,SourceXY+FVector2D(FRotator(0,A*45.0,0).Vector()*36),At,65)){continue;}
                     FHitResult Hit;FCollisionQueryParams Q(SCENE_QUERY_STAT(EquipmentJourneyGet),true,P);
                     if(W->LineTraceSingleByChannel(Hit,At+FVector(0,0,22),Pickup->GetActorLocation(),ANativeWadPickup::InteractionChannel,Q)&&Hit.GetActor()!=Pickup){continue;}
                     Site=At;Direction=(Pickup->GetActorLocation()-At).GetSafeNormal2D();Position(*P,*PC);PC->SetControlRotation((Pickup->GetActorLocation()-P->GetPawnViewLocation()).Rotation());Placed=true;}
                    if(!Placed){return Finish(PC,TEXT("no clear source pickup approach"));}Until=Time+3;Step=5;return true;
                }
            case 5:
                if(!M->IsMovingOnGround()){return Time<Until?true:Finish(PC,TEXT("authored pickup approach did not land"));}
                Press(*PC,EKeys::E);Step=6;return true;
            case 6:
                if(P->GetItemCount(434)!=1){return Finish(PC,TEXT("normal E did not collect source jumping ring"));}
                Proof->SetNumberField(TEXT("jump_source_thing"),PickupThing);Proof->SetNumberField(TEXT("jump_source_type"),434);
                if(!Terrain(*L,*P)){return Finish(PC,TEXT("real source16 terrain trail unavailable"));}Position(*P,*PC);Until=Time+4;Step=20;return true;
            case 10:
                if(!M->IsMovingOnGround()){return Time<Until?true:Finish(PC,TEXT("mapping terrain did not land"));}
                if(!P->GetMagicMap().HasOwners()||P->GetMagicMap().Tier!=1){return Finish(PC,TEXT("earned Bank435 has no world map owner"));}
                Press(*PC,EKeys::One);Step=11;return true;
            case 11:
                if(P->GetMagicMap().bOn){Press(*PC,EKeys::One);return true;}
                Press(*PC,EKeys::One);Step=12;return true;
            case 12:
                if(!P->GetMagicMap().bOn){return Finish(PC,TEXT("source row1 did not restore purchased map display"));}
                {const uint8 Before=P->GetMagicMap().Features;Press(*PC,EKeys::Two);Proof->SetNumberField(TEXT("map_features_before"),Before);}Step=13;return true;
            case 13:
                if(P->GetMagicMap().Features!=(uint8(Proof->GetNumberField(TEXT("map_features_before")))^FWadMagicMap::Rotate)){return Finish(PC,TEXT("source map rotate control failed"));}
                if(!Take(*P,*HUD,*PC,244)){return Finish(PC,TEXT("owned carrot inaccessible in original bag"));}Click(*HUD,*PC,NativeWadInventoryView::Ready.GetCenter());Click(*HUD,*PC,{310,9});
                if(P->GetReadyItem()!=244||P->GetMouseHandItem()!=0){return Finish(PC,TEXT("original carrot Ready placement failed"));}Press(*PC,EKeys::LeftControl);Step=14;return true;
            case 14:
                if(P->GetItemCount(244)!=OriginalCarrots-1||P->GetNightVisionPower()!=20||P->GetOwnedEffectRemaining(TEXT("item:244"))<=65)
                {return Finish(PC,TEXT("ordinary earned carrot USE/owner/power/duration failed"));}
                Until=Time+2;Step=15;return true;
            case 15:
                if(Time<Until){return true;}
                {int32 Seen=0;for(int32 I=0;I<P->GetMagicMapLines().Num();++I){Seen+=P->GetMagicMap().IsSeen(P->GetMagicMapName(),I);}
                 if(Seen==0){return Finish(PC,TEXT("earned map did not observe real source lines"));}Proof->SetNumberField(TEXT("observed_lines"),Seen);}
                if(!Capture(TEXT("earned-map-and-carrot"))){return true;}Step=40;return true;
            case 20: // Friction: normal W acceleration/release on genuine marked terrain, with purchased ring on/off.
                if(!M->IsMovingOnGround()){return Time<Until?true:Finish(PC,TEXT("real terrain did not settle"));}
                if(!Wear(*P,*HUD,*PC,432,Ring1Slot,false)){return Finish(PC,TEXT("traction unREADY through original UI"));}Position(*P,*PC);Until=Time+3;Step=21;return true;
            case 21:
                if(!M->IsMovingOnGround()){return Time<Until?true:Finish(PC,TEXT("traction off did not settle"));}
                if(P->GetWadGroundFriction(M->CurrentFloor.HitResult.GetComponent())!=16){return Finish(PC,TEXT("actual support is not source16 without ring"));}
                Press(*PC,EKeys::W);ActionTime=Time;Step=22;return true;
            case 22:
                if(Time-ActionTime<0.18){return true;}InitialSpeed=M->Velocity.Size2D();Release(PC);
                if(InitialSpeed<10){return Finish(PC,TEXT("normal W did not produce actual terrain movement"));}ActionTime=Time;Step=23;return true;
            case 23:
                if(Time-ActionTime<0.20){return true;}ReleaseRatio[0]=M->Velocity.Size2D()/InitialSpeed;
                if(!Wear(*P,*HUD,*PC,432,Ring1Slot,true)){return Finish(PC,TEXT("traction reREADY original UI"));}Position(*P,*PC);Until=Time+3;Step=24;return true;
            case 24:
                if(!M->IsMovingOnGround()){return Time<Until?true:Finish(PC,TEXT("traction on did not settle"));}
                if(P->GetWadGroundFriction(M->CurrentFloor.HitResult.GetComponent())!=12){return Finish(PC,TEXT("purchased432 failed to force source12 on same real support"));}
                Press(*PC,EKeys::W);ActionTime=Time;Step=25;return true;
            case 25:
                if(Time-ActionTime<0.18){return true;}InitialSpeed=M->Velocity.Size2D();Release(PC);
                if(InitialSpeed<10){return Finish(PC,TEXT("ring-on movement failed"));}ActionTime=Time;Step=26;return true;
            case 26:
                if(Time-ActionTime<0.20){return true;}ReleaseRatio[1]=M->Velocity.Size2D()/InitialSpeed;M->StopMovementImmediately();
                if(ReleaseRatio[1]<=ReleaseRatio[0]+0.02){return Finish(PC,TEXT("real source12 versus16 release deceleration did not differ as expected"));}
                Proof->SetNumberField(TEXT("friction16_release_ratio"),ReleaseRatio[0]);Proof->SetNumberField(TEXT("friction12_release_ratio"),ReleaseRatio[1]);
                Position(*P,*PC);Until=Time+3;Step=30;return true;
            case 30:
                if(!M->IsMovingOnGround()){return Time<Until?true:Finish(PC,TEXT("baseline jump ground missing"));}
                if(P->CanFly()||P->HasEquippedItem(434)){return Finish(PC,TEXT("baseline jump has flight or jumping ring"));}
                JumpPeak=P->GetActorLocation().Z;ActionTime=JumpPeak;bSawAir=false;Press(*PC,EKeys::SpaceBar);Until=Time+5;Step=31;return true;
            case 31:case 33:
                bSawAir|=M->IsFalling();JumpPeak=FMath::Max(JumpPeak,P->GetActorLocation().Z);
                if(M->IsMovingOnGround()&&bSawAir)
                {
                    const double Apex=JumpPeak-ActionTime;
                    if(Step==31)
                    {BasePeak=Apex;if(BasePeak<25||!Wear(*P,*HUD,*PC,434,Ring2Slot,true)){return Finish(PC,TEXT("baseline physical jump/placed ring equip failed"));}Position(*P,*PC);Until=Time+3;Step=32;return true;}
                    BoostPeak=Apex;if(BoostPeak<BasePeak*1.3||P->GetWadJumpPower()!=SourceJumpPower(P->GetCharacterClass(),6000)){return Finish(PC,TEXT("source placed ring failed real physical apex increase"));}
                    UE_LOG(LogTemp,Display,TEXT("Earned physical terrain: friction16 ratio%.6f /12 ratio%.6f; source434 Thing%d Space apex%.3f -> %.3f, no flight."),ReleaseRatio[0],ReleaseRatio[1],PickupThing,BasePeak,BoostPeak);Step=34;return true;
                }
                return Time<Until?true:Finish(PC,TEXT("physical jump failed to land without a synthetic trajectory"));
            case 32:
                if(!M->IsMovingOnGround()){return Time<Until?true:Finish(PC,TEXT("boosted jump ground missing"));}
                JumpPeak=P->GetActorLocation().Z;ActionTime=JumpPeak;bSawAir=false;Press(*PC,EKeys::SpaceBar);Until=Time+5;Step=33;return true;
            case 34:
                if(!Capture(TEXT("earned-traction-and-placed-jumping"))){return true;}Step=40;return true;
            case 40:
                if(!M->IsMovingOnGround()){return true;}if(!SaveProof(*P,*T)){return Finish(PC,TEXT("earned end-state ownership/wallet/disk save proof failed"));}
                UE_LOG(LogTemp,Display,TEXT("Equipment journey save %s in %s; restart SAME independent profile with matching reload mode. Wallet%lld, no funds/items granted."),*Slot(),*MapName,T->Quest.GetWalletCopper());return Finish(PC);
            }
            return true;
        }
    };
}

bool StartNativeWadEquipmentJourneyReview(UWorld* W,const FString& Output,const FString& Mode)
{
    if(!W||!W->IsGameWorld()||!W->URL.HasOption(TEXT("WadEquipmentJourney"))){UE_LOG(LogTemp,Error,TEXT("Equipment journey needs an explicit ?WadEquipmentJourney isolated earned-save profile."));return false;}
    const auto* C=GEngine->GetWorldContextFromWorld(W);if(!C){return false;}
    auto R=MakeShared<NativeWadEquipmentJourneyReview::FJourney>();R->Context=C->ContextHandle;R->Output=Output;
    R->bMapping=Mode.Contains(TEXT("mapping"),ESearchCase::IgnoreCase);R->bReload=Mode.Contains(TEXT("reload"),ESearchCase::IgnoreCase);
    R->Ring=R->bMapping?435:432;R->Price=R->bMapping?10000:2600;R->Branch=R->bMapping?TEXT("Mapping"):TEXT("Traction");
    if(Mode.Contains(TEXT("l31"),ESearchCase::IgnoreCase)){R->MapName=TEXT("L31");R->PickupThing=225;R->Branch+=TEXT("L31");}
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([R](float){return R->Tick();}));return true;
}
