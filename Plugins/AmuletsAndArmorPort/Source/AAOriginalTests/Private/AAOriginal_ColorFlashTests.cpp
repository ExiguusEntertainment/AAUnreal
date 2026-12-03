#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "Misc/App.h"
#include "HAL/FileManager.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "NativeWadColorFlash.h"
#include "../../AAOriginal/Private/NativeWadCheckpoint.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NativeWadLevel.h"
#include "NativeWadPlayer.h"
#include "NativeWadScript.h"
#include "UObject/UnrealType.h"
#include "TimerManager.h"

namespace AAOriginalColorFlashTests
{
    FString SourceFile(const TCHAR* Name)
    { return FPaths::ProjectDir()/TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Exe")/Name; }
    bool ReadPlate(FWadScriptActivity& Out)
    {
        const int32 Entries[]={211}; TArray<FWadScriptActivity> Activities;
        if (!ImportWadScriptActivities(SourceFile(TEXT("S41.SRP")),Entries,10000,10000,Activities,*GLog)) { return false; }
        const auto* A=Activities.FindByPredicate([](const auto& V){return V.Id==211;});
        if (!A) { return false; } Out=*A; return true;
    }
    void Word(TArray<uint8>& Out,uint32 Value,int32 Count)
    { for (int32 I=0;I<Count;++I) { Out.Add(uint8(Value>>(I*8))); } }
    struct FCall { const TCHAR* File; int32 CodeOffset; int32 Args[4]; };
    // Decoded all unique bodies in thirty S*.SRP plus legacy L41.SRP. These are
    // all18 actual generic effect calls, not a byte-pattern search through data.
    const FCall Calls[]={
        {TEXT("S30.SRP"),1103,{29,500,500,500}},
        {TEXT("S41.SRP"),3796,{9,10000,10000,10000}},
        {TEXT("S41.SRP"),3808,{10,10000,10000,10000}},
        {TEXT("S41.SRP"),3820,{52,50,50,50}},
        {TEXT("S60.SRP"),1115,{9,0,0,1000}},
        {TEXT("S60.SRP"),1125,{8,0,0,4000}},
        {TEXT("S60.SRP"),1135,{10,0,0,2000}},
        {TEXT("S60.SRP"),1190,{9,0,0,2000}},
        {TEXT("S60.SRP"),1200,{8,0,0,4000}},
        {TEXT("S60.SRP"),1210,{10,0,0,1000}},
        {TEXT("S61.SRP"),203,{7,0,0,-4000}},
        {TEXT("S61.SRP"),213,{8,0,0,-4000}},
        {TEXT("S61.SRP"),223,{9,0,0,-4000}},
        {TEXT("S61.SRP"),233,{10,0,0,-4000}},
        {TEXT("S61.SRP"),243,{11,0,0,500}},
        {TEXT("S73.SRP"),526,{9,0,0,2000}},
        {TEXT("S73.SRP"),536,{8,0,0,2000}},
        {TEXT("S73.SRP"),546,{10,0,0,-4000}},
    };
    bool ReadIsolatedCall(const FCall& Call,TArray<FWadScriptActivity>& Out)
    {
        TArray<uint8> Original;
        if (!FFileHelper::LoadFileToArray(Original,*SourceFile(Call.File))) { return false; }
        const int32 Start=64+Call.CodeOffset; int32 End=Start;
        if (!Original.IsValidIndex(End) || Original[End++]!=52) { return false; }
        for (int32 A=0;A<4;++A)
        {
            if (!Original.IsValidIndex(End)) { return false; }
            const uint8 Tag=Original[End++]; const int32 N=Tag==0?1:Tag==1?2:Tag==2?4:0;
            if (!N || End+N>Original.Num()) { return false; } End+=N;
        }
        TArray<uint8> Bytes;
        Word(Bytes,0,2); Word(Bytes,1,2); Word(Bytes,uint32(End-Start+1),4); Bytes.SetNumZeroed(64);
        Bytes.Append(Original.GetData()+Start,End-Start); Bytes.Add(0); Word(Bytes,0,2);
        const FString File=FPaths::CreateTempFilename(*FPaths::ProjectIntermediateDir(),TEXT("AAFlash"),TEXT(".srp"));
        ON_SCOPE_EXIT { IFileManager::Get().Delete(*File); };
        const int32 Entries[]={0};
        return FFileHelper::SaveArrayToFile(Bytes,*File) && ImportWadScriptActivities(File,Entries,1,1,Out,*GLog);
    }
    struct FFlashWorld
    {
        UGameInstance* Instance=NewObject<UGameInstance>(GEngine); UWorld* World=nullptr;
        ANativeWadLevel* Level=nullptr; ANativeWadPlayer* A=nullptr; ANativeWadPlayer* B=nullptr;
        double Volume=FApp::GetVolumeMultiplier();
        explicit FFlashWorld(const FWadScriptActivity& Activity)
        {
            FApp::SetVolumeMultiplier(0); Instance->InitializeStandalone(); World=Instance->GetWorld(); if (!World) { return; }
            World->URL=FURL(nullptr,TEXT("/Game/Maps/L41?WadCreated=1?WadItems=?WadReady=-1?WadHealth=1000?WadMaxHealth=30000?WadMana=1000?WadMaxMana=30000?WadFood=0?WadWater=0"),TRAVEL_Absolute);
            Level=World->SpawnActor<ANativeWadLevel>();
            const auto* P=FindFProperty<FArrayProperty>(ANativeWadLevel::StaticClass(),TEXT("ImportedActivities"));
            if (!Level || !P) { return; }
            *P->ContainerPtrToValuePtr<TArray<FWadScriptActivity>>(Level)={Activity};
            for (ANativeWadPlayer** Slot:{&A,&B})
            {
                auto* PC=World->SpawnActor<APlayerController>(); FActorSpawnParameters Spawn; Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
                *Slot=World->SpawnActor<ANativeWadPlayer>(FVector(Slot==&A?-10000:-20000,0,100),FRotator::ZeroRotator,Spawn);
                if (!PC || !*Slot) { return; } World->AddController(PC); PC->Possess(*Slot); (*Slot)->DispatchBeginPlay();
            }
        }
        ~FFlashWorld()
        {
            Instance->Shutdown(); if (World) { GEngine->DestroyWorldContext(World); World->DestroyWorld(false); }
            FApp::SetVolumeMultiplier(Volume);
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalColorFlashModel,"AAOriginal.WAD.Interface.ColorFlashModel",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalColorFlashModel::RunTest(const FString& Parameters)
{
    for (int32 V:{-65537,-257,-256,-129,-128,-1,0,63,127,128,255,256,32768,65535})
    {
        const int32 Byte=(V%256+256)%256;
        TestEqual(TEXT("SCRIPT word16 then EFFECT signed8 conversion"),FWadColorFlash::SignedScriptByte(V),Byte>127?Byte-256:Byte);
    }
    FWadColorFlash Healing;Healing.AddGlobalRGB(FIntVector(5000>>5));
    TestEqual(TEXT("ColorAddGlobal healing156 stays positive signed16"),Healing.GetOffsets(),FIntVector(63));
    Healing.Reset();Healing.AddScriptRGB(FIntVector(156));
    TestEqual(TEXT("Only script effect52 narrows to signed8"),Healing.GetOffsets(),FIntVector(-63));
    FWadColorFlash F; F.AddScriptRGB({50,50,50}); TestEqual(TEXT("Actual authored plate flash"),F.GetOffsets(),FIntVector(50));
    F.AddScriptRGB({50,-128,206}); TestEqual(TEXT("Independent signed addition clamps accumulated channels"),F.GetOffsets(),FIntVector(63,-63,0));
    F.AdvanceTicks(20); TestEqual(TEXT("One DAC step per source tick, either sign"),F.GetOffsets(),FIntVector(43,-43,0));
    F.AdvanceTicks(65535); TestFalse(TEXT("Large elapsed tick count cannot cross zero"),F.IsActive());
    F.Reset(); F.UpdateClock(1); F.AddScriptRGB({50,50,50}); F.UpdateClock(1.013);
    TestEqual(TEXT("Sub-tick frame does not prematurely decay"),F.GetOffsets(),FIntVector(50));
    F.UpdateClock(1+1.0/70); TestEqual(TEXT("First whole70Hz tick decays before palette update"),F.GetOffsets(),FIntVector(49));
    F.UpdateClock(1.5); TestEqual(TEXT("Fractional frames do not lose accumulated ticks"),F.GetOffsets(),FIntVector(15));
    F.UpdateClock(1+50.0/70); TestFalse(TEXT("Authored50-unit flash expires after50 ticks"),F.IsActive());
    F.AddScriptRGB({0,0,-20}); TestEqual(TEXT("Same tick leaves added offset intact"),F.GetOffsets().Z,-20);
    F.UpdateClock(1+50.0/70); TestEqual(TEXT("Repeated update in same tick cannot double-decay"),F.GetOffsets().Z,-20);
    for (int32 Base=0;Base<=63;++Base)
    {
        TestEqual(TEXT("Exact DAC positive saturation"),FWadColorFlash::ApplyDACChannel(Base,50),FMath::Min(63,Base+50));
        TestEqual(TEXT("Exact DAC negative floor"),FWadColorFlash::ApplyDACChannel(Base,-50),FMath::Max(0,Base-50));
    }
    F.Reset(); TestEqual(TEXT("Native rendering is exactly neutral when inactive"),F.NegativeModulation(),FLinearColor::White);
    F.AddScriptRGB({63,0,-63}); TestEqual(TEXT("Independent native signed rendering channels"),F.PositiveRGB(),FLinearColor(1,0,0,1));
    TestEqual(TEXT("Negative native modulation bounded to0..1"),F.NegativeModulation(),FLinearColor(1,1,0,1));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalColorFlashSource,"AAOriginal.WAD.Scripts.ColorFlashSource",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalColorFlashSource::RunTest(const FString& Parameters)
{
    using namespace AAOriginalColorFlashTests;
    int32 Flash=0,Quake=0,Vitals=0;
    for (const auto& Call:Calls)
    {
        TArray<FWadScriptActivity> Out;
        if (!TestTrue(TEXT("Decode actual generic-effect call bytes"),ReadIsolatedCall(Call,Out)) || Out.Num()!=1 || Out[0].Commands.Num()!=1) { return false; }
        const auto& C=Out[0].Commands[0]; TestEqual(TEXT("Generic opcode52 keeps effect type distinct"),C.Target,Call.Args[0]);
        if (Call.Args[0]==52)
        {
            ++Flash; TestTrue(TEXT("Only effect52 becomes ColorFlash"),C.Operation==EWadScriptOperation::ColorFlash);
            TestEqual(TEXT("RGB exact authored arguments"),C.Position,FIntVector(50));
        }
        else if (Call.Args[0]==29)
        {
            ++Quake; TestTrue(TEXT("Earthquake generic effect remains intact"),C.Operation==EWadScriptOperation::Earthquake);
            TestEqual(TEXT("Original earthquake duration"),C.Ticks,Call.Args[1]);
        }
        else
        {
            ++Vitals; TestTrue(TEXT("Vitals generic effects remain intact"),C.Operation==EWadScriptOperation::RestoreVitals);
            TestEqual(TEXT("Original signed vitals amount"),C.Value,Call.Args[3]);
        }
    }
    TestEqual(TEXT("Exactly one authored flash acrossall source scripts"),Flash,1); TestEqual(TEXT("Existing quake call retained"),Quake,1);
    TestEqual(TEXT("All sixteen existing vitals calls retained"),Vitals,16);
    FWadScriptActivity A;
    if (!TestTrue(TEXT("Decode complete original L41 plate body"),ReadPlate(A))) { return false; }
    const auto* C=A.Commands.FindByPredicate([](const auto& V){return V.Operation==EWadScriptOperation::ColorFlash;});
    if (!TestNotNull(TEXT("Actual activity211 includes flash"),C)) { return false; }
    TestEqual(TEXT("Original source command byte offset"),C->SourceOffset,36);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalColorFlashDispatch,"AAOriginal.WAD.Scripts.ColorFlashDispatch",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalColorFlashDispatch::RunTest(const FString& Parameters)
{
    using namespace AAOriginalColorFlashTests;
    FWadScriptActivity Plate; if (!ReadPlate(Plate)) { return false; }
    // Omit only source sound playback/message for this isolated dispatch check;
    // source compare/vitals/flash/once flag stay in their actual order.
    Plate.Commands.RemoveAll([](const auto& C){return C.Operation==EWadScriptOperation::PlayAreaSound || C.Operation==EWadScriptOperation::Message;});
    FFlashWorld F(Plate); if (!F.Level || !F.A || !F.B) { return false; }
    TestTrue(TEXT("Run normal activity211 interpreter"),F.Level->RunWadActivity(211,F.A));
    TestEqual(TEXT("Actual generic dispatch reaches source50 RGB"),F.A->GetWadColorFlash().GetOffsets(),FIntVector(50));
    TestEqual(TEXT("Preceding source health effect is retained"),F.A->GetHealth(),11000);
    TestEqual(TEXT("Preceding source mana effect is retained"),F.A->GetMana(),11000);
    TestFalse(TEXT("Independent viewer does not inherit flash"),F.B->GetWadColorFlash().IsActive());
    TestTrue(TEXT("Original once flag still allows activity to be invoked"),F.Level->RunWadActivity(211,F.A));
    TestEqual(TEXT("Original compare/if branch prevents repeat reward/flash"),F.A->GetWadColorFlash().GetOffsets(),FIntVector(50));
    FWadScriptActivity Only; Only.Id=1;
    FWadScriptCommand C; C.Operation=EWadScriptOperation::ColorFlash; C.Position={-1,255,300}; Only.Commands.Add(C);
    const auto* P=FindFProperty<FArrayProperty>(ANativeWadLevel::StaticClass(),TEXT("ImportedActivities"));
    *P->ContainerPtrToValuePtr<TArray<FWadScriptActivity>>(F.Level)={Only};
    F.Level->RunWadActivity(1,F.B);
    TestEqual(TEXT("Direct effect uses signed lowbyte conversion"),F.B->GetWadColorFlash().GetOffsets(),FIntVector(-1,-1,44));
    TestEqual(TEXT("Other player's existing flash is unchanged"),F.A->GetWadColorFlash().GetOffsets(),FIntVector(50));
    const FString SaveSlot=TEXT("AAFlashTransient_")+FGuid::NewGuid().ToString(EGuidFormats::Digits);
    ON_SCOPE_EXIT { UGameplayStatics::DeleteGameInSlot(SaveSlot,0); };
    F.A->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    if (!TestTrue(TEXT("Production checkpoint writer accepts ordinary flash state"),F.A->SaveWadCheckpoint(SaveSlot))) { return false; }
    const auto* Saved=Cast<UNativeWadCheckpoint>(UGameplayStatics::LoadGameFromSlot(SaveSlot,0));
    if (!TestNotNull(TEXT("Read actual checkpoint from disk"),Saved)) { return false; }
    TestFalse(TEXT("Transient palette offset is absent from character travel"),Saved->PlayerOptions.Contains(TEXT("ColorFlash")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalColorFlashMigration,"AAOriginal.WAD.Scripts.ColorFlashMigration",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalColorFlashMigration::RunTest(const FString& Parameters)
{
    using namespace AAOriginalColorFlashTests;
    FWadScriptActivity Source; if (!ReadPlate(Source)) { return false; }
    FWadScriptActivity Old=Source; const int32 At=Old.Commands.IndexOfByPredicate([](const auto& C){return C.Operation==EWadScriptOperation::ColorFlash;});
    if (At==INDEX_NONE) { return false; } Old.Commands.RemoveAt(At);
    FWadScriptActivity Other; Other.Id=123; Other.Commands.AddDefaulted_GetRef().Value=234;
    TArray<FWadScriptActivity> Saved{Old,Other};
    TestTrue(TEXT("Targeted metadata merge restores missing flash"),MergeWadColorFlashActivity(Saved,Source,*GLog));
    TestEqual(TEXT("Other stored activity retained"),Saved[1].Commands[0].Value,234);
    TestTrue(TEXT("Refresh is idempotent"),MergeWadColorFlashActivity(Saved,Source,*GLog));
    TestEqual(TEXT("Legacy pre-flash callback resumes at newly restored flash"),ResolveWadScriptContinuation(Source,At,INDEX_NONE),At);
    TestEqual(TEXT("Modern source-offset callback skips an already executed flash"),ResolveWadScriptContinuation(Source,At,45),At+1);
    Saved[0].Commands[0].Value+=1; const auto Before=Saved;
    TestFalse(TEXT("Existing authored override is refused"),MergeWadColorFlashActivity(Saved,Source,*GLog));
    TestTrue(TEXT("Refusal is atomic"),FWadScriptActivity::StaticStruct()->CompareScriptStruct(&Saved[0],&Before[0],0));
    Saved={Source}; Saved[0].Commands[At].Position.X=10;
    TestFalse(TEXT("Flash override itself is also refused"),MergeWadColorFlashActivity(Saved,Source,*GLog));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalColorFlashLostContext,"AAOriginal.WAD.Scripts.ColorFlashLostContext",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalColorFlashLostContext::RunTest(const FString& Parameters)
{
    using namespace AAOriginalColorFlashTests;
    FWadScriptActivity Delayed;Delayed.Id=17;
    auto& Wait=Delayed.Commands.AddDefaulted_GetRef();Wait.Operation=EWadScriptOperation::Wait;Wait.Ticks=1;
    auto& Flash=Delayed.Commands.AddDefaulted_GetRef();Flash.Operation=EWadScriptOperation::ColorFlash;Flash.Position={10,20,30};
    FFlashWorld F(Delayed);if (!F.Level||!F.A||!F.B) { return false; }
    TestTrue(TEXT("Normal interpreter schedules contextual flash"),F.Level->RunWadActivity(17,F.A));
    TWeakObjectPtr<ANativeWadPlayer> Lost=F.A;F.A->Destroy();F.A=nullptr;
    TestFalse(TEXT("Destroyed owner's weak context cannot resolve"),Lost.IsValid());
    TestFalse(TEXT("A lost context remains distinct from no context"),Lost.IsExplicitlyNull());
    { TGuardValue<uint64> Frame(GFrameCounter,GFrameCounter+1);F.World->GetTimerManager().Tick(0); }
    { TGuardValue<uint64> Frame(GFrameCounter,GFrameCounter+2);F.World->GetTimerManager().Tick(0.03f); }
    TestFalse(TEXT("Expired owner's continuation cannot flash another local viewer"),F.B->GetWadColorFlash().IsActive());
    // The same command deliberately run without any player context remains a
    // local-client event, as source client-global script effects were.
    Delayed.Commands.RemoveAt(0);
    const auto* P=FindFProperty<FArrayProperty>(ANativeWadLevel::StaticClass(),TEXT("ImportedActivities"));
    *P->ContainerPtrToValuePtr<TArray<FWadScriptActivity>>(F.Level)={Delayed};
    F.Level->RunWadActivity(17);
    TestEqual(TEXT("Explicit context-free activity reaches a local viewer"),F.B->GetWadColorFlash().GetOffsets(),FIntVector(10,20,30));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalManaFeedback,"AAOriginal.WAD.Interface.SourceManaFeedback",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalManaFeedback::RunTest(const FString& Parameters)
{
    FWadManaFeedback A,B;A.UpdateClock(0);B.UpdateClock(0);
    TestEqual(TEXT("Source225 initial gray"),A.GetDAC(),FIntVector(10));
    A.Notify(true);TestEqual(TEXT("Accepted rune magenta, not global flash"),A.GetDAC(),FIntVector(30,0,30));
    TestEqual(TEXT("Another player's gauge is unchanged"),B.GetDAC(),FIntVector(10));
    A.UpdateClock(8.0/70);TestEqual(TEXT("Source strict greater-than8 cadence"),A.GetDAC(),FIntVector(30,0,30));
    A.UpdateClock(9.0/70);TestEqual(TEXT("Each display update decrements2"),A.GetDAC(),FIntVector(28,0,28));
    A.Notify(false);TestEqual(TEXT("Refused/full-strip rune red"),A.GetDAC(),FIntVector(55,0,0));
    A.UpdateClock(100.0/70);TestEqual(TEXT("Source hitches cause one update, not interval catchup"),A.GetDAC(),FIntVector(53,0,0));
    for (int32 Tick=109;Tick<1000;Tick+=9) { A.UpdateClock(Tick/70.0); }
    TestEqual(TEXT("Source red baseline clamps20/0/0"),A.GetDAC(),FIntVector(20,0,0));
    TestEqual(TEXT("Source6bit RGB expands consistently"),A.GetColor(),FColor(80,0,0));
    A.Reset();TestEqual(TEXT("Fresh character/view starts gray"),A.GetDAC(),FIntVector(10));
    return true;
}
