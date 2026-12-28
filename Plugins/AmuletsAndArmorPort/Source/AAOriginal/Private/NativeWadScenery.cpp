#include "NativeWadScenery.h"
#include "NativeWadSpriteLighting.h"
#include "NativeWadEncounter.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "NativeWadBillboard.h"
#include "NativeWadLevel.h"
#include "NativeWadRules.h"
#include "NativeWadObjectSupport.h"
#include "NativeWadHudData.h"
#include "EngineUtils.h"
#include "TimerManager.h"

ANativeWadScenery::ANativeWadScenery()
{
    // Ordinary decorations are complete in the map package. Wake only the
    // actors with a changed script heading or a changed support offset.
    bReplicates = true;
    bAlwaysRelevant = true;
    NetDormancy = DORM_Initial;
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickGroup = TG_PostUpdateWork;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Anchor")));

    Obstacle = CreateDefaultSubobject<UBoxComponent>(TEXT("Obstacle"));
    Obstacle->SetupAttachment(GetRootComponent());
    Obstacle->SetAbsolute(false, true, false);
    Obstacle->SetCollisionResponseToAllChannels(ECR_Ignore);
    Obstacle->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
    Obstacle->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
    Obstacle->SetGenerateOverlapEvents(false);
    Obstacle->SetCanEverAffectNavigation(false);

    Sprite = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Sprite"));
    Sprite->SetupAttachment(GetRootComponent());
    Sprite->SetAbsolute(false, true, false);
    Sprite->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Sprite->SetCastShadow(false);
    Sprite->SetCanEverAffectNavigation(false);
    Sprite->SetAffectDistanceFieldLighting(false);
}

void ANativeWadScenery::Configure(ANativeWadLevel& Level, UStaticMesh* Plane, const FWadSceneryDefinition& InDefinition,
    int32 InSector, int32 InThingId, bool bPreserveOverrides, int32 InSourceType)
{
    const FTransform PreviousTransform = GetActorTransform();
    const int32 OldFrame = FMath::Max(0, CurrentFrame);
    const int32 OldAngle = FMath::Max(0, CurrentAngle);
    if (bPreserveOverrides && Definition.Frames.IsValidIndex(OldFrame)
        && Definition.Frames[OldFrame].Views.IsValidIndex(OldAngle))
    {
        UMaterialInterface* Material = Sprite->GetMaterial(0);
        if (Material && Material != Definition.Frames[OldFrame].Views[OldAngle].Material)
        { SpriteMaterialOverride = Material; }
    }
    else if (!bPreserveOverrides) { SpriteMaterialOverride = nullptr; }
    WadLevel = &Level;
    Definition = InDefinition;
    Sector = InSector;
    ThingId = InThingId;
    SourceType = InSourceType;
    MountOffset = 0.0;
    PickupSupportLift = 0.0;
    bHasMountedZ = false;

    Sprite->SetStaticMesh(Plane);
    Sprite->SetWorldRotation(FRotator(0, 90, 90));
    InitializeMount();
    if (bPreserveOverrides)
    {
        MountOffset = PreviousTransform.GetLocation().Z - GetActorLocation().Z;
        SetActorTransform(PreviousTransform);
        LastMountedZ = PreviousTransform.GetLocation().Z;
        bHasMountedZ = true;
    }
}

void ANativeWadScenery::BeginPlay()
{
    Super::BeginPlay();
    Random.Initialize(ThingId);
    if (!Definition.Frames.IsEmpty())
    {
        InitializeMount();
    }
}

uint16 ANativeWadScenery::GetSourceAngle() const
{
    return uint16(FMath::RoundToInt(GetActorRotation().Yaw * (65536.0 / 360.0)));
}

void ANativeWadScenery::SetSourceAngle(uint16 Angle)
{
    if (!HasAuthority()) { return; }
    if (GetNetMode() != NM_Standalone)
    {
        FlushNetDormancy();
        SharedAngle = Angle;
    }
    SetActorRotation(FRotator(0, Angle * (360.0 / 65536.0), 0));
}

void ANativeWadScenery::SetPickup(ANativeWadPickup* Item)
{
    Pickup = Item;
}

ANativeWadPickup* ANativeWadScenery::GetPickup() const
{
    return IsValid(Pickup) ? Pickup.Get() : nullptr;
}

