#include "Misc/AutomationTest.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Level.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/Material.h"
#include "NativeWadLevel.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalL25SkyCoverage,"AAOriginal.WAD.Presentation.L25SkyCoverage",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)

bool FAAOriginalL25SkyCoverage::RunTest(const FString& Parameters)
{
    // Inspect the actual shipped map without importing, spawning, or mutating it.
    const auto* World=LoadObject<UWorld>(nullptr,TEXT("/Game/Maps/L25.L25"));
    if(!World||!World->PersistentLevel){AddError(TEXT("Saved L25 map is unavailable."));return false;}
    const ANativeWadLevel* Level=nullptr;
    for(const AActor* Actor:World->PersistentLevel->Actors)
    {if(const auto* Candidate=Cast<ANativeWadLevel>(Actor)){Level=Candidate;break;}}
    if(!TestNotNull(TEXT("Saved L25 native geometry actor"),Level)){return false;}
    const UStaticMeshComponent* Sky=nullptr;
    TInlineComponentArray<UStaticMeshComponent*> Components(Level);
    for(const auto* Component:Components)
    {if(Component->GetName()==TEXT("AuthoredBackdrop")){Sky=Component;break;}}
    if(!TestNotNull(TEXT("Saved original authored backdrop"),Sky)||!Sky->GetStaticMesh()){return false;}
    const auto* Material=Sky->GetMaterial(0);
    TestNotNull(TEXT("Backdrop has its saved original material"),Material);
    if(Material)
    {
        TestTrue(TEXT("Sky renders from inside its sphere"),Material->IsTwoSided());
        TestTrue(TEXT("Sky material retains Unreal sky classification"),Material->GetMaterial()->bIsSky!=0);
    }
    const auto Bounds=Sky->GetStaticMesh()->GetBounds();
    const FTransform Transform=Sky->GetComponentTransform();
    const FVector Center=Transform.TransformPosition(Bounds.Origin);
    const double Radius=Bounds.SphereRadius*Transform.GetMinimumAxisScale();
    const FVector WaterEye(-272,1208,-170);
    AddInfo(FString::Printf(TEXT("Saved L25 sky scale%s center%s radius%.3f water-eye distance%.3f visibility%d mainpass%d"),
        *Sky->GetRelativeScale3D().ToString(),*Center.ToString(),Radius,FVector::Dist(Center,WaterEye),Sky->IsVisible(),int32(Sky->bRenderInMainPass)));
    TestTrue(TEXT("Sky sphere encloses the reported water-channel camera"),FVector::Dist(Center,WaterEye)<Radius);
    TestTrue(TEXT("Backdrop remains visible in the actual base/sky pass"),Sky->IsVisible()&&Sky->bRenderInMainPass);
    FBox MapBounds(ForceInit);
    for(const auto& Sector:Level->GetSectors())
    {
        for(const auto* Component:{Sector.Floor.Get(),Sector.Ceiling.Get()})
        {if(Component&&Component->GetStaticMesh()){MapBounds+=Component->CalcBounds(Component->GetComponentTransform()).GetBox();}}
    }
    if(!TestTrue(TEXT("Actual saved map surface bounds are available"),MapBounds.IsValid!=0)){return false;}
    for(int32 Corner=0;Corner<8;++Corner)
    {
        const FVector Point((Corner&1)?MapBounds.Max.X:MapBounds.Min.X,
            (Corner&2)?MapBounds.Max.Y:MapBounds.Min.Y,(Corner&4)?MapBounds.Max.Z:MapBounds.Min.Z);
        TestTrue(TEXT("Every authored map-bound corner is inside the sky sphere"),FVector::Dist(Center,Point)<Radius);
    }
    return true;
}
