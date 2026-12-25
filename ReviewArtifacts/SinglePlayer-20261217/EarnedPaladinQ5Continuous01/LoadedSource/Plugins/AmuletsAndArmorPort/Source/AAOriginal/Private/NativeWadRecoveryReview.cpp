#include "NativeWadReview.h"
#include "NativeWadPlayer.h"
#include "NativeWadLevel.h"
#include "NativeWadEncounter.h"
#include "NativeWadDeathDrops.h"
#include "NativeWadCheckpoint.h"
#include "NativeWadInventoryView.h"
#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "InputKeyEventArgs.h"
#include "Kismet/GameplayStatics.h"
#include "HAL/FileManager.h"
#include "Json.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#if WITH_EDITOR
#include "AssetCompilingManager.h"
#include "ShaderCompiler.h"
#endif

namespace
{
    // This reviewer never grants supplies, teleports, damages actors or disables
    // encounters. The starting save is an isolated copy of the earned Loop10 hero.
    struct FRecoveryReview
    {
        FName Context;FString Output,Mode;
        int32 Step=0,Route=0,Frames=0,Recoveries=0;
        double Started=FPlatformTime::Seconds(),ProgressAt=0,ActionAt=0,ConfuseAt=0,LogAt=0;
        FVector Origin,Death;TOptional<FKey> Held;
        bool bPaused=false;
        TSharedPtr<FJsonObject> Proof=MakeShared<FJsonObject>();
        TArray<uint8> BeforeDisk;
        TWeakObjectPtr<ANativeWadPickup> Target;
        TArray<FString> OriginalItems,ExpectedDrops;
        TArray<int32> ArmorTypes;
        int64 ExpectedWallet=0;
        UWorld* World() const
        {if(GEngine){for(const auto& C:GEngine->GetWorldContexts()){if(C.ContextHandle==Context){return C.World();}}}return nullptr;}
        FString Witness() const{return FPaths::GetPath(Output)/TEXT("Loop12-earned-recovery-state.json");}
        static FString Item(int32 Type,bool Recorded,int32 Data)
        {return FString::Printf(TEXT("%d:%d:%d"),Type,int32(Recorded),Data);}
        static TArray<FString> Items(const ANativeWadPlayer& P)
        {
            TArray<FString> Result;for(int32 I=0;I<P.GetCarriedItems().Num();++I)
            {const auto* D=P.GetCarriedObjectData(I);Result.Add(Item(P.GetCarriedItems()[I],D&&D->bAccessoryDataRecorded,D?D->AccessoryData:0));}
            Result.Sort();return Result;
        }
        static TArray<FString> Drops(UWorld& W)
        {
            TArray<FString> Result;for(TActorIterator<ANativeWadPickup> I(&W);I;++I)
            {if(I->IsDropped()&&I->IsAvailable()){Result.Add(Item(I->GetItemType(),I->HasAccessoryData(),I->GetAccessoryData()));}}
            Result.Sort();return Result;
        }
        void Strings(const TCHAR* Key,const TArray<FString>& Values)
        {TArray<TSharedPtr<FJsonValue>> A;for(const auto& V:Values){A.Add(MakeShared<FJsonValueString>(V));}Proof->SetArrayField(Key,A);}
        bool LoadWitness()
        {
            FString Text;if(!FFileHelper::LoadFileToString(Text,*Witness())||!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text),Proof)||!Proof){return false;}
            OriginalItems.Reset();ExpectedDrops.Reset();ArmorTypes.Reset();
            for(const auto& V:Proof->GetArrayField(TEXT("original_items"))){OriginalItems.Add(V->AsString());}
            for(const auto& V:Proof->GetArrayField(TEXT("expected_drops"))){ExpectedDrops.Add(V->AsString());}
            for(const auto& V:Proof->GetArrayField(TEXT("armor_types"))){ArmorTypes.Add(int32(V->AsNumber()));}
            Origin=FVector(Proof->GetNumberField(TEXT("origin_x")),Proof->GetNumberField(TEXT("origin_y")),Proof->GetNumberField(TEXT("origin_z")));
            Death=FVector(Proof->GetNumberField(TEXT("death_x")),Proof->GetNumberField(TEXT("death_y")),Proof->GetNumberField(TEXT("death_z")));
            ExpectedWallet=int64(Proof->GetNumberField(TEXT("recoverable_copper")));return true;
        }
        bool StoreWitness()
        {FString Text;return FJsonSerializer::Serialize(Proof.ToSharedRef(),TJsonWriterFactory<>::Create(&Text))&&FFileHelper::SaveStringToFile(Text,*Witness());}
        bool Finish(const TCHAR* Error=nullptr)
        {
            if(bPaused&&World()){UGameplayStatics::SetGamePaused(World(),false);}
            if(auto* W=World()){if(auto* P=Cast<ANativeWadPlayer>(W->GetFirstPlayerController()?W->GetFirstPlayerController()->GetPawn():nullptr)){if(Held){Key(*P,Held.GetValue(),IE_Released);}Key(*P,EKeys::W,IE_Released);}}
            Proof->SetBoolField(TEXT("passed"),!Error);Proof->SetStringField(TEXT("mode"),Mode);
            Proof->SetStringField(TEXT("error"),Error?Error:TEXT(""));
            FString Text;FJsonSerializer::Serialize(Proof.ToSharedRef(),TJsonWriterFactory<>::Create(&Text));
            FFileHelper::SaveStringToFile(Text,*FPaths::ChangeExtension(Output,TEXT("json")));
            if(Error){UE_LOG(LogTemp,Error,TEXT("Loop 12 earned recovery review failed step %d route %d: %s"),Step,Route,Error);}
            else{UE_LOG(LogTemp,Display,TEXT("Verified Loop12 earned recovery: %s; no grants, teleports, scripted damage or disabled encounters."),*Mode);}
            UE_LOG(LogTemp,Display,TEXT("Native WAD port review finished"));return false;
        }
        void Key(ANativeWadPlayer& P,FKey K,EInputEvent E)
        {P.GetController<APlayerController>()->InputKey(FInputKeyEventArgs(nullptr,IPlatformInputDeviceMapper::Get().GetDefaultInputDevice(),K,E,FPlatformTime::Cycles64()));}
        void Press(ANativeWadPlayer& P,FKey K){Key(P,K,IE_Pressed);Held=K;}
        void Aim(ANativeWadPlayer& P,FVector At)
        {P.GetController<APlayerController>()->SetControlRotation((At-P.GetPawnViewLocation()).Rotation());}
        bool Walk(ANativeWadPlayer& P,FVector2D At,double Tolerance=10)
        {
            const FVector Delta=FVector(At.X-P.GetActorLocation().X,At.Y-P.GetActorLocation().Y,0);
            if(Delta.Size2D()<=Tolerance){Key(P,EKeys::W,IE_Released);return true;}
            P.GetController<APlayerController>()->SetControlRotation(Delta.Rotation());Key(P,EKeys::W,IE_Pressed);return false;
        }
        bool Capture(const TCHAR* Name)
        {
#if WITH_EDITOR
            if((GShaderCompilingManager&&GShaderCompilingManager->IsCompiling())||FAssetCompilingManager::Get().GetNumRemainingAssets()>0){return false;}
#endif
            const FString File=FPaths::GetPath(Output)/(FPaths::GetBaseFilename(Output)+TEXT("-")+Name+TEXT(".png"));
            if(Frames++==0){FScreenshotRequest::RequestScreenshot(File,true,false);}if(Frames<20){return false;}
            Frames=0;return IFileManager::Get().FileExists(*File);
        }
        bool Identity(const ANativeWadPlayer& P,const UNativeWadTravelState& T) const
        {return P.GetCharacterClass()==4&&P.GetCharacterSlot()==0&&P.GetExperience()==61046&&P.GetCharacterLevel()==3
            &&T.Quest.Active==1&&T.Quest.BankCopper==600;}
        void Pause(UWorld& W,bool On){UGameplayStatics::SetGamePaused(&W,On);bPaused=On;}
        bool Path(ANativeWadPlayer& P,ANativeWadLevel& L)
        {
            if(Route==0)
            {if(Walk(P,FVector2D(160,1525))){++Route;}return false;}
            if(Route==1)
            {
                FVector2D H;const auto* Door=L.GetDoors().FindByPredicate([](const auto& D){return D.Sector==145;});
                if(!Door||!L.GetSectorSurfaceHeights(145,H)){return false;}
                if(H.Y<Door->OpenZ-1)
                {if(P.GetWorld()->GetTimeSeconds()>ActionAt){Aim(P,FVector(116,1494,-155));Press(P,EKeys::E);ActionAt=P.GetWorld()->GetTimeSeconds()+0.4;}return false;}
                ++Route;ProgressAt=P.GetWorld()->GetTimeSeconds();
            }
            // Follow the authored spawn neck, skirt the fountain, and operate
            // the source bridge switch from the water side with ordinary E.
            static const FVector2D Points[]={{100,1466},{-70,1420},{-380,1260},{-380,1000},{-250,850},{-180,790}};
            if(Route<UE_ARRAY_COUNT(Points)+2)
            {if(Walk(P,Points[Route-2])){++Route;ProgressAt=P.GetWorld()->GetTimeSeconds();}return false;}
            FVector2D H;if(!L.GetSectorSurfaceHeights(158,H)){return false;}
            if(Route==UE_ARRAY_COUNT(Points)+2)
            {
                Key(P,EKeys::W,IE_Released);
                if(H.X>-200)
                {if(P.GetWorld()->GetTimeSeconds()>ActionAt){Aim(P,FVector(-180,728,-168));Press(P,EKeys::E);ActionAt=P.GetWorld()->GetTimeSeconds()+0.4;}return false;}
                ++Route;ProgressAt=P.GetWorld()->GetTimeSeconds();
            }
            return Walk(P,FVector2D(-180,600));
        }
        bool CoverRecovery(ANativeWadPlayer& P)
        {
            const double Now=P.GetWorld()->GetTimeSeconds();
            if(Now<ConfuseAt||!P.HasRune(2)||!P.HasRune(5)){return false;}
            int32 Cost=MAX_int32;for(const auto& S:NativeWadRules::SupportedSpells)
            {if(S.School==NativeWadRules::ESpellSchool::Cleric&&FCString::Strcmp(S.Runes,TEXT("25"))==0){Cost=S.Mana;break;}}
            if(P.GetMana()<=Cost+50){return false;}
            ANativeWadGuardian* Threat=nullptr;double Closest=350*350;
            for(TActorIterator<ANativeWadGuardian> E(P.GetWorld());E;++E)
            {const double D=FVector::DistSquared2D(P.GetActorLocation(),E->GetActorLocation());if(!E->IsDefeated()&&!E->IsHidden()&&D<Closest&&P.GetController<APlayerController>()->LineOfSightTo(*E)){Closest=D;Threat=*E;}}
            if(!Threat){return false;}
            Key(P,EKeys::W,IE_Released);Aim(P,Threat->GetActorLocation()+FVector(0,0,20));
            if(P.GetRunes().IsEmpty()){Press(P,EKeys::NumPadTwo);}
            else if(P.GetRunes()==TEXT("2")){Press(P,EKeys::NumPadFive);}
            else if(P.GetRunes()==TEXT("25")){Press(P,EKeys::RightMouseButton);ConfuseAt=Now+8.0;}
            else{Press(P,EKeys::BackSpace);}
            return true;
        }
        bool Tick()
        {
            auto* W=World();auto* C=W?W->GetFirstPlayerController():nullptr;auto* P=C?Cast<ANativeWadPlayer>(C->GetPawn()):nullptr;
            auto* T=W&&W->GetGameInstance()?W->GetGameInstance()->GetSubsystem<UNativeWadTravelState>():nullptr;
            if(FPlatformTime::Seconds()-Started>300){return Finish(TEXT("bounded review timeout"));}
            if(!P||!T||!P->HasRestoredWadCheckpoint()){return true;}
            const TActorIterator<ANativeWadLevel> It(W);if(!It||!W->GetMapName().EndsWith(TEXT("L25"))){return Finish(TEXT("earned L25 level missing"));}auto& L=**It;
            if(Held){Key(*P,Held.GetValue(),IE_Released);Held.Reset();}
            const double Now=W->GetTimeSeconds();
            if(Now>LogAt)
            {UE_LOG(LogTemp,Display,TEXT("Loop 12 recovery step %d route %d at %s; health %d mana %d"),Step,Route,*P->GetActorLocation().ToString(),P->GetHealth(),P->GetMana());LogAt=Now+10;}
            if(!Identity(*P,*T)){return Finish(TEXT("earned class/slot/XP/quest/bank changed"));}
            if(Step==0)
            {
                if(!P->GetCharacterMovement()->IsMovingOnGround()){return true;}
                if(Mode==TEXT("loop12survey"))
                {
                    TArray<TSharedPtr<FJsonValue>> A;for(TActorIterator<ANativeWadGuardian> E(W);E;++E)
                    {auto J=MakeShared<FJsonObject>();J->SetStringField(TEXT("actor"),E->GetName());J->SetNumberField(TEXT("type"),E->GetSourceType());J->SetStringField(TEXT("position"),E->GetActorLocation().ToString());J->SetNumberField(TEXT("health"),E->GetEncounterHealth());A.Add(MakeShared<FJsonValueObject>(J));}
                    Proof->SetArrayField(TEXT("encounters"),A);Proof->SetStringField(TEXT("player"),P->GetActorLocation().ToString());return Finish();
                }
                if(Mode!=TEXT("loop12defeat"))
                {
                    if(!LoadWitness()){return Finish(TEXT("earned witness missing"));}
                    FVector2D Bridge;
                    if(!L.GetSectorSurfaceHeights(158,Bridge)||!FMath::IsNearlyEqual(Bridge.X,Proof->GetNumberField(TEXT("saved_bridge_floor")),8.0))
                    {return Finish(TEXT("source bridge height did not survive the fresh process"));}
                    Proof->SetBoolField(TEXT("bridge_new_process_verified"),true);
                    if(Mode==TEXT("loop12recoveredreload"))
                    {
                        bool Armor=ArmorTypes.Num()==NativeWadRules::EquipmentSlotCount;
                        for(int32 I=0;I<ArmorTypes.Num();++I){const int32 S=P->GetWornSlot(I);Armor&=(P->GetCarriedItems().IsValidIndex(S)?P->GetCarriedItems()[S]:0)==ArmorTypes[I];}
                        if(Items(*P)!=OriginalItems||T->Quest.GetWalletCopper()!=ExpectedWallet||!Drops(*W).IsEmpty()||P->GetReadyItem()!=201||!Armor)
                        {return Finish(TEXT("fresh recovered save lost exact owners/equipment/money or recreated drops"));}
                        if(Capture(TEXT("recovered-restart"))){return Finish();}return true;
                    }
                    if(Drops(*W)!=ExpectedDrops||P->GetCarriedItems().Num()!=6||T->Quest.GetWalletCopper()!=0||P->GetReadyItem()!=0)
                    {return Finish(TEXT("fresh revived save lost source drops/runes/wallet state"));}
                    Proof->SetBoolField(TEXT("revived_new_process_verified"),true);Step=10;Route=0;ProgressAt=Now;return true;
                }
                // The earned checkpoint was saved just south of the authored spawn.
                if(T->Quest.GetWalletCopper()!=16||FVector2D::Distance(FVector2D(P->GetActorLocation()),FVector2D(298,1636))>100)
                {return Finish(TEXT("baseline must be untouched Loop10 L25 arrival"));}
                Origin=P->GetActorLocation();OriginalItems=Items(*P);Strings(TEXT("original_items"),OriginalItems);
                Proof->SetNumberField(TEXT("origin_x"),Origin.X);Proof->SetNumberField(TEXT("origin_y"),Origin.Y);Proof->SetNumberField(TEXT("origin_z"),Origin.Z);
                TArray<int32> Ammo;for(int32 I=0;I<7;++I){Ammo.Add(P->GetAmmoReserve(I));}
                NativeWadDeathDrops::FPlan Plan;FString Error;
                if(!NativeWadDeathDrops::Resolve(P->GetCarriedItems(),P->GetBagLayout().GetPlacements(),Ammo,16,false,Plan,Error)){return Finish(*Error);}
                if(!Plan.Ammo.IsEmpty()){return Finish(TEXT("earned baseline unexpectedly contains ammunition; this route proof expects none"));}
                for(int32 I=0;I<NativeWadRules::JewelrySlotCount;++I)
                {if(P->GetJewelryInventorySlot(I)!=INDEX_NONE){return Finish(TEXT("earned baseline unexpectedly has jewelry equipped"));}}
                for(int32 Slot:Plan.DroppedSlots){const auto* D=P->GetCarriedObjectData(Slot);ExpectedDrops.Add(Item(P->GetCarriedItems()[Slot],D&&D->bAccessoryDataRecorded,D?D->AccessoryData:0));}
                for(const auto& Coin:Plan.CoinPiles){ExpectedDrops.Add(Item(Coin.Type,false,0));ExpectedWallet+=NativeWadRules::CoinValueCopper(Coin.Type);}
                ExpectedDrops.Sort();Strings(TEXT("expected_drops"),ExpectedDrops);Proof->SetNumberField(TEXT("recoverable_copper"),ExpectedWallet);
                TArray<TSharedPtr<FJsonValue>> Armor;for(int32 I=0;I<NativeWadRules::EquipmentSlotCount;++I)
                {const int32 S=P->GetWornSlot(I);const int32 Type=P->GetCarriedItems().IsValidIndex(S)?P->GetCarriedItems()[S]:0;ArmorTypes.Add(Type);Armor.Add(MakeShared<FJsonValueNumber>(Type));}Proof->SetArrayField(TEXT("armor_types"),Armor);
                Press(*P,EKeys::F5);Step=1;return true;
            }
            if(Step==1)
            {if(!UGameplayStatics::LoadDataFromSlot(BeforeDisk,TEXT("NativeWadCharacter0"),0)){return Finish(TEXT("normal baseline F5 did not save"));}Step=2;ProgressAt=Now;return true;}
            if(Step==2)
            {
                if(P->IsDefeated())
                {
                    Key(*P,EKeys::W,IE_Released);Death=P->GetActorLocation();
                    if(Drops(*W)!=ExpectedDrops){return Finish(TEXT("natural defeat did not follow exact source row drop plan"));}
                    Proof->SetNumberField(TEXT("death_x"),Death.X);Proof->SetNumberField(TEXT("death_y"),Death.Y);Proof->SetNumberField(TEXT("death_z"),Death.Z);
                    Pause(*W,true);Step=3;return true;
                }
                if(Now-ProgressAt>45){return Finish(TEXT("normal outbound path stalled"));}
                if(Path(*P,L))
                {Key(*P,EKeys::W,IE_Released);Aim(*P,FVector(216,272,0));}
                return true;
            }
            if(Step==3)
            {if(!Capture(TEXT("natural-defeat"))){return true;}Pause(*W,false);Press(*P,EKeys::F5);Step=4;return true;}
            if(Step==4)
            {
                TArray<uint8> After;if(!UGameplayStatics::LoadDataFromSlot(After,TEXT("NativeWadCharacter0"),0)||After!=BeforeDisk)
                {return Finish(TEXT("refused dead F5 changed prior checkpoint bytes"));}
                Proof->SetBoolField(TEXT("dead_save_refusal_preserved_bytes"),true);Press(*P,EKeys::SpaceBar);Step=5;ProgressAt=Now;return true;
            }
            if(Step==5)
            {
                if(P->IsDefeated()){return Now-ProgressAt<4?true:Finish(TEXT("Space revival blocked"));}
                if(!P->GetCharacterMovement()->IsMovingOnGround()){return true;}
                if(!FVector2D(P->GetActorLocation()).Equals(FVector2D(298,1636),5)||P->GetHealth()!=P->GetMaxHealth()
                    ||P->GetMana()<P->GetMaxMana()/2||P->GetMana()>P->GetMaxMana()/2+P->GetManaRegeneration()
                    ||P->GetCarriedItems().Num()!=6||T->Quest.GetWalletCopper()!=0||Drops(*W)!=ExpectedDrops)
                {return Finish(*FString::Printf(TEXT("Space revival differs: position %s expected %s health %d/%d mana %d/%d regen %d items %d wallet %lld drops %d/%d equal %d"),
                    *P->GetActorLocation().ToString(),TEXT("authored entrance X=298 Y=1636"),P->GetHealth(),P->GetMaxHealth(),P->GetMana(),P->GetMaxMana(),P->GetManaRegeneration(),
                    P->GetCarriedItems().Num(),T->Quest.GetWalletCopper(),Drops(*W).Num(),ExpectedDrops.Num(),int32(Drops(*W)==ExpectedDrops)));}
                Pause(*W,true);Step=6;return true;
            }
            if(Step==6)
            {
                if(!Capture(TEXT("revived"))){return true;}Pause(*W,false);
                FVector2D Bridge;if(!L.GetSectorSurfaceHeights(158,Bridge)){return Finish(TEXT("revived bridge state unavailable"));}
                Proof->SetNumberField(TEXT("saved_bridge_floor"),Bridge.X);
                if(!StoreWitness()||!P->SaveWadCheckpoint(TEXT("NativeWadLoop12Revived"))){return Finish(TEXT("could not checkpoint real revival"));}
                return Finish();
            }
            if(Step==10)
            {
                if(Now-ProgressAt>45){return Finish(TEXT("recovery outbound path stalled"));}
                if(CoverRecovery(*P)){return true;}
                if(Path(*P,L)){Route=0;Step=11;ProgressAt=Now;}return true;
            }
            if(Step==11)
            {
                if(P->IsDefeated()){return Finish(TEXT("defeated again during recovery; tactics require adjustment"));}
                if(CoverRecovery(*P)){return true;}
                const auto Remaining=Drops(*W);
                if(Remaining.IsEmpty()){Key(*P,EKeys::W,IE_Released);Step=12;Route=0;return true;}
                if(Now-ProgressAt>30){return Finish(TEXT("normal recovery pickup path stalled"));}
                ANativeWadPickup* Closest=nullptr;double Distance=DBL_MAX;
                for(TActorIterator<ANativeWadPickup> I(W);I;++I)
                {if(I->IsDropped()&&I->IsAvailable()){const double D=FVector::DistSquared2D(P->GetActorLocation(),I->GetActorLocation());if(D<Distance){Distance=D;Closest=*I;}}}
                if(!Closest){return Finish(TEXT("drop query mismatch"));}
                const FVector At=Closest->GetActorLocation();
                if(Distance>35*35){Walk(*P,FVector2D(At),30);return true;}
                Key(*P,EKeys::W,IE_Released);Aim(*P,At);
                if(Now>ActionAt){Press(*P,EKeys::E);ActionAt=Now+0.15;}
                if(Remaining.Num()<ExpectedDrops.Num()-Recoveries){Recoveries=ExpectedDrops.Num()-Remaining.Num();ProgressAt=Now;}
                return true;
            }
            if(Step==12)
            {
                if(Items(*P)!=OriginalItems||T->Quest.GetWalletCopper()!=ExpectedWallet){return Finish(TEXT("recovered owner metadata/counts or source coin penalty incorrect"));}
                auto* H=C->GetHUD<ANativeWadHUD>();if(!H){return Finish(TEXT("classic inventory unavailable"));}
                if(!P->IsInventoryOpen()){Press(*P,EKeys::I);return true;}
                int32 Type=Route==0?201:Route<=ArmorTypes.Num()?ArmorTypes[Route-1]:0;
                if(Route>ArmorTypes.Num())
                {Press(*P,EKeys::I);Step=13;Route=0;return true;}
                if(Type==0){++Route;return true;}
                const int32 Current=Route==0?P->GetReadySlot():P->GetWornSlot(Route-1);
                if(P->GetCarriedItems().IsValidIndex(Current)&&P->GetCarriedItems()[Current]==Type){++Route;return true;}
                int32 Slot=INDEX_NONE;const auto Bag=P->GetBagItems();
                for(int32 I=0;I<Bag.Num();++I){if(Bag[I].Type==Type&&!Bag[I].bOffPage){Slot=I;break;}}
                if(P->GetMouseHandItem()!=Type)
                {
                    if(H->GetOpenBanner()!=TEXT("Inventory"))
                    {
                        int32 VW=0,VH=0;C->GetViewportSize(VW,VH);const double Scale=FMath::Min(VW/320.0,VH/200.0);
                        H->ClickHUD((FVector2D(VW,VH)-FVector2D(320,200)*Scale)*0.5+FVector2D(13,161)*Scale);return true;
                    }
                    if(Slot==INDEX_NONE){return Finish(TEXT("recovered unequipped item missing"));}
                    P->SetBagPage(P->GetBagLayout().GetPlacements()[Slot].Page);H->ClickHUD(H->InventorySlotCenter(Slot));return true;
                }
                int32 VW=0,VH=0;C->GetViewportSize(VW,VH);const double Scale=FMath::Min(VW/320.0,VH/200.0);
                if(Route>0&&H->GetOpenBanner()!=TEXT("Equipment"))
                {H->ClickHUD((FVector2D(VW,VH)-FVector2D(320,200)*Scale)*0.5+FVector2D(30,161)*Scale);return true;}
                const FVector2D Center=Route==0?NativeWadInventoryView::Ready.GetCenter():NativeWadInventoryView::ArmorBoxes[Route-1].GetCenter();
                H->ClickHUD((FVector2D(VW,VH)-FVector2D(320,200)*Scale)*0.5+Center*Scale);return true;
            }
            if(Step==13)
            {
                if(P->IsDefeated()){return Finish(TEXT("defeated returning recovered belongings to entrance"));}
                if(CoverRecovery(*P)){return true;}
                if(Route==0)
                {
                    if(!Walk(*P,FVector2D(-180,680))){return true;}
                    FVector2D H;if(!L.GetSectorSurfaceHeights(158,H)){return Finish(TEXT("bridge missing on return"));}
                    if(H.X>-200){if(Now>ActionAt){Aim(*P,FVector(-180,728,-168));Press(*P,EKeys::E);ActionAt=Now+0.4;}return true;}
                    ++Route;
                }
                if(Route==7)
                {
                    FVector2D H;const auto* Door=L.GetDoors().FindByPredicate([](const auto& D){return D.Sector==145;});
                    if(!Door||!L.GetSectorSurfaceHeights(145,H)){return Finish(TEXT("entrance return door missing"));}
                    if(H.Y<Door->OpenZ-1)
                    {if(Now>ActionAt){Aim(*P,FVector(116,1494,-155));Press(*P,EKeys::E);ActionAt=Now+0.4;}return true;}
                }
                const FVector2D Return[]={{-180,790},{-250,850},{-380,1000},{-380,1260},{-70,1420},{100,1466},{160,1525},FVector2D(Origin)};
                if(Route<=UE_ARRAY_COUNT(Return)){if(Walk(*P,Return[Route-1])){++Route;}return true;}
                Step=14;return true;
            }
            if(Step==14)
            {
                if(!P->GetCharacterMovement()->IsMovingOnGround()){return true;}
                if(!P->SaveWadCheckpoint(TEXT("NativeWadLoop12Recovered"))){return true;}
                FVector2D Bridge;if(!L.GetSectorSurfaceHeights(158,Bridge)){return Finish(TEXT("recovered bridge state unavailable"));}
                Proof->SetNumberField(TEXT("saved_bridge_floor"),Bridge.X);
                if(!StoreWitness()){return Finish(TEXT("recovered state witness could not be stored"));}
                if(Capture(TEXT("recovered"))){return Finish();}return true;
            }
            return true;
        }
    };
}

bool StartNativeWadRecoveryReview(UWorld* World,const FString& Output,const FString& Mode)
{
    FString UserDir;FParse::Value(FCommandLine::Get(),TEXT("UserDir="),UserDir);
    if(!World||!World->IsGameWorld()||!World->URL.HasOption(TEXT("WadRecoveryJourney"))||!FPaths::GetCleanFilename(UserDir).StartsWith(TEXT("Loop12"))){return false;}
    auto R=MakeShared<FRecoveryReview>();R->Output=Output;R->Mode=Mode;
    for(const auto& C:GEngine->GetWorldContexts()){if(C.World()==World){R->Context=C.ContextHandle;break;}}
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Output),true);
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([R](float){return R->Tick();}));return true;
}