void ANativeWadScenery::InitializeMount()
{
    if (Definition.Frames.IsEmpty() || Definition.Frames[0].Views.IsEmpty()) { return; }
    Sprite->SetVisibility((Definition.SourceAttributes & 0x0004) == 0, true);
    const double HalfHeight = Definition.Frames[0].Views[0].Size.Y * 0.5;
    Obstacle->SetBoxExtent(FVector(Definition.Radius, Definition.Radius, HalfHeight));
    Obstacle->SetRelativeLocation(FVector(0, 0, Definition.bHanging ? -HalfHeight : HalfHeight));
    Obstacle->SetWorldRotation(FRotator::ZeroRotator);
    Obstacle->SetCollisionEnabled(Definition.bPassable ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryOnly);
    Sprite->SetAbsolute(false, true, false);
    SetView(0, 0);
    UpdateElevation();
}

void ANativeWadScenery::UpdateElevation()
{
    FVector2D Heights;
    if (!WadLevel || !WadLevel->GetSectorSurfaceHeights(Sector, Heights))
    {
        return;
    }
    const double Height = Definition.Frames[0].Views[0].Size.Y;
    const double Floor = Definition.bStaysAboveLiquid ? Heights.X : WadLevel->GetWalkingHeight(Sector);
    const double Mount = Definition.bHanging ? Heights.Y
        : FMath::Max(Floor, FMath::Min(Floor + (Definition.bRaised ? 32.0 : 0.0), Heights.Y - Height));
    // Retain explicit actor Z edits while continuing to track the moving source surface.
    if (bHasMountedZ && !FMath::IsNearlyEqual(GetActorLocation().Z, LastMountedZ))
    { MountOffset += GetActorLocation().Z - LastMountedZ; }
    const double WorldZ = WadLevel->GetActorLocation().Z + Mount + MountOffset + (Definition.bHanging?0.0:PickupSupportLift);
    LastMountedZ = WorldZ;
    bHasMountedZ = true;
    if (!FMath::IsNearlyEqual(GetActorLocation().Z, WorldZ))
    {
        FVector Location = GetActorLocation();
        Location.Z = WorldZ;
        SetActorLocation(Location);
    }
}

void ANativeWadScenery::SetView(int32 Frame, int32 Angle)
{
    const FWadSceneryView& View = Definition.Frames[Frame].Views[Angle];
    const double Width = View.bMirrored ? -View.Size.X : View.Size.X;
    Sprite->SetMaterial(0, SpriteMaterialOverride ? SpriteMaterialOverride.Get() : View.Material.Get());
    Sprite->SetRelativeScale3D(FVector(Width * 0.01, View.Size.Y * 0.01, 1.0));
    const double HalfHeight = View.Size.Y * 0.5;
    Sprite->SetRelativeLocation(FVector(0, 0, Definition.bHanging ? -HalfHeight : HalfHeight));
    CurrentFrame = Frame;
    CurrentAngle = Angle;
}

void ANativeWadScenery::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (Definition.Frames.IsEmpty())
    {
        return;
    }

    UpdateElevation();
    NativeWadSpriteLighting::Apply(*Sprite,SourceType,Definition.SourceAttributes,Sector);
    const APlayerController* Controller = NativeWadBillboard::LocalController(GetWorld());
    if (!Controller || !Controller->GetViewTarget())
    {
        return;
    }

    int32 Frame = FMath::Max(0, CurrentFrame);
    const int32 FrameCount = Definition.Frames.Num();
    if (FrameCount > 1 && Definition.FrameTicks > 0)
    {
        FrameTime += DeltaSeconds;
        const double Interval = Definition.FrameTicks / double(NativeWadRules::TicksPerSecond);
        while (FrameTime >= Interval)
        {
            FrameTime -= Interval;
            switch (Definition.AnimationType)
            {
            case 1: // Bounce at both endpoints.
            {
                const int32 Period = 2 * (FrameCount - 1);
                AnimationStep = (AnimationStep + 1) % Period;
                Frame = FMath::Min(AnimationStep, Period - AnimationStep);
                break;
            }
            case 2:
                Frame = Random.RandRange(0, FrameCount - 1);
                break;
            default:
                Frame = (Frame + 1) % FrameCount;
                break;
            }
        }
    }

    const FVector Facing = NativeWadBillboard::AlignToCamera(*Sprite, *Controller);
    if (Facing.IsNearlyZero())
    {
        return;
    }
    const int32 Views = Definition.Frames[Frame].Views.Num();
    const double Step = 360.0 / Views;
    const double RelativeYaw = FRotator::ClampAxis(GetActorRotation().Yaw - Facing.Rotation().Yaw);
    const int32 Angle = FMath::RoundToInt(RelativeYaw / Step) % Views;
    if (Frame != CurrentFrame || Angle != CurrentAngle)
    {
        SetView(Frame, Angle);
    }
}

