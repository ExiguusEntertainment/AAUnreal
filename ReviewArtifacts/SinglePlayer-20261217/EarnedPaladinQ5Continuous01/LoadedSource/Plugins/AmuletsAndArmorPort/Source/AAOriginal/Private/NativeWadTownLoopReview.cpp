#include "NativeWadTownLoopReview.h"
#include "Algo/Compare.h"
#include "NativeWadTown.h"
#include "NativeWadPlayer.h"
#include "NativeWadHudData.h"
#include "NativeWadCheckpoint.h"
#include "NativeWadLevel.h"
#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/FileManager.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "InputKeyEventArgs.h"
#include "Json.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#if WITH_EDITOR
#include "AssetCompilingManager.h"
#include "ShaderCompiler.h"
#endif

namespace
{
    // Review-only state machine. The earned journey never grants money/items,
    // changes vitals, positions the pawn, or disables an encounter.
    struct FTownLoopReview
    {
        FName Context;
        FString Output,Mode;
        int32 Step=0,Frame=0,OriginalXP=0,OriginalClass=0,OriginalLevel=0;
        int32 OriginalMaxHP=0,OriginalMaxMP=0,Potions=0,Scrolls=0;
        int32 BeforeHP=0,BeforeMP=0,BeforeFood=0,BeforeWater=0;
        TArray<int32> OriginalAttributes;
        double Started=FPlatformTime::Seconds(),WalkStarted=0;
        FVector WalkOrigin;
        TArray<FKey> Held;

        void Key(ANativeWadPlayer& P,FKey K,EInputEvent Event)
        {
            const auto Device=IPlatformInputDeviceMapper::Get().GetDefaultInputDevice();
            P.GetController<APlayerController>()->InputKey(FInputKeyEventArgs(nullptr,Device,K,Event,FPlatformTime::Cycles64()));
        }
        void Press(ANativeWadPlayer& P,FKey K,bool Alt=false)
        {
            if(Alt){Key(P,EKeys::LeftAlt,IE_Pressed);Held.Add(EKeys::LeftAlt);}
            Key(P,K,IE_Pressed);Held.Insert(K,0);
        }
        FVector2D ViewPoint(ANativeWadPlayer& P,FVector2D Point)
        {
            int32 W=0,H=0;P.GetController<APlayerController>()->GetViewportSize(W,H);
            const double Scale=FMath::Min(W/320.0,H/200.0);
            return (FVector2D(W,H)-FVector2D(320,200)*Scale)*0.5+Point*Scale;
        }
        void Click(ANativeWadPlayer& P,FVector2D Point)
        {
            auto* C=P.GetController<APlayerController>();
            if(auto* T=C->GetHUD<ANativeWadTownHUD>()){T->ClickAction(ViewPoint(P,Point));}
            else if(auto* H=C->GetHUD<ANativeWadHUD>()){H->ClickHUD(ViewPoint(P,Point));}
        }
        bool Finish(const TCHAR* Error=nullptr)
        {
            if(Error){UE_LOG(LogTemp,Error,TEXT("Loop10 review failed at step%d: %s"),Step,Error);}
            else {UE_LOG(LogTemp,Display,TEXT("Loop10 review passed: %s."),*Mode);}
            UE_LOG(LogTemp,Display,TEXT("Native WAD port review finished"));return false;
        }
        bool Capture(const TCHAR* Suffix)
        {
#if WITH_EDITOR
            if((GShaderCompilingManager&&GShaderCompilingManager->IsCompiling())||FAssetCompilingManager::Get().GetNumRemainingAssets()>0){Frame=0;return false;}
#endif
            const FString Path=FPaths::GetPath(Output)/(FPaths::GetBaseFilename(Output)+TEXT("-")+Suffix+TEXT(".png"));
            if(Frame++==0){FScreenshotRequest::RequestScreenshot(Path,true,false);}
            if(Frame<20){return false;}
            Frame=0;
            if(!IFileManager::Get().FileExists(*Path)){return false;}
            return true;
        }
        bool Stock(ANativeWadPlayer& P,int32 Type)
        {
            auto* H=P.GetController<APlayerController>()->GetHUD<ANativeWadTownHUD>();
            const int32 Page=H->ServiceStockItemPage(Type);
            if(Page<0){return false;}
            while(H->GetServiceStockPage()<Page){Click(P,{78,129});}
            while(H->GetServiceStockPage()>Page){Click(P,{68,129});}
            const FVector2D Point=H->ServiceStockItemCenter(Type);
            if(Point.X<0){return false;}Click(P,Point);return true;
        }
        bool StoreHeld(ANativeWadPlayer& P)
        {P.StoreMouseHandInInventory();return P.GetMouseHandItem()==0;}

