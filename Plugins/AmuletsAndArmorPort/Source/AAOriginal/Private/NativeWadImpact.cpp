#include "NativeWadSpriteLighting.h"
#include "NativeWadImpact.h"
#include "Components/StaticMeshComponent.h"
#include "NativeWadBillboard.h"
#include "NativeWadHudData.h"
#include "NativeWadSpellFeedback.h"
#include "NativeWadPlayer.h"
#include "Engine/World.h"

FWadProjectileImpact GetWadProjectileImpact(int32 Type)
{
    // CRELOGIC.C T_creatureLogic dieSound/efxAtDeath; EFX.C generic explosion offsets.
    constexpr int32 Sounds[]={9106,9106,9109,9100,9103,9102,9109,9108,9107,9110,9111,9106,9112,9112,9102,9113,9108,9101,9106,9103,9102};
    constexpr int32 Objects[]={97,97,82,98,86,98,87,97,97,97,97,82,82,82,86,83,97,82,82,86,98};
    if(Type<4000||Type>4020) { return {}; }
    const int32 Object=Objects[Type-4000];
    return {Sounds[Type-4000],Object,Object==98?-25:Object==97||Object==87?-20:0};
}

ANativeWadImpact::ANativeWadImpact()
{
    PrimaryActorTick.bCanEverTick=true;
    Sprite=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("OriginalImpact"));SetRootComponent(Sprite);
    Sprite->SetCollisionEnabled(ECollisionEnabled::NoCollision);Sprite->SetCastShadow(false);
    Sprite->SetCanEverAffectNavigation(false);Sprite->SetAffectDistanceFieldLighting(false);
}

void ANativeWadImpact::Present(UWorld& World, int32 Type, const FVector& Position, UStaticMesh* Plane)
{
    // Impact actors are cosmetic and short lived. Spawn them at the confirmed
    // hit position on each machine, independent of its projectile channel.
    const auto Impact = GetWadProjectileImpact(Type);
    if (!Impact.Sound || World.GetNetMode() == NM_DedicatedServer) { return; }
    if (const auto* PC = NativeWadBillboard::LocalController(&World))
    {
        if (auto* Player = Cast<ANativeWadPlayer>(PC->GetPawn()))
        {
            NativeWadSpellFeedback::FCue Cue;
            Cue.Sound = Impact.Sound;
            Cue.AreaRadius = 800;
            NativeWadSpellFeedback::PresentAt(*Player, MakeArrayView(&Cue, 1), Position);
        }
    }
    const auto* Catalog = UNativeWadHudData::LoadCatalog();
    if (!Catalog) { return; }
    if (const auto* Art = Catalog->ProjectileImpactArt.Find(Impact.ObjectType))
    {
        if (auto* Visual = World.SpawnActor<ANativeWadImpact>(Position + FVector(0, 0, Impact.ZOffset), FRotator::ZeroRotator))
        {
            Visual->Configure(Plane, *Art);
        }
    }
    const auto* Flame = Impact.ObjectType == 98 ? Catalog->ProjectileImpactArt.Find(85) : nullptr;
    if (!Flame) { return; }
    for (int32 Index = 0; Index < 3; ++Index)
    {
        if (auto* Visual = World.SpawnActor<ANativeWadImpact>(Position, FRotator::ZeroRotator))
        {
            Visual->Configure(Plane, *Flame);
            Visual->ConfigureFlame(SourceShrapnelVelocity(FMath::RandRange(0,32767), FMath::RandRange(0,32767),
                FMath::RandRange(0,32767), FMath::RandRange(0,32767), FMath::RandRange(0,32767)));
        }
    }
}
void ANativeWadImpact::Configure(UStaticMesh* Plane,const FWadSceneryDefinition& Art)
{
    Definition=Art;Sprite->SetStaticMesh(Plane);Age=0;Frame=INDEX_NONE;Tick(0);
}
FVector ANativeWadImpact::SourceShrapnelVelocity(int32 A,int32 B,int32 C,int32 D,int32 E)
{
    // EFX.C raw 16.16 XV/YV and source ZV; OBJMOVE.C advances XY /8 and Z <<4.
    return FVector((A-B)*30.0*70/(8*65536),(C-D)*30.0*70/(8*65536),E*70.0/4096);
}
void ANativeWadImpact::ConfigureFlame(const FVector& InVelocity)
{ bFlame=true;Velocity=InVelocity; }
void ANativeWadImpact::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    // EFX.C adds NO_SHADING to both generic explosions and shrapnel.
    NativeWadSpriteLighting::Apply(*Sprite,0,uint16(Definition.SourceAttributes|NativeWadSpriteLighting::NoShading));
    Age+=FMath::Max(0.0f,DeltaSeconds);
    if(bFlame)
    {
        if(Age>=80.0/70.0) { Destroy();return; }
        const double Gravity=GetWorld()->GetGravityZ();
        const FVector End=GetActorLocation()+Velocity*DeltaSeconds+FVector(0,0,.5*Gravity*DeltaSeconds*DeltaSeconds);
        FHitResult Hit;FCollisionQueryParams Query(SCENE_QUERY_STAT(WadFlameShrapnel),false,this);
        if(GetWorld()->LineTraceSingleByChannel(Hit,GetActorLocation(),End,ECC_WorldStatic,Query))
        { SetActorLocation(Hit.Location);Velocity=FVector::ZeroVector; }
        else { SetActorLocation(End);Velocity.Z+=Gravity*DeltaSeconds; }
    }
    int32 Index=FMath::FloorToInt(Age*70.0/FMath::Max(1,Definition.FrameTicks));
    if(bFlame&&!Definition.Frames.IsEmpty()) { Index%=Definition.Frames.Num(); }
    if(!Definition.Frames.IsValidIndex(Index)) { Destroy();return; }
    if(Index!=Frame&&!Definition.Frames[Index].Views.IsEmpty())
    {
        const auto& View=Definition.Frames[Index].Views[0];
        Sprite->SetMaterial(0,View.Material);Sprite->SetRelativeScale3D(FVector(View.Size.X*.01,View.Size.Y*.01,1));Frame=Index;
    }
    if(const auto* Controller=NativeWadBillboard::LocalController(GetWorld())) { NativeWadBillboard::AlignToCamera(*Sprite,*Controller); }
}
