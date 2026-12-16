#include "Misc/AutomationTest.h"
#include "../../AAOriginal/Private/NativeWadObjectSupport.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalFloorStackPush,"AAOriginal.WAD.Gameplay.FloorStackPush",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalFloorStackPush::RunTest(const FString&)
{
    using namespace NativeWadObjectSupport;
    const auto Entry=[](int32 Id,double X,double Bottom,int32 Height,uint16 Attributes,bool OnFloor)
    { FStackObject E;E.Object.Thing=Id;E.Object.XY={X,0};E.Object.Bottom=Bottom;E.Object.Height=Height;E.Object.Radius=5;E.Object.Attributes=Attributes;E.bOnFloor=OnFloor;return E; };
    TArray<FStackObject> Stack={Entry(0,0,0,20,0,true),Entry(1,0,20,10,0,false),Entry(2,0,30,5,1,false),Entry(3,20,20,10,0,false)};
    PushFloorStack(Stack,8.9);
    TestEqual(TEXT("Floor movement uses original signed integer height"),Stack[0].Object.Bottom,8.0);
    TestEqual(TEXT("Solid lower object pushes the next object"),Stack[1].Object.Bottom,28.0);
    TestEqual(TEXT("Recursive stack includes passable item above solid supports"),Stack[2].Object.Bottom,38.0);
    TestEqual(TEXT("Outside square footprint remains untouched"),Stack[3].Object.Bottom,20.0);
    PushFloorStack(Stack,2);
    TestEqual(TEXT("Lowering floor does not teleport a falling stack down"),Stack[0].Object.Bottom,8.0);
    TArray<FStackObject> Passable={Entry(0,0,0,20,1,true),Entry(1,0,20,10,0,false)};
    PushFloorStack(Passable,8);
    TestEqual(TEXT("Passable objects are raised by floors"),Passable[0].Object.Bottom,8.0);
    TestEqual(TEXT("Passable objects never recursively push another object"),Passable[1].Object.Bottom,20.0);
    TArray<FStackObject> Degenerate={Entry(0,0,0,0,0,true),Entry(1,0,0,20,0,true)};
    PushFloorStack(Degenerate,8);
    TestTrue(TEXT("Zero-height and initially intersecting input terminates finitely"),FMath::IsFinite(Degenerate[1].Object.Bottom));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalObjectSupportRules, "AAOriginal.WAD.Gameplay.ObjectSupportRules",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAAOriginalObjectSupportRules::RunTest(const FString& Parameters)
{
    using namespace NativeWadObjectSupport;
    // Authored L22 book123 and table15, using original BOOK/TABLE01 radii,
    // attributes and first-picture heights. Absolute floor choice is irrelevant.
    FObject Book{123, {-1666,2067}, 5, 0, 25, 67};
    TArray<FObject> Objects{{15, {-1652,2057}, 30, 0, 33, 0}};
    FResult Result=Resolve(Book,Objects,0,128);
    TestEqual(TEXT("The original ordinary-passable book stands on the table top"),Result.Floor,33.0);
    TestEqual(TEXT("Support identity is the authored table, not an arbitrary raise"),Result.SupportThing,15);
    Book.Attributes|=0x2000;
    TestEqual(TEXT("Fully passable objects do not use object support"),Resolve(Book,Objects,0,128).Floor,0.0);
    Book.Attributes=67;
    Objects[0].Attributes=1;
    TestEqual(TEXT("Passable objects cannot act as solid supports"),Resolve(Book,Objects,0,128).Floor,0.0);
    Objects[0].Attributes=0;
    Book.XY={-1617,2092}; // Exactly35 from the table on BOTH axes.
    TestEqual(TEXT("Source square overlap includes diagonal corners and the exact radius sum"),Resolve(Book,Objects,0,128).Floor,33.0);
    Book.XY.X+=0.01;
    TestEqual(TEXT("Outside either source square edge is not support"),Resolve(Book,Objects,0,128).Floor,0.0);
    Book.XY={-1666,2067};
    Objects[0].Bottom=25;
    TestEqual(TEXT("A support whose bottom equals the moving object's top is excluded"),Resolve(Book,Objects,0,128).Floor,0.0);
    TestEqual(TEXT("Initial sentinel placement permits that same higher support"),Resolve(Book,Objects,0,128,true).Floor,58.0);
    Book.Bottom=-32768;
    TestEqual(TEXT("The actual source initial Z sentinel naturally has the same behavior"),Resolve(Book,Objects,0,128).Floor,58.0);
    Book.Bottom=0;Objects[0].Bottom=0;
    TestEqual(TEXT("Exact ceiling contact fails the original strict headroom test"),Resolve(Book,Objects,0,58).Floor,0.0);
    TestEqual(TEXT("One source unit of headroom permits support"),Resolve(Book,Objects,0,59).Floor,33.0);
    Objects.Add({16,Book.XY,30,0,60,0});
    TestEqual(TEXT("A highest support failing headroom never falls back to a shorter support"),Resolve(Book,Objects,0,80).Floor,0.0);
    Objects[1].Height=33;
    TestEqual(TEXT("Equal-height support ties retain the first source-ordered object"),Resolve(Book,Objects,0,128).SupportThing,15);
    Book.Thing=15;
    TestEqual(TEXT("An object never supports itself"),Resolve(Book,TConstArrayView<FObject>(Objects.GetData(),1),0,128).Floor,0.0);
    Book.Thing=123;
    TestEqual(TEXT("A support below an already higher sector floor cannot lower that floor"),Resolve(Book,Objects,40,128).Floor,40.0);
    return true;
}

#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "Materials/Material.h"
#include "NativeWadEncounter.h"
#include "NativeWadLevel.h"
#include "NativeWadScenery.h"
#include "UObject/UnrealType.h"

namespace AAOriginalObjectSupportRuntimeTests
{
    struct FFixture
    {
        UWorld* World=nullptr;ANativeWadLevel* Level=nullptr;UStaticMesh* Plane=nullptr;
        UStaticMeshComponent* Floor=nullptr;UStaticMeshComponent* Ceiling=nullptr;
        explicit FFixture(double CeilingZ=128)
        {
            World=UWorld::CreateWorld(EWorldType::Game,false);if(!World){return;}
            Level=World->SpawnActor<ANativeWadLevel>();Plane=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane"));
            const auto* Property=FindFProperty<FArrayProperty>(ANativeWadLevel::StaticClass(),TEXT("Sectors"));
            if(!Level||!Property){return;}
            auto& S=Property->ContainerPtrToValuePtr<TArray<FAAWadNativeSector>>(Level)->AddDefaulted_GetRef();
            S.RepairedBoundaryPoints={{-500,-500},{500,-500},{500,-500},{500,500},{500,500},{-500,500},{-500,500},{-500,-500}};
            const auto Surface=[&](double Z)
            {auto* C=NewObject<UStaticMeshComponent>(Level);C->SetMobility(EComponentMobility::Movable);C->SetupAttachment(Level->GetRootComponent());C->RegisterComponent();C->SetRelativeLocation(FVector(0,0,Z));return C;};
            S.Floor=Floor=Surface(0);S.Ceiling=Ceiling=Surface(CeilingZ);
            // Repaired footprints are consumed only after native topology has
            // sized LinesBySector. Use the public normal surface API, as the
            // other synthetic level fixtures do, rather than bypassing lookup.
            Level->SetSectorFloorZ(0,0);
        }
        bool Valid() const
        {return World&&Level&&Plane&&Floor&&Ceiling&&Level->FindWadSector(FVector2D::ZeroVector)==0;}
        ~FFixture(){if(World){World->DestroyWorld(false);}}
        ANativeWadScenery* Scene(int32 Thing,FVector2D XY,int32 Radius,int32 Height,uint16 Attributes=0)
        {
            FWadSceneryDefinition D;D.Radius=Radius;D.SourceAttributes=Attributes;D.bPassable=(Attributes&0x2001)!=0;
            D.Frames.AddDefaulted_GetRef().Views.Add({UMaterial::GetDefaultMaterial(MD_Surface),{40,Height},false});
            auto* Actor=World->SpawnActor<ANativeWadScenery>(FVector(XY,0),FRotator::ZeroRotator);
            Actor->Configure(*Level,Plane,D,0,Thing);return Actor;
        }
        ANativeWadPickup* Book(ANativeWadScenery* Scene=nullptr)
        {
            auto* Actor=World->SpawnActor<ANativeWadPickup>(FVector(0,0,12.5),FRotator::ZeroRotator);
            Actor->ConfigureAuthored(Plane,UMaterial::GetDefaultMaterial(MD_Surface),957,0,{13,25},5,true,Scene);
            return Actor;
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalObjectSupportRuntime,"AAOriginal.WAD.Gameplay.ObjectSupportRuntime",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalObjectSupportRuntime::RunTest(const FString& Parameters)
{
    using namespace AAOriginalObjectSupportRuntimeTests;
    FFixture F;if(!TestTrue(TEXT("Synthetic native sector resolves the source fixture XY"),F.Valid())){return false;}
    auto* Table=F.Scene(15,{14,-10},30,33);auto* BookScene=F.Scene(123,{0,0},5,25,67);auto* Book=F.Book(BookScene);
    InitializeWadPickupSupports(*F.World);
    if(!TestTrue(TEXT("Normal generic cache actually initializes the authored pickup"),Book->HasSourceSupportCache())){return false;}
    TestEqual(TEXT("Normal generic cache links authored book to table"),Book->GetSupportThingId(),15);
    TestEqual(TEXT("Book source feet are tabletop33"),BookScene->GetActorLocation().Z,33.0);
    TestEqual(TEXT("Pickup proxy matches source25px sprite center"),Book->GetActorLocation().Z,45.5);
    F.Floor->SetRelativeLocation(FVector(0,0,10));Table->Tick(0);Book->UpdateSourceSupport();
    TestEqual(TEXT("Dynamic table follows real moving surface"),Table->GetActorLocation().Z,10.0);
    TestEqual(TEXT("Cached source relationship follows dynamic top without rescan"),Book->GetActorLocation().Z,55.5);
    for(int32 I=0;I<4;++I){Book->UpdateSourceSupport();BookScene->Tick(0);}
    TestEqual(TEXT("Repeated sprite/proxy updates never double add support"),Book->GetActorLocation().Z,55.5);
    BookScene->AddActorWorldOffset(FVector(0,0,4));Book->UpdateSourceSupport();
    TestEqual(TEXT("Explicit linked sprite edit retained"),BookScene->GetActorLocation().Z,47.0);
    TestEqual(TEXT("Linked proxy remains aligned after external edit"),Book->GetActorLocation().Z,59.5);
    Table->SetActorHiddenInGame(true);Book->UpdateSourceSupport();
    TestEqual(TEXT("Unavailable support is not used"),Book->GetSupportThingId(),INDEX_NONE);
    TestEqual(TEXT("Removal falls to floor retaining explicit edit"),Book->GetActorLocation().Z,26.5);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalFloorStackRuntime,"AAOriginal.WAD.Gameplay.FloorStackRuntime",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalFloorStackRuntime::RunTest(const FString&)
{
    using namespace AAOriginalObjectSupportRuntimeTests;
    FFixture F;if(!F.Valid()) { return false; }
    auto* Lower=F.Scene(10,{0,0},10,20);
    auto* Upper=F.Scene(11,{0,0},10,10);Upper->SetSourceBottom(20);
    auto* Item=F.Scene(12,{0,0},5,5,1);Item->SetSourceBottom(30);
    F.Level->SetSectorFloorZ(0,8);
    TestEqual(TEXT("Actual floor movement raises the solid lower prop"),Lower->GetActorLocation().Z,8.0);
    TestEqual(TEXT("Normal sector API recursively raises the upper solid prop"),Upper->GetActorLocation().Z,28.0);
    TestEqual(TEXT("A passable top item rides the physical support chain"),Item->GetActorLocation().Z,38.0);
    for(int32 I=0;I<3;++I){Lower->Tick(0);Upper->Tick(0);Item->Tick(0);}
    TestEqual(TEXT("Following mount ticks never double-add moving floor displacement"),Upper->GetActorLocation().Z,28.0);
    TestEqual(TEXT("Support top includes the displaced stack height"),Upper->GetSourceSupportTop(),38.0);
    F.Level->SetSectorFloorZ(0,12);
    TestEqual(TEXT("A second floor motion preserves the stack's geometry"),Item->GetActorLocation().Z,42.0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalCrushedFloorClamp,"AAOriginal.WAD.Gameplay.CrushedFloorClamp",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalCrushedFloorClamp::RunTest(const FString&)
{
    using namespace AAOriginalObjectSupportRuntimeTests;
    FFixture F(30);if(!F.Valid()) { return false; }
    auto* Crushed=F.Scene(1,{0,0},10,40);
    F.Level->SetSectorFloorZ(0,10);
    FVector2D Heights;F.Level->GetSectorSurfaceHeights(0,Heights);
    TestEqual(TEXT("MAP.C stops a floor at an already-crushed object's source bottom"),Heights.X,0.0);
    Crushed->Destroy();F.Level->SetSectorFloorZ(0,10);F.Level->GetSectorSurfaceHeights(0,Heights);
    TestEqual(TEXT("Removing the crushed object permits the requested rise"),Heights.X,10.0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalObjectSupportRuntimeStrict,"AAOriginal.WAD.Gameplay.ObjectSupportRuntimeStrict",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalObjectSupportRuntimeStrict::RunTest(const FString& Parameters)
{
    using namespace AAOriginalObjectSupportRuntimeTests;
    {
        FFixture F(58);if(!TestTrue(TEXT("Strict ceiling sector lookup initialized"),F.Valid())){return false;}auto* Table=F.Scene(15,{14,-10},30,33);auto* Scene=F.Scene(123,{0,0},5,25,67);auto* Book=F.Book(Scene);
        InitializeWadPickupSupports(*F.World);
        if(!TestTrue(TEXT("Headroom fixture ran actual support initialization"),Book->HasSourceSupportCache())){return false;}
        TestEqual(TEXT("Exact ceiling contact rejects original source support"),Book->GetSupportThingId(),INDEX_NONE);
        TestEqual(TEXT("Rejected support changes neither proxy nor sprite"),Book->GetActorLocation().Z,12.5);
    }
    {
        FFixture F(256);if(!TestTrue(TEXT("Raised/ignore-gravity sector lookup initialized"),F.Valid())){return false;}auto* Table=F.Scene(15,{14,-10},30,33);Table->SetActorLocation(FVector(14,-10,30));Table->Tick(0);
        auto* Scene=F.Scene(123,{0,0},5,25,67);auto* Book=F.Book(Scene);InitializeWadPickupSupports(*F.World);
        if(!TestTrue(TEXT("Sentinel fixture ran actual support initialization"),Book->HasSourceSupportCache())){return false;}
        TestEqual(TEXT("Initial sentinel permits higher support at setup"),Book->GetActorLocation().Z,75.5);
        Table->SetActorLocation(FVector(14,-10,100));Table->Tick(0);Book->UpdateSourceSupport();
        TestEqual(TEXT("Later live bottom excludes a newly overhead support"),Book->GetSupportThingId(),INDEX_NONE);
    }
    {
        FFixture F;if(!TestTrue(TEXT("Standalone attached sector lookup initialized"),F.Valid())){return false;}auto* Table=F.Scene(15,{14,-10},30,33);auto* Book=F.Book();
        if(!TestTrue(TEXT("Fixture uses normal actual floor attachment"),Book->AttachToComponent(F.Floor,FAttachmentTransformRules::KeepWorldTransform))){return false;}
        InitializeWadPickupSupports(*F.World);
        if(!TestTrue(TEXT("Attached fixture ran actual support initialization"),Book->HasSourceSupportCache())){return false;}
        Book->AddActorWorldOffset(FVector(0,0,3));Book->UpdateSourceSupport();
        TestEqual(TEXT("Standalone attached proxy edit remains additive"),Book->GetActorLocation().Z,48.5);
        F.Floor->SetRelativeLocation(FVector(0,0,10));Table->Tick(0);Book->UpdateSourceSupport();
        TestEqual(TEXT("Moving attachment not counted as another explicit edit"),Book->GetActorLocation().Z,58.5);
    }
    {
        FFixture F(256);if(!TestTrue(TEXT("Raised/ignore-gravity sector lookup initialized"),F.Valid())){return false;}auto* Table=F.Scene(15,{14,-10},30,33);auto* Scene=F.Scene(123,{0,0},5,25,67);
        auto Definition=Scene->GetSceneryDefinition();Definition.SourceMoveAttributes=8;
        Scene->Configure(*F.Level,F.Plane,Definition,0,123);auto* Book=F.Book(Scene);
        InitializeWadPickupSupports(*F.World);
        if(!TestTrue(TEXT("Ignore-gravity fixture ran actual support initialization"),Book->HasSourceSupportCache())){return false;}
        TestEqual(TEXT("Ignore-gravity fixture starts at the real support top"),Book->GetActorLocation().Z,45.5);
        F.Floor->SetRelativeLocation(FVector(0,0,-10));Table->Tick(0);Scene->Tick(0);Book->UpdateSourceSupport();
        TestEqual(TEXT("Ignore gravity retains synchronized height even if scenery ticks first"),Book->GetActorLocation().Z,45.5);
        TestEqual(TEXT("Ignore-gravity sprite stays aligned with proxy"),Scene->GetActorLocation().Z,33.0);
    }
    return true;
}