        FString WitnessPath() const {return FPaths::GetPath(Output)/TEXT("Loop10-earned-state.json");}
        TSharedRef<FJsonObject> State(ANativeWadPlayer& P,const UNativeWadTravelState& T)
        {
            auto J=MakeShared<FJsonObject>();
            J->SetStringField(TEXT("name"),P.GetCharacterName());
            J->SetNumberField(TEXT("slot"),P.GetCharacterSlot());J->SetNumberField(TEXT("class"),P.GetCharacterClass());
            J->SetNumberField(TEXT("xp"),P.GetExperience());J->SetNumberField(TEXT("level"),P.GetCharacterLevel());
            J->SetNumberField(TEXT("maxHP"),P.GetMaxHealth());J->SetNumberField(TEXT("maxMP"),P.GetMaxMana());
            J->SetNumberField(TEXT("wallet"),T.Quest.GetWalletCopper());J->SetNumberField(TEXT("bank"),T.Quest.BankCopper);
            J->SetNumberField(TEXT("quest"),T.Quest.Active);J->SetNumberField(TEXT("tier"),T.Quest.ShopTier);
            J->SetNumberField(TEXT("ready"),P.GetReadySlot());J->SetNumberField(TEXT("held"),P.GetMouseHandSlot());
            const auto Numbers=[&](const TCHAR* Field,TConstArrayView<int32> Values)
            {TArray<TSharedPtr<FJsonValue>> A;for(int32 V:Values){A.Add(MakeShared<FJsonValueNumber>(V));}J->SetArrayField(Field,A);};
            Numbers(TEXT("attributes"),P.GetAttributes());Numbers(TEXT("items"),P.GetCarriedItems());
            TArray<int32> Armor,Jewelry;
            for(int32 I=0;I<NativeWadRules::EquipmentSlotCount;++I){Armor.Add(P.GetWornSlot(I));}
            for(int32 I=0;I<NativeWadRules::JewelrySlotCount;++I){Jewelry.Add(P.GetJewelryInventorySlot(I));}
            Numbers(TEXT("armor"),Armor);Numbers(TEXT("jewelry"),Jewelry);
            TArray<FString> Maps;T.VisitedLevels.GetKeys(Maps);Maps.Sort();
            TArray<TSharedPtr<FJsonValue>> MapValues;for(const auto& Map:Maps){MapValues.Add(MakeShared<FJsonValueString>(Map));}
            J->SetArrayField(TEXT("worlds"),MapValues);
            return J;
        }
        FString Encode(const TSharedRef<FJsonObject>& J)
        {FString Text;FJsonSerializer::Serialize(J,TJsonWriterFactory<TCHAR,TCondensedJsonPrintPolicy<TCHAR>>::Create(&Text));return Text;}

        bool Tick()
        {
            const auto* Ctx=GEngine->GetWorldContextFromHandle(Context);
            UWorld* W=Ctx?Ctx->World():nullptr;
            auto* C=W?W->GetFirstPlayerController():nullptr;
            auto* P=C?Cast<ANativeWadPlayer>(C->GetPawn()):nullptr;
            auto* T=W&&W->GetGameInstance()?W->GetGameInstance()->GetSubsystem<UNativeWadTravelState>():nullptr;
            if(!P||!T||(Step==0&&!P->HasRestoredWadCheckpoint())){return FPlatformTime::Seconds()-Started<40?true:Finish(TEXT("saved character did not restore"));}
            for(FKey K:Held){Key(*P,K,IE_Released);}Held.Reset();
            if(FPlatformTime::Seconds()-Started>180||P->IsDefeated()){return Finish(TEXT("timeout or defeated character"));}
            auto* Town=C->GetHUD<ANativeWadTownHUD>();
            auto* Hud=C->GetHUD<ANativeWadHUD>();
            if(Mode==TEXT("loop10prices")){return PriceTick(*P,*T,Town);}
            if(Mode==TEXT("loop10reload"))
            {
                FString Saved;if(!FFileHelper::LoadFileToString(Saved,*WitnessPath())){return Finish(TEXT("earned restart witness missing"));}
                if(Encode(State(*P,*T))!=Saved){return Finish(TEXT("exact earned identity/items/equipment/wallet/bank/quest/worlds changed on restart"));}
                if(!Hud||!W->GetMapName().EndsWith(TEXT("L25"))){return Finish(TEXT("restart lost original L25"));}
                if(!Capture(TEXT("earned-restart"))){return true;}
                UE_LOG(LogTemp,Display,TEXT("Loop10 exact earned state restored: class%d level%d XP%d wallet%lld bank%lld, items/equipment and five earlier worlds intact."),P->GetCharacterClass(),P->GetCharacterLevel(),P->GetExperience(),T->Quest.GetWalletCopper(),T->Quest.BankCopper);
                return Finish();
            }
            return JourneyTick(*P,*T,Town,Hud);
        }

