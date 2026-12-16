#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Misc/Guid.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "NativeWadDeathDrops.h"
#include "NativeWadEncounter.h"
#include "NativeWadLevel.h"
#include "NativeWadPlayer.h"
#include "UObject/UnrealType.h"
#include "../../AAOriginal/Private/NativeWadCheckpoint.h"
#include "../../AAOriginal/Private/NativeWadHudData.h"

namespace AAOriginalDeathDropTests
{
    struct FFixture
    {
        UGameInstance* Instance=nullptr;UWorld* World=nullptr;ANativeWadLevel* Level=nullptr;
        ANativeWadPlayer* Player=nullptr;UInputComponent* Input=nullptr;
        FVector Origin=FVector(1000,2000,300);
        explicit FFixture(bool bAcid=false,const TCHAR* Options=nullptr)
        {
            Instance=NewObject<UGameInstance>(GEngine);Instance->InitializeStandalone();World=Instance->GetWorld();if(!World){return;}
            World->URL=FURL(nullptr,Options?Options:TEXT("/Game/Maps/L30?WadClass=4?WadCreated=1?WadRuneRules=1?WadReady=-1?WadItems=309")
                TEXT("?WadHealth=10000?WadMaxHealth=30000?WadMana=10000?WadMaxMana=30000?WadDefeated=0?WadFood=0?WadWater=0"),TRAVEL_Absolute);
            Level=World->SpawnActor<ANativeWadLevel>(Origin,FRotator::ZeroRotator);
            const auto* Property=FindFProperty<FArrayProperty>(ANativeWadLevel::StaticClass(),TEXT("Sectors"));if(!Level||!Property){return;}
            auto& Sectors=*Property->ContainerPtrToValuePtr<TArray<FAAWadNativeSector>>(Level);auto& Sector=Sectors.AddDefaulted_GetRef();
            Sector.bAcid=bAcid;Sector.RepairedBoundaryPoints={{-500,-500},{500,-500},{500,-500},{500,500},{500,500},{-500,500},{-500,500},{-500,-500}};
            Sector.Floor=NewObject<UStaticMeshComponent>(Level);Sector.Ceiling=NewObject<UStaticMeshComponent>(Level);
            Sector.Floor->SetupAttachment(Level->GetRootComponent());Sector.Ceiling->SetupAttachment(Level->GetRootComponent());
            Sector.Ceiling->SetRelativeLocation(FVector(0,0,256));Sector.Floor->RegisterComponent();Sector.Ceiling->RegisterComponent();Level->SetSectorFloorZ(0,0);
            Player=World->SpawnActor<ANativeWadPlayer>(Origin+FVector(100,0,32),FRotator::ZeroRotator);
            auto* PC=World->SpawnActor<APlayerController>();if(!Player||!PC){return;}World->AddController(PC);PC->Possess(Player);Player->DispatchBeginPlay();
            Input=NewObject<UInputComponent>(Player);Player->SetupPlayerInputComponent(Input);
        }
        ~FFixture(){if(Instance){Instance->Shutdown();}if(World){GEngine->DestroyWorldContext(World);World->DestroyWorld(false);}}
        bool Valid() const{return Player&&Input&&Level;}
        UNativeWadTravelState* Travel() const
        {auto* Class=FindObject<UClass>(nullptr,TEXT("/Script/AAOriginal.NativeWadTravelState"));return Class?static_cast<UNativeWadTravelState*>(Instance->GetSubsystemBase(Class)):nullptr;}
        bool Press(FKey Key) const
        {for(const auto& B:Input->KeyBindings){if(B.KeyEvent==IE_Pressed&&B.Chord==FInputChord(Key)){B.KeyDelegate.Execute(Key);return true;}}return false;}
        bool Release(FKey Key) const
        {for(const auto& B:Input->KeyBindings){if(B.KeyEvent==IE_Released&&B.Chord==FInputChord(Key)){B.KeyDelegate.Execute(Key);return true;}}return false;}
        bool Add(int32 Type,int32 Data,bool bStore=true)
        {if(!Player->CreateWadItemInMouseHandWithAccessoryData(Type,Data)){return false;}if(bStore){Player->StoreMouseHandInInventory();}return true;}
        TArray<ANativeWadPickup*> Drops(int32 Type=0) const
        {TArray<ANativeWadPickup*> R;for(TActorIterator<ANativeWadPickup> I(World);I;++I){if(I->IsDropped()&&!I->IsActorBeingDestroyed()&&(Type==0||I->GetItemType()==Type)){R.Add(*I);}}return R;}
        bool Prepare()
        {
            if(!Travel()){return false;}Travel()->Quest.SetWalletCopper(6789);Travel()->Quest.BankCopper=12345;
            for(int32 I=0;I<6;++I){if(!Add(362,100+I)){return false;}}
            if(!Player->CollectItem(201)||!Player->TakeInventoryItem(Player->GetCarriedItems().Num()-1)||!Player->SwapMouseAndReady()){return false;}
            if(!Add(613,55,false)){return false;}Player->ClickJewelrySlot(NativeWadRules::NeckSlot);
            for(int32 I=0;I<7;++I){if(!Player->CollectAmmo(I,I+1)){return false;}}
            // Normal USE consumes807 before defeat, so it cannot reappear as loot.
            if(!Add(807,77,false)||!Player->SwapMouseAndReady()){return false;}
            if(!Press(EKeys::LeftControl)||Player->GetItemCount(807)!=0){return false;}
            if(Player->GetMouseHandItem()){Player->StoreMouseHandInInventory();}
            return Add(373,407,false);
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalDeathDropPlan,"AAOriginal.WAD.Inventory.DeathDropPlan",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalDeathDropPlan::RunTest(const FString& Parameters)
{
    using namespace NativeWadDeathDrops;
    // Five same-type bag members form one source row; a separate identical
    // equipped/held record and another bag row retain their own caps.
    TArray<int32> Types{362,362,362,362,362,362,362,309,37569,41669};
    TArray<FWadBagPlacement> P;P.SetNum(Types.Num());
    for(int32 I=0;I<5;++I){P[I].Leader=0;}P[5].Leader=5;
    const int32 Bolts[7]={1,2,3,4,5,6,65535};FPlan Plan;FString Error;
    if(!TestTrue(TEXT("Source per-row policy resolves"),Resolve(Types,P,Bolts,6789,false,Plan,Error))){return false;}
    TestEqual(TEXT("A five-member row drops three, independent rows/owners still drop"),Plan.DroppedSlots.Num(),7);
    TestEqual(TEXT("Every non-rune owner is removed including cap overflow"),Plan.RemovedSlots.Num(),9);
    TestTrue(TEXT("Exact rune range survives"),Plan.RetainedRuneSlots.Num()==1&&Plan.RetainedRuneSlots[0]==7);
    TestEqual(TEXT("Full packed variants remain separate rows"),Plan.Rows.Num(),5);
    TestEqual(TEXT("Every source ammo family drops a partial quiver"),Plan.Ammo.Num(),7);
    constexpr int32 Quivers[]={144,146,147,145,149,150,148};
    for(int32 I=0;I<7;++I){TestEqual(TEXT("Source bolt family maps to the exact quiver"),Plan.Ammo[I].Type,Quivers[I]);TestEqual(TEXT("Source uint16 quantity is preserved"),Plan.Ammo[I].Quantity,Bolts[I]);}
    TestEqual(TEXT("Each qualifying denomination produces one five-coin pile"),Plan.CoinPiles.Num(),4);
    TestTrue(TEXT("Copper/gold pile identities remain denomination-specific"),Plan.CoinPiles[0].Type==101&&Plan.CoinPiles[2].Type==105);
    if(!Resolve(Types,P,Bolts,6789,true,Plan,Error)){return false;}
    TestTrue(TEXT("Acid keeps removal plan but emits no gear/ammo/coins"),Plan.RemovedSlots.Num()==9&&Plan.DroppedSlots.IsEmpty()&&Plan.Ammo.IsEmpty()&&Plan.CoinPiles.IsEmpty());
    const int32 Before=Plan.RemovedSlots.Num();P[1].Leader=8;
    TestFalse(TEXT("Mismatched full-type row is refused atomically"),Resolve(Types,P,Bolts,6789,false,Plan,Error));
    TestEqual(TEXT("Invalid row cannot replace the prior plan"),Plan.RemovedSlots.Num(),Before);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalDeathDropRuntime,"AAOriginal.WAD.Inventory.DeathDropRuntime",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalDeathDropRuntime::RunTest(const FString& Parameters)
{
    using namespace AAOriginalDeathDropTests;
    const auto* Catalog=LoadObject<UNativeWadHudData>(nullptr,UNativeWadHudData::ObjectPath);
    if(!TestNotNull(TEXT("Saved death-drop item catalog exists"),Catalog)){return false;}
    for(const auto& Ammo:NativeWadRules::CrossbowAmmo)
    {
        const auto* Quiver=Catalog->ItemDetails.Find(Ammo.Quiver);
        if(!TestNotNull(FString::Printf(TEXT("Saved rules for source quiver %d exist before actual drop"),Ammo.Quiver),Quiver)){return false;}
        if(!TestTrue(FString::Printf(TEXT("Source quiver %d has saved world art and dimensions"),Ammo.Quiver),
            Quiver->WorldMaterial.ToSoftObjectPath().IsValid()&&Quiver->SpriteSize.X>0&&Quiver->SpriteSize.Y>0)){return false;}
    }
    for(const bool bAcid:{false,true})
    {
        FFixture F(bAcid);if(!F.Valid()||!F.Prepare()){AddError(TEXT("Could not prepare real source-owned runtime fixture"));return false;}
        const FVector Death=F.Player->GetActorLocation();F.Player->ReceiveEncounterHit(MAX_int32);
        TestTrue(TEXT("True defeat removes held/bag/equipped non-runes while retaining the installed rune"),F.Player->IsDefeated()
            &&F.Player->GetCarriedItems().Num()==1&&F.Player->GetItemCount(309)==1&&F.Player->GetMouseHandItem()==0&&F.Player->GetReadyItem()==0);
        TestEqual(TEXT("Bank wealth is never part of defeat drops"),F.Travel()->Quest.BankCopper,int64(12345));
        TestEqual(TEXT("Loose wealth clears after successful placement or acid destruction"),F.Travel()->Quest.GetWalletCopper(),int64(0));
        for(int32 I=0;I<7;++I){TestEqual(TEXT("Loaded bolt reserve clears exactly once"),F.Player->GetAmmoReserve(I),0);}
        const auto Drops=F.Drops();
        if(bAcid){TestTrue(TEXT("Acid defeat creates no physical gear, ammo or coin drops"),Drops.IsEmpty());}
        else
        {
            TestEqual(TEXT("Five-member scroll row drops three; separate one-member row also drops"),F.Drops(362).Num(),4);
            TSet<int32> Values;for(const auto* D:F.Drops(362)){Values.Add(D->GetAccessoryData());}
            TestTrue(TEXT("Selected native owners retain exact auxiliary identities"),Values.Num()==4&&Values.Contains(100)&&Values.Contains(101)&&Values.Contains(102)&&Values.Contains(105));
            TestTrue(TEXT("Consumed cure never reappears in death loot"),F.Drops(807).IsEmpty());
            const auto Pages=F.Drops(373);TestTrue(TEXT("Retained mouse-hand page drops with its exact identity"),Pages.Num()==1&&Pages[0]->HasAccessoryData()&&Pages[0]->GetAccessoryData()==407);
            for(const auto* D:Drops){TestTrue(TEXT("Source death drops use exact death XY even on translated levels"),FVector2D(D->GetActorLocation()).Equals(FVector2D(Death),0.01));}
            TArray<double> Z;for(const auto* D:Drops){Z.Add(D->GetActorLocation().Z);}F.Level->SetSectorFloorZ(0,15);
            for(int32 I=0;I<Drops.Num();++I){TestTrue(TEXT("Drops retain the existing moving-floor attachment"),FMath::IsNearlyEqual(Drops[I]->GetActorLocation().Z,Z[I]+15,0.01));}
            FWadLevelCheckpoint Snapshot;if(!TestTrue(TEXT("Production level checkpoint captures source death loot"),F.Level->WriteCheckpoint(Snapshot))){return false;}
            if(!TestTrue(TEXT("Production revisit restores loot transactionally"),F.Level->RestoreCheckpoint(Snapshot))){return false;}
            TestEqual(TEXT("Restoring loot does not duplicate original consumed or capped objects"),F.Drops().Num(),Drops.Num());
            TestEqual(TEXT("Revisit preserves capped source scroll count"),F.Drops(362).Num(),4);
        }
        const int32 Count=F.Drops().Num();F.Player->ReceiveEncounterHit(1);TestEqual(TEXT("Repeated damage while dead never repeats drops"),F.Drops().Num(),Count);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalDeathDropFailure,"AAOriginal.WAD.Inventory.DeathDropPlacementFailure",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalDeathDropFailure::RunTest(const FString& Parameters)
{
    using namespace AAOriginalDeathDropTests;
    FFixture F;if(!F.Valid()||!F.Prepare()){return false;}
    const auto Before=F.Player->GetCarriedItems();F.Player->SetActorLocation(F.Origin+FVector(5000,0,32));
    F.Player->ReceiveEncounterHit(MAX_int32);
    TestTrue(TEXT("Explicit native failure policy retains all owners if the exact death position has no sector"),F.Player->GetCarriedItems()==Before);
    TestTrue(TEXT("Failed rows leave no physical duplicates"),F.Drops().IsEmpty());
    TestEqual(TEXT("Failed coin placement retains qualifying denomination holdings"),F.Travel()->Quest.GetWalletCopper(),int64(6789));
    for(int32 I=0;I<7;++I){TestEqual(TEXT("Failed quiver placement retains loaded quantity"),F.Player->GetAmmoReserve(I),I+1);}
    TestTrue(TEXT("Failed death placement keeps metadata aligned"),F.Player->HasValidCarriedObjectData());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalDeathDropRollback,"AAOriginal.WAD.Inventory.DeathDropRowRollback",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalDeathDropRollback::RunTest(const FString& Parameters)
{
    using namespace AAOriginalDeathDropTests;
    FFixture F;if(!F.Valid()){return false;}
    for(int32 I=0;I<4;++I){if(!F.Add(362,1000+I)){return false;}}
    auto* Catalog=static_cast<UNativeWadHudData*>(LoadObject<UObject>(nullptr,UNativeWadHudData::ObjectPath));
    if(!Catalog||!Catalog->ItemDetails.Contains(362)){return false;}
    auto& Rule=Catalog->ItemDetails.FindChecked(362);const auto Material=Rule.WorldMaterial;bool bFirstSpawned=false;
    // A scoped fault after the first actual actor spawn makes the second
    // placement fail. This exercises rollback of real staged pickups, not a
    // mock of the runtime transaction. The shared catalog is always restored.
    const FDelegateHandle Handle=F.World->AddOnActorSpawnedHandler(FOnActorSpawned::FDelegate::CreateLambda([&](AActor* Actor)
    {if(!bFirstSpawned&&Cast<ANativeWadPickup>(Actor)){bFirstSpawned=true;Rule.WorldMaterial.Reset();}}));
    ON_SCOPE_EXIT{F.World->RemoveOnActorSpawnedHandler(Handle);Rule.WorldMaterial=Material;};
    const auto Before=F.Player->GetCarriedItems();F.Player->ReceiveEncounterHit(MAX_int32);
    TestTrue(TEXT("Fault occurs after one actual physical pickup was spawned"),bFirstSpawned);
    TestTrue(TEXT("Partial placement failure retains the complete row including source-cap overflow"),F.Player->GetCarriedItems()==Before);
    TestTrue(TEXT("Rollback destroys the staged pickup instead of duplicating its carried owner"),F.Drops().IsEmpty());
    FWadLevelCheckpoint Snapshot;
    TestTrue(TEXT("A same-frame checkpoint cannot serialize rolled-back ghost drops"),F.Level->WriteCheckpoint(Snapshot)&&Snapshot.DroppedItems.IsEmpty());
    for(int32 I=0;I<4;++I)
    {
        const auto* Data=F.Player->GetCarriedObjectData(I+1);
        TestTrue(TEXT("Rolled-back members retain exact independent auxiliary identity"),Data&&Data->bAccessoryDataRecorded&&Data->AccessoryData==1000+I);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalRevivalCollision,"AAOriginal.WAD.Gameplay.RevivalCollision",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalRevivalCollision::RunTest(const FString& Parameters)
{
    using namespace AAOriginalDeathDropTests;
    FFixture F;if(!F.Valid()){return false;}
    const FVector Entrance=F.Player->GetActorLocation();
    auto* Obstacle=F.World->SpawnActor<AActor>();auto* Box=NewObject<UBoxComponent>(Obstacle);Obstacle->SetRootComponent(Box);
    Box->SetBoxExtent(FVector(180,180,100));Box->SetCollisionProfileName(TEXT("BlockAll"));Box->SetWorldLocation(Entrance);Box->RegisterComponent();
    F.Player->SetActorLocation(F.Origin+FVector(350,0,32));F.Player->ReceiveEncounterHit(MAX_int32);const FVector Dead=F.Player->GetActorLocation();
    const FVector Destination(Entrance.X,Entrance.Y,F.Origin.Z+ANativeWadPlayer::CapsuleHalfHeight+2);
    const auto* Capsule=F.Player->GetCapsuleComponent();
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(RevivalCollisionFixture),false,F.Player);
    const FCollisionResponseParams Response(Capsule->GetCollisionResponseToChannels());
    if(!TestTrue(TEXT("The registered fixture physically blocks the exact destination capsule"),F.World->OverlapBlockingTestByChannel(Destination,
        FQuat::Identity,Capsule->GetCollisionObjectType(),Capsule->GetCollisionShape(),Query,Response))){return false;}
    F.Press(EKeys::SpaceBar);
    TestTrue(TEXT("Space press alone stays defeated"),F.Player->IsDefeated());
    F.Release(EKeys::SpaceBar);
    TestTrue(TEXT("Blocked entrance cannot teleport a defeated capsule inside solid geometry"),F.Player->IsDefeated()&&F.Player->GetActorLocation().Equals(Dead));
    TestEqual(TEXT("Blocked revival preserves vitals already primed at death"),F.Player->GetHealth(),F.Player->GetMaxHealth());
    Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);F.Level->SetSectorFloorZ(0,40);
    F.Press(EKeys::SpaceBar);F.Release(EKeys::SpaceBar);
    TestFalse(TEXT("Normal Space retry revives once the entrance is clear"),F.Player->IsDefeated());
    TestTrue(TEXT("Revival follows the current moved entrance floor instead of stale spawn Z"),FMath::IsNearlyEqual(F.Player->GetActorLocation().Z,
        F.Origin.Z+40+ANativeWadPlayer::CapsuleHalfHeight+2,0.01));
    TestTrue(TEXT("Original entrance XY is retained"),FVector2D(F.Player->GetActorLocation()).Equals(FVector2D(Entrance),0.01));
    TestEqual(TEXT("Release revival preserves health already primed at death"),F.Player->GetHealth(),F.Player->GetMaxHealth());
    TestEqual(TEXT("Release revival preserves mana already primed at death"),F.Player->GetMana(),F.Player->GetMaxMana()/2);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalDeathDropPersistence,"AAOriginal.WAD.Inventory.DeathDropPersistence",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalDeathDropPersistence::RunTest(const FString& Parameters)
{
    using namespace AAOriginalDeathDropTests;
    FFixture F;if(!F.Valid()||!F.Prepare()){return false;}
    F.Player->ReceiveEncounterHit(MAX_int32);F.Press(EKeys::SpaceBar);F.Release(EKeys::SpaceBar);
    if(!TestFalse(TEXT("Source Space revival completes before ordinary checkpoint saving"),F.Player->IsDefeated())){return false;}
    F.Player->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    const FString Slot=TEXT("DeathDrop-")+FGuid::NewGuid().ToString(EGuidFormats::Digits);
    ON_SCOPE_EXIT{UGameplayStatics::DeleteGameInSlot(Slot,0);};
    if(!TestTrue(TEXT("Production disk checkpoint saves revived ownership and physical death loot"),F.Player->SaveWadCheckpoint(Slot))){return false;}
    const auto* Save=static_cast<UNativeWadCheckpoint*>(UGameplayStatics::LoadGameFromSlot(Slot,0));
    if(!TestNotNull(TEXT("Read actual disk checkpoint"),Save)){return false;}
    const FString URL=Save->LevelPackage+TEXT("?")+Save->PlayerOptions;FFixture Reload(false,*URL);
    if(!Reload.Valid()||!Reload.Level->RestoreCheckpoint(Save->Level)){return false;}
    TestTrue(TEXT("A fresh actor restores only retained runes, without regranting consumed or dropped items"),Reload.Player->GetCarriedItems().Num()==1
        &&Reload.Player->GetItemCount(309)==1&&Reload.Player->GetItemCount(807)==0&&Reload.Player->GetItemCount(362)==0);
    TestFalse(TEXT("Revival liveness survives serialized options"),Reload.Player->IsDefeated());
    TestEqual(TEXT("Disk loot retains both independent source row caps"),Reload.Drops(362).Num(),4);
    const auto Pages=Reload.Drops(373);
    TestTrue(TEXT("The held physical page's exact407 auxiliary identity survives disk and new actor restoration"),Pages.Num()==1&&Pages[0]->HasAccessoryData()&&Pages[0]->GetAccessoryData()==407);
    TestTrue(TEXT("Consumed cure stays absent from physical loot across disk"),Reload.Drops(807).IsEmpty());
    // Fresh-process map loading is verified by the root's earned route; this
    // bounded test uses real disk serialization plus fresh actor/level restore.
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalSourceRevivalRelease,"AAOriginal.WAD.Gameplay.SourceRevivalRelease",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalSourceRevivalRelease::RunTest(const FString&)
{
    using namespace AAOriginalDeathDropTests;
    FFixture F;if(!F.Valid()){return false;}auto* P=F.Player;
    P->ReceiveTrapPoison(100);P->ReceiveTrapParalysis();
    TestTrue(TEXT("Source control and poison are real pre-death effects"),P->IsParalyzed()&&P->GetPoisonLevel()>0);
    P->ReceiveEncounterHit(MAX_int32);
    TestTrue(TEXT("Health priming does not clear actual defeat state"),P->IsDefeated());
    TestEqual(TEXT("Death primes full health before ClientDied/drop"),P->GetHealth(),P->GetMaxHealth());
    TestEqual(TEXT("Death primes half maximum mana"),P->GetMana(),P->GetMaxMana()/2);
    TestEqual(TEXT("Death clears poison immediately"),P->GetPoisonLevel(),0);
    TestTrue(TEXT("Death does not remove the original paralysis owner"),P->IsParalyzed());
    P->RestoreWadVital(9,-1234);P->RestoreWadVital(10,-321);
    const int32 ChangedHealth=P->GetHealth(),ChangedMana=P->GetMana();
    TestTrue(TEXT("Production Space pressed binding executes"),F.Press(EKeys::SpaceBar));
    TestTrue(TEXT("Pressed Space never revives the dead"),P->IsDefeated());
    TestTrue(TEXT("Production Space released binding executes"),F.Release(EKeys::SpaceBar));
    TestFalse(TEXT("Released Space revives explicit dead state"),P->IsDefeated());
    TestEqual(TEXT("Release never refills health changed during death"),P->GetHealth(),ChangedHealth);
    TestEqual(TEXT("Release never refills mana changed during death"),P->GetMana(),ChangedMana);
    TestTrue(TEXT("Release preserves remaining paralysis lifetime"),P->IsParalyzed());
    P->Tick(10.1f);
    TestFalse(TEXT("Preserved paralysis expires through ordinary effect advancement"),P->IsParalyzed());
    FFixture Expiry;if(!Expiry.Valid()){return false;}
    Expiry.Player->ReceiveTrapParalysis();Expiry.Player->ReceiveEncounterHit(MAX_int32);Expiry.Player->Tick(10.1f);
    TestTrue(TEXT("Effect expiry while dead never revives"),Expiry.Player->IsDefeated());
    TestFalse(TEXT("Paralysis continues to expire during defeat"),Expiry.Player->IsParalyzed());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalDeathCheckpointTiming,"AAOriginal.WAD.Gameplay.DeathCheckpointTimingMigration",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalDeathCheckpointTiming::RunTest(const FString&)
{
    using namespace AAOriginalDeathDropTests;
    struct FCase {const TCHAR* Timing;bool Defeated;int32 Health;bool Prime;};
    const FCase Cases[]={{nullptr,true,0,true},{TEXT("1"),true,0,false},{TEXT("1"),false,0,false},{nullptr,true,500,false}};
    for(const auto& Case:Cases)
    {
        FFixture F;if(!F.Valid()){return false;}
        auto* Loot=ANativeWadPickup::SpawnDropped(*F.Level,373,F.Origin+FVector(200,0,16));
        if(!TestNotNull(TEXT("Controlled existing world loot fixture"),Loot)){return false;}
        Loot->RestoreAccessoryData(407,true);
        F.Player->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
        const FString Slot=TEXT("NativeDeathTiming-")+FGuid::NewGuid().ToString(EGuidFormats::Digits);
        ON_SCOPE_EXIT {UGameplayStatics::DeleteGameInSlot(Slot,0);};
        if(!TestTrue(TEXT("Real current writer creates baseline disk checkpoint"),F.Player->SaveWadCheckpoint(Slot))){return false;}
        auto* Save=Cast<UNativeWadCheckpoint>(UGameplayStatics::LoadGameFromSlot(Slot,0));if(!Save){return false;}
        FURL Options(nullptr,*(Save->LevelPackage+TEXT("?")+Save->PlayerOptions),TRAVEL_Absolute);
        TestTrue(TEXT("New writers stamp source death-timing provenance"),FCString::Strcmp(Options.GetOption(TEXT("WadDeathTiming="),TEXT("")),TEXT("1"))==0);
        Options.RemoveOption(TEXT("WadDeathTiming"));
        if(Case.Timing){Options.AddOption(*(FString(TEXT("WadDeathTiming="))+Case.Timing));}
        Options.AddOption(*FString::Printf(TEXT("WadDefeated=%d"),int32(Case.Defeated)));
        Options.AddOption(*FString::Printf(TEXT("WadHealth=%d"),Case.Health));
        Options.AddOption(TEXT("WadMana=321"));Options.AddOption(TEXT("WadPoison=320"));
        Save->PlayerOptions.Reset();for(const auto& Option:Options.Op){Save->PlayerOptions+=TEXT("?")+Option;}
        if(!TestTrue(TEXT("Serialize actual legacy or modern defeated disk fixture"),UGameplayStatics::SaveGameToSlot(Save,Slot,0))){return false;}
        const auto Carried=F.Player->GetCarriedItems();
        auto* Controller=F.Player->GetController<APlayerController>();Controller->UnPossess();F.Player->Destroy();
        F.World->URL=FURL(nullptr,*(Save->LevelPackage+TEXT("?WadLoad=")+Slot),TRAVEL_Absolute);
        F.Player=F.World->SpawnActor<ANativeWadPlayer>(F.Origin+FVector(100,0,32),FRotator::ZeroRotator);
        if(!F.Player){return false;}Controller->Possess(F.Player);F.Player->DispatchBeginPlay();
        F.Input=NewObject<UInputComponent>(F.Player);F.Player->SetupPlayerInputComponent(F.Input);F.Player->Tick(0);
        if(!TestTrue(TEXT("Fresh actor restores through the actual disk-loading path"),F.Player->HasRestoredWadCheckpoint())){return false;}
        TestEqual(TEXT("Migration never changes explicit liveness"),F.Player->IsDefeated(),Case.Defeated);
        TestEqual(TEXT("Only absent-marker defeated zero is health-primed"),F.Player->GetHealth(),Case.Prime?F.Player->GetMaxHealth():Case.Health);
        TestEqual(TEXT("Modern or positive legacy dead-time mana is retained"),F.Player->GetMana(),Case.Prime?F.Player->GetMaxMana()/2:321);
        TestEqual(TEXT("Only the migrated original death transition clears poison"),F.Player->GetPoisonLevel(),Case.Prime?0:320);
        TestTrue(TEXT("Checkpoint migration never replays inventory drops"),F.Player->GetCarriedItems()==Carried);
        const auto RestoredLoot=F.Drops(373);
        if(!TestEqual(TEXT("Existing saved world loot is not duplicated"),RestoredLoot.Num(),1)){return false;}
        TestTrue(TEXT("Existing world loot retains exact auxiliary ownership"),RestoredLoot[0]->HasAccessoryData()&&RestoredLoot[0]->GetAccessoryData()==407);
        const int32 Health=F.Player->GetHealth(),Mana=F.Player->GetMana();
        F.Press(EKeys::SpaceBar);F.Release(EKeys::SpaceBar);
        if(Case.Defeated){TestFalse(TEXT("Restored defeated state revives on release"),F.Player->IsDefeated());}
        TestEqual(TEXT("Release performs no second health migration or refill"),F.Player->GetHealth(),Health);
        TestEqual(TEXT("Release performs no second mana migration or refill"),F.Player->GetMana(),Mana);
        if(Case.Prime)
        {
            for(const TCHAR* Invalid:{TEXT("0"),TEXT("2"),TEXT("junk")})
            {
                FURL InvalidURL(nullptr,*(Save->LevelPackage+TEXT("?")+Save->PlayerOptions),TRAVEL_Absolute);
                InvalidURL.AddOption(*(FString(TEXT("WadDeathTiming="))+Invalid));
                Save->PlayerOptions.Reset();for(const auto& Option:InvalidURL.Op){Save->PlayerOptions+=TEXT("?")+Option;}
                if(!UGameplayStatics::SaveGameToSlot(Save,Slot,0)){return false;}
                Controller->UnPossess();F.Player->Destroy();
                F.Player=F.World->SpawnActor<ANativeWadPlayer>(F.Origin+FVector(100,0,32),FRotator::ZeroRotator);
                if(!F.Player){return false;}Controller->Possess(F.Player);F.Player->DispatchBeginPlay();
                AddExpectedError(TEXT("No compatible WAD checkpoint for this map."),EAutomationExpectedErrorFlags::Contains,1);
                F.Player->Tick(0);
                TestFalse(TEXT("Unsupported or malformed death-timing marker rejects actual disk restore"),F.Player->HasRestoredWadCheckpoint());
            }
        }
    }
    return true;
}
