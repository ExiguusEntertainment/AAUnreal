#include "NativeWadPicking.h"
#include "NativeWadArt.h"
#include "NativeWadPlayer.h"
#include "NativeWadCoop.h"
#include "NativeWadEncounter.h"
#include "NativeWadScenery.h"
#include "NativeWadHudData.h"
#include "Components/StaticMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Camera/CameraComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"

namespace NativeWadPicking
{
bool InGrabRange(FVector Player,FVector Object)
{
    if(Player.ContainsNaN()||Object.ContainsNaN()){return false;}
    const double X=FMath::FloorToDouble(Object.X)-FMath::FloorToDouble(Player.X);
    const double Y=FMath::FloorToDouble(Object.Y)-FMath::FloorToDouble(Player.Y);
    // CLI_SEND.C: CalculateDistance of signed source integer XY must be <200.
    return X*X+Y*Y<200.0*200.0;
}
TArray<FIntPoint> PixelOffsets()
{
    TArray<FIntPoint> Out{{0,0}};
    // VIEW.C tries the center, then row-major dy=-2..2/dx=-2..2.
    for(int32 Y=-2;Y<=2;++Y){for(int32 X=-2;X<=2;++X){Out.Add({X,Y});}}
    return Out;
}
bool PlaneUV(const UStaticMeshComponent& Sprite,FVector Origin,FVector Direction,FVector2D& UV,double& Distance)
{
    const UStaticMesh* Mesh=Sprite.GetStaticMesh();
    if(!Mesh||Mesh->GetPathName()!=TEXT("/Engine/BasicShapes/Plane.Plane")||Origin.ContainsNaN()||Direction.ContainsNaN()
        ||Sprite.GetComponentScale().GetAbsMin()<UE_SMALL_NUMBER){return false;}
    const auto& Transform=Sprite.GetComponentTransform();
    const FVector O=Transform.InverseTransformPosition(Origin),D=Transform.InverseTransformVector(Direction);
    if(FMath::Abs(D.Z)<UE_SMALL_NUMBER){return false;}
    const double T=-O.Z/D.Z;if(!FMath::IsFinite(T)||T<=0){return false;}
    const FVector P=O+D*T;if(P.X<-50||P.X>50||P.Y<-50||P.Y>50){return false;}
    UV=FVector2D((P.X+50)/100,(P.Y+50)/100);Distance=T;return true;
}
namespace
{
struct FVisibleSprite{AActor* Actor;UStaticMeshComponent* Mesh;UTexture2D* Texture;};
UTexture2D* Coverage(UMaterialInterface* Material)
{
    auto* Texture=Material?NativeWadArt::PickingTexture(*Material):nullptr;
    return Texture&&NativeWadArt::HasOpacity(*Texture)?Texture:nullptr;
}
struct FQuery
{
    ANativeWadPlayer& Player;TArray<FVisibleSprite> Sprites;
    FCollisionQueryParams Walls;
    explicit FQuery(ANativeWadPlayer& P,bool bFindPixel=true):Player(P),Walls(SCENE_QUERY_STAT(WadOpaquePixelPick),true,&P)
    {
        NativeWadCoop::IgnorePartyForInteraction(P.GetWorld(),Walls);
        if(!bFindPixel){return;}
        for(TActorIterator<AActor> It(P.GetWorld());It;++It)
        {
            auto* Actor=*It;
            if(Actor->IsHidden()||(!Cast<ANativeWadScenery>(Actor)&&!Cast<ANativeWadGuardian>(Actor)&&!Cast<ANativeWadPickup>(Actor)&&!Cast<ANativeWadBolt>(Actor))){continue;}
            TInlineComponentArray<UStaticMeshComponent*> Meshes(Actor);
            for(auto* Mesh:Meshes)
            {
                if(!Mesh||!Mesh->IsVisible()||!Mesh->GetStaticMesh()
                    ||Mesh->GetStaticMesh()->GetPathName()!=TEXT("/Engine/BasicShapes/Plane.Plane")){continue;}
                if(auto* Texture=Coverage(Mesh->GetMaterial(0)))
                {
                    Sprites.Add({Actor,Mesh,Texture});Walls.AddIgnoredActor(Actor);
                    if(auto* Scenery=Cast<ANativeWadScenery>(Actor)){if(Scenery->GetPickup()){Walls.AddIgnoredActor(Scenery->GetPickup());}}
                }
            }
        }
    }
    AActor* Ray(FVector Origin,FVector Direction)
    {
        FHitResult Block;double Best=20000;
        if(Player.GetWorld()->LineTraceSingleByChannel(Block,Origin,Origin+Direction*Best,ECC_Visibility,Walls)){Best=Block.Distance;}
        AActor* Found=nullptr;
        for(const auto& S:Sprites)
        {
            FVector2D UV;double T;
            if(!PlaneUV(*S.Mesh,Origin,Direction,UV,T)||T>=Best){continue;}
            const auto* Source=NativeWadArt::GetSource(*S.Texture);const auto Size=Source->OriginalSize;
            const int32 X=FMath::Clamp(FMath::FloorToInt(UV.X*Size.X),0,Size.X-1);
            const int32 Y=FMath::Clamp(FMath::FloorToInt(UV.Y*Size.Y),0,Size.Y-1);
            if(NativeWadArt::IsOpaque(*S.Texture,X,Y)){Best=T;Found=S.Actor;}
        }
        return Found;
    }
    AActor* At(FVector2D Point,double Scale,bool bFromView)
    {
        auto* Controller=Player.GetController<APlayerController>();
        const FVector Eye=Player.GetPawnViewLocation();const FRotator View=Player.GetControlRotation();
        int32 W=0,H=0;if(Controller){Controller->GetViewportSize(W,H);}
        if(bFromView&&W>0&&H>0){Point=FVector2D(W*0.5,H*0.5);Scale=FMath::Min(W/320.0,H/200.0);}
        for(const auto Offset:PixelOffsets())
        {
            FVector Direction=View.Vector(),Unused;
            if(Controller&&W>0&&H>0)
            {
                const auto Pixel=Point+FVector2D(Offset)*Scale;
                if(Pixel.X<0||Pixel.Y<0||Pixel.X>=W||Pixel.Y>=H){continue;}
                if(const auto* HUD=Controller->GetHUD<ANativeWadHUD>();HUD&&HUD->HasClassicHud())
                {
                    const FVector2D Origin((W-320*Scale)*0.5,(H-200*Scale)*0.5);
                    const FBox2D Visible({4,3},{Player.IsInventoryOpen()?205.0:316.0,151});
                    if(!Visible.IsInside((Pixel-Origin)/Scale)){continue;}
                }
                if(!Controller->DeprojectScreenPositionToWorld(Pixel.X,Pixel.Y,Unused,Direction)){continue;}
            }
            else
            {
                // Native headless tests have no viewport. Keep the same source
                // pixel footprint under the default 90-degree horizontal FOV.
                const auto Axes=FRotationMatrix(View);
                Direction=(Direction+Axes.GetUnitAxis(EAxis::Y)*(Offset.X/160.0)-Axes.GetUnitAxis(EAxis::Z)*(Offset.Y/160.0)).GetSafeNormal();
            }
            if(auto* Actor=Ray(Eye,Direction)){return Actor;}
        }
        return nullptr;
    }
    bool Collect(AActor* Actor,bool bAutoEquip=false)
    {
        auto* Item=Cast<ANativeWadPickup>(Actor);
        if(auto* Scenery=Cast<ANativeWadScenery>(Actor)){Item=Scenery->GetPickup();}
        if(!IsValid(Item)||!Item->IsAvailable()){return false;}
        if(!Player.HasAuthority())
        {
            using E=ANativeWadPlayer::EInventoryAction;
            return Player.RequestInventoryAction(bAutoEquip?E::PickupEquip:E::Pickup,INDEX_NONE,FVector2D::ZeroVector,Item);
        }
        if(!InGrabRange(Player.GetActorLocation(),Item->GetActorLocation()))
        {Player.ShowInteractionMessage(TEXT("Object too far away to take."));return false;}
        FVector Start=Player.GetActorLocation();Start.Z-=Player.GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
        FVector End=Item->GetActorLocation();double ObjectHeight=0;
        if(const auto* Scenery=Item->GetSourceScenery())
        {
            const auto& Def=Scenery->GetSceneryDefinition();
            if(!Def.Frames.IsEmpty()&&!Def.Frames[0].Views.IsEmpty())
            {ObjectHeight=Def.Frames[0].Views[0].Size.Y;End.Z=Scenery->GetSourceSupportTop()-ObjectHeight;}
        }
        else if(const auto* Catalog=UNativeWadHudData::LoadCatalog())
        {
            if(const auto* Details=Catalog->ItemDetails.Find(Item->GetItemType()))
            {ObjectHeight=Details->SpriteSize.Y;End.Z-=ObjectHeight*0.5;}
        }
        if(End.Z<Start.Z){End.Z+=ObjectHeight;}
        // CLI_SEND tests horizontal walls at mutual object height. Native floor
        // triangles also answer visibility rays, so keep the ray just above an
        // exactly coplanar floor rather than reporting that floor as a wall.
        Start.Z=End.Z+=0.001;
        FHitResult Hit;if(Player.GetWorld()->LineTraceSingleByChannel(Hit,Start,End,ECC_Visibility,Walls))
        {Player.ShowInteractionMessage(TEXT("Cannot grab through wall."));return false;}
        return Item->Collect(Player,bAutoEquip);
    }
};
}
AActor* FindAt(ANativeWadPlayer& P,FVector2D Point,double Scale){return FQuery(P).At(Point,Scale,false);}
bool CollectAt(ANativeWadPlayer& P,FVector2D Point,double Scale)
{
    if(P.IsDefeated()||P.GetMouseHandItem()!=0){return false;}
    // CONTROL.C passes Alt on cursor pickup. INVENTOR.C checks Left Shift
    // first, directing the item to storage even with Alt held.
    const auto* PC=P.GetController<APlayerController>();
    const bool bAutoEquip=PC&&!PC->IsInputKeyDown(EKeys::LeftShift)
        &&(PC->IsInputKeyDown(EKeys::LeftAlt)||PC->IsInputKeyDown(EKeys::RightAlt));
    FQuery Q(P);
    return Q.Collect(Q.At(Point,Scale,false),bAutoEquip);
}
bool CollectFromView(ANativeWadPlayer& P){FQuery Q(P);return Q.Collect(Q.At({},1,true));}
bool CollectRequested(ANativeWadPlayer& P,ANativeWadPickup& Item,bool bAutoEquip)
{
    if(!P.HasAuthority()||P.IsDefeated()||P.GetMouseHandItem()||Item.GetWorld()!=P.GetWorld()
        ||!Item.HasAuthority()||!Item.IsAvailable()||Item.IsActorBeingDestroyed()
        ||!InGrabRange(P.GetActorLocation(),Item.GetActorLocation())){return false;}
    // Resolve the actor on the server; a client cannot supply an item type,
    // the pickup's accessory data, the player's position or a collision result.
    FQuery Query(P,false);
    Query.Walls.AddIgnoredActor(&Item);
    if(const auto* Scenery=Item.GetSourceScenery()){Query.Walls.AddIgnoredActor(Scenery);}
    if(P.GetWorld()->LineTraceTestByChannel(P.GetPawnViewLocation(),Item.GetActorLocation(),ECC_Visibility,Query.Walls))
    { P.ShowInteractionMessage(TEXT("Cannot grab through wall.")); return false; }
    return Query.Collect(&Item,bAutoEquip);
}
}