        bool PriceTick(ANativeWadPlayer& P,UNativeWadTravelState& T,ANativeWadTownHUD* H)
        {
            if(!H){return Finish(TEXT("price probe needs Town Hall"));}
            const auto* Data=UNativeWadHudData::LoadCatalog();
            if(!Data||!Data->ItemDetails.Contains(611)||Data->ItemDetails[611].ValueCopper!=35000){return Finish(TEXT("compiled amulet611 price must be35000"));}
            if(T.Quest.bShowResult){Press(P,EKeys::Enter);return true;}
            switch(Step)
            {
            case 0:
                UE_LOG(LogTemp,Display,TEXT("Loop10 price probe uses declared wallet/tier fixtures in an isolated profile; not earned progression."));
                if(P.GetMouseHandItem()){return Finish(TEXT("fixture needs empty mouse hand"));}
                T.Quest.SetWalletCopper(0);T.Quest.ShopTier=7;Potions=P.GetItemCount(611);Click(P,{168,24});
                if(!Stock(P,611)||P.GetItemCount(611)!=Potions||T.Quest.GetWalletCopper()!=0){return Finish(TEXT("zero-wallet expensive purchase did not refuse atomically"));}
                ++Step;return true;
            case 1:
                T.Quest.SetWalletCopper(35000);
                if(!Stock(P,611)||P.GetItemCount(611)!=Potions+1||P.GetMouseHandItem()!=611||T.Quest.GetWalletCopper()!=0)
                {return Finish(TEXT("normal Bank purchase did not charge exactly35000"));}
                ++Step;return true;
            case 2:
                if(!Capture(TEXT("unsigned-bank-price"))){return true;}
                if(!Stock(P,611)||P.GetItemCount(611)!=Potions||P.GetMouseHandItem()!=0||T.Quest.GetWalletCopper()!=35000/3)
                {return Finish(TEXT("Bank sale did not use unsigned price and original third-value resale"));}
                UE_LOG(LogTemp,Display,TEXT("Loop10 real Bank pointer handlers:611 refuses at0, buys for35000, sells for11666 copper; explicit independent fixture."));
                return Finish();
            }
            return Finish(TEXT("unexpected price phase"));
        }

