#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "HAL/FileManager.h"
#include "Components/InputComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Serialization/JsonSerializer.h"
#include "NativeWadGameplayRng.h"
#include "NativeWadEncounter.h"
#include "NativeWadLevel.h"
#include "NativeWadPlayer.h"
#include "UObject/UnrealType.h"
#include "TimerManager.h"
#include "Misc/ScopeExit.h"
#include "UObject/Package.h"
#include "../../AAOriginal/Private/NativeWadCheckpoint.h"
#include "../../AAOriginal/Private/NativeWadWeaponAudio.h"

namespace
{
bool SameRng(const FWadGameplayRngState& A,const FWadGameplayRngState& B)
{return FWadGameplayRngState::StaticStruct()->CompareScriptStruct(&A,&B,0);}
struct FRngFixture
{
    UGameInstance* Instance=NewObject<UGameInstance>(GEngine);UWorld* World=nullptr;ANativeWadLevel* Level=nullptr;
    ANativeWadPlayer* Player=nullptr;ANativeWadGuardian* Target=nullptr;ANativeWadGuardian* Loot=nullptr;UInputComponent* Input=nullptr;
    explicit FRngFixture(bool Pending=false,const FString& LoadSlot=FString())
    {
        Instance->InitializeStandalone();World=Instance->GetWorld();if(!World){return;}
        // Match the existing production checkpoint fixture without changing a shipped asset.
        UPackage* Package=World->GetOutermost();
        const FString PackageName=FString::Printf(TEXT("/Game/Maps/UEDPIE_%u_L30"),FGuid::NewGuid().A&0x7fffffffu);
        if(!Package||Package==GetTransientPackage()||!Package->Rename(*PackageName,nullptr,REN_DontCreateRedirectors|REN_NonTransactional)){return;}
        FString URL=TEXT("/Game/Maps/L30?WadRngSeed=10321?WadCreated=1?WadRuneRules=1?WadClass=5?WadItems=200?WadReady=0?WadLevel=1?WadXP=0?WadMaxHealth=30000?WadHealth=30000?WadMaxMana=30000?WadMana=30000?WadFood=2000?WadWater=2000?WadAttributes=50,50,50,50,50,50");
        if(Pending){URL+=TEXT("?WadLoad=RngFixturePending");}if(!LoadSlot.IsEmpty()){URL+=TEXT("?WadLoad=")+LoadSlot;}World->URL=FURL(nullptr,*URL,TRAVEL_Absolute);
        Level=World->SpawnActor<ANativeWadLevel>();const auto* P=FindFProperty<FArrayProperty>(ANativeWadLevel::StaticClass(),TEXT("Sectors"));if(!Level||!P){return;}
        auto& S=P->ContainerPtrToValuePtr<TArray<FAAWadNativeSector>>(Level)->AddDefaulted_GetRef();
        S.RepairedBoundaryPoints={{-500,-500},{500,-500},{500,-500},{500,500},{500,500},{-500,500},{-500,500},{-500,-500}};
        const auto Surface=[&](double Z){auto* C=NewObject<UStaticMeshComponent>(Level);C->SetupAttachment(Level->GetRootComponent());C->SetRelativeLocation(FVector(0,0,Z));C->RegisterComponent();return C;};
        S.Floor=Surface(0);S.Ceiling=Surface(256);Level->SetSectorFloorZ(0,0);
        Player=World->SpawnActor<ANativeWadPlayer>(FVector(0,0,ANativeWadPlayer::CapsuleHalfHeight),FRotator::ZeroRotator);
        auto* C=World->SpawnActor<APlayerController>();if(!Player||!C){return;}World->AddController(C);C->Possess(Player);Player->DispatchBeginPlay();C->SetControlRotation(FRotator::ZeroRotator);
        Input=NewObject<UInputComponent>(Player);Player->SetupPlayerInputComponent(Input);Player->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
        const auto Enemy=[&](int32 Type,const TCHAR* Tag,FVector Pos)
        {
            auto* E=World->SpawnActor<ANativeWadGuardian>(Pos,FRotator::ZeroRotator);if(!E){return E;}
            FWadEncounterProfile Profile;Profile.SourceType=Type;Profile.MaxHealth=10000;Profile.CollisionHalfHeight=32;Profile.CollisionRadius=15;
            E->Configure(nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,Profile);E->Tags.Add(Tag);E->DispatchBeginPlay();return E;
        };
        Target=Enemy(1002,TEXT("RngFixtureTarget"),FVector(50,0,Player->GetPawnViewLocation().Z));
        Loot=Enemy(4080,TEXT("RngFixtureLoot"),FVector(120,0,34));
        if(!LoadSlot.IsEmpty()){Player->Tick(0.0f);} // Real URL-driven private restore, through public lifecycle.
    }
    ~FRngFixture(){Instance->Shutdown();if(World){GEngine->DestroyWorldContext(World);World->DestroyWorld(false);}}
    bool Valid()const{return Player&&Target&&Loot&&Input;}
    FString Actions(bool CosmeticNoise,FAutomationTestBase* Test=nullptr)
    {
        const auto Fail=[&](const FString& Reason){if(Test){Test->AddError(TEXT("Gameplay RNG actual-action fixture: ")+Reason);}return FString();};
        FHitResult Probe;const FVector Eye=Player->GetPawnViewLocation();
        const bool Hit=World->LineTraceSingleByChannel(Probe,Eye,Eye+Player->GetControlRotation().Vector()*78.0,ECC_Visibility,
            FCollisionQueryParams(SCENE_QUERY_STAT(GameplayRngMeleeFixture),true,Player));
        if(!Hit||Probe.GetActor()!=Target){return Fail(FString::Printf(TEXT("Melee precondition trace missed intended target: hit=%s eye=%s target=%s"),*GetNameSafe(Probe.GetActor()),*Eye.ToString(),*Target->GetActorLocation().ToString()));}
        if(CosmeticNoise){for(int32 I=0;I<1000;++I){(void)FMath::Rand();}NativeWadWeaponAudio::AttackStarted(*Player);}
        const int32 Before=Target->GetEncounterHealth();bool Pressed=false;
        for(const auto& B:Input->KeyBindings){if(B.KeyEvent==IE_Pressed&&B.Chord==FInputChord(EKeys::LeftControl)){B.KeyDelegate.Execute(EKeys::LeftControl);Pressed=true;break;}}
        if(!Pressed){return Fail(TEXT("Public attack key was not bound"));}
        // New timers enter the pending set until the manager completes a tick.
        // Give each real tick a separate isolated engine frame, matching the
        // existing script-timer fixture. Never call ResolveMeleeHit directly.
        {TGuardValue<uint64> Frame(GFrameCounter,GFrameCounter+1);World->GetTimerManager().Tick(0.0f);}
        {TGuardValue<uint64> Frame(GFrameCounter,GFrameCounter+2);World->GetTimerManager().Tick(2.0f);}
        const int32 Damage=Before-Target->GetEncounterHealth();
        if(Damage<=0){return Fail(FString::Printf(TEXT("Queued public swing produced no damage after pending/active timer ticks: raw=%d before=%d after=%d authority=%d pendingRestore=%d"),Player->GetLastMeleeRawDamage(),Before,Target->GetEncounterHealth(),NativeWadGameplayRng::HasAuthority(Player),NativeWadGameplayRng::IsRestorePending(Player)));}
        if(!Target->TakeHit(1,nullptr,NativeWadRules::SpecialDamageFlag(NativeWadRules::ESpecialDamage::Confuse))){return Fail(TEXT("Actual Confuse hit was refused"));}
        if(!Loot->TakeHit(100000)){return Fail(TEXT("Actual lethal loot hit was refused"));}
        TArray<FString> Items;
        for(TActorIterator<ANativeWadPickup> P(World);P;++P)
        {if(P->IsDropped()){Items.Add(FString::Printf(TEXT("%d/%d/%.4f/%.4f"),P->GetItemType(),P->GetSourceAccessoryData(),P->GetActorLocation().X,P->GetActorLocation().Y));}}
        Items.Sort();return FString::Printf(TEXT("damage:%d|critical:%d|ai:%.8f|loot:%s"),Damage,Player->WasLastMeleeCritical(),Target->GetActorRotation().Yaw,*FString::Join(Items,TEXT(";")));
    }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalGameplayRngState,"AAOriginal.WAD.Gameplay.GameplayRngState",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalGameplayRngState::RunTest(const FString& Parameters)
{
    FRngFixture F;if(!F.Valid()){return false;}auto* R=F.World->GetSubsystem<UNativeWadGameplayRng>();if(!R){return false;}
    for(int32 I=0;I<37;++I){NativeWadGameplayRng::Draw(F.Player,EWadGameplayRng::Combat);}
    const auto Saved=R->Capture();const uint32 Expected=NativeWadGameplayRng::Draw(F.Player,EWadGameplayRng::Combat);
    TestTrue(TEXT("Restoring modern current seed succeeds"),R->Restore(Saved,TEXT("ignored")));
    for(int32 I=0;I<100;++I){(void)FMath::Rand();NativeWadGameplayRng::Draw(F.Target,EWadGameplayRng::AI);}
    TestEqual(TEXT("Cosmetic and another actor/domain draws cannot shift player combat"),NativeWadGameplayRng::Draw(F.Player,EWadGameplayRng::Combat),Expected);
    const auto Before=R->Capture();auto Bad=Before;Bad.Version=999;
    TestFalse(TEXT("Unknown RNG algorithm version rejects"),R->Restore(Bad,TEXT("legacy")));TestTrue(TEXT("Rejected state leaves every stream exact"),SameRng(Before,R->Capture()));
    Bad=Before;Bad.CurrentSeeds.Add(TEXT("Unknown/Injected"),0);TestFalse(TEXT("Unknown domain rejects atomically"),R->Restore(Bad,TEXT("legacy")));
    TestTrue(TEXT("Invalid key cannot alter current RNG state"),SameRng(Before,R->Capture()));
    FWadGameplayRngState Legacy;TestTrue(TEXT("Legacy zero payload migrates"),R->Restore(Legacy,TEXT("unchanged old checkpoint")));
    const uint32 First=NativeWadGameplayRng::Draw(F.Player,EWadGameplayRng::Combat);
    TestTrue(TEXT("Repeated load uses same documented legacy migration"),R->Restore(Legacy,TEXT("unchanged old checkpoint")));
    TestEqual(TEXT("Legacy missing history is repeatable, never clock-reseeded"),NativeWadGameplayRng::Draw(F.Player,EWadGameplayRng::Combat),First);
    TestEqual(TEXT("Next capture records migrated format"),R->Capture().Version,UNativeWadGameplayRng::CurrentVersion);
    FRngFixture Pending(true);if(!Pending.Valid()){return false;}const auto PendingBefore=NativeWadGameplayRng::Capture(Pending.Player);
    TestTrue(TEXT("Startup checkpoint load is pending"),NativeWadGameplayRng::IsRestorePending(Pending.Player));
    NativeWadGameplayRng::Draw(Pending.Player,EWadGameplayRng::Combat);Pending.Target->Tick(0.1f);
    TestTrue(TEXT("BeginPlay/AI cannot consume saved stream before restoration"),SameRng(PendingBefore,NativeWadGameplayRng::Capture(Pending.Player)));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalGameplayRngPersistence,"AAOriginal.WAD.Gameplay.GameplayRngPersistence",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalGameplayRngPersistence::RunTest(const FString& Parameters)
{
    FRngFixture F;if(!F.Valid()){return false;}
    NativeWadGameplayRng::Draw(F.Player,EWadGameplayRng::Combat);NativeWadGameplayRng::Draw(F.Loot,EWadGameplayRng::Loot);NativeWadGameplayRng::Draw(F.Target,EWadGameplayRng::AI);
    FWadLevelCheckpoint State;if(!TestTrue(TEXT("Actual native checkpoint snapshots evolved streams with map state"),F.Level->WriteCheckpoint(State,true))){return false;}
    auto* Save=NewObject<UNativeWadCheckpoint>();Save->Level=State;TArray<uint8> Bytes;
    if(!TestTrue(TEXT("Actual SaveGame tagged serialization stores the RNG payload"),UGameplayStatics::SaveGameToMemory(Save,Bytes))){return false;}
    const FString Result=F.Actions(false,this);if(!TestFalse(TEXT("Actual melee, AI and source loot produced outcomes"),Result.IsEmpty())){return false;}
    auto* Read=Cast<UNativeWadCheckpoint>(UGameplayStatics::LoadGameFromMemory(Bytes));if(!Read){return false;}
    FRngFixture Reload;if(!Reload.Valid()){return false;}
    TestTrue(TEXT("Fresh world restores actual saved level and generator states"),Reload.Level->RestoreCheckpoint(Read->Level));
    TestEqual(TEXT("Actual damage/critical, creature heading, loot identity and offsets resume exactly despite cosmetic draws"),Reload.Actions(true,this),Result);
    FRngFixture Atomic;if(!Atomic.Valid()){return false;}const auto Before=NativeWadGameplayRng::Capture(Atomic.Player);auto Invalid=State;
    Invalid.GameplayRng.Version=444;Invalid.SectorHeights[0]=FVector2D(123,256);const int32 HP=Atomic.Target->GetEncounterHealth();
    TestFalse(TEXT("Invalid RNG rejects before map restore"),Atomic.Level->RestoreCheckpoint(Invalid));FVector2D Heights;Atomic.Level->GetSectorSurfaceHeights(0,Heights);
    TestEqual(TEXT("Failed RNG restore cannot mutate floor"),Heights.X,0.0);TestEqual(TEXT("Failed RNG restore cannot mutate encounter"),Atomic.Target->GetEncounterHealth(),HP);
    TestTrue(TEXT("Failed RNG restore cannot mutate any random stream"),SameRng(Before,NativeWadGameplayRng::Capture(Atomic.Player)));
    auto Legacy=State;Legacy.GameplayRng={};FRngFixture LegacyA,LegacyB;
    if(!LegacyA.Valid()||!LegacyB.Valid()||!LegacyA.Level->RestoreCheckpoint(Legacy)||!LegacyB.Level->RestoreCheckpoint(Legacy)){return false;}
    TestTrue(TEXT("Actual unchanged legacy map checkpoints migrate to identical roots and streams"),SameRng(NativeWadGameplayRng::Capture(LegacyA.Player),NativeWadGameplayRng::Capture(LegacyB.Player)));
    TestEqual(TEXT("Actual legacy damage, AI and loot repeat after independent world migration"),LegacyA.Actions(false,this),LegacyB.Actions(true,this));
    FWadLevelCheckpoint Migrated;if(!LegacyA.Level->WriteCheckpoint(Migrated,true)){return false;}
    TestEqual(TEXT("Actual next native save records migrated RNG format"),Migrated.GameplayRng.Version,UNativeWadGameplayRng::CurrentVersion);
    FString Witness;if(FParse::Value(FCommandLine::Get(),TEXT("WadRngWitness="),Witness))
    {
        const bool Replay=FParse::Param(FCommandLine::Get(),TEXT("WadRngWitnessReload"));
        if(Replay)
        {
            TArray<uint8> Disk;FString Expected;if(!FFileHelper::LoadFileToArray(Disk,*(Witness+TEXT(".sav")))||!FFileHelper::LoadFileToString(Expected,*(Witness+TEXT(".txt")))){return false;}
            auto* DiskSave=Cast<UNativeWadCheckpoint>(UGameplayStatics::LoadGameFromMemory(Disk));FRngFixture Fresh;
            if(!DiskSave||!Fresh.Valid()||!Fresh.Level->RestoreCheckpoint(DiskSave->Level)){return false;}
            TestEqual(TEXT("Independent process resumes immutable saved gameplay witness"),Fresh.Actions(true,this),Expected);
        }
        else
        {
            if(IFileManager::Get().FileExists(*(Witness+TEXT(".sav")))||IFileManager::Get().FileExists(*(Witness+TEXT(".txt")))){AddError(TEXT("RNG witness already exists; immutable inputs not overwritten"));return false;}
            IFileManager::Get().MakeDirectory(*FPaths::GetPath(Witness),true);
            if(!FFileHelper::SaveArrayToFile(Bytes,*(Witness+TEXT(".sav")))||!FFileHelper::SaveStringToFile(Result,*(Witness+TEXT(".txt")))){return false;}
        }
    }
    return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalGameplayRngCaches,"AAOriginal.WAD.Gameplay.GameplayRngCaches",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalGameplayRngCaches::RunTest(const FString& Parameters)
{
    const FString Slot=TEXT("NativeWadRngCacheFixture_")+FGuid::NewGuid().ToString(EGuidFormats::Digits);
    const FString ResavedSlot=Slot+TEXT("Reloaded");
    ON_SCOPE_EXIT { UGameplayStatics::DeleteGameInSlot(Slot,0);UGameplayStatics::DeleteGameInSlot(ResavedSlot,0); };
    FRngFixture Original;if(!Original.Valid()){return false;}
    if(!TestEqual(TEXT("Controlled cache fixture cannot write a real character canonical"),Original.Player->GetCharacterSlot(),INDEX_NONE)){return false;}
    // Establish a nonzero decision phase using the public restoration contract.
    Original.Target->RestoreGameplayRngPhase(0.013,true);
    if(!TestTrue(TEXT("Public top-level checkpoint writes actual cache fields to disk"),Original.Player->SaveWadCheckpoint(Slot))){return false;}
    const auto* Saved=Cast<UNativeWadCheckpoint>(UGameplayStatics::LoadGameFromSlot(Slot,0));if(!Saved){return false;}
    TestEqual(TEXT("Top-level disk save records concealment cache format"),Saved->GameplayRngCacheVersion,1);
    TestEqual(TEXT("Actual cached concealment matches disk field"),Saved->bGameplayConcealed,Original.Player->IsConcealed());
    TestTrue(TEXT("Concealment's next decision remains in the future"),Saved->GameplayConcealmentWait>0.0&&Saved->GameplayConcealmentWait<=3.0);
    const auto* SavedTarget=Saved->Level.Encounters.Find(TEXT("RngFixtureTarget"));if(!SavedTarget){return false;}
    TestEqual(TEXT("Encounter phase cache is serialized"),SavedTarget->RngPhaseVersion,1);
    TestEqual(TEXT("Nonzero decision phase is serialized exactly"),SavedTarget->RngLogicTime,0.013);
    TestTrue(TEXT("Target-acquisition cache is serialized"),SavedTarget->bRngHadTarget);
    FRngFixture Fresh(false,Slot);if(!Fresh.Valid()){return false;}
    if(!TestTrue(TEXT("Fresh world restores actual top-level disk save through production URL lifecycle"),Fresh.Player->HasRestoredWadCheckpoint())){return false;}
    TestEqual(TEXT("Restored player keeps its concealment result"),Fresh.Player->IsConcealed(),Saved->bGameplayConcealed);
    TestEqual(TEXT("Restored encounter keeps its decision phase"),Fresh.Target->GetGameplayRngLogicTime(),SavedTarget->RngLogicTime);
    TestTrue(TEXT("Restored encounter keeps acquired-target cache"),Fresh.Target->HasAcquiredTarget());
    TestTrue(TEXT("Restoration and its zero-duration status update add no gameplay draw"),SameRng(NativeWadGameplayRng::Capture(Fresh.Player),Saved->Level.GameplayRng));
    if(!TestTrue(TEXT("Fresh world can resave its restored caches through public API"),Fresh.Player->SaveWadCheckpoint(ResavedSlot))){return false;}
    const auto* Resaved=Cast<UNativeWadCheckpoint>(UGameplayStatics::LoadGameFromSlot(ResavedSlot,0));if(!Resaved){return false;}
    TestEqual(TEXT("Restoration preserves next concealment decision deadline"),Resaved->GameplayConcealmentWait,Saved->GameplayConcealmentWait);
    TestEqual(TEXT("Restoration preserves cached concealment field"),Resaved->bGameplayConcealed,Saved->bGameplayConcealed);
    // Cross the same real AI update boundary on both sides; this is an actor Tick,
    // not a manually advanced random stream or reflection-only cache comparison.
    Original.Target->Tick(0.2f);Fresh.Target->Tick(0.2f);
    TestEqual(TEXT("Next real AI update resumes the same residual phase"),Fresh.Target->GetGameplayRngLogicTime(),Original.Target->GetGameplayRngLogicTime());
    TestEqual(TEXT("Next AI decisions preserve real target health"),Fresh.Target->GetEncounterHealth(),Original.Target->GetEncounterHealth());
    TestTrue(TEXT("Next real AI update advances exactly the same gameplay streams"),SameRng(NativeWadGameplayRng::Capture(Fresh.Player),NativeWadGameplayRng::Capture(Original.Player)));
    return true;
}
