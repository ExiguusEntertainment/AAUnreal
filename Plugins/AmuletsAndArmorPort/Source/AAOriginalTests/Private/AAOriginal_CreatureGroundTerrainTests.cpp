#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Internationalization/Regex.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NativeWadEncounter.h"
#include "NativeWadLevel.h"
#include "UObject/UnrealType.h"
#include "../../AAOriginal/Private/NativeWadCreatureTerrain.h"

namespace
{
struct FGroundTerrainWorld
{
    UGameInstance* Instance=NewObject<UGameInstance>(GEngine);UWorld* World=nullptr;ANativeWadLevel* Level=nullptr;
    TArray<FAAWadNativeSector>* Sectors=nullptr;
    FGroundTerrainWorld(bool Lava,bool Acid,bool Water=false)
    {
        Instance->InitializeStandalone();World=Instance->GetWorld();if(!World){return;}
#if UE_SUPPORT_FOR_ACTOR_TICK_DISABLE
        World->EnableActorTickAndUserCallbacks(true);
#endif
        Level=World->SpawnActor<ANativeWadLevel>(FVector(1000,2000,300),FRotator::ZeroRotator);
        auto* Property=FindFProperty<FArrayProperty>(ANativeWadLevel::StaticClass(),TEXT("Sectors"));
        Sectors=Property->ContainerPtrToValuePtr<TArray<FAAWadNativeSector>>(Level);
        for(int32 I=0;I<2;++I)
        {
            auto& S=Sectors->AddDefaulted_GetRef();const double L=I?0:-400,R=I?400:0;
            S.RepairedBoundaryPoints={{L,-200},{R,-200},{R,-200},{R,200},{R,200},{L,200},{L,200},{L,-200}};
            S.Floor=NewObject<UStaticMeshComponent>(Level);S.Ceiling=NewObject<UStaticMeshComponent>(Level);
            for(auto* C:{S.Floor.Get(),S.Ceiling.Get()}){C->SetupAttachment(Level->GetRootComponent());C->RegisterComponent();}
            S.Ceiling->SetRelativeLocation(FVector(0,0,200));
            if(I){S.bLava=Lava;S.bAcid=Acid;S.bWater=Water;}
        }
        Level->SetSectorFloorZ(0,0);
        auto* Ground=World->SpawnActor<AActor>();auto* Box=NewObject<UBoxComponent>(Ground);Ground->SetRootComponent(Box);
        Box->SetBoxExtent(FVector(500,300,5));Box->SetCollisionProfileName(TEXT("BlockAll"));Box->RegisterComponent();Ground->SetActorLocation(FVector(1000,2000,295));
        World->InitializeActorsForPlay(World->URL);
    }
    ~FGroundTerrainWorld(){if(Instance){Instance->Shutdown();}if(World){GEngine->DestroyWorldContext(World);World->DestroyWorld(false);}}
    ANativeWadGuardian* Creature(int32 Type)
    {
        auto* C=World->SpawnActor<ANativeWadGuardian>(FVector(960,2000,322.15),FRotator::ZeroRotator);
        FWadEncounterProfile P;P.SourceType=Type;P.MaxHealth=1000;P.RetreatHealth=0;P.CollisionRadius=10;P.CollisionHalfHeight=20;P.SpriteSize={20,40};P.WalkSpeed=80;
        C->Configure(nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,P);C->DispatchBeginPlay();C->GetCharacterMovement()->SetMovementMode(MOVE_Walking);return C;
    }
    void Walk(ANativeWadGuardian& C)
    {
        uint64 Counter=GFrameCounter;
        for(int32 I=0;I<120;++I)
        {
            TGuardValue<uint64> Frame(GFrameCounter,++Counter);World->DeltaTimeSeconds=1.f/120;World->TimeSeconds+=1.f/120;
            C.AddMovementInput(FVector::ForwardVector,1,true);C.GetCharacterMovement()->TickComponent(1.f/120,LEVELTICK_All,nullptr);
        }
    }
};
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalGroundTerrainCensus,"AAOriginal.WAD.Combat.GroundTerrainSourceMasks",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalGroundTerrainCensus::RunTest(const FString&)
{
    const FString Root=FPaths::ProjectDir()/TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor");
    FString Source;if(!FFileHelper::LoadFileToString(Source,*(Root/TEXT("Include/CREDATA.H")))){return false;}
    FString Clean;int32 End=0;FRegexMatcher Comments(FRegexPattern(TEXT("/\\*[\\s\\S]*?\\*/|//[^\\r\\n]*")),Source);
    while(Comments.FindNext()){Clean+=Source.Mid(End,Comments.GetMatchBeginning()-End);End=Comments.GetMatchEnding();}Clean+=Source.Mid(End);
    FRegexMatcher Records(FRegexPattern(TEXT("\\{\\s*([0-9]+\\s*,[^{}]+)\\}")),Clean);int32 Count=0;
    while(Records.FindNext())
    {
        TArray<FString> F;Records.GetCaptureGroup(1).ParseIntoArray(F,TEXT(","),true);for(auto& V:F){V.TrimStartAndEndInline();}while(!F.IsEmpty()&&F.Last().IsEmpty()){F.Pop();}
        if(F.Num()!=43){return false;}const int32 Type=FCString::Atoi(*F[0]);if(Type<1000||(Type>=4000&&Type<=4020)){continue;}
        const FString Mask=F[37];const bool Default=Mask.Contains(TEXT("CRELOGIC_DFT_STAY_ON_SECTOR"));
        ++Count;
        for(int32 Terrain=0;Terrain<4;++Terrain)
        {
            FAAWadNativeSector S;S.bWater=Terrain==1;S.bLava=Terrain==2;S.bAcid=Terrain==3;
            const bool Expected=Terrain==0?Default:Terrain==1?(Default||Mask.Contains(TEXT("SECTOR_TYPE_WATER"))):Terrain==2?Mask.Contains(TEXT("SECTOR_TYPE_LAVA")):Mask.Contains(TEXT("SECTOR_TYPE_ACID"));
            TestEqual(*FString::Printf(TEXT("Actual source type %d terrain %d respects compiled stay-on mask"),Type,Terrain),NativeWadCreatureTerrain::AllowsGroundSector(Type,S),Expected);
        }
    }
    TestEqual(TEXT("Independent non-projectile source profile census"),Count,45);
    FString Logic;if(!FFileHelper::LoadFileToString(Logic,*(Root/TEXT("Source/CRELOGIC.C")))){return false;}
    TestTrue(TEXT("Actual source retains explicit destination stay-on filter after edge escape"),Logic.Contains(TEXT("if (p_logic->stayOnSectorType != 0)")));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalGroundTerrainMovement,"AAOriginal.WAD.Combat.GroundTerrainActualMovement",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalGroundTerrainMovement::RunTest(const FString&)
{
    struct FCase{int32 Type;bool Lava,Acid,Water,Allowed;};
    for(const FCase Case: {FCase{1001,true,false,false,false},FCase{1001,false,true,false,false},FCase{1001,false,false,true,true},FCase{1014,true,false,false,true},FCase{1014,false,true,false,false}})
    {
        FGroundTerrainWorld F(Case.Lava,Case.Acid,Case.Water);if(!F.World||!F.Level){return false;}auto* C=F.Creature(Case.Type);if(!C){return false;}
        TestTrue(TEXT("Normal NPC startup binds real movement contact enforcement"),C->OnCharacterMovementUpdated.IsAlreadyBound(C,&ANativeWadGuardian::CheckSourceGroundMovement));
        const FVector From=C->GetActorLocation(),Destination(1020,2000,From.Z);
        TestEqual(TEXT("Complete original footprint evaluates destination terrain before voluntary step"),C->CanTakeSourceGroundStep(From,Destination),Case.Allowed);
        F.Walk(*C);
        TestTrue(TEXT("Real movement approaches the terrain boundary"),C->GetActorLocation().X>From.X+1);
        TestTrue(Case.Allowed?TEXT("Actual permitted water/Eastern Archer lava movement crosses boundary"):TEXT("Actual forbidden lava/acid movement cannot cross its footprint boundary"),Case.Allowed?C->GetActorLocation().X>1020:C->GetActorLocation().X<=990.01);
        TestTrue(TEXT("Terrain refusal does not invent health damage"),C->GetEncounterHealth()==1000);
    }
    FGroundTerrainWorld F(true,false);if(!F.World||!F.Level){return false;}auto* C=F.Creature(1001);if(!C){return false;}
    const FVector Bad(1040,2000,322.15),Dry(980,2000,322.15);
    TestTrue(TEXT("Existing unsuitable terrain can escape to permitted dry ground"),C->CanTakeSourceGroundStep(Bad,Dry));
    TestFalse(TEXT("The edge escape exception never permits remaining in forbidden lava"),C->CanTakeSourceGroundStep(Bad,Bad+FVector(20,0,0)));
    (*F.Sectors)[0].bAcid=true;
    TestFalse(TEXT("Escaping lava cannot enter a different forbidden acid sector"),C->CanTakeSourceGroundStep(Bad,Dry));
    return true;
}
