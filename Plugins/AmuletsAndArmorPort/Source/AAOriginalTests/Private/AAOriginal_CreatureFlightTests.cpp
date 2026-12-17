#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Internationalization/Regex.h"
#include "Engine/World.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NativeWadEncounter.h"
#include "NativeWadLevel.h"
#include "UObject/UnrealType.h"
#include "../../AAOriginal/Private/NativeWadCreatureFlight.h"

namespace
{
struct FFlightWorld
{
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);ANativeWadLevel* Level=nullptr;
    FFlightWorld()
    {
        if(!World){return;}Level=World->SpawnActor<ANativeWadLevel>();if(!Level){return;}
        auto* Property=FindFProperty<FArrayProperty>(ANativeWadLevel::StaticClass(),TEXT("Sectors"));
        auto& Sector=Property->ContainerPtrToValuePtr<TArray<FAAWadNativeSector>>(Level)->AddDefaulted_GetRef();
        Sector.RepairedBoundaryPoints={{-1000,-1000},{1000,-1000},{1000,-1000},{1000,1000},{1000,1000},{-1000,1000},{-1000,1000},{-1000,-1000}};
        Sector.Floor=NewObject<UStaticMeshComponent>(Level);Sector.Ceiling=NewObject<UStaticMeshComponent>(Level);
        for(auto* Component:{Sector.Floor.Get(),Sector.Ceiling.Get()}){Component->SetupAttachment(Level->GetRootComponent());Component->RegisterComponent();}
        Sector.Ceiling->SetRelativeLocation(FVector(0,0,500));Level->SetSectorFloorZ(0,0);
    }
    ~FFlightWorld(){if(World){World->DestroyWorld(false);}}
    ANativeWadGuardian* Flyer(FVector Position)
    {
        auto* Actor=World->SpawnActor<ANativeWadGuardian>(Position,FRotator::ZeroRotator);if(!Actor){return nullptr;}
        FWadEncounterProfile P;P.SourceType=1012;P.MaxHealth=5000;P.UpdateTicks=7;P.CollisionRadius=10;P.CollisionHalfHeight=10;P.SpriteSize={20,20};
        Actor->Configure(nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,P);return Actor;
    }
    AActor* Target(FVector Position)
    {
        auto* Actor=World->SpawnActor<AActor>();if(!Actor){return nullptr;}
        auto* Root=NewObject<USceneComponent>(Actor);Actor->SetRootComponent(Root);Actor->AddInstanceComponent(Root);Root->RegisterComponent();Actor->SetActorLocation(Position);return Actor;
    }
};
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalFlightRules,"AAOriginal.WAD.Combat.SourceFlightGuidanceRules",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalFlightRules::RunTest(const FString&)
{
    using namespace NativeWadCreatureFlight;
    TestEqual(TEXT("Actual source Banshee flat acceleration is one rather than generic engine acceleration"),Rules(1012).Acceleration,1);
    TestEqual(TEXT("Actual source Griffon independent flight velocity is fifteen"),Rules(1023).MaxVelocity,15);
    TestTrue(TEXT("Source Banshee acceleration per ten-tick navigation update converts to 61.25 native units/second squared"),FMath::IsNearlyEqual(Acceleration(1012,7,false,false),61.25));
    TestTrue(TEXT("Slow expands the original update interval rather than speeding acceleration"),Acceleration(1012,7,true,false)<Acceleration(1012,7,false,false));
    TestEqual(TEXT("A blocked flyer still adjusts one vertical source unit toward its target"),VerticalStep(0,200,100,200,10,false),1.0);
    TestEqual(TEXT("A small positive source slope has a four-unit minimum"),VerticalStep(10,100,100,120,10,false),4.0);
    TestEqual(TEXT("A small negative source slope has a four-unit minimum"),VerticalStep(10,100,100,80,10,false),-4.0);
    TestEqual(TEXT("Fleeing reverses separate vertical guidance"),VerticalStep(10,100,100,120,10,true),-4.0);
    TestEqual(TEXT("Native target arrival avoids source minimum-step bobbing"),VerticalStep(10,100,100,101,10,false),1.0);
    TestEqual(TEXT("Same-height guidance adds no vertical motion"),VerticalStep(10,100,100,100,10,false),0.0);
    TestEqual(TEXT("Zero horizontal separation can approach a target below without divide-by-zero"),VerticalStep(0,0,100,0,10,false),-10.0);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalFlightAxes,"AAOriginal.WAD.Combat.FlightHorizontalIndependentOfTargetHeight",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalFlightAxes::RunTest(const FString&)
{
    FFlightWorld F;if(!F.World||!F.Level){return false;}
    auto* Flat=F.Flyer({-200,-200,100});auto* High=F.Flyer({-200,200,100});
    auto* FlatTarget=F.Target({500,-200,100});auto* HighTarget=F.Target({500,200,400});
    if(!Flat||!High||!FlatTarget||!HighTarget){return false;}
    TestTrue(TEXT("Actual target transforms establish different heights at equal horizontal offsets"),HighTarget->GetActorLocation().Z>FlatTarget->GetActorLocation().Z);
    TestTrue(TEXT("Real Configure applies declared source flight acceleration immediately"),FMath::IsNearlyEqual(double(Flat->GetCharacterMovement()->MaxAcceleration),61.25));
    uint64 Counter=GFrameCounter;
    for(int32 I=0;I<120;++I)
    {
        TGuardValue<uint64> Frame(GFrameCounter,++Counter);F.World->DeltaTimeSeconds=1.0f/120;F.World->TimeSeconds+=1.0f/120;
        for(const auto& Pair:TArray<TPair<ANativeWadGuardian*,AActor*>>{{Flat,FlatTarget},{High,HighTarget}})
        {
            const FVector Toward=(Pair.Value->GetActorLocation()-Pair.Key->GetActorLocation()).GetSafeNormal();
            const auto Guided=NativeWadCreatureFlight::Move(*Pair.Key,*Pair.Value,Toward,0,false,false);
            TestTrue(TEXT("Actual flying movement uses bounded source guidance"),Guided.Guided);
            Pair.Key->GetCharacterMovement()->TickComponent(1.0f/120,LEVELTICK_All,nullptr);
        }
    }
    TestTrue(TEXT("High target no longer steals horizontal flight acceleration"),FMath::IsNearlyEqual(Flat->GetVelocity().X,High->GetVelocity().X,.01));
    TestTrue(TEXT("Source low acceleration does not instantly reach the 262.5 flight cap"),Flat->GetVelocity().X>1&&Flat->GetVelocity().X<80);
    TestTrue(TEXT("No vertical input is invented between actual source AI updates"),FMath::IsNearlyZero(High->GetVelocity().Z,.01));
    Flat->RestoreControlEffects(10,0);
    TestTrue(TEXT("Slow retains the original maxVelocity 2 cap"),FMath::IsNearlyEqual(double(Flat->GetCharacterMovement()->MaxFlySpeed),17.5));
    TestTrue(TEXT("Slow applies its source-expanded acceleration interval"),FMath::IsNearlyEqual(double(Flat->GetCharacterMovement()->MaxAcceleration),NativeWadCreatureFlight::Acceleration(1012,7,true,false),.001));
    Flat->RestoreControlEffects(0,10);
    const double Default=GetDefault<UCharacterMovementComponent>()->MaxAcceleration;
    TestEqual(TEXT("Earthbind restores ground/falling acceleration instead of leaking the slow flying rule"),double(Flat->GetCharacterMovement()->MaxAcceleration),Default);
    Flat->RestoreControlEffects(0,0);Flat->ResetForGenerator();
    TestTrue(TEXT("Generator reset restores source flight acceleration"),FMath::IsNearlyEqual(double(Flat->GetCharacterMovement()->MaxAcceleration),61.25));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalFlightBounds,"AAOriginal.WAD.Combat.FlightSourceBoundsAndPhysicalSweep",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalFlightBounds::RunTest(const FString&)
{
    FFlightWorld F;if(!F.World||!F.Level){return false;}
    auto* Flyer=F.Flyer({0,0,100});auto* Target=F.Target({200,0,400});
    if(!Flyer||!Target){return false;}auto* Movement=Flyer->GetCharacterMovement();Movement->Velocity=FVector(100,0,0);
    auto* Wall=F.World->SpawnActor<AActor>();auto* Slab=NewObject<UBoxComponent>(Wall);Wall->SetRootComponent(Slab);Wall->AddInstanceComponent(Slab);
    Slab->SetBoxExtent(FVector(50,50,1));Slab->SetCollisionProfileName(TEXT("BlockAll"));Slab->RegisterComponent();Wall->SetActorLocation(FVector(0,0,123));
    const auto Blocked=NativeWadCreatureFlight::Move(*Flyer,*Target,FVector::ForwardVector,1,false,false);
    TestTrue(TEXT("Guidance actually requests an upward source slope"),Blocked.RequestedZ>12);
    TestTrue(TEXT("A real world slab blocks the normal capsule sweep"),Blocked.WorldBlocked);
    TestTrue(TEXT("Vertical guidance cannot teleport through the physical slab"),Blocked.AppliedZ>=0&&Blocked.AppliedZ<Blocked.RequestedZ);
    Slab->DestroyComponent();Wall->Destroy();Flyer->SetActorLocation(FVector(0,0,100));Movement->Velocity=FVector(100,0,0);
    F.Level->SetSectorCeilingZ(0,125);
    const auto Ceiling=NativeWadCreatureFlight::Move(*Flyer,*Target,FVector::ForwardVector,1,false,false);
    TestTrue(TEXT("Original picture-height source ceiling bounds apply even without a ceiling physics mesh"),Ceiling.SourceBoundsBlocked);
    TestEqual(TEXT("Rejected ceiling step leaves actual position unchanged"),Flyer->GetActorLocation().Z,100.0);
    F.Level->SetSectorCeilingZ(0,500);F.Level->SetSectorFloorZ(0,85);Target->SetActorLocation(FVector(200,0,-300));
    const auto Floor=NativeWadCreatureFlight::Move(*Flyer,*Target,FVector::ForwardVector,1,false,false);
    TestTrue(TEXT("Original source floor bounds reject downward guidance"),Floor.SourceBoundsBlocked);
    TestEqual(TEXT("Rejected floor step leaves actual position unchanged"),Flyer->GetActorLocation().Z,100.0);
    return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalFlightSourceCensus,"AAOriginal.WAD.Combat.FlightOriginalProfileCensus",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalFlightSourceCensus::RunTest(const FString&)
{
    const FString Root=FPaths::ProjectDir()/TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor");
    FString Header;if(!FFileHelper::LoadFileToString(Header,*(Root/TEXT("Include/CREDATA.H")))){return false;}
    // Remove both comment forms before interpreting the actual compiled table.
    FString Clean;int32 End=0;FRegexMatcher Comments(FRegexPattern(TEXT("/\\*[\\s\\S]*?\\*/|//[^\\r\\n]*")),Header);
    while(Comments.FindNext()){Clean+=Header.Mid(End,Comments.GetMatchBeginning()-End);End=Comments.GetMatchEnding();}Clean+=Header.Mid(End);
    FRegexMatcher Records(FRegexPattern(TEXT("\\{\\s*([0-9]+\\s*,[^{}]+)\\}")),Clean);TSet<int32> Flyers;int32 Creatures=0;
    while(Records.FindNext())
    {
        TArray<FString> Fields;Records.GetCaptureGroup(1).ParseIntoArray(Fields,TEXT(","),true);for(auto& F:Fields){F.TrimStartAndEndInline();}while(!Fields.IsEmpty()&&Fields.Last().IsEmpty()){Fields.Pop();}
        if(Fields.Num()!=43){AddError(TEXT("Original CREDATA record does not have its expected 43 fields"));return false;}
        const int32 Type=FCString::Atoi(*Fields[0]);if(Type<1000||Type>=2000){continue;}++Creatures;
        const bool Fly=Fields[3].Equals(TEXT("TRUE"),ESearchCase::IgnoreCase);const auto Rules=NativeWadCreatureFlight::Rules(Type);
        if(!Fly){TestEqual(TEXT("A grounded original creature gains no flight rules"),Rules.MaxVelocity,0);continue;}
        Flyers.Add(Type);FWadEncounterProfile Profile;Profile.SourceType=Type;
        // NativeWadImport supplies the parsed CREDATA cadence before Configure
        // applies supplemental runtime rules; ApplySourceRules is not a loader.
        Profile.UpdateTicks=FCString::Atoi(*Fields[7]);Profile.ApplySourceRules();
        TestTrue(TEXT("Native profile preserves actual original can-fly flag"),Profile.bCanFly);
        TestEqual(TEXT("Flyer horizontal acceleration equals independently parsed CREDATA"),Rules.Acceleration,FCString::Atoi(*Fields[5]));
        TestEqual(TEXT("Flyer max velocity equals independently parsed CREDATA"),Rules.MaxVelocity,FCString::Atoi(*Fields[6]));
        TestEqual(TEXT("Flyer raw update cadence equals independently parsed CREDATA"),Profile.UpdateTicks,FCString::Atoi(*Fields[7]));
        TestEqual(TEXT("Flyer vertical zero-distance step equals independently parsed CREDATA"),Rules.Step,FCString::Atoi(*Fields[8]));
        TestTrue(TEXT("All actual original flyers retain wall collision"),Fields[4].Equals(TEXT("FALSE"),ESearchCase::IgnoreCase));
    }
    TestEqual(TEXT("Complete actual source flying-creature census"),Flyers.Num(),6);TestTrue(TEXT("Source census includes grounded creature controls"),Creatures>Flyers.Num());
    FString Logic;if(!FFileHelper::LoadFileToString(Logic,*(Root/TEXT("Source/CRELOGIC.C")))){return false;}
    Logic.ReplaceInline(TEXT(" "),TEXT(""));Logic.ReplaceInline(TEXT("\t"),TEXT(""));Logic.ReplaceInline(TEXT("\r"),TEXT(""));Logic.ReplaceInline(TEXT("\n"),TEXT(""));
    TestTrue(TEXT("Original ordinary navigation interval adds its half interval"),Logic.Contains(TEXT("updateTime+=(updateTime>>1)")));
    TestTrue(TEXT("Original slowed navigation interval triples its raw interval"),Logic.Contains(TEXT("updateTime=p_logic->updateTime*3")));
    TestTrue(TEXT("Original retreat removes one quarter of its interval"),Logic.Contains(TEXT("updateTime-=(updateTime>>2)")));
    AddInfo(FString::Printf(TEXT("Independently parsed %d original creature records and all %d flying profiles."),Creatures,Flyers.Num()));return true;
}
