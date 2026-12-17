#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Components/StaticMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "Engine/Level.h"
#include "Engine/GameInstance.h"
#include "Engine/Engine.h"
#include "Components/BoxComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NativeWadEncounter.h"
#include "NativeWadLevel.h"
#include "../../AAOriginal/Private/NativeWadForces.h"
#include "UObject/UnrealType.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalSourceCreatureLedge,"AAOriginal.WAD.Combat.SourceCreatureLedge",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalSourceCreatureLedge::RunTest(const FString&)
{
    TArray<uint8> OriginalPicture;
    if(!TestTrue(TEXT("Read original Elymas stance zero frame zero CPC"),FFileHelper::LoadFileToArray(OriginalPicture,*(FPaths::ProjectDir()/TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Resources/ArtFinal/OBJS/WIZEVL/WIZEVL8.CPC"))))) { return false; }
    if(OriginalPicture.Num()<4) { return false; }
    const int32 SourceHeight=int32(OriginalPicture[0])+256*OriginalPicture[1];
    TestEqual(TEXT("Independent source picture height used by ObjTypeGetHeight"),SourceHeight,71);
    auto* SavedWorld=LoadObject<UWorld>(nullptr,TEXT("/Game/Maps/L44.L44"));
    if(!TestNotNull(TEXT("Read original saved L44 asset without writing it"),SavedWorld)||!SavedWorld->PersistentLevel) { return false; }
    bool FoundSaved=false;
    for(const auto& Actor:SavedWorld->PersistentLevel->Actors)
    { if(auto* Boss=Cast<ANativeWadGuardian>(Actor.Get());Boss&&Boss->GetEncounterName()==TEXT("Elymas"))
      { FoundSaved=true;TestEqual(TEXT("Actual serialized boss profile height matches independent CPC"),Boss->GetEncounterProfile().SpriteSize.Y,double(SourceHeight)); } }
    if(!TestTrue(TEXT("Saved level contains actual Elymas actor"),FoundSaved)) { return false; }
    for(bool Legacy:{false,true})
    {
        auto* Instance=NewObject<UGameInstance>(GEngine);Instance->InitializeStandalone();
        UWorld* World=Instance->GetWorld();if(!World) { return false; }
#if UE_SUPPORT_FOR_ACTOR_TICK_DISABLE
        World->EnableActorTickAndUserCallbacks(true);
#endif
        auto* Level=World->SpawnActor<ANativeWadLevel>(FVector(1000,2000,300),FRotator::ZeroRotator);
        auto* Prop=FindFProperty<FArrayProperty>(ANativeWadLevel::StaticClass(),TEXT("Sectors"));
        auto& Sectors=*Prop->ContainerPtrToValuePtr<TArray<FAAWadNativeSector>>(Level);
        for(int32 I=0;I<2;++I)
        {
            auto& S=Sectors.AddDefaulted_GetRef();double Left=I?50:-100,Right=I?200:50;
            S.RepairedBoundaryPoints={{Left,-100},{Right,-100},{Right,-100},{Right,100},{Right,100},{Left,100},{Left,100},{Left,-100}};
            S.Floor=NewObject<UStaticMeshComponent>(Level);S.Ceiling=NewObject<UStaticMeshComponent>(Level);
            for(auto* Mesh:{S.Floor.Get(),S.Ceiling.Get()}) { Mesh->SetupAttachment(Level->GetRootComponent());Mesh->RegisterComponent(); }
            S.Floor->SetRelativeLocation(FVector(0,0,I?0:500));S.Ceiling->SetRelativeLocation(FVector(0,0,1000));
        }
        Level->SetSectorFloorZ(0,500); // Real height path initializes topology before footprint queries.
        World->InitializeActorsForPlay(World->URL);
        TestTrue(TEXT("Standalone world permits actual reflected movement callbacks"),World->AreActorsInitialized());
        auto* Enemy=World->SpawnActor<ANativeWadGuardian>();FWadEncounterProfile Profile;
        Profile.Name=TEXT("Elymas");Profile.SourceType=Legacy?0:50158;Profile.SpriteSize={40,double(SourceHeight)};Profile.CollisionHalfHeight=SourceHeight*.5;Profile.CollisionRadius=10;
        Enemy->Configure(nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,Profile);Enemy->DispatchBeginPlay();
        TestTrue(TEXT("Fixture executes normal actor BeginPlay"),Enemy->HasActorBegunPlay());
        TestTrue(TEXT("Production BeginPlay binds source ground movement callback"),Enemy->OnCharacterMovementUpdated.IsAlreadyBound(Enemy,&ANativeWadGuardian::CheckSourceGroundMovement));
        AddInfo(FString::Printf(TEXT("Ledge BeginPlay begun %d callback bound %d"),Enemy->HasActorBegunPlay(),Enemy->OnCharacterMovementUpdated.IsBound()));
        const FVector From(1000,2000,800+SourceHeight*.5),To(1045,2000,800+SourceHeight*.5);Enemy->SetActorLocation(From);
        TestFalse(TEXT("Entire source square footprint rejects new excessive drop"),Enemy->CanTakeSourceGroundStep(From,To));
        TestFalse(TEXT("Standing twenty units above sector floor on a solid stack does not bypass source ledge rule"),Enemy->CanTakeSourceGroundStep(From+FVector(0,0,20),To+FVector(0,0,20)));
        TestTrue(TEXT("Walking within high platform remains allowed"),Enemy->CanTakeSourceGroundStep(From,From+FVector(20,0,0)));
        Enemy->SetActorLocation(To);Enemy->OnCharacterMovementUpdated.Broadcast(.016f,From,FVector(70,0,0));
        TestEqual(TEXT("Existing movement component callback rolls actual actor back"),Enemy->GetActorLocation(),From);
        TestTrue(TEXT("Already spanning drop retains original escape exception"),Enemy->CanTakeSourceGroundStep(To,To+FVector(30,0,0)));
        Enemy->SetActorLocation(To);Enemy->OnCharacterMovementUpdated.Broadcast(.016f,From,FVector(0,0,100));
        TestEqual(TEXT("External vertical air movement is not rewound as walking"),Enemy->GetActorLocation(),To);
        Sectors[0].bLava=true;
        TestFalse(TEXT("Source escape still refuses a destination footprint touching forbidden lava"),Enemy->CanTakeSourceGroundStep(From,To));
        TestTrue(TEXT("Existing unsuitable lava permits complete escape onto allowed dry ground despite the drop"),Enemy->CanTakeSourceGroundStep(From,To+FVector(30,0,0)));
        Sectors[0].bLava=false;
        Level->SetSectorFloorZ(1,429);
        TestFalse(TEXT("Exact source object-height drop is rejected by <= boundary"),Enemy->CanTakeSourceGroundStep(From,To));
        Level->SetSectorFloorZ(1,430);
        TestTrue(TEXT("One source unit shorter than object height permits step"),Enemy->CanTakeSourceGroundStep(From,To));
        // A small cutout touches only the source square's diagonal corner.
        auto& Cutout=Sectors.AddDefaulted_GetRef();
        Cutout.RepairedBoundaryPoints={{38,38},{40,38},{40,38},{40,40},{40,40},{38,40},{38,40},{38,38}};
        Cutout.Floor=NewObject<UStaticMeshComponent>(Level);Cutout.Ceiling=NewObject<UStaticMeshComponent>(Level);
        for(auto* Mesh:{Cutout.Floor.Get(),Cutout.Ceiling.Get()}) { Mesh->SetupAttachment(Level->GetRootComponent());Mesh->RegisterComponent(); }
        Cutout.Ceiling->SetRelativeLocation(FVector(0,0,1000));
        TestFalse(TEXT("Diagonal-only cutout overlap rejects step that circular radius would miss"),Enemy->CanTakeSourceGroundStep(From,FVector(1030,2030,From.Z)));
        Level->SetSectorFloorZ(1,460);
        TestTrue(TEXT("A drop shorter than original object height is permitted"),Enemy->CanTakeSourceGroundStep(From,To));
        Profile.SourceType=1003;Profile.bCanFly=true;Enemy->Configure(nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,Profile);
        Level->SetSectorFloorZ(1,0);TestTrue(TEXT("True source flight remains unconstrained by ground ledge rule"),Enemy->CanTakeSourceGroundStep(From,To));
        Profile.SourceType=Legacy?0:50158;Profile.Name=TEXT("Elymas");Profile.bCanFly=false;
        Enemy->Configure(nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,Profile);
        Enemy->SetActorLocation(From);Enemy->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
        auto* GroundActor=World->SpawnActor<AActor>();auto* Ground=NewObject<UBoxComponent>(GroundActor);GroundActor->SetRootComponent(Ground);
        Ground->SetBoxExtent(FVector(75,100,10));Ground->SetCollisionProfileName(TEXT("BlockAll"));Ground->RegisterComponent();GroundActor->SetActorLocation(FVector(975,2000,790));
        auto* Movement=Enemy->GetCharacterMovement();Movement->Activate(true);Movement->SetMovementMode(MOVE_Walking);
        for(int32 Frame=0;Frame<40;++Frame)
        {
            Enemy->AddMovementInput(FVector::ForwardVector,1,true);
            World->DeltaTimeSeconds=.025f;World->TimeSeconds+=.025f;
            Movement->TickComponent(.025f,LEVELTICK_All,nullptr);
        }
        AddInfo(FString::Printf(TEXT("Ledge real movement legacy %d final %s velocity %s mode %d halfheight %.2f sourceHeight %.2f noController %d"),Legacy,*Enemy->GetActorLocation().ToString(),*Movement->Velocity.ToString(),int32(Movement->MovementMode),Enemy->GetCapsuleComponent()->GetScaledCapsuleHalfHeight(),Enemy->GetEncounterProfile().SpriteSize.Y,Movement->bRunPhysicsWithNoController));
        TestTrue(TEXT("Real native walking component approaches the edge"),Enemy->GetActorLocation().X>From.X+1);
        TestTrue(TEXT("Real component tick and delegate prevent first step into deep pit"),Enemy->GetActorLocation().X<=1040.01&&Enemy->GetActorLocation().Z>=From.Z-3);
        for(bool Launch:{false,true})
        {
            Enemy->RestoreEncounterHealth(Profile.MaxHealth);Movement->StopMovementImmediately();Movement->ClearAccumulatedForces();
            Enemy->SetActorLocation(From+FVector(35,0,0));Movement->SetMovementMode(MOVE_Walking);
            if(Launch) { Enemy->LaunchCharacter(FVector(400,0,0),true,true); }
            else { NativeWadForces::AddImpulse(*Enemy,FVector(400,0,0),true); }
            TestTrue(TEXT("Horizontal external force has explicit bounded provenance"),Enemy->HasSourceExternalGroundMotion());
            for(int32 Frame=0;Frame<3;++Frame)
            { World->DeltaTimeSeconds=.025f;World->TimeSeconds+=.025f;Movement->TickComponent(.025f,LEVELTICK_All,nullptr); }
            TestTrue(Launch?TEXT("Real horizontal launch crosses ledge without voluntary-step rewind"):TEXT("Real source Push impulse crosses ledge without voluntary-step rewind"),Enemy->GetActorLocation().X>1040.0);
            // Keep ordinary AI movement active while the provenance window expires.
            Enemy->SetActorLocation(From);Movement->StopMovementImmediately();Movement->ClearAccumulatedForces();Movement->SetMovementMode(MOVE_Walking);
            for(int32 Frame=0;Frame<80;++Frame)
            { Enemy->AddMovementInput(FVector::ForwardVector,1,true);World->DeltaTimeSeconds=.025f;World->TimeSeconds+=.025f;Movement->TickComponent(.025f,LEVELTICK_All,nullptr); }
            TestFalse(TEXT("Continued AI walking cannot retain external ledge immunity indefinitely"),Enemy->HasSourceExternalGroundMotion());
            TestTrue(TEXT("Normal walking ledge protection returns after force contribution expires"),Enemy->GetActorLocation().X<=1040.01);
        }
        NativeWadForces::AddImpulse(*Enemy,FVector(400,0,0),true);Enemy->ResetForGenerator();
        TestFalse(TEXT("Generator reuse clears stale external force provenance"),Enemy->HasSourceExternalGroundMotion());
        NativeWadForces::AddImpulse(*Enemy,FVector(400,0,0),true);Enemy->RestoreEncounterHealth(Profile.MaxHealth);
        TestFalse(TEXT("Checkpoint restoration clears unsaved external momentum provenance"),Enemy->HasSourceExternalGroundMotion());
        Instance->Shutdown();GEngine->DestroyWorldContext(World);World->DestroyWorld(false);
    }
    return true;
}