double ANativeWadScenery::GetSourceUnstackedMount() const
{
    FVector2D Heights;
    if(!WadLevel||Definition.Frames.IsEmpty()||Definition.Frames[0].Views.IsEmpty()
        ||!WadLevel->GetSectorSurfaceHeights(Sector,Heights)){return GetActorLocation().Z-PickupSupportLift;}
    const double Height=Definition.Frames[0].Views[0].Size.Y;
    const double Floor=Definition.bStaysAboveLiquid?Heights.X:WadLevel->GetWalkingHeight(Sector);
    const double Mount=Definition.bHanging?Heights.Y:FMath::Max(Floor,FMath::Min(Floor+(Definition.bRaised?32.0:0.0),Heights.Y-Height));
    return WadLevel->GetActorLocation().Z+Mount+MountOffset;
}

double ANativeWadScenery::GetSourceSupportTop() const
{
    if(Definition.Frames.IsEmpty()||Definition.Frames[0].Views.IsEmpty()){return GetSourceUnstackedMount();}
    return GetSourceUnstackedMount()+(Definition.bHanging?0.0:PickupSupportLift+Definition.Frames[0].Views[0].Size.Y);
}

void ANativeWadScenery::SetSourceBottom(double WorldBottom)
{
    if(!FMath::IsFinite(WorldBottom)||Definition.Frames.IsEmpty()||Definition.Frames[0].Views.IsEmpty()) { return; }
    if (HasAuthority() && GetNetMode() != NM_Standalone) { FlushNetDormancy(); }
    const double Anchor=WorldBottom+(Definition.bHanging?Definition.Frames[0].Views[0].Size.Y:0.0);
    const double Current=GetSourceUnstackedMount()+(Definition.bHanging?0.0:PickupSupportLift);
    MountOffset+=Anchor-Current;
    FVector Position=GetActorLocation();Position.Z=Anchor;SetActorLocation(Position);
    LastMountedZ=Anchor;bHasMountedZ=true;
}

void ANativeWadScenery::RefreshSourceCeilingMount(const ANativeWadLevel& Level, int32 ChangedSector)
{
    // MAP.C MapSetCeilingHeight moves ceiling-stuck objects synchronously.
    // Reuse mount ownership/artist-offset handling without advancing animation,
    // visibility, sprite lighting, RNG or unrelated actors' tick state.
    if (WadLevel == &Level && Sector == ChangedSector && Definition.bHanging
        && !Definition.Frames.IsEmpty() && !Definition.Frames[0].Views.IsEmpty())
    {
        UpdateElevation();
    }
}

void ANativeWadScenery::SetPickupSupportLift(double Lift)
{
    const double NewLift=FMath::IsFinite(Lift)?FMath::Max(0.0,Lift):0.0;
    if (HasAuthority() && NewLift != PickupSupportLift && GetNetMode() != NM_Standalone) { FlushNetDormancy(); }
    PickupSupportLift=NewLift;
    UpdateElevation();
}

bool UNativeWadPickupSupportWorld::DoesSupportWorldType(EWorldType::Type Type) const
{return Type==EWorldType::Game||Type==EWorldType::PIE;}
void UNativeWadPickupSupportWorld::OnWorldBeginPlay(UWorld& World)
{
    Super::OnWorldBeginPlay(World);
    World.GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this,[this]
    {if(UWorld* Current=GetWorld()){InitializeWadPickupSupports(*Current);}}));
}