        bool JourneyTick(ANativeWadPlayer& P,UNativeWadTravelState& T,ANativeWadTownHUD* Town,ANativeWadHUD* Hud)
        {
            if(Step==0)
            {
                if(!Town||P.GetCharacterName()!=TEXT("Loop9 Priest?")||P.GetExperience()!=61046||T.Quest.GetWalletCopper()!=1116||T.Quest.BankCopper!=0)
                {return Finish(TEXT("journey requires untouched earned Loop9 canonical character"));}
                OriginalXP=P.GetExperience();OriginalClass=P.GetCharacterClass();OriginalLevel=P.GetCharacterLevel();
                OriginalMaxHP=P.GetMaxHealth();OriginalMaxMP=P.GetMaxMana();OriginalAttributes.Reset();OriginalAttributes.Append(P.GetAttributes().GetData(),P.GetAttributes().Num());
                Potions=P.GetItemCount(800);Scrolls=P.GetItemCount(362);
                Click(P,{75,24});Click(P,{55,118});
                if(T.Quest.GetWalletCopper()!=1116||P.GetInteractionMessage()!=TEXT("You cannot afford that room.")){return Finish(TEXT("earned purse incorrectly afforded suite"));}
                BeforeHP=P.GetHealth();BeforeMP=P.GetMana();BeforeFood=P.GetFood();BeforeWater=P.GetWater();
                Click(P,{55,60});
                if(T.Quest.GetWalletCopper()!=916||P.GetHealth()!=FMath::Min(P.GetMaxHealth(),BeforeHP+P.GetMaxHealth()/4)
                    ||P.GetMana()!=FMath::Min(P.GetMaxMana(),BeforeMP+P.GetMaxMana()/4)
                    ||P.GetFood()!=FMath::Min(NativeWadRules::MaxFood,BeforeFood+1000)||P.GetWater()!=FMath::Min(NativeWadRules::MaxFood,BeforeWater+1000))
                {return Finish(TEXT("paid small room source recovery/cost differs"));}
                ++Step;return true;
            }
            switch(Step)
            {
            case 1:
                if(!Capture(TEXT("earned-inn"))){return true;}Click(P,{200,9});Click(P,{168,24});Click(P,{123,46});
                if(T.Quest.GetWalletCopper()!=16||T.Quest.BankCopper!=900){return Finish(TEXT("normal gold deposit lost denominations"));}
                ++Step;return true;
            case 2:
                if(!Capture(TEXT("earned-bank"))){return true;}Click(P,{200,9});Click(P,{122,24});
                if(!Stock(P,800)||P.GetItemCount(800)!=Potions||T.Quest.GetWalletCopper()!=16){return Finish(TEXT("Store accepted unaffordable potion"));}
                Click(P,{200,9});Click(P,{168,24});
                for(int32 I=0;I<3;++I){Click(P,{135,46});}
                if(T.Quest.GetWalletCopper()!=316||T.Quest.BankCopper!=600){return Finish(TEXT("three original gold withdrawals failed"));}
                Click(P,{200,9});Click(P,{122,24});
                if(!Stock(P,800)||P.GetMouseHandItem()!=800||T.Quest.GetWalletCopper()!=166||!StoreHeld(P))
                {return Finish(TEXT("earned potion purchase/stow failed"));}
                if(!Stock(P,362)||P.GetMouseHandItem()!=362||T.Quest.GetWalletCopper()!=16||!StoreHeld(P))
                {return Finish(TEXT("earned mana-scroll purchase/stow failed"));}
                ++Step;return true;
            case 3:
                if(!Capture(TEXT("earned-store"))){return true;}
                Click(P,{217,143});++Step;return true;
            case 4:
                if(!Capture(TEXT("town-equipment"))){return true;}
                Click(P,{217,143});Click(P,{200,9});
                if(T.Quest.Selected!=0){return Finish(TEXT("earned Town selector unexpectedly changed"));}
                Press(P,EKeys::Right);++Step;return true;
            case 5:
                if(T.Quest.Selected!=1){return Finish(TEXT("normal next quest key did not select Andrew"));}
                Click(P,{25,24});++Step;return true;
            case 6:
                if(!Capture(TEXT("next-briefing"))){return true;}Click(P,{100,170});++Step;return true;
            case 7:
                if(Town){return true;}
                if(!Hud||!P.GetWorld()->GetMapName().EndsWith(TEXT("L25"))||T.Quest.Active!=1
                    ||!FVector2D(P.GetActorLocation()).Equals({298,1636},3)||P.GetExperience()!=OriginalXP
                    ||P.GetCharacterClass()!=OriginalClass||P.GetCharacterLevel()!=OriginalLevel||!Algo::Compare(P.GetAttributes(),OriginalAttributes)
                    ||P.GetMaxHealth()!=OriginalMaxHP||P.GetMaxMana()!=OriginalMaxMP||T.Quest.GetWalletCopper()!=16||T.Quest.BankCopper!=600
                    ||P.GetItemCount(800)!=Potions+1||P.GetItemCount(362)!=Scrolls+1||!T.VisitedLevels.Contains(TEXT("/Game/Maps/L22")))
                {return Finish(TEXT("regular next-quest departure lost earned state or authored spawn"));}
                Press(P,EKeys::BackSpace);++Step;return true;
            case 8: Press(P,EKeys::NumPadEight,true);++Step;return true;
            case 9:
                if(Hud->GetOpenBanner()!=TEXT("Equipment")){return Finish(TEXT("Alt+keypad8 did not open Equipment"));}
                if(!Capture(TEXT("level-equipment"))){return true;}Press(P,EKeys::NumPadNine,true);++Step;return true;
            case 10:
                if(Hud->GetOpenBanner()!=TEXT("Statistics")){return Finish(TEXT("Alt+keypad9 did not open Statistics"));}
                if(!Capture(TEXT("level-statistics"))){return true;}Press(P,EKeys::NumPadOne,true);++Step;return true;
            case 11:
                if(Hud->GetOpenBanner()!=TEXT("Ammo")||!P.GetRunes().IsEmpty()){return Finish(TEXT("Alt+keypad1 did not open Ammo or leaked a rune"));}
                Press(P,EKeys::NumPadSix,true);++Step;return true;
            case 12:
                if(Hud->GetOpenBanner()!=TEXT("Finances")){return Finish(TEXT("original finances shortcut failed"));}
                Click(P,{219,60});
                if(P.GetMouseHandItem()!=102||T.Quest.GetWalletCopper()!=6){return Finish(TEXT("single silver retrieval differs"));}
                Click(P,{250,80});
                if(P.GetMouseHandItem()!=0||T.Quest.GetWalletCopper()!=16){return Finish(TEXT("returning held coin differs"));}
                if(!Capture(TEXT("level-finances"))){return true;}
                Click(P,{13,161});++Step;return true;
            case 13:
            {
                if(Hud->GetOpenBanner()!=TEXT("Inventory")){return Finish(TEXT("normal Inventory button did not switch banner"));}
                const int32 Mana=P.GetMana(),Casts=P.GetSuccessfulCasts(),ReadyType=P.GetReadyItem();
                const auto Items=P.GetCarriedItems();const auto Known=P.GetIdentifiedItemTypes();
                if(!Hud->ExamineAt(ViewPoint(P,{110,170}))||P.GetInteractionMessage()!=P.GetInventoryItemDescription(ReadyType)
                    ||P.GetMana()!=Mana||P.GetSuccessfulCasts()!=Casts||P.GetCarriedItems()!=Items||P.GetIdentifiedItemTypes().Num()!=Known.Num())
                {return Finish(TEXT("ready-hand pointer examination with bag open changed state or failed"));}
                if(!Capture(TEXT("ready-look-with-bag"))){return true;}
                Click(P,{310,9});++Step;return true;
            }
            case 14:
                if(P.IsInventoryOpen()){return Finish(TEXT("original close button did not close banner"));}
                if(!P.IsMouseLook()){Press(P,EKeys::Tab);return true;}
                WalkOrigin=P.GetActorLocation();WalkStarted=P.GetWorld()->GetTimeSeconds();
                P.GetController()->SetControlRotation((FVector(298,1608,P.GetActorLocation().Z)-P.GetActorLocation()).Rotation());
                Key(P,EKeys::W,IE_Pressed);++Step;return true;
            case 15:
                if(P.GetWorld()->GetTimeSeconds()-WalkStarted<0.4){return true;}
                Key(P,EKeys::W,IE_Released);
                if(FVector::Dist2D(WalkOrigin,P.GetActorLocation())<8){return Finish(TEXT("banner close failed to return movement focus"));}
                if(!P.GetCharacterMovement()->IsMovingOnGround()){return true;}
                if(!P.SaveWadCheckpoint(TEXT("NativeWadLoop10LevelReview"))||!FFileHelper::SaveStringToFile(Encode(State(P,T)),*WitnessPath()))
                {return Finish(TEXT("earned level checkpoint/witness could not save"));}
                UE_LOG(LogTemp,Display,TEXT("Loop10 earned journey verified: source Inn, Bank/Store refusals/paid purchases, original banners/hotkeys/ready Look, movement and L25 departure. XP%d unchanged, wallet16 bank600; no grants or actor overrides."),P.GetExperience());
                return Finish();
            }
            return true;
        }
    };
}

bool StartNativeWadTownLoopReview(UWorld* World,const FString& Output,const FString& Mode)
{
    const auto* Ctx=World?GEngine->GetWorldContextFromWorld(World):nullptr;
    if(!Ctx||(Mode!=TEXT("loop10town")&&Mode!=TEXT("loop10reload")&&Mode!=TEXT("loop10prices"))){return false;}
    auto R=MakeShared<FTownLoopReview>();R->Context=Ctx->ContextHandle;R->Output=Output;R->Mode=Mode;
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([R](float){return R->Tick();}));return true;
}
