#include "Misc/AutomationTest.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "NativeWadLevel.h"
#include "NativeWadPlayer.h"
#include "NativeWadRules.h"
#include "UObject/UnrealType.h"

namespace
{
    struct FClimbFixture
    {
        UWorld* World=nullptr;
        ANativeWadLevel* Level=nullptr;
        ANativeWadPlayer* Player=nullptr;
        explicit FClimbFixture(double LedgeHeight,double Ceiling=500.0,double StartX=-90.0)
        {
            World=UWorld::CreateWorld(EWorldType::Game,false);
            if(!World){return;}
            World->SetGameInstance(NewObject<UGameInstance>());
            World->URL=FURL(nullptr,TEXT("/Game/Maps/L531?WadClass=4?WadCreated=1?WadRuneRules=1?WadItems=?WadReady=-1"),TRAVEL_Absolute);
            Level=World->SpawnActor<ANativeWadLevel>();
            if(!Level){return;}
            Box({-500,0,-5},{500,500,5});
            Box({500,0,LedgeHeight*0.5-5},{500,500,LedgeHeight*0.5+5});
            Box({500,0,Ceiling+5},{500,500,5});
            Player=World->SpawnActor<ANativeWadPlayer>(FVector(StartX,0,ANativeWadPlayer::CapsuleHalfHeight+0.2),FRotator::ZeroRotator);
            auto* Controller=World->SpawnActor<APlayerController>();
            if(!Player||!Controller){return;}
            World->AddController(Controller);Controller->Possess(Player);Player->DispatchBeginPlay();
            Player->GetCharacterMovement()->bRunPhysicsWithNoController=true;
            for(int32 I=0;I<30;++I){Tick(false);}
        }
        ~FClimbFixture(){if(World){World->DestroyWorld(false);}}
        void Box(const FVector& Center,const FVector& Extent) const
        {
            auto* Component=NewObject<UBoxComponent>(Level);
            Component->SetupAttachment(Level->GetRootComponent());
            Component->SetBoxExtent(Extent);Component->SetCollisionProfileName(TEXT("BlockAll"));
            Component->SetWorldLocation(Center);Component->RegisterComponent();
        }
        bool Valid()const{return World&&Level&&Player;}
        bool SetAuthoredFloor(double FloorHeight,double CeilingHeight,double MinimumX=-1000,double MaximumX=1000) const
        {
            const auto* Property=FindFProperty<FArrayProperty>(ANativeWadLevel::StaticClass(),TEXT("Sectors"));
            if(!Property){return false;}
            auto& Sectors=*Property->ContainerPtrToValuePtr<TArray<FAAWadNativeSector>>(Level);
            auto& Sector=Sectors.AddDefaulted_GetRef();
            Sector.RepairedBoundaryPoints={{MinimumX,-500},{MaximumX,-500},{MaximumX,-500},{MaximumX,500},
                {MaximumX,500},{MinimumX,500},{MinimumX,500},{MinimumX,-500}};
            const auto Surface=[&](double Z)
            {
                auto* Component=NewObject<UStaticMeshComponent>(Level);
                Component->SetMobility(EComponentMobility::Movable);
                Component->SetupAttachment(Level->GetRootComponent());
                Component->SetRelativeLocation(FVector(0,0,Z));Component->RegisterComponent();return Component;
            };
            Sector.Floor=Surface(FloorHeight);Sector.Ceiling=Surface(CeilingHeight);
            return true;
        }
        double Feet()const{return Player->GetActorLocation().Z-Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();}
        void Tick(bool bForward=true) const
        {
            constexpr float Delta=1.0f/240.0f;
            Player->Tick(Delta);
            if(bForward){Player->AddMovementInput(FVector::ForwardVector,1.0f);}
            Player->GetCharacterMovement()->TickComponent(Delta,LEVELTICK_All,nullptr);
        }
        bool RunJump()
        {
            // Reflected test sectors need the same native topology cache as
            // imported maps. Initialize only after every sector has been added.
            if(!Level->GetSectors().IsEmpty())
            {Level->SetSectorFloorZ(0,float(Level->GetWalkingHeight(0)));}
            // Accelerate through normal movement input, then invoke the same
            // Priest Jump method bound to Space. No velocity/position injection.
            for(int32 I=0;I<480&&Player->GetActorLocation().X<-68.0;++I){Tick();}
            if(Player->GetActorLocation().X<-68.0){return false;}
            Player->Jump();
            for(int32 I=0;I<480;++I)
            {
                Tick();
                if(Player->GetActorLocation().X>35.0&&Player->GetCharacterMovement()->IsMovingOnGround()){return true;}
            }
            return false;
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalPriestAirborneClimb,"AAOriginal.WAD.Gameplay.PriestAirborneClimb",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)

bool FAAOriginalPriestAirborneClimb::RunTest(const FString& Parameters)
{
    for(const double Height:{72.0,56.0})
    {
        FClimbFixture Fixture(Height);
        if(!Fixture.Valid()||!Fixture.SetAuthoredFloor(0,500,-1000,0)
            ||!Fixture.SetAuthoredFloor(Height,500,0,1000)){return false;}
        TestEqual(TEXT("The real source Priest retains ordinary jump power"),Fixture.Player->GetWadJumpPower(),19200);
        TestEqual(TEXT("Grounded UE step height is unchanged"),Fixture.Player->GetCharacterMovement()->MaxStepHeight,44.0f);
        TestTrue(*FString::Printf(TEXT("Ordinary Priest jump plus source collision climb reaches the authored +%.0f ledge"),Height),Fixture.RunJump());
        TestEqual(TEXT("The test's old source sector has a valid initialized footprint"),Fixture.Level->FindWadSector({-20,0}),0);
        TestEqual(TEXT("The raised source sector has a distinct valid footprint"),Fixture.Level->FindWadSector({20,0}),1);
        TestEqual(TEXT("Its source walking floor matches the physical raised floor"),Fixture.Level->GetWalkingHeight(1),Height);
        TestTrue(TEXT("Success rests on the real raised collision floor"),FMath::Abs(Fixture.Feet()-Height)<3.0);
        TestEqual(TEXT("Climbing adds no jump status or stronger jump power"),Fixture.Player->GetWadJumpPower(),19200);
        TestEqual(TEXT("Source gravity remains unchanged"),Fixture.Player->GetCharacterMovement()->GetGravityZ(),-1225.0f);
    }
    {
        FClimbFixture TooHigh(100);
        if(!TooHigh.Valid()){return false;}
        TestFalse(TEXT("Jump apex plus48 climb cannot clear an out-of-reach100-unit ledge"),TooHigh.RunJump());
        TestTrue(TEXT("A blocked wall cannot become an accumulating air boost"),TooHigh.Feet()<45.0);
    }
    {
        FClimbFixture LowCeiling(72,125.0);
        if(!LowCeiling.Valid()){return false;}
        TestFalse(TEXT("A72 ledge with less than capsule-height headroom cannot be climbed through its ceiling"),LowCeiling.RunJump());
    }
    for(const double Ceiling:{128.0,132.0})
    {
        FClimbFixture SourceHeadroom(72,Ceiling);
        if(!SourceHeadroom.Valid()){return false;}
        TestFalse(*FString::Printf(TEXT("Source60-unit player height rejects ceiling%.0f even though the54-unit capsule fits"),Ceiling),SourceHeadroom.RunJump());
    }
    {
        FClimbFixture DoorRoof(72);
        if(!DoorRoof.Valid()||!DoorRoof.SetAuthoredFloor(0,500)){return false;}
        TestFalse(TEXT("A walkable same-level door or ceiling roof cannot impersonate the authored walking floor"),DoorRoof.RunJump());
        TestEqual(TEXT("Roof refusal uses a valid source-sector lookup, not missing test topology"),DoorRoof.Level->FindWadSector({20,0}),0);
        TestTrue(TEXT("Rejected roof climbing leaves the player below the fake floor"),DoorRoof.Feet()<45.0);
    }
    {
        FClimbFixture TooEarly(72,500,-11.0);
        if(!TooEarly.Valid()){return false;}
        TooEarly.Player->Jump();
        for(int32 I=0;I<6;++I){TooEarly.Tick();}
        TestTrue(TEXT("Before the jump earns the missing rise, the72-unit wall is still blocked"),TooEarly.Player->GetActorLocation().X<0&&TooEarly.Feet()<15.0);
        // Continue holding normal forward input against the wall. Falling
        // deflection may zero XY velocity; the pending input must still permit
        // the source climb once the original jump has earned the missing rise.
        bool bReached=false;
        for(int32 I=0;I<480;++I)
        {
            TooEarly.Tick();
            if(TooEarly.Player->GetActorLocation().X>35.0&&TooEarly.Player->GetCharacterMovement()->IsMovingOnGround())
            {bReached=true;break;}
        }
        TestTrue(TEXT("Holding forward and one real jump at the wall succeeds after enough earned rise"),bReached);
    }
    {
        FClimbFixture Grounded(72);
        if(!Grounded.Valid()){return false;}
        for(int32 I=0;I<480;++I){Grounded.Tick();}
        TestTrue(TEXT("Walking without a real jump cannot acquire the missing72-unit rise"),Grounded.Player->GetActorLocation().X<0&&Grounded.Feet()<3.0);
    }
    return true;
}
