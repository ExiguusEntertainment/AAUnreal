#include "Misc/AutomationTest.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "NativeWadLevel.h"
#include "NativeWadPlayer.h"
#include "NativeWadEncounter.h"
#include "UObject/UnrealType.h"
#include "../../AAOriginal/Private/NativeWadCombatPursuitReview.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalL12BossFocusPursuit,
    "AAOriginal.WAD.Campaign.L12BossFocusPhysicalSummonDetour",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalL12BossFocusPursuit::RunTest(const FString&)
{
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!TestNotNull(TEXT("Controlled physical world"),World)){return false;}
    World->SetGameInstance(NewObject<UGameInstance>());
    auto* Level=World->SpawnActor<ANativeWadLevel>();
    const auto* Property=FindFProperty<FArrayProperty>(ANativeWadLevel::StaticClass(),TEXT("Sectors"));
    auto& Sectors=*Property->ContainerPtrToValuePtr<TArray<FAAWadNativeSector>>(Level);
    const auto Room=[&](double L,double R,double B,double T)
    {
        auto& Sector=Sectors.AddDefaulted_GetRef();
        Sector.RepairedBoundaryPoints={{L,B},{R,B},{R,B},{R,T},{R,T},{L,T},{L,T},{L,B}};
        Sector.Floor=NewObject<UStaticMeshComponent>(Level);Sector.Ceiling=NewObject<UStaticMeshComponent>(Level);
        for(auto* C:{Sector.Floor.Get(),Sector.Ceiling.Get()}){C->SetupAttachment(Level->GetRootComponent());C->RegisterComponent();}
        Sector.Ceiling->SetRelativeLocation(FVector(0,0,256));
    };
    Room(-256,256,-256,256);Room(-32,32,-128,-32);
    auto* Floor=NewObject<UBoxComponent>(Level);Floor->SetupAttachment(Level->GetRootComponent());
    Floor->SetBoxExtent(FVector(256,256,4));Floor->SetRelativeLocation(FVector(0,0,-4));
    Floor->SetCollisionProfileName(TEXT("BlockAll"));Floor->RegisterComponent();
    Level->SetSectorFloorZ(0,0);
    FActorSpawnParameters Params;Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Player=World->SpawnActor<ANativeWadPlayer>(FVector(-120,0,27),FRotator::ZeroRotator,Params);
    auto* Boss=World->SpawnActor<ANativeWadGuardian>(FVector(120,0,27),FRotator::ZeroRotator,Params);
    auto* Summon=World->SpawnActor<ANativeWadGuardian>(FVector(-60,0,40),FRotator::ZeroRotator,Params);
    Summon->GetCapsuleComponent()->SetCapsuleSize(20,40);
    Summon->GetCapsuleComponent()->SetCollisionProfileName(TEXT("BlockAll"));
    const FVector PlayerBefore=Player->GetActorLocation(),BossBefore=Boss->GetActorLocation(),SummonBefore=Summon->GetActorLocation();
    const int32 BossHealth=Boss->GetEncounterHealth(),SummonHealth=Summon->GetEncounterHealth();
    const FVector Target=BossBefore+FVector(0,0,Boss->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()*.35);
    FHitResult Hit;FCollisionQueryParams WeaponQuery(SCENE_QUERY_STAT(L12FocusWeapon),false,Player);
    TestTrue(TEXT("A real living summon blocks the existing 100-unit foreground weapon ray"),
        World->LineTraceSingleByChannel(Hit,Player->GetPawnViewLocation(),Player->GetPawnViewLocation()+(Target-Player->GetPawnViewLocation()).GetSafeNormal()*100,ECC_Visibility,WeaponQuery)
        &&Hit.GetActor()==Summon);
    const int32 Pad=1;const TConstArrayView<int32> Avoid(&Pad,1);
    TestFalse(TEXT("Direct ground pursuit remains blocked by the actual summon capsule"),
        WadReviewGroundSegmentSafe(*Level,*Player,*Boss,FVector2D(70,0),Avoid));
    TArray<FVector2D> Path;
    TestTrue(TEXT("Boss pursuit finds a physical strike approach around summon and avoided pad"),
        BuildWadCombatPursuitPath(*Level,*Player,*Boss,Path,Avoid));
    FVector2D Last(PlayerBefore);
    for(const FVector2D Point:Path)
    {
        TestTrue(TEXT("Every smoothed segment retains the pad footprint policy"),WadReviewSegmentAvoidsSectors(*Level,Last,Point,10,Avoid));
        // Validate real collision independently; only the intended boss is ignored.
        FCollisionQueryParams SweepQuery(SCENE_QUERY_STAT(L12FocusPath),false,Player);SweepQuery.AddIgnoredActor(Boss);
        TestFalse(TEXT("Every returned segment clears the living summon and actual floor"),World->SweepSingleByChannel(Hit,
            FVector(Last,28),FVector(Point,28),FQuat::Identity,ECC_Pawn,Player->GetCapsuleComponent()->GetCollisionShape(),SweepQuery,
            FCollisionResponseParams(Player->GetCapsuleComponent()->GetCollisionResponseToChannels())));
        Last=Point;
    }
    if(!Path.IsEmpty())
    {
        FCollisionQueryParams Sight(SCENE_QUERY_STAT(L12FocusStrike),false,Player);Sight.AddIgnoredActor(Boss);
        const FVector Eye(Path.Last(),Player->GetPawnViewLocation().Z);
        TestTrue(TEXT("Planned final pose is within real 3D melee reach"),FVector::Distance(Eye,Target)<=78);
        TestFalse(TEXT("Planned final strike sees boss without ignoring the summon"),World->LineTraceSingleByChannel(Hit,Eye,Target,ECC_Visibility,Sight));
    }
    TestEqual(TEXT("No player relocation or movement grant"),Player->GetActorLocation(),PlayerBefore);
    TestEqual(TEXT("Boss remains in place"),Boss->GetActorLocation(),BossBefore);
    TestEqual(TEXT("Summon remains in place and collidable"),Summon->GetActorLocation(),SummonBefore);
    TestEqual(TEXT("Boss health is unchanged by planning"),Boss->GetEncounterHealth(),BossHealth);
    TestEqual(TEXT("Summon health is unchanged by planning"),Summon->GetEncounterHealth(),SummonHealth);
    Floor->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    TestFalse(TEXT("Focus strategy cannot invent support after physical floor removal"),BuildWadCombatPursuitPath(*Level,*Player,*Boss,Path,Avoid));
    World->DestroyWorld(false);return true;
}
