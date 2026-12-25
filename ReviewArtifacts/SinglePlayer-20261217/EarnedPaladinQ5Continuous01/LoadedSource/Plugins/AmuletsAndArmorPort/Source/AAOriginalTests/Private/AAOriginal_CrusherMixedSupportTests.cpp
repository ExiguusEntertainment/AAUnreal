#include "Misc/AutomationTest.h"
#include "Components/StaticMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NativeWadEncounter.h"
#include "NativeWadLevel.h"
#include "NativeWadScenery.h"
#include "NativeWadScript.h"
#include "UObject/UnrealType.h"
#include "../../AAOriginal/Private/NativeWadCheckpoint.h"

namespace
{
struct FMixedWorld
{
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);ANativeWadLevel* Level=nullptr;
    FMixedWorld(double Ceiling=128)
    {
        if(!World){return;}World->SetGameInstance(NewObject<UGameInstance>());Level=World->SpawnActor<ANativeWadLevel>();if(!Level){return;}
        auto* Property=FindFProperty<FArrayProperty>(ANativeWadLevel::StaticClass(),TEXT("Sectors"));
        auto& S=Property->ContainerPtrToValuePtr<TArray<FAAWadNativeSector>>(Level)->AddDefaulted_GetRef();
        S.RepairedBoundaryPoints={{-300,-200},{300,-200},{300,-200},{300,200},{300,200},{-300,200},{-300,200},{-300,-200}};
        S.Floor=NewObject<UStaticMeshComponent>(Level);S.Ceiling=NewObject<UStaticMeshComponent>(Level);
        for(auto* Component:{S.Floor.Get(),S.Ceiling.Get()}){Component->SetupAttachment(Level->GetRootComponent());Component->RegisterComponent();}
        S.Ceiling->SetRelativeLocation(FVector(0,0,Ceiling));Level->SetSectorFloorZ(0,0);
    }
    ~FMixedWorld(){if(World){World->DestroyWorld(false);}}
    ANativeWadScenery* Scene(int32 Id,double X,double Bottom,int32 Height,bool Passable,bool Hanging=false)
    {
        auto* Actor=World->SpawnActor<ANativeWadScenery>(FVector(X,0,0),FRotator::ZeroRotator);if(!Actor){return nullptr;}
        FWadSceneryDefinition D;D.Radius=10;D.bPassable=Passable;D.SourceAttributes=Passable?1:0;D.bHanging=Hanging;
        if(Hanging){D.SourceMoveAttributes=0x0200;}D.Frames.AddDefaulted_GetRef().Views.AddDefaulted_GetRef().Size={20,Height};
        Actor->Configure(*Level,nullptr,D,0,Id,false,100+Id);Actor->SetSourceBottom(Bottom);return Actor;
    }
    ANativeWadGuardian* NPC(double X,double Bottom,int32 Height,int32 Half,int32 Regen=0)
    {
        auto* Actor=World->SpawnActor<ANativeWadGuardian>(FVector(X,0,Bottom+Half),FRotator::ZeroRotator);if(!Actor){return nullptr;}
        FWadEncounterProfile P;P.Name=TEXT("Declared crusher/support fixture");P.MaxHealth=1000;P.RegenPerUpdate=Regen;P.UpdateTicks=7;
        P.RetreatHealth=0;P.CollisionRadius=10;P.CollisionHalfHeight=Half;P.SpriteSize={20,double(Height)};
        Actor->Configure(nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,P);
        // Normal actor startup initializes live Health from the configured profile.
        Actor->DispatchBeginPlay();Actor->GetCharacterMovement()->DisableMovement();return Actor;
    }
    void Slide(bool Nice,bool Ceiling,int32 Target)
    {
        auto* Property=FindFProperty<FArrayProperty>(ANativeWadLevel::StaticClass(),TEXT("ImportedActivities"));
        auto& Activities=*Property->ContainerPtrToValuePtr<TArray<FWadScriptActivity>>(Level);Activities.Reset();
        auto& A=Activities.AddDefaulted_GetRef();A.Id=88;auto& C=A.Commands.AddDefaulted_GetRef();
        C.Operation=Ceiling?EWadScriptOperation::SlideCeiling:EWadScriptOperation::SlideFloor;
        C.Target=0;C.Value=Target;C.Ticks=70;C.bPauseOnCrush=Nice;Level->RunWadActivity(88,nullptr);
    }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalMixedFloorStack,"AAOriginal.WAD.Gameplay.MixedActorRisingFloorSupport",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalMixedFloorStack::RunTest(const FString&)
{
    FMixedWorld F;if(!F.World||!F.Level){return false;}
    auto* Solid=F.Scene(1,0,0,20,false);auto* NPC=F.NPC(0,20,50,25);auto* Item=F.Scene(2,0,70,10,true);
    auto* Hanging=F.Scene(3,-150,118,10,true,true);
    auto* Passer=F.Scene(4,150,0,20,true);auto* AbovePasser=F.NPC(150,20,30,15);
    if(!Solid||!NPC||!Item||!Hanging||!Passer||!AbovePasser){return false;}
    const double HangingAnchor=Hanging->GetActorLocation().Z;
    TestEqual(TEXT("Actual solid support starts at original floor"),Solid->GetActorLocation().Z,0.0);
    TestEqual(TEXT("Actual NPC stands on its solid source support"),NPC->GetActorLocation().Z-NPC->GetCapsuleComponent()->GetScaledCapsuleHalfHeight(),20.0);
    F.Level->SetSectorFloorZ(0,8);
    TestEqual(TEXT("Real floor relocation raises solid support exactly once"),Solid->GetActorLocation().Z,8.0);
    TestEqual(TEXT("Recursive floor push raises actual NPC above the solid support"),NPC->GetActorLocation().Z-NPC->GetCapsuleComponent()->GetScaledCapsuleHalfHeight(),28.0);
    TestEqual(TEXT("Actual passable item is carried atop the NPC's original picture height"),Item->GetActorLocation().Z,78.0);
    TestEqual(TEXT("A hanging owner's ceiling root is not directly lifted by the floor"),Hanging->GetActorLocation().Z,HangingAnchor);
    TestEqual(TEXT("Passable original object itself follows the raising floor"),Passer->GetActorLocation().Z,8.0);
    TestEqual(TEXT("Passable carrier cannot recursively push the actual NPC above it"),AbovePasser->GetActorLocation().Z-AbovePasser->GetCapsuleComponent()->GetScaledCapsuleHalfHeight(),20.0);
    Solid->Tick(0);Item->Tick(0);Hanging->Tick(0);Passer->Tick(0);
    TestEqual(TEXT("Ordinary scenery elevation cannot apply the same support lift twice"),Item->GetActorLocation().Z,78.0);
    F.Level->SetSectorFloorZ(0,8);
    TestEqual(TEXT("Repeating identical public floor height cannot lift the NPC twice"),NPC->GetActorLocation().Z-NPC->GetCapsuleComponent()->GetScaledCapsuleHalfHeight(),28.0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalNPCCrushIntegration,"AAOriginal.WAD.Gameplay.NPCCrushCadenceAndWorldRestore",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalNPCCrushIntegration::RunTest(const FString&)
{
    FMixedWorld F(90);if(!F.World||!F.Level){return false;}auto* NPC=F.NPC(0,0,80,15,2);if(!NPC){return false;}
    TestEqual(TEXT("Ordinary startup initializes the declared NPC maximum health"),NPC->GetEncounterHealth(),1000);
    NPC->Tags.Add(TEXT("Declared crusher NPC checkpoint owner"));
    F.Slide(true,true,70);F.Level->Tick(1);
    FVector2D Heights;F.Level->GetSectorSurfaceHeights(0,Heights);
    TestEqual(TEXT("Nice ceiling refuses source 80 height even though the physical NPC capsule is only 30"),Heights.Y,90.0);
    TestFalse(TEXT("An actually paused nice ceiling does not squeeze the NPC"),F.Level->IsWadCharacterCrushed(*NPC));
    F.Slide(false,true,70);F.Level->Tick(1);
    TestTrue(TEXT("Ordinary source crusher really overlaps the stance-picture height"),F.Level->IsWadCharacterCrushed(*NPC));
    NPC->Tick(10.0f/70.0f);
    TestEqual(TEXT("Actual NPC update takes 10 * 30 normal crush damage before 2 regeneration"),NPC->GetEncounterHealth(),702);
    TestEqual(TEXT("Actual NPC source regeneration executes after crush handling"),NPC->GetRegeneratedHealth(),2);
    F.Slide(true,true,90);
    TestFalse(TEXT("Nice upward relief is not another NPC squeeze"),F.Level->IsWadCharacterCrushed(*NPC));
    F.Level->Tick(1);
    FWadLevelCheckpoint Saved;
    if(!TestTrue(TEXT("Actual mixed controller/NPC world checkpoint writes"),F.Level->WriteCheckpoint(Saved,true))){return false;}
    NPC->TakeHit(100,nullptr,NativeWadRules::NormalDamage);
    TestTrue(TEXT("Fixture mutation really changes live NPC health"),NPC->GetEncounterHealth()!=702);
    TestTrue(TEXT("Production world restore accepts original NPC ownership and crusher state"),F.Level->RestoreCheckpoint(Saved));
    TestEqual(TEXT("World restoration preserves the exact actual NPC health owner"),NPC->GetEncounterHealth(),702);
    NPC->ResetForGenerator();
    TestEqual(TEXT("Source generator reuse restores the same NPC's original health"),NPC->GetEncounterHealth(),1000);
    TestFalse(TEXT("Open ceiling remains safe after generator reuse"),F.Level->IsWadCharacterCrushed(*NPC));
    return true;
}
