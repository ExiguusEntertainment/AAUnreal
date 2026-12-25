#include "Misc/AutomationTest.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "../../AAOriginal/Private/NativeWadCheckpoint.h"
#include "../../AAOriginal/Private/NativeWadMovement.h"
#include "../../AAOriginal/Private/NativeWadReviewFlight.h"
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
        explicit FCrushWorld(int32 Class=NativeWadRules::PaladinClass,bool Door=false,const TCHAR* OwnedEffects=nullptr)
        {
            if(!World) { return; }
            World->SetGameInstance(NewObject<UGameInstance>());
            World->URL=FURL(nullptr,TEXT("/Game/Maps/L34?WadCreated=1?WadItems=?WadWorn=-1,-1,-1,-1,-1,-1?WadHealth=10000?WadMaxHealth=10000?WadFood=0?WadWater=0"),TRAVEL_Absolute);
            World->URL.AddOption(*FString::Printf(TEXT("WadClass=%d"),Class));
            if(OwnedEffects) { World->URL.AddOption(*(TEXT("WadOwnedEffects=")+FString(OwnedEffects))); }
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
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalPhysicalSourceHeadroom,"AAOriginal.WAD.Gameplay.PhysicalSourceHeadroom",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalPhysicalSourceHeadroom::RunTest(const FString&)
{
    const FString FlightState=FString::Printf(TEXT("1~spell:41,%d,-1,1,60"),int32(EWadTimedEffectKind::Flight));
    FCrushWorld F(NativeWadRules::PaladinClass,false,*FlightState);if(!F.Valid()) { return false; }
    F.Level->SetSectorFloorZ(0,40);F.Level->SetSectorCeilingZ(0,168);
    F.Player->SetActorLocation(FVector(0,0,140.10626725393016));
    TestTrue(TEXT("Recorded sector106 case is airborne with ordinary earned-effect mechanics"),F.Player->CanFly());
    TestTrue(TEXT("The 54-unit physical capsule fits beneath 168"),F.Player->GetActorLocation().Z+27.0<168.0);
    TestTrue(TEXT("The same recorded position exceeds original 60-unit source headroom"),F.Level->IsWadCharacterCrushed(*F.Player));
    const int32 HP=F.Player->GetHealth();FVector Velocity(30,0,100);
    TestTrue(TEXT("Physical ceiling constrains the recorded mismatch"),NativeWadMovementRules::ConstrainPhysicalCeiling(*F.Player,*F.Level,Velocity));
    TestEqual(TEXT("Source-safe maximum center is exactly 168-60+27"),F.Player->GetActorLocation().Z,135.0);
    TestEqual(TEXT("Head contact removes upward velocity without changing horizontal motion"),Velocity,FVector(30,0,0));
    F.Player->AdvanceWadCrushDamage(*F.Level,1.0/70.0);
    TestEqual(TEXT("Corrected flight position receives no spurious source crush"),F.Player->GetHealth(),HP);
    TestFalse(TEXT("Source head equality does not require another correction"),NativeWadMovementRules::ConstrainPhysicalCeiling(*F.Player,*F.Level,Velocity));

    // Exercise the actual movement callback repeatedly, rather than repeatedly
    // calling only the helper: held upward flight must not recreate the injury.
    auto* Cube=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
    if(!TestNotNull(TEXT("Real physical ceiling mesh"),Cube)) { return false; }
    auto* CeilingMesh=F.Level->GetSectors()[0].Ceiling.Get();
    CeilingMesh->SetStaticMesh(Cube);CeilingMesh->SetRelativeScale3D(FVector(2,2,0.02));
    CeilingMesh->SetCollisionProfileName(TEXT("BlockAll"));
    auto* Movement=F.Player->GetCharacterMovement();Movement->bRunPhysicsWithNoController=true;
    Movement->Activate(true);Movement->SetMovementMode(MOVE_Flying);
    uint64 Frame=GFrameCounter;
    for(int32 I=0;I<30;++I)
    {
        TGuardValue<uint64> Counter(GFrameCounter,++Frame);
        Movement->Velocity=FVector(0,0,100);
        Movement->TickComponent(1.0f/60.0f,LEVELTICK_All,nullptr);
        TestFalse(TEXT("Continued upward flight ends each update within source clearance"),F.Level->IsWadCharacterCrushed(*F.Player));
        F.Player->AdvanceWadCrushDamage(*F.Level,1.0/70.0);
    }
    TestEqual(TEXT("Sustained upward flight cannot accumulate false crusher damage"),F.Player->GetHealth(),HP);
    F.Player->SetActorLocation(FVector(0,0,67.15));Velocity=FVector(10,0,0);
    TestFalse(TEXT("Ordinary resting ground clearance is unchanged"),NativeWadMovementRules::ConstrainPhysicalCeiling(*F.Player,*F.Level,Velocity));
    TestEqual(TEXT("Ground resting margin is preserved"),F.Player->GetActorLocation().Z,67.15);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalPhysicalHeadroomTranslation,"AAOriginal.WAD.Gameplay.PhysicalHeadroomTranslation",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalPhysicalHeadroomTranslation::RunTest(const FString&)
{
    FCrushWorld F;if(!F.Valid()) { return false; }
    F.Level->SetSectorFloorZ(0,40);F.Level->SetSectorCeilingZ(0,168);
    const FVector Offset(1200,-700,300);F.Level->SetActorLocation(Offset);
    F.Player->SetActorLocation(Offset+FVector(0,0,140.10626725393016));
    FVector Velocity(0,0,100);
    TestTrue(TEXT("Translated map uses its local source ceiling"),NativeWadMovementRules::ConstrainPhysicalCeiling(*F.Player,*F.Level,Velocity));
    TestEqual(TEXT("Source-safe translated center"),F.Player->GetActorLocation(),Offset+FVector(0,0,135));
    TestFalse(TEXT("Translated correction agrees with original crush geometry"),F.Level->IsWadCharacterCrushed(*F.Player));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalPhysicalHeadroomRealCrush,"AAOriginal.WAD.Gameplay.PhysicalHeadroomRealCrush",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalPhysicalHeadroomRealCrush::RunTest(const FString&)
{
    FCrushWorld F;if(!F.Valid()) { return false; }
    F.Level->SetSectorFloorZ(0,40);F.Level->SetSectorCeilingZ(0,168);
    F.Player->SetActorLocation(FVector(0,0,67));
    F.Activity(false,true,99);F.Level->Tick(1.0f);
    FVector Velocity(10,0,100);const int32 HP=F.Player->GetHealth();
    TestFalse(TEXT("A real moving crusher with a 59-unit gap has no safe correction"),NativeWadMovementRules::ConstrainPhysicalCeiling(*F.Player,*F.Level,Velocity));
    TestEqual(TEXT("An insufficient interval never pushes source feet below its floor"),F.Player->GetActorLocation().Z,67.0);
    TestTrue(TEXT("Actual source crush remains present"),F.Level->IsWadCharacterCrushed(*F.Player));
    F.Player->AdvanceWadCrushDamage(*F.Level,1.0/70.0);
    TestEqual(TEXT("Real moving crusher still inflicts the original 30 damage per tick"),F.Player->GetHealth(),HP-30);
    F.Level->SetSectorCeilingZ(0,100);Velocity.Z=100;
    TestFalse(TEXT("Exact 60-unit source headroom preserves grounded position"),NativeWadMovementRules::ConstrainPhysicalCeiling(*F.Player,*F.Level,Velocity));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalPhysicalHeadroomSweep,"AAOriginal.WAD.Gameplay.PhysicalHeadroomSweep",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalPhysicalHeadroomSweep::RunTest(const FString&)
{
    FCrushWorld F;if(!F.Valid()) { return false; }
    F.Level->SetSectorFloorZ(0,40);F.Level->SetSectorCeilingZ(0,168);
    F.Player->SetActorLocation(FVector(0,0,140.10626725393016));
    auto* Cube=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
    if(!TestNotNull(TEXT("Real intervening blocker mesh"),Cube)) { return false; }
    auto* Blocker=F.Surface();Blocker->SetStaticMesh(Cube);
    Blocker->SetRelativeScale3D(FVector(2,2,0.02));Blocker->SetRelativeLocation(FVector(0,0,110));
    Blocker->SetCollisionProfileName(TEXT("BlockAll"));
    FVector Velocity(0,0,100);
    TestTrue(TEXT("A legal source interval requests ordinary swept correction"),NativeWadMovementRules::ConstrainPhysicalCeiling(*F.Player,*F.Level,Velocity));
    TestTrue(TEXT("An intervening physical obstacle prevents teleporting to the target"),F.Player->GetActorLocation().Z>135.0);
    TestTrue(TEXT("Blocked correction does not place the capsule inside the obstacle"),F.Player->GetActorLocation().Z-27.0>=111.0);
    TestTrue(TEXT("An unresolved physical obstruction retains real crush semantics"),F.Level->IsWadCharacterCrushed(*F.Player));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalFlyingCreatureHeadroom,"AAOriginal.WAD.Gameplay.FlyingCreatureHeadroom",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalFlyingCreatureHeadroom::RunTest(const FString&)
{
    const FString Flight=FString::Printf(TEXT("1~spell:41,%d,-1,1,60"),int32(EWadTimedEffectKind::Flight));
    for(double Ceiling:{168.0,300.0})
    {
        FCrushWorld F(NativeWadRules::PaladinClass,false,*Flight);if(!F.Valid()) { return false; }
        F.Level->SetSectorFloorZ(0,40);F.Level->SetSectorCeilingZ(0,Ceiling);
        F.Player->SetActorLocation(FVector(-45,0,125));
        auto* Creature=F.World->SpawnActor<ANativeWadGuardian>(FVector(0,0,80),FRotator::ZeroRotator);
        if(!TestNotNull(TEXT("Actual rounded creature collision owner"),Creature)) { return false; }
        FWadEncounterProfile Profile;Profile.MaxHealth=1000;Profile.CollisionRadius=20;Profile.CollisionHalfHeight=40;
        Creature->Configure(nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,Profile);
        Creature->GetCharacterMovement()->DisableMovement();
        const auto* Capsule=F.Player->GetCapsuleComponent();
        const FCollisionQueryParams Query(SCENE_QUERY_STAT(WadFlyingCreatureHeadroom),false,F.Player);
        const FCollisionResponseParams Response(Capsule->GetCollisionResponseToChannels());
        FHitResult Contact;
        TestTrue(TEXT("Horizontal flight really contacts a creature's rounded upper capsule"),F.World->SweepSingleByChannel(
            Contact,F.Player->GetActorLocation(),FVector(0,0,125),FQuat::Identity,Capsule->GetCollisionObjectType(),
            Capsule->GetCollisionShape(),Query,Response)&&Contact.GetActor()==Creature&&Contact.Normal.Z>0.2);
        auto* Movement=F.Player->GetCharacterMovement();Movement->bRunPhysicsWithNoController=true;
        Movement->Activate(true);Movement->SetMovementMode(MOVE_Flying);
        const int32 HP=F.Player->GetHealth();double Highest=125;uint64 Frame=GFrameCounter;
        for(int32 I=0;I<45;++I)
        {
            TGuardValue<uint64> Counter(GFrameCounter,++Frame);
            Movement->Velocity=FVector(150,0,0);
            Movement->TickComponent(1.0f/60.0f,LEVELTICK_All,nullptr);
            Highest=FMath::Max(Highest,F.Player->GetActorLocation().Z);
            TestFalse(TEXT("Normal creature sweeps never enter source-invalid headspace"),F.Level->IsWadCharacterCrushed(*F.Player));
            TestFalse(TEXT("Source headroom guard does not tunnel through the real creature capsule"),F.World->OverlapBlockingTestByChannel(
                F.Player->GetActorLocation(),FQuat::Identity,Capsule->GetCollisionObjectType(),Capsule->GetCollisionShape(),Query,Response));
            F.Player->AdvanceWadCrushDamage(*F.Level,1.0/70.0);
        }
        TestEqual(TEXT("Horizontal flying collision causes no spurious sector injury"),F.Player->GetHealth(),HP);
        if(Ceiling==168.0)
        {
            TestTrue(TEXT("Rounded collision still makes real upward slide contact"),Highest>125.0);
            TestTrue(TEXT("Low headroom keeps the player outside the blocking creature"),F.Player->GetActorLocation().X<0.0);
            TestTrue(TEXT("Source-quantized head remains at or below 168"),FMath::FloorToDouble(Highest-27.0)+60.0<=168.0);
        }
        else
        {
            TestTrue(TEXT("Ample headroom retains ordinary upward creature slide"),Highest>136.0);
            TestTrue(TEXT("With ample headroom ordinary flying can pass over the creature"),F.Player->GetActorLocation().X>0.0);
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalUpwardHeadroomScope,"AAOriginal.WAD.Gameplay.UpwardHeadroomScope",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalUpwardHeadroomScope::RunTest(const FString&)
{
    FCrushWorld F;if(!F.Valid()) { return false; }
    F.Level->SetSectorFloorZ(0,40);F.Level->SetSectorCeilingZ(0,168);
    auto* Movement=F.Player->GetCharacterMovement();FHitResult Hit;
    const auto Move=[&](const FVector& Start,const FVector& Delta,bool Sweep=true)
    {
        F.Player->SetActorLocation(Start);
        Movement->MoveUpdatedComponent(Delta,FQuat::Identity,Sweep,&Hit);
        return F.Player->GetActorLocation();
    };
    TestEqual(TEXT("An upward sweep caps only vertical displacement before commit"),Move(FVector(0,0,135),FVector(5,0,10)),FVector(5,0,135));
    TestEqual(TEXT("Downward movement is preserved"),Move(FVector(0,0,135),FVector(5,0,-10)),FVector(5,0,125));
    TestEqual(TEXT("Unrelated horizontal movement is preserved"),Move(FVector(0,0,125),FVector(5,0,0)),FVector(5,0,125));
    TestEqual(TEXT("Nonswept fixture/restore movement is not rewritten"),Move(FVector(0,0,135),FVector(5,0,10),false),FVector(5,0,145));
    TestEqual(TEXT("Already source-unsafe starts remain with ordinary collision/recovery"),Move(FVector(0,0,140),FVector(5,0,1)),FVector(5,0,141));
    F.Level->SetSectorCeilingZ(0,99);
    TestEqual(TEXT("A genuine interval below 60 is not made safe by capping movement"),Move(FVector(0,0,67),FVector(0,0,1)),FVector(0,0,68));
    const int32 HP=F.Player->GetHealth();F.Player->AdvanceWadCrushDamage(*F.Level,1.0/70.0);
    TestEqual(TEXT("A real insufficient interval still inflicts ordinary crush damage"),F.Player->GetHealth(),HP-30);
    F.Level->SetSectorCeilingZ(0,300);
    TestEqual(TEXT("Ample headroom does not cap upward movement"),Move(FVector(0,0,135),FVector(5,0,10)),FVector(5,0,145));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalUpwardHeadroomCrossing,"AAOriginal.WAD.Gameplay.UpwardHeadroomCrossing",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalUpwardHeadroomCrossing::RunTest(const FString&)
{
    FCrushWorld F;if(!F.Valid()) { return false; }
    F.Level->SetSectorFloorZ(0,40);F.Level->SetSectorCeilingZ(0,168);
    F.Level->SetSectorFloorZ(1,40);F.Level->SetSectorCeilingZ(1,200);
    auto* Movement=F.Player->GetCharacterMovement();FHitResult Hit;
    F.Player->SetActorLocation(FVector(95,0,135));
    Movement->MoveUpdatedComponent(FVector(25,0,10),FQuat::Identity,true,&Hit);
    TestEqual(TEXT("Leaving a low ceiling keeps its starting footprint constrained for this sweep"),F.Player->GetActorLocation(),FVector(120,0,135));
    Movement->MoveUpdatedComponent(FVector(5,0,10),FQuat::Identity,true,&Hit);
    TestEqual(TEXT("Upward travel resumes once both footprints have left the lower ceiling"),F.Player->GetActorLocation(),FVector(125,0,145));
    F.Player->SetActorLocation(FVector(120,0,135));
    Movement->MoveUpdatedComponent(FVector(-25,0,10),FQuat::Identity,true,&Hit);
    TestEqual(TEXT("Entering a low ceiling considers its destination footprint before upward motion"),F.Player->GetActorLocation(),FVector(95,0,135));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalReviewFlightFootprintHeadroom,"AAOriginal.WAD.Gameplay.ReviewFlightFootprintHeadroom",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalReviewFlightFootprintHeadroom::RunTest(const FString&)
{
    for(const FVector Offset:{FVector::ZeroVector,FVector(1200,-700,300)})
    {
        FCrushWorld F;if(!F.Valid()) { return false; }
        const auto* P=FindFProperty<FArrayProperty>(ANativeWadLevel::StaticClass(),TEXT("Sectors"));
        auto& Sectors=*P->ContainerPtrToValuePtr<TArray<FAAWadNativeSector>>(F.Level);
        // Actual L44 sectors 37/38 occupy fixture indices 0/1. Keep the
        // already initialized two-sector topology, changing only its polygons.
        Sectors[0].RepairedBoundaryPoints={{-1152,1984},{-1392,1968},{-1408,896},{-1392,1968},
            {-1152,1984},{-1192,-184},{-1192,-184},{-1408,-256},{-1408,-256},{-1408,768},{-1408,768},{-1408,896}};
        Sectors[1].RepairedBoundaryPoints={{-1192,-184},{-1408,-256},{-1192,-184},{-1088,-192},
            {-1088,-192},{-1024,-512},{-1296,-584},{-1408,-256},{-1024,-512},{-1296,-584}};
        F.Level->SetSectorFloorZ(0,32);F.Level->SetSectorCeilingZ(0,144);
        F.Level->SetSectorFloorZ(1,24);F.Level->SetSectorCeilingZ(1,360);
        F.Level->SetActorLocation(Offset);
        const FVector Local(-1296.4583986856244,-227.37230664122904,111);
        F.Player->SetActorLocation(Offset+Local);
        TestEqual(TEXT("Actual failed position's center is in high-ceiling sector 38 geometry"),F.Level->FindWadSector(FVector2D(Offset+Local)),1);
        TArray<int32> Footprint;F.Level->GetOverlappingWadSectors(F.Player->GetActorLocation(),10,Footprint);
        TestTrue(TEXT("Capsule also overlaps low-ceiling sector 37 geometry across the slanted edge"),Footprint.Contains(0)&&Footprint.Contains(1));
        const auto Desired=[&](const FVector& Position,double Goal)
        { return NativeWadReviewFlight::DesiredCenterZ(*F.Level,Offset+Position,10,27,Offset.Z+Goal); };
        const double Here=Desired(Local,170);
        TestEqual(TEXT("Footprint source headroom clamps current desired center to 111"),Here,Offset.Z+111);
        TestTrue(TEXT("Zero height difference permits ordinary horizontal steering out of the doorway"),FMath::Abs(Here-F.Player->GetActorLocation().Z)<=30.0);
        TestTrue(TEXT("Old center-only target 170 would stop horizontal steering"),170.0-Local.Z>30.0);
        const FVector Clear(-1288,-280,111);
        F.Level->GetOverlappingWadSectors(Offset+Clear,10,Footprint);
        TestFalse(TEXT("Normal horizontal approach completely leaves the lower ceiling"),Footprint.Contains(0));
        const double Outside=Desired(Clear,170);
        TestEqual(TEXT("Outside the low footprint the original requested height is restored"),Outside,Offset.Z+170);
        TestTrue(TEXT("Now ascent occurs before continuing to the original target"),Outside-(Offset.Z+Clear.Z)>30.0);
        F.Level->SetSectorFloorZ(0,84);
        TestEqual(TEXT("Exact 60-unit source interval wins over native resting margin"),Desired(Local,10),Offset.Z+111);
        F.Level->SetSectorFloorZ(0,85);
        const double Cramped=Desired(Local,10);
        TestTrue(TEXT("A real insufficient interval is not clamped below its actual floor"),Cramped-Offset.Z-27.0>=85.0);
        TestTrue(TEXT("A real insufficient interval retains its source crush instead of invented clearance"),FMath::FloorToDouble(Cramped-Offset.Z-27.0)+60.0>144.0);
    }
    return true;
}
#endif
