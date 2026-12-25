#include "NativeWadReviewPicking.h"
#include "NativeWadPicking.h"
#include "NativeWadArt.h"
#include "NativeWadPlayer.h"
#include "NativeWadEncounter.h"
#include "NativeWadScenery.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"
namespace
{
bool IsTarget(AActor* Found,ANativeWadPickup& Pickup)
{return Found==&Pickup||(Cast<ANativeWadScenery>(Found)&&Cast<ANativeWadScenery>(Found)->GetPickup()==&Pickup);}
void Diagnose(ANativeWadPickup& Pickup,const FString& Reason)
{
    static TWeakObjectPtr<ANativeWadPickup> Last;static FString Previous;
    if(Last.Get()!=&Pickup||Previous!=Reason)
    {UE_LOG(LogTemp,Display,TEXT("Source pickup aim %s, full type %d: %s"),*Pickup.GetName(),Pickup.GetItemType(),*Reason);Last=&Pickup;Previous=Reason;}
}
}
bool AimReviewAtVisiblePickupPixel(ANativeWadPlayer& Player,ANativeWadPickup& Pickup)
{
    auto* PC=Player.GetController<APlayerController>();if(!PC){return false;}
    int32 W=0,H=0;PC->GetViewportSize(W,H);
    if(W<=0||H<=0){Diagnose(Pickup,TEXT("No rendered viewport; no selection or Use attempted."));return false;}
    const double Scale=FMath::Min(W/320.0,H/200.0);const FVector2D Center(W*0.5,H*0.5);
    AActor* AtCenter=NativeWadPicking::FindAt(Player,Center,Scale);
    if(IsTarget(AtCenter,Pickup)){Diagnose(Pickup,TEXT("Actual centre selection is the requested pickup; normal Use may run."));return true;}
    AActor* Visible=Pickup.GetSourceScenery()?static_cast<AActor*>(Pickup.GetSourceScenery()):static_cast<AActor*>(&Pickup);
    TInlineComponentArray<UStaticMeshComponent*> Meshes(Visible);
    const FVector2D Origin=(FVector2D(W,H)-FVector2D(320,200)*Scale)*0.5;
    double Best=DBL_MAX;FVector Aim;FIntPoint Selected(-1,-1);int32 Opaque=0,Clear=0;bool bCoverage=false;
    for(auto* Mesh:Meshes)
    {
        if(!Mesh||!Mesh->IsVisible()){continue;}auto* Material=Mesh->GetMaterial(0);
        auto* Texture=Material?NativeWadArt::PickingTexture(*Material):nullptr;
        const auto* Source=Texture?NativeWadArt::GetSource(*Texture):nullptr;
        if(!Source||!NativeWadArt::HasOpacity(*Texture)){continue;}bCoverage=true;
        const auto Size=Source->OriginalSize;
        for(int32 Y=0;Y<Size.Y;++Y){for(int32 X=0;X<Size.X;++X)
        {
            if(!NativeWadArt::IsOpaque(*Texture,X,Y)){continue;}++Opaque;
            const FVector Local((X+0.5)/Size.X*100-50,(Y+0.5)/Size.Y*100-50,0);
            const FVector World=Mesh->GetComponentTransform().TransformPosition(Local);FVector2D Pixel;
            if(!PC->ProjectWorldLocationToScreen(World,Pixel)){continue;}
            const FVector2D Logical=(Pixel-Origin)/Scale;
            if(!FBox2D({4,3},{Player.IsInventoryOpen()?205.0:316.0,151}).IsInside(Logical)
                ||!IsTarget(NativeWadPicking::FindAt(Player,Pixel,Scale),Pickup)){continue;}
            ++Clear;const double D=(Pixel-Center).SizeSquared();
            if(D<Best){Best=D;Aim=World;Selected={X,Y};}
        }}
    }
    if(Selected.X>=0)
    {
        PC->SetControlRotation((Aim-Player.GetPawnViewLocation()).Rotation());
        Diagnose(Pickup,FString::Printf(TEXT("Turning toward real opaque CPC pixel %d,%d (%d visible of %d opaque); waiting for camera/billboard frame."),Selected.X,Selected.Y,Clear,Opaque));
    }
    else
    {
        // Coarse look is ordinary camera orientation, never a take: it lets an
        // off-screen ground item enter the viewport before testing real pixels.
        PC->SetControlRotation((Visible->GetActorLocation()-Player.GetPawnViewLocation()).Rotation());
        Diagnose(Pickup,FString::Printf(TEXT("No visible opaque target yet; coverage %d, %d opaque pixels, centre blocker %s. Coarse look only."),bCoverage,Opaque,*GetNameSafe(AtCenter)));
    }
    return false;
}
