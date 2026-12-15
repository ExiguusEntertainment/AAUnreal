#include "Misc/AutomationTest.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "../../AAOriginal/Private/NativeWadCheckpoint.h"
#include "NativeWadEncounter.h"
#include "NativeWadLevel.h"
#include "NativeWadPlayer.h"
#include "NativeWadScenery.h"
#include "UObject/UnrealType.h"

#if WITH_DEV_AUTOMATION_TESTS
namespace
{
    struct FCrushWorld
    {
        UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);
        ANativeWadLevel* Level=nullptr;
        ANativeWadPlayer* Player=nullptr;
        explicit FCrushWorld(int32 Class=NativeWadRules::PaladinClass,bool Door=false)
        {
            if(!World) { return; }
            World->SetGameInstance(NewObject<UGameInstance>());
            World->URL=FURL(nullptr,TEXT("/Game/Maps/L34?WadCreated=1?WadItems=?WadWorn=-1,-1,-1,-1,-1,-1?WadHealth=10000?WadMaxHealth=10000?WadFood=0?WadWater=0"),TRAVEL_Absolute);
            World->URL.AddOption(*FString::Printf(TEXT("WadClass=%d"),Class));
            Level=World->SpawnActor<ANativeWadLevel>();
            const auto* Property=FindFProperty<FArrayProperty>(ANativeWadLevel::StaticClass(),TEXT("Sectors"));
            if(!Level||!Property) { return; }
            auto& Sectors=*Property->ContainerPtrToValuePtr<TArray<FAAWadNativeSector>>(Level);
            for(int32 I=0;I<2;++I)
            {
                auto& S=Sectors.AddDefaulted_GetRef();
                const double Left=I==0?-100.0:100.0,Right=I==0?100.0:200.0;
                S.RepairedBoundaryPoints={{Left,-100},{Right,-100},{Right,-100},{Right,100},
                    {Right,100},{Left,100},{Left,100},{Left,-100}};
                S.Floor=Surface();S.Ceiling=Surface();
                S.Ceiling->SetRelativeLocation(FVector(0,0,I==0?100:90));
            }
            if(Door)
            {
                const auto* P=FindFProperty<FArrayProperty>(ANativeWadLevel::StaticClass(),TEXT("Doors"));
                auto& D=P->ContainerPtrToValuePtr<TArray<FAAWadNativeDoor>>(Level)->AddDefaulted_GetRef();
                D.Sector=0;D.ClosedZ=0;D.OpenZ=100;D.TravelSeconds=1.0f;D.HoldSeconds=0.1f;D.LockStrength=0;
            }
            Level->SetSectorFloorZ(0,0); // Public height path initializes topology.
            FActorSpawnParameters Spawn;Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            Player=World->SpawnActor<ANativeWadPlayer>(FVector(95,0,ANativeWadPlayer::CapsuleHalfHeight),FRotator::ZeroRotator,Spawn);
            if(Player) { Player->DispatchBeginPlay();Player->GetCharacterMovement()->DisableMovement(); }
        }
        ~FCrushWorld() { if(World) { World->DestroyWorld(false); } }
        UStaticMeshComponent* Surface()
        {
            auto* Mesh=NewObject<UStaticMeshComponent>(Level);
            Mesh->SetMobility(EComponentMobility::Movable);Mesh->SetupAttachment(Level->GetRootComponent());
            Mesh->RegisterComponent();return Mesh;
        }
        bool Valid() const { return World&&Level&&Player; }
        void Activity(bool Nice,bool Ceiling,double Target,int32 Completion=INDEX_NONE)
        {
            const auto* P=FindFProperty<FArrayProperty>(ANativeWadLevel::StaticClass(),TEXT("ImportedActivities"));
            auto& Activities=*P->ContainerPtrToValuePtr<TArray<FWadScriptActivity>>(Level);
            Activities.Reset();FWadScriptActivity A;A.Id=1;FWadScriptCommand C;
            C.Operation=Ceiling?EWadScriptOperation::SlideCeiling:EWadScriptOperation::SlideFloor;
            C.Target=0;C.Value=int32(Target);C.Ticks=70;C.bPauseOnCrush=Nice;C.CompletionActivity=Completion;
            A.Commands.Add(C);Activities.Add(A);
            FWadScriptActivity Done;Done.Id=2;FWadScriptCommand Increment;
            Increment.Operation=EWadScriptOperation::IncrementVariable;Increment.Target=0;
            Done.Commands.Add(Increment);Activities.Add(Done);
            Level->RunWadActivity(1,Player);
        }
        double Floor() const { FVector2D H;Level->GetSectorSurfaceHeights(0,H);return H.X; }
        int32 Completions() const { FWadLevelCheckpoint S;Level->WriteCheckpoint(S,false);return S.Variables.IsEmpty()?-1:S.Variables[0]; }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalNiceFloorCrush,"AAOriginal.WAD.Gameplay.NiceFloorCrush",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalNiceFloorCrush::RunTest(const FString&)
{
    FCrushWorld F;if(!TestTrue(TEXT("Real sector and player fixture"),F.Valid())) { return false; }
    TArray<int32> Footprint;F.Level->GetOverlappingWadSectors(F.Player->GetActorLocation(),10,Footprint);
    TestTrue(TEXT("Capsule overlaps adjacent sector although its center does not"),Footprint.Contains(0)&&Footprint.Contains(1));
    F.Activity(true,false,30,2);F.Level->Tick(1.0f);
    TestEqual(TEXT("Nice floor pauses at equality with adjacent lower ceiling"),F.Floor(),0.0);
    TestEqual(TEXT("Paused slider does not complete"),F.Completions(),0);
    F.Level->Tick(4.0f);
    TestEqual(TEXT("Waiting does not advance the paused floor"),F.Floor(),0.0);
    FWadLevelCheckpoint Paused;
    TestTrue(TEXT("Paused source slider writes its checkpoint"),F.Level->WriteCheckpoint(Paused,false));
    if(!TestEqual(TEXT("One paused floor owner is serialized"),Paused.Slides.Num(),1)) { return false; }
    TestEqual(TEXT("Obstruction does not consume serialized slide time"),Paused.Slides[0].Elapsed,0.0);
    TestTrue(TEXT("Checkpoint preserves the original nice-slide rule"),Paused.Slides[0].bPauseOnCrush);
    TestTrue(TEXT("Paused floor and pending callback restore through the native checkpoint path"),F.Level->RestoreCheckpoint(Paused));
    F.Player->SetActorLocation(FVector(0,0,ANativeWadPlayer::CapsuleHalfHeight));
    F.Level->Tick(1.0f);
    TestEqual(TEXT("Removing the actual obstruction lets the original slide finish"),F.Floor(),30.0);
    TestEqual(TEXT("Completion runs after physical obstruction clears"),F.Completions(),1);
    F.Level->Tick(1.0f);
    TestEqual(TEXT("Completion activity runs once"),F.Completions(),1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalNiceCeilingCrush,"AAOriginal.WAD.Gameplay.NiceCeilingCrush",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalNiceCeilingCrush::RunTest(const FString&)
{
    FCrushWorld F;if(!F.Valid()) { return false; }
    F.Activity(true,true,60,2);F.Level->Tick(1.0f);
    FVector2D H;F.Level->GetSectorSurfaceHeights(0,H);
    TestEqual(TEXT("Nice ceiling pauses at original 60-unit player head, before physical 54-unit contact"),H.Y,100.0);
    TestEqual(TEXT("Blocked nice ceiling does not fire its callback"),F.Completions(),0);
    F.Player->SetActorLocation(FVector(115,0,27));F.Level->Tick(1.0f);
    F.Level->GetSectorSurfaceHeights(0,H);
    TestEqual(TEXT("Leaving the overlapping source footprint lets the ceiling finish"),H.Y,60.0);
    TestEqual(TEXT("Unblocked ceiling callback executes exactly once"),F.Completions(),1);
    F.Level->Tick(1.0f);TestEqual(TEXT("No repeated completion on subsequent ticks"),F.Completions(),1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalSceneryFloorCrush,"AAOriginal.WAD.Gameplay.SceneryFloorCrush",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalSceneryFloorCrush::RunTest(const FString&)
{
    FCrushWorld F;if(!F.Valid()) { return false; }
    F.Player->SetActorLocation(FVector(-1000,0,27));
    auto* Prop=F.World->SpawnActor<ANativeWadScenery>(FVector(0,0,0),FRotator::ZeroRotator);
    FWadSceneryDefinition D;D.Radius=10;auto& Frame=D.Frames.AddDefaulted_GetRef();
    Frame.Views.AddDefaulted_GetRef().Size={20,20};Prop->Configure(*F.Level,nullptr,D,0,1);
    F.Activity(true,false,80);F.Level->Tick(1.0f);
    TestEqual(TEXT("A nonpassable original prop also pauses a nice floor at equality"),F.Floor(),0.0);
    Prop->Destroy();F.Level->Tick(1.0f);
    TestEqual(TEXT("The floor resumes after the prop is removed"),F.Floor(),80.0);
    F.Level->SetSectorFloorZ(0,0);
    auto* Creature=F.World->SpawnActor<ANativeWadGuardian>(FVector(0,0,15),FRotator::ZeroRotator);
    FWadEncounterProfile Profile;Profile.MaxHealth=1000;Profile.SpriteSize={20,80};Profile.CollisionRadius=10;Profile.CollisionHalfHeight=15;
    Creature->Configure(nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,Profile);
    F.Activity(true,true,70);F.Level->Tick(1.0f);
    FVector2D H;F.Level->GetSectorSurfaceHeights(0,H);
    TestEqual(TEXT("Nice ceiling uses original stance-picture height rather than smaller NPC capsule"),H.Y,100.0);
    Creature->SetSpawned(false);F.Level->Tick(1.0f);F.Level->GetSectorSurfaceHeights(0,H);
    TestEqual(TEXT("A hidden noncolliding generator owner cannot obstruct a nice slider"),H.Y,70.0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalDoorSourceHead,"AAOriginal.WAD.Gameplay.DoorSourceHeadClearance",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalDoorSourceHead::RunTest(const FString&)
{
    FCrushWorld F(NativeWadRules::PaladinClass,true);if(!F.Valid()) { return false; }
    const int32 HP=F.Player->GetHealth();
    if(!TestTrue(TEXT("Start the ordinary source door cycle"),F.Level->UseDoor(0))) { return false; }
    F.Level->Tick(0.5f);
    FVector2D H;F.Level->GetSectorSurfaceHeights(0,H);
    TestEqual(TEXT("A nice door reverses at source head equality before smaller capsule contact"),H.Y,100.0);
    F.Player->AdvanceWadCrushDamage(*F.Level,1.0/70.0);
    TestEqual(TEXT("Ordinary door reversal prevents source crusher injury"),F.Player->GetHealth(),HP);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalCrushDamage,"AAOriginal.WAD.Gameplay.SourceCrushDamage",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalCrushDamage::RunTest(const FString&)
{
    for(int32 Class:{NativeWadRules::PaladinClass,NativeWadRules::PriestClass})
    {
    FCrushWorld F(Class);if(!F.Valid()) { return false; }
    F.Player->SetActorLocation(FVector(0,0,ANativeWadPlayer::CapsuleHalfHeight));
    F.Level->SetSectorCeilingZ(0,60);
    const int32 Initial=F.Player->GetHealth();
    F.Player->AdvanceWadCrushDamage(*F.Level,1.0);
    TestEqual(TEXT("Exact source 60-unit head/ceiling equality does not injure"),F.Player->GetHealth(),Initial);
    F.Activity(false,true,59);F.Level->Tick(1.0f);
    FVector2D H;F.Level->GetSectorSurfaceHeights(0,H);
    TestEqual(TEXT("Ordinary crusher continues instead of using nice-slide pause"),H.Y,59.0);
    F.Player->AdvanceWadCrushDamage(*F.Level,0.5/70.0);
    TestEqual(TEXT("Less than one source tick has no invented minimum damage"),F.Player->GetHealth(),Initial);
    F.Player->AdvanceWadCrushDamage(*F.Level,0.5/70.0);
    TestEqual(TEXT("Source normal crush injury is 30 per 70-Hz tick"),F.Player->GetHealth(),Initial-30);
    F.Player->AdvanceWadCrushDamage(*F.Level,1.0);
    TestEqual(TEXT("One second applies original delta times 30, not frame-rate damage"),F.Player->GetHealth(),Initial-30-2100);
    F.Level->SetSectorCeilingZ(0,100);F.Player->AdvanceWadCrushDamage(*F.Level,0.5/70.0);
    F.Level->SetSectorCeilingZ(0,59);F.Player->AdvanceWadCrushDamage(*F.Level,0.5/70.0);
    TestEqual(TEXT("Safe time does not build a later crush damage tick"),F.Player->GetHealth(),Initial-30-2100);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalCrushIntegerBoundary,"AAOriginal.WAD.Gameplay.CrushSourceIntegerBoundary",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalCrushIntegerBoundary::RunTest(const FString&)
{
    FCrushWorld F;if(!F.Valid()) { return false; }
    F.Player->SetActorLocation(FVector(0,0,27.15));
    F.Level->SetSectorCeilingZ(0,60);
    const int32 HP=F.Player->GetHealth();
    F.Player->AdvanceWadCrushDamage(*F.Level,1.0);
    TestEqual(TEXT("UE resting margin does not injure an exact source 60-unit gap"),F.Player->GetHealth(),HP);
    F.Level->SetSectorCeilingZ(0,59.9);
    F.Player->AdvanceWadCrushDamage(*F.Level,1.0/70.0);
    TestEqual(TEXT("A fractional visual ceiling uses original integer height 59"),F.Player->GetHealth(),HP-30);
    F.Player->SetActorLocation(FVector(0,0,26.85));
    F.Player->AdvanceWadCrushDamage(*F.Level,1.0);
    TestEqual(TEXT("Negative fractional feet floor to minus one, matching signed shift"),F.Player->GetHealth(),HP-30);
    F.Level->SetSectorCeilingZ(0,100);F.Player->SetActorLocation(FVector(0,0,27.15));
    F.Activity(true,true,50);F.Level->Tick(0.79f);
    FVector2D H;F.Level->GetSectorSurfaceHeights(0,H);
    TestEqual(TEXT("Nice ceiling pauses at integer equality despite fractional visual interpolation"),H.Y,100.0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalCrushNoAboveEjection,"AAOriginal.WAD.Gameplay.CrushNoAboveEjection",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalCrushNoAboveEjection::RunTest(const FString&)
{
    FCrushWorld F;if(!F.Valid()) { return false; }
    auto* Cube=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
    if(!TestNotNull(TEXT("Real blocking slab mesh"),Cube)) { return false; }
    const auto& Sector=F.Level->GetSectors()[0];
    for(auto* Mesh:{Sector.Floor.Get(),Sector.Ceiling.Get()})
    { Mesh->SetStaticMesh(Cube);Mesh->SetRelativeScale3D(FVector(2,2,0.02));Mesh->SetCollisionProfileName(TEXT("BlockAll")); }
    F.Level->SetSectorCeilingZ(0,100);
    F.Player->SetActorLocation(FVector(0,0,28.2));
    auto* Movement=F.Player->GetCharacterMovement();Movement->bRunPhysicsWithNoController=true;
    Movement->Activate(true);Movement->SetMovementMode(MOVE_Falling);
    F.Level->SetSectorCeilingZ(0,20); // An ordinary moving slab now overlaps the real capsule.
    uint64 Frame=GFrameCounter;
    for(int32 I=0;I<12;++I)
    {
        TGuardValue<uint64> Counter(GFrameCounter,++Frame);
        Movement->TickComponent(1.0f/60.0f,LEVELTICK_All,nullptr);
    }
    TestTrue(TEXT("Collision recovery never ejects a crushed player onto the slab top"),F.Player->GetActorLocation().Z<=28.21);
    TestTrue(TEXT("The player remains geometrically crushed while the slab is closed"),F.Level->IsWadCharacterCrushed(*F.Player));
    return true;
}
#endif