void InitializeWadPickupSupports(UWorld& World)
{
    if (World.GetNetMode() == NM_Client) { return; }
    using namespace NativeWadObjectSupport;
    ANativeWadLevel* Level=nullptr;for(TActorIterator<ANativeWadLevel> It(&World);It;++It){Level=*It;break;}
    if(!Level){return;}
    const auto* Catalog=UNativeWadHudData::LoadCatalog();if(!Catalog){return;}
    struct FEntry{ANativeWadScenery* Actor=nullptr;FObject Object;};
    TArray<FEntry> Sources;
    for(TActorIterator<ANativeWadScenery> It(&World);It;++It)
    {
        const auto& D=It->GetSceneryDefinition();
        if(It->IsHidden()||(D.SourceAttributes&1)||D.Frames.IsEmpty()||D.Frames[0].Views.IsEmpty()){continue;}
        FObject Object;Object.Thing=It->GetSourceThingId();Object.XY=FVector2D(It->GetActorLocation());
        Object.Radius=D.Radius;Object.Height=D.Frames[0].Views[0].Size.Y;Object.Attributes=D.SourceAttributes;
        Object.Bottom=It->GetSourceSupportTop()-Object.Height;
        Sources.Add({*It,Object});
    }
    Sources.Sort([](const FEntry& A,const FEntry& B)
    {return A.Object.Thing==B.Object.Thing?A.Actor->GetPathName()<B.Actor->GetPathName():A.Object.Thing<B.Object.Thing;});
    // Insert each source square in64-unit spatial bins. Query only the moving
    // item's square; deduplicate and restore source order before the pure rule.
    TMap<FIntPoint,TArray<int32>> Bins;
    const auto Cell=[](double Value){return FMath::FloorToInt32(Value/64.0);};
    for(int32 I=0;I<Sources.Num();++I)
    {
        const auto& O=Sources[I].Object;
        for(int32 Y=Cell(O.XY.Y-O.Radius);Y<=Cell(O.XY.Y+O.Radius);++Y)
        {for(int32 X=Cell(O.XY.X-O.Radius);X<=Cell(O.XY.X+O.Radius);++X){Bins.FindOrAdd({X,Y}).Add(I);}}
    }
    int32 Initialized=0;
    for(TActorIterator<ANativeWadPickup> It(&World);It;++It)
    {
        if(It->IsDropped()||!It->IsAvailable()||It->HasSourceSupportCache()){continue;}
        const auto* Rules=Catalog->ItemDetails.Find(It->GetItemType());
        if(!Rules||Rules->SpriteSize.Y<=0){continue;}
        const auto* Scene=It->GetSourceScenery();const auto* D=Scene?&Scene->GetSceneryDefinition():nullptr;
        const FVector2D XY(It->GetActorLocation());
        const int32 Sector=Level->FindWadSector(XY);FVector2D Heights;
        if(Sector==INDEX_NONE||!Level->GetSectorSurfaceHeights(Sector,Heights)){continue;}
        if(D&&(D->Frames.IsEmpty()||D->Frames[0].Views.IsEmpty())){continue;}
        const bool Hanging=D?D->bHanging:It->IsSourceHanging();
        if(Hanging){continue;}
        const double Height=D?D->Frames[0].Views[0].Size.Y:Rules->SpriteSize.Y;
        const double BaseFloor=Level->GetActorLocation().Z+(((D&&D->bStaysAboveLiquid)||(It->GetSourceMoveAttributes()&256))?Heights.X:Level->GetWalkingHeight(Sector));
        FObject Moving;Moving.Thing=Scene?Scene->GetSourceThingId():INDEX_NONE;Moving.XY=XY;
        Moving.Radius=D?D->Radius:Rules->WorldRadius;Moving.Height=int32(Height);Moving.Attributes=D?D->SourceAttributes:Rules->WorldAttributes;
        Moving.Bottom=Scene?Scene->GetSourceUnstackedMount():It->GetActorLocation().Z-Height*0.5;
        TSet<int32> Unique;
        for(int32 Y=Cell(XY.Y-Moving.Radius);Y<=Cell(XY.Y+Moving.Radius);++Y)
        {for(int32 X=Cell(XY.X-Moving.Radius);X<=Cell(XY.X+Moving.Radius);++X)
            {if(const auto* Found=Bins.Find({X,Y})){for(int32 I:*Found){Unique.Add(I);}}}}
        TArray<int32> Order=Unique.Array();Order.Sort();
        TArray<ANativeWadScenery*> Candidates;
        for(int32 I:Order)
        {
            const auto& E=Sources[I];const auto& O=E.Object;
            if(E.Actor==Scene||FMath::Abs(XY.X-O.XY.X)>Moving.Radius+O.Radius||FMath::Abs(XY.Y-O.XY.Y)>Moving.Radius+O.Radius){continue;}
            Candidates.Add(E.Actor);
        }
        It->InitializeSourceSupport(*Level,Sector,Moving.Bottom-BaseFloor,Height,Moving.Radius,Moving.Attributes,
            D?D->SourceMoveAttributes:It->GetSourceMoveAttributes(),Candidates);
        ++Initialized;
    }
    UE_LOG(LogTemp,Display,TEXT("Initialized cached source support for%d authored pickups from%d solid scenery records."),Initialized,Sources.Num());
}
