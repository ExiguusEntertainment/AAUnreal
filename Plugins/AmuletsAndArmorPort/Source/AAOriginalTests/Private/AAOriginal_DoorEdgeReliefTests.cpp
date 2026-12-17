#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NativeWadLevel.h"
#include "NativeWadPlayer.h"
#include "NativeWadScript.h"
#include "UObject/UnrealType.h"

namespace
{
    struct FDoorEdgeWorld
    {
        UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);ANativeWadLevel* Level=nullptr;ANativeWadPlayer* Player=nullptr;
        UBoxComponent* Barrier=nullptr;
        FDoorEdgeWorld()
        {
            if(!World){return;}World->SetGameInstance(NewObject<UGameInstance>());
            World->URL=FURL(nullptr,TEXT("/Game/Maps/L30?WadCreated=1?WadClass=8?WadHealth=10000?WadMaxHealth=10000?WadItems=?WadWorn=-1,-1,-1,-1,-1,-1?WadFood=0?WadWater=0"),TRAVEL_Absolute);
            Level=World->SpawnActor<ANativeWadLevel>();if(!Level){return;}
            auto* Property=FindFProperty<FArrayProperty>(ANativeWadLevel::StaticClass(),TEXT("Sectors"));
            auto& Sectors=*Property->ContainerPtrToValuePtr<TArray<FAAWadNativeSector>>(Level);
            // Actual source166 rectangle is [-40,56]x[1032,1048], floor0,
            // ceiling0 when closed. Adjacent corridor spans both sides.
            for(int32 I=0;I<3;++I)
            {
                auto& Sector=Sectors.AddDefaulted_GetRef();const double Low=I==0?1032:I==1?1048:700,High=I==0?1048:I==1?1200:1032;
                Sector.RepairedBoundaryPoints={{-40,Low},{56,Low},{56,Low},{56,High},{56,High},{-40,High},{-40,High},{-40,Low}};
                for(auto* Slot:{&Sector.Floor,&Sector.Ceiling})
                {
                    auto* Component=NewObject<UStaticMeshComponent>(Level);Component->SetMobility(EComponentMobility::Movable);
                    Component->SetupAttachment(Level->GetRootComponent());Component->RegisterComponent();*Slot=Component;
                }
                Sector.Ceiling->SetRelativeLocation(FVector(0,0,I==0?0:140));
            }
            auto* Ground=NewObject<UBoxComponent>(Level);Ground->SetupAttachment(Sectors[1].Floor);Ground->SetBoxExtent(FVector(80,250,5));
            Ground->SetRelativeLocation(FVector(8,950,-5));Ground->SetCollisionProfileName(TEXT("BlockAll"));Ground->RegisterComponent();
            Barrier=NewObject<UBoxComponent>(Level);Barrier->SetupAttachment(Sectors[0].Ceiling);Barrier->SetBoxExtent(FVector(48,8,70));
            Barrier->SetRelativeLocation(FVector(8,1040,70));Barrier->SetCollisionProfileName(TEXT("BlockAll"));Barrier->RegisterComponent();
            Level->SetSectorFloorZ(0,0);
            FActorSpawnParameters Spawn;Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            Player=World->SpawnActor<ANativeWadPlayer>(FVector(7.931,1080,28.849),FRotator::ZeroRotator,Spawn);
            if(Player){Player->DispatchBeginPlay();auto* Movement=Player->GetCharacterMovement();Movement->bRunPhysicsWithNoController=true;Movement->Activate(true);Movement->SetMovementMode(MOVE_Walking);}
        }
        ~FDoorEdgeWorld(){if(World){World->DestroyWorld(false);}}
        bool Valid() const {return World&&Level&&Player&&Barrier;}
        void Slide(bool Ceiling,int32 Target,bool Nice=true,int32 Sector=0)
        {
            auto* Property=FindFProperty<FArrayProperty>(ANativeWadLevel::StaticClass(),TEXT("ImportedActivities"));
            auto& Activities=*Property->ContainerPtrToValuePtr<TArray<FWadScriptActivity>>(Level);Activities.Reset();
            auto& Activity=Activities.AddDefaulted_GetRef();Activity.Id=77;auto& Command=Activity.Commands.AddDefaulted_GetRef();
            Command.Operation=Ceiling?EWadScriptOperation::SlideCeiling:EWadScriptOperation::SlideFloor;
            Command.Target=Sector;Command.Value=Target;Command.Ticks=50;Command.bPauseOnCrush=Nice;Level->RunWadActivity(77,Player);
        }
        void Move(float Delta)
        {
            World->DeltaTimeSeconds=Delta;World->TimeSeconds+=Delta;Level->Tick(Delta);
            Player->AddMovementInput(FVector(0,-1,0),1,true);Player->GetCharacterMovement()->TickComponent(Delta,LEVELTICK_All,nullptr);
            Player->AdvanceWadCrushDamage(*Level,Delta);
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalDoorEdgeRelief,"AAOriginal.WAD.Gameplay.DoorEdgeReliefPhysics",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalDoorEdgeRelief::RunTest(const FString&)
{
    FDoorEdgeWorld F;if(!TestTrue(TEXT("Actual capsule, floor and moving door collider exist"),F.Valid())){return false;}
    F.Player->SetActorLocation(FVector(7.931,1057.205,28.849));
    TArray<int32> Footprint;F.Level->GetOverlappingWadSectors(F.Player->GetActorLocation(),10,Footprint);
    TestTrue(TEXT("Exact recorded contact pose overlaps the source166 footprint by0.795 units"),Footprint.Contains(0));
    TestEqual(TEXT("Contact center remains in the adjacent corridor, outside the sealed doorway"),F.Level->FindWadSector(FVector2D(7.931,1057.205)),1);
    const int32 HP=F.Player->GetHealth();F.Player->AdvanceWadCrushDamage(*F.Level,1.0);
    TestEqual(TEXT("Exterior sealed wall contact is not overhead crushing"),F.Player->GetHealth(),HP);
    F.Player->SetActorLocation(FVector(7.931,1040,28.849));
    TestTrue(TEXT("A genuinely occupied sealed doorway still identifies crushing"),F.Level->IsWadCharacterCrushed(*F.Player));
    // Start a separate physical attempt outside the barrier. No pose changes
    // occur during either closed-door pressure or the subsequent opening.
    F.Player->SetActorLocation(FVector(7.931,1080,28.849));F.Player->GetCharacterMovement()->StopMovementImmediately();
    uint64 Counter=GFrameCounter;
    for(int32 I=0;I<120;++I){TGuardValue<uint64> Frame(GFrameCounter,++Counter);F.Move(1.0f/120.0f);}
    TestTrue(TEXT("Ordinary forward input cannot pass through the actual closed door"),F.Player->GetActorLocation().Y>1048);
    TestEqual(TEXT("Pressing against the physical closed door retains health"),F.Player->GetHealth(),HP);
    F.Slide(true,120);
    for(int32 I=0;I<240&&F.Player->GetActorLocation().Y>=1000;++I){TGuardValue<uint64> Frame(GFrameCounter,++Counter);F.Move(1.0f/120.0f);}
    TestTrue(TEXT("A nice opening creates space instead of deadlocking on exterior contact"),F.Player->GetActorLocation().Y<1032);
    TestEqual(TEXT("Relief motion adds no crush injury while ordinary input crosses"),F.Player->GetHealth(),HP);
    FVector2D Heights;F.Level->GetSectorSurfaceHeights(0,Heights);
    TestTrue(TEXT("The original opening advanced through actual capsule clearance"),Heights.Y>=60);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalDoorReliefOtherCrush,"AAOriginal.WAD.Gameplay.ReliefDoesNotHideOtherCrush",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalDoorReliefOtherCrush::RunTest(const FString&)
{
    FDoorEdgeWorld F;if(!F.Valid()){return false;}
    F.Player->GetCharacterMovement()->DisableMovement();F.Player->SetActorLocation(FVector(7.931,1049,28.849));
    F.Level->SetSectorCeilingZ(0,20);F.Slide(true,120);
    TestFalse(TEXT("Opening alone is relief even while source-height headroom is recovering"),F.Level->IsWadCharacterCrushed(*F.Player));
    F.Level->SetSectorCeilingZ(1,59);
    TestTrue(TEXT("An independent nonsealed low ceiling still compresses the same footprint"),F.Level->IsWadCharacterCrushed(*F.Player));
    const int32 HP=F.Player->GetHealth();F.Player->AdvanceWadCrushDamage(*F.Level,1.0/70.0);
    TestEqual(TEXT("Another sector's crusher still applies exact source damage during relief"),F.Player->GetHealth(),HP-30);
    return true;
}
