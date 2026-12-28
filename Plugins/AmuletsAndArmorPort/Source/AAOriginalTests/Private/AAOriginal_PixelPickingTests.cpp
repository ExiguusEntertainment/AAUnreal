#include "Misc/AutomationTest.h"
#include "NativeWadArt.h"
#include "../../AAOriginal/Private/NativeWadPicking.h"
#include "Engine/Texture2D.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "StaticMeshResources.h"
#include "NativeWadPlayer.h"
#include "NativeWadEncounter.h"
#include "NativeWadScenery.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerInput.h"
#include "InputKeyEventArgs.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "Components/CapsuleComponent.h"
#include "NativeWadLevel.h"
#include "UObject/UnrealType.h"
#include "Components/BoxComponent.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceConstant.h"
#include "Materials/MaterialExpressionTextureSample.h"
#include "TextureResource.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalPickingMaterialCoverage,"AAOriginal.WAD.Interface.PickingEffectiveMaterialCoverage",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalPickingMaterialCoverage::RunTest(const FString&)
{
    auto* Texture=NewObject<UTexture2D>();FWadArtProvenance P;P.Encoding=EWadArtEncoding::Sprite;P.OriginalSize={4,4};P.bZeroTransparent=true;
    P.ResourcePath=TEXT("OBJS/PICKMATERIAL.CPC");P.SourceSHA1=FString::ChrN(40,'0');P.MipSHA1.Add(P.SourceSHA1);
    if(!NativeWadArt::RecordSource(*Texture,P)){return false;}
    auto* Base=NewObject<UMaterial>();Base->SetShadingModel(MSM_Unlit);Base->BlendMode=BLEND_Masked;Base->TwoSided=true;
    auto* Sample=NewObject<UMaterialExpressionTextureSample>(Base);Sample->Texture=Texture;
    Base->GetExpressionCollection().AddExpression(Sample);Base->GetEditorOnlyData()->EmissiveColor.Connect(0,Sample);Base->GetEditorOnlyData()->OpacityMask.Connect(4,Sample);
    TestTrue(TEXT("Actual canonical source coverage is recognized"),NativeWadArt::PickingTexture(*Base)==Texture);
    auto* Instance=NewObject<UMaterialInstanceConstant>();Instance->SetParentEditorOnly(Base,false);Instance->UpdateOverridableBaseProperties();
    TestTrue(TEXT("An unchanged instance retains its actual parent's source mask"),NativeWadArt::PickingTexture(*Instance)==Texture);
    Instance->BasePropertyOverrides.bOverride_BlendMode=true;Instance->BasePropertyOverrides.BlendMode=BLEND_Opaque;Instance->UpdateOverridableBaseProperties();
    TestEqual(TEXT("Fixture really changes effective rendered blend mode"),Instance->GetBlendMode(),BLEND_Opaque);
    TestNull(TEXT("Opaque instance cannot borrow its parent's transparent source holes"),NativeWadArt::PickingTexture(*Instance));
    Instance->BasePropertyOverrides=FMaterialInstanceBasePropertyOverrides();Instance->BasePropertyOverrides.bOverride_TwoSided=true;
    Instance->BasePropertyOverrides.TwoSided=false;Instance->UpdateOverridableBaseProperties();
    TestFalse(TEXT("Fixture really changes effective face visibility"),Instance->IsTwoSided());
    TestNull(TEXT("Coverage-changing one-sided instance is conservatively refused"),NativeWadArt::PickingTexture(*Instance));
    Instance->BasePropertyOverrides=FMaterialInstanceBasePropertyOverrides();Instance->BasePropertyOverrides.bOverride_OpacityMaskClipValue=true;
    Instance->BasePropertyOverrides.OpacityMaskClipValue=1.1f;Instance->UpdateOverridableBaseProperties();
    TestTrue(TEXT("Fixture really changes effective opacity clip"),Instance->GetOpacityMaskClipValue()!=Base->GetOpacityMaskClipValue());
    TestNull(TEXT("An effectively invisible clipped instance cannot retain source picking"),NativeWadArt::PickingTexture(*Instance));
    Instance->BasePropertyOverrides=FMaterialInstanceBasePropertyOverrides();Instance->UpdateOverridableBaseProperties();
    TestTrue(TEXT("Removing actual coverage overrides restores supported picking"),NativeWadArt::PickingTexture(*Instance)==Texture);
    Sample->ConstCoordinate=1;
    TestNull(TEXT("Implicit UV1 is refused because native plane picking samples UV0"),NativeWadArt::PickingTexture(*Base));
    Sample->ConstCoordinate=0;
    TestTrue(TEXT("Restoring the actual source UV0 binding restores picking"),NativeWadArt::PickingTexture(*Base)==Texture);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalPickingMask,"AAOriginal.WAD.Interface.CookedPickingCoverage",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalPickingMask::RunTest(const FString&)
{
    auto* Texture=NewObject<UTexture2D>();FWadArtProvenance P;
    P.Encoding=EWadArtEncoding::Sprite;P.Palette=EWadArtPalette::WorldStandard;
    P.ResourcePath=TEXT("OBJS/PICKTEST.CPC");P.OriginalSize={4,3};P.bZeroTransparent=true;
    P.SourceSHA1=FString::ChrN(40,'0');P.MipSHA1.Add(P.SourceSHA1);
    if(!TestTrue(TEXT("Valid source provenance"),NativeWadArt::RecordSource(*Texture,P))){return false;}
    TArray<FColor> Pixels;Pixels.Init(FColor::Transparent,12);Pixels[0]=Pixels[7]=Pixels[8]=Pixels[11]=FColor::White;
    TestTrue(TEXT("Source alpha packs across byte and row boundaries"),NativeWadArt::RecordOpacity(*Texture,P.OriginalSize,Pixels));
    for(int32 I=0;I<12;++I){TestEqual(TEXT("Each original nonzero pixel is preserved"),NativeWadArt::IsOpaque(*Texture,I%4,I/4),Pixels[I].A!=0);}
    TestFalse(TEXT("Negative pixel cannot wrap"),NativeWadArt::IsOpaque(*Texture,-1,1));
    TestFalse(TEXT("Right edge cannot wrap"),NativeWadArt::IsOpaque(*Texture,4,1));
    TestFalse(TEXT("Malformed new payload refuses"),NativeWadArt::RecordOpacity(*Texture,{3,4},Pixels));
    TestTrue(TEXT("Rejected update preserves previous coverage"),NativeWadArt::HasOpacity(*Texture));
    P.MipSHA1[0]=FString::ChrN(40,'1');NativeWadArt::RecordSource(*Texture,P);
    TestFalse(TEXT("Changing a frame invalidates old pixels"),NativeWadArt::HasOpacity(*Texture));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalOpaqueScenePicking,"AAOriginal.WAD.Interface.OpaqueScenePicking",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalOpaqueScenePicking::RunTest(const FString&)
{
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);if(!World){return false;}
    ON_SCOPE_EXIT{World->DestroyWorld(false);};
    auto* Player=World->SpawnActor<ANativeWadPlayer>();
    auto* Plane=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane"));
    if(!Player||!Plane){return false;}
    const auto MakeTexture=[](const TArray<FColor>& Pixels)
    {
        auto* T=UTexture2D::CreateTransient(4,4,PF_B8G8R8A8);auto& Mip=T->GetPlatformData()->Mips[0];
        void* Data=Mip.BulkData.Lock(LOCK_READ_WRITE);FMemory::Memcpy(Data,Pixels.GetData(),Pixels.Num()*sizeof(FColor));Mip.BulkData.Unlock();
        FWadArtProvenance P;P.Encoding=EWadArtEncoding::Sprite;P.OriginalSize={4,4};P.bZeroTransparent=true;
        P.ResourcePath=TEXT("OBJS/PICKFIXTURE.CPC");P.SourceSHA1=FString::ChrN(40,'0');
        P.MipSHA1.Add(NativeWadArt::SHA1(MakeArrayView(reinterpret_cast<const uint8*>(Pixels.GetData()),Pixels.Num()*int32(sizeof(FColor)))));
        NativeWadArt::RecordSource(*T,P);NativeWadArt::RecordOpacity(*T,{4,4},Pixels);T->UpdateResource();return T;
    };
    const auto MakeMaterial=[](UTexture2D* Texture)
    {
        auto* M=NewObject<UMaterial>();M->BlendMode=BLEND_Masked;M->TwoSided=true;M->SetShadingModel(MSM_Unlit);
        auto* Sample=NewObject<UMaterialExpressionTextureSample>(M);Sample->Texture=Texture;
        M->GetExpressionCollection().Expressions.Add(Sample);
        M->GetEditorOnlyData()->EmissiveColor.Connect(0,Sample);M->GetEditorOnlyData()->OpacityMask.Connect(4,Sample);
        M->PostEditChange();return M;
    };
    TArray<FColor> ClearCenter;ClearCenter.Init(FColor::White,16);
    for(int32 Y=1;Y<=2;++Y){for(int32 X=1;X<=2;++X){ClearCenter[Y*4+X]=FColor::Transparent;}}
    TArray<FColor> Solid;Solid.Init(FColor::White,16);
    auto* Front=World->SpawnActor<ANativeWadPickup>(FVector(100,0,Player->GetPawnViewLocation().Z),FRotator::ZeroRotator);
    auto* Back=World->SpawnActor<ANativeWadPickup>(FVector(120,0,Player->GetPawnViewLocation().Z),FRotator::ZeroRotator);
    if(!Front||!Back){return false;}
    Front->ConfigureAuthored(Plane,MakeMaterial(MakeTexture(ClearCenter)),200,0,{100,100},0,true,nullptr);
    Back->ConfigureAuthored(Plane,MakeMaterial(MakeTexture(Solid)),201,0,{100,100},0,true,nullptr);
    const auto Face=[](AActor& Actor)
    {
        TInlineComponentArray<UStaticMeshComponent*> Meshes(&Actor);
        for(auto* M:Meshes){M->SetWorldRotation(FRotator(90,0,0));}
    };
    Face(*Front);Face(*Back);
    TestTrue(TEXT("Transparent source pixels reveal rear object despite front interaction sphere"),NativeWadPicking::FindAt(*Player,{},1)==Back);
    TInlineComponentArray<UStaticMeshComponent*> FrontMeshes(Front);
    FrontMeshes[0]->SetMaterial(0,MakeMaterial(MakeTexture(Solid)));
    TestTrue(TEXT("Opaque source pixels select the nearer visible plane"),NativeWadPicking::FindAt(*Player,{},1)==Front);
    auto* Wall=World->SpawnActor<AActor>();auto* Box=NewObject<UBoxComponent>(Wall);
    Wall->SetRootComponent(Box);Wall->AddInstanceComponent(Box);Box->SetBoxExtent(FVector(1,30,30));
    Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);Box->SetCollisionResponseToAllChannels(ECR_Block);
    Box->RegisterComponent();Wall->SetActorLocation(FVector(80,0,Player->GetPawnViewLocation().Z));
    TestNull(TEXT("Real blocking world geometry hides both objects for the complete fallback"),NativeWadPicking::FindAt(*Player,{},1));
    Wall->Destroy();
    auto* Decor=World->SpawnActor<ANativeWadScenery>(FVector(60,0,Player->GetPawnViewLocation().Z),FRotator::ZeroRotator);
    TInlineComponentArray<UStaticMeshComponent*> DecorMeshes(Decor);
    DecorMeshes[0]->SetStaticMesh(Plane);DecorMeshes[0]->SetMaterial(0,MakeMaterial(MakeTexture(Solid)));DecorMeshes[0]->SetWorldScale3D(FVector(1));Face(*Decor);
    TestTrue(TEXT("An opaque non-grabbable object still occludes pickups behind it"),NativeWadPicking::FindAt(*Player,{},1)==Decor);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalPickingLowWall,"AAOriginal.WAD.Interface.SourceGrabMutualHeight",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalPickingLowWall::RunTest(const FString&)
{
    auto* Instance=NewObject<UGameInstance>(GEngine);Instance->InitializeStandalone();auto* World=Instance->GetWorld();
    if(!World){Instance->Shutdown();return false;}
    ON_SCOPE_EXIT{Instance->Shutdown();GEngine->DestroyWorldContext(World);World->DestroyWorld(false);};
    World->URL=FURL(nullptr,TEXT("/Game/Maps/L30?WadCreated=1?WadClass=4?WadHealth=100?WadFood=0?WadWater=0?WadItems=309?WadReady=-1"),TRAVEL_Absolute);
    auto* Level=World->SpawnActor<ANativeWadLevel>();auto* Player=World->SpawnActor<ANativeWadPlayer>();auto* Controller=World->SpawnActor<APlayerController>();
    if(!Level||!Player||!Controller){return false;}World->AddController(Controller);Controller->Possess(Player);Player->DispatchBeginPlay();
    Player->SetActorLocation(FVector(0,0,Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()));
    auto* Property=FindFProperty<FArrayProperty>(ANativeWadLevel::StaticClass(),TEXT("Sectors"));
    auto& Sectors=*Property->ContainerPtrToValuePtr<TArray<FAAWadNativeSector>>(Level);auto& Sector=Sectors.AddDefaulted_GetRef();
    Sector.RepairedBoundaryPoints={{-100,-100},{300,-100},{300,-100},{300,100},{300,100},{-100,100},{-100,100},{-100,-100}};
    Sector.Floor=NewObject<UStaticMeshComponent>(Level);Sector.Ceiling=NewObject<UStaticMeshComponent>(Level);
    for(auto* Component:{Sector.Floor.Get(),Sector.Ceiling.Get()}){Component->SetupAttachment(Level->GetRootComponent());Component->RegisterComponent();}
    Sector.Ceiling->SetRelativeLocation(FVector(0,0,128));Level->SetSectorFloorZ(0,0);
    auto* Texture=NewObject<UTexture2D>();FWadArtProvenance Source;Source.Encoding=EWadArtEncoding::Sprite;Source.OriginalSize={4,4};Source.bZeroTransparent=true;
    Source.ResourcePath=TEXT("OBJS/PICKHEIGHT.CPC");Source.SourceSHA1=FString::ChrN(40,'0');Source.MipSHA1.Add(Source.SourceSHA1);
    TArray<FColor> Pixels;Pixels.Init(FColor::White,16);
    if(!NativeWadArt::RecordSource(*Texture,Source)||!NativeWadArt::RecordOpacity(*Texture,{4,4},Pixels)){return false;}
    auto* Material=NewObject<UMaterial>();Material->BlendMode=BLEND_Masked;Material->TwoSided=true;Material->SetShadingModel(MSM_Unlit);
    auto* Sample=NewObject<UMaterialExpressionTextureSample>(Material);Sample->Texture=Texture;Material->GetExpressionCollection().AddExpression(Sample);
    Material->GetEditorOnlyData()->EmissiveColor.Connect(0,Sample);Material->GetEditorOnlyData()->OpacityMask.Connect(4,Sample);
    auto* Plane=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane"));if(!Plane){return false;}
    auto* Scenery=World->SpawnActor<ANativeWadScenery>(FVector(100,0,0),FRotator::ZeroRotator);
    auto* Pickup=World->SpawnActor<ANativeWadPickup>(FVector(100,0,10),FRotator::ZeroRotator);if(!Scenery||!Pickup){return false;}
    FWadSceneryDefinition Definition;Definition.bPassable=true;Definition.SourceAttributes=3;
    auto& View=Definition.Frames.AddDefaulted_GetRef().Views.AddDefaulted_GetRef();View.Material=Material;View.Size={20,20};
    Scenery->Configure(*Level,Plane,Definition,0,123,false,803);Scenery->SetPickup(Pickup);
    Pickup->ConfigureAuthored(Plane,Material,803,0,{20,20},0,true,Scenery);
    TInlineComponentArray<UStaticMeshComponent*> Meshes(Scenery);for(auto* Mesh:Meshes){Mesh->SetWorldRotation(FRotator(90,0,0));}
    Controller->SetControlRotation((FVector(100,0,10)-Player->GetPawnViewLocation()).Rotation());
    auto* Wall=World->SpawnActor<AActor>();auto* Box=NewObject<UBoxComponent>(Wall);Wall->SetRootComponent(Box);Wall->AddInstanceComponent(Box);
    Box->SetBoxExtent(FVector(1,30,2));Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);Box->SetCollisionResponseToAllChannels(ECR_Block);Box->RegisterComponent();Wall->SetActorLocation(FVector(50,0,2));
    TestTrue(TEXT("The camera actually sees the opaque item above the low wall"),NativeWadPicking::FindAt(*Player,{},1)==Scenery);
    TestTrue(TEXT("Fixture pickup center is above the wall while source bottom remains at player feet"),Pickup->GetActorLocation().Z>4&&FMath::IsNearlyZero(Scenery->GetSourceSupportTop()-20));
    const int32 Owned=Player->GetItemCount(803);
    const auto RequestPickup=[&](ANativeWadPickup* Item)
    {
        Player->ServerWadInventory_Implementation(uint8(ANativeWadPlayer::EInventoryAction::Pickup), INDEX_NONE,
            FVector2D::ZeroVector, Item, Player->InventoryOwnershipStamp());
    };
    RequestPickup(Pickup);
    TestTrue(TEXT("Authoritative pickup request also checks mutual-height wall occlusion"),
        IsValid(Pickup)&&Pickup->IsAvailable()&&Player->GetItemCount(803)==Owned);
    TestFalse(TEXT("Source mutual-bottom wall test refuses a visible item above a low wall"),NativeWadPicking::CollectFromView(*Player));
    TestTrue(TEXT("A blocked grab retains the actual world owner"),Pickup->IsAvailable());
    TestEqual(TEXT("A blocked grab cannot add inventory ownership"),Player->GetItemCount(803),Owned);
    Box->DestroyComponent();Wall->Destroy();
    TestTrue(TEXT("Removing only the actual low wall permits the same normal native grab"),NativeWadPicking::CollectFromView(*Player));
    TestEqual(TEXT("Exactly one original item transfers into actual inventory"),Player->GetItemCount(803),Owned+1);

    Controller->PlayerInput=NewObject<UPlayerInput>(Controller);
    const auto Key=[&](FKey K,EInputEvent Event)
    {
        Controller->InputKey(FInputKeyEventArgs(nullptr,IPlatformInputDeviceMapper::Get().GetDefaultInputDevice(),K,Event,FPlatformTime::Cycles64()));
        TArray<UInputComponent*> Empty;
        Controller->PlayerInput->ProcessInputStack(Empty,1.0f/70.0f,false);
    };
    const auto PlaceRing=[&]()
    {
        auto* Ring=World->SpawnActor<ANativeWadPickup>(FVector(100,0,10),FRotator::ZeroRotator);
        if(!Ring){return false;}
        Ring->ConfigureAuthored(Plane,Material,417,0,{20,20},0,true,nullptr);
        TInlineComponentArray<UStaticMeshComponent*> RingMeshes(Ring);
        for(auto* Mesh:RingMeshes){Mesh->SetWorldRotation(FRotator(90,0,0));}
        return NativeWadPicking::FindAt(*Player,{},1)==Ring;
    };
    Key(EKeys::LeftAlt,IE_Pressed);
    Key(EKeys::LeftShift,IE_Pressed);
    if(!TestTrue(TEXT("An Alt and Left Shift click takes the visible ring"),
        PlaceRing()&&NativeWadPicking::CollectAt(*Player,{},1))){return false;}
    TestEqual(TEXT("Left Shift overrides Alt and stores the ring"),Player->GetJewelryInventorySlot(NativeWadRules::Ring1Slot),INDEX_NONE);
    Key(EKeys::LeftShift,IE_Released);
    if(!TestTrue(TEXT("An Alt click takes the next visible ring"),
        PlaceRing()&&NativeWadPicking::CollectAt(*Player,{},1))){return false;}
    TestEqual(TEXT("Only the second ring goes to the free finger"),
        Player->GetJewelryInventorySlot(NativeWadRules::Ring1Slot),Player->GetCarriedItems().Num()-1);
    TestEqual(TEXT("Each click granted exactly one item"),Player->GetItemCount(417),2);
    Key(EKeys::LeftAlt,IE_Released);
    auto* Remote=World->SpawnActor<ANativeWadPickup>(FVector(244,0,10),FRotator::ZeroRotator);
    if(!Remote){return false;}
    Remote->ConfigureAuthored(Plane,Material,803,0,{20,20},0,true,nullptr);
    RequestPickup(Remote);
    TestTrue(TEXT("Naming a distant pickup cannot extend server reach"),
        IsValid(Remote)&&Remote->IsAvailable()&&Player->GetItemCount(803)==Owned+1);
    Remote->SetActorLocation(FVector(100,0,10));
    RequestPickup(Remote);
    TestEqual(TEXT("One in-range request transfers exactly one object"),Player->GetItemCount(803),Owned+2);
    RequestPickup(nullptr);
    TestEqual(TEXT("A missing target cannot create an object"),Player->GetItemCount(803),Owned+2);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalPickingProjection,"AAOriginal.WAD.Interface.SourcePickingProjection",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalPickingProjection::RunTest(const FString&)
{
    using namespace NativeWadPicking;
    TestTrue(TEXT("Range is XY, not a 3D sphere"),InGrabRange({},FVector(199,0,1000)));
    TestFalse(TEXT("Source exactly200 refuses"),InGrabRange({},FVector(200,0,0)));
    TestFalse(TEXT("Diagonal outside radius refuses"),InGrabRange({},FVector(150,150,0)));
    TestFalse(TEXT("Signed coordinates are floored before distance"),InGrabRange(FVector(-0.1,0,0),FVector(199.1,0,0)));
    const auto Offsets=PixelOffsets();TestEqual(TEXT("Center then complete5x5"),Offsets.Num(),26);
    TestEqual(TEXT("Center first"),Offsets[0],FIntPoint(0,0));
    TestEqual(TEXT("Source row-major fallback begins top left"),Offsets[1],FIntPoint(-2,-2));
    TestEqual(TEXT("Source row-major fallback ends bottom right"),Offsets.Last(),FIntPoint(2,2));
    auto* Mesh=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane"));
    if(!TestNotNull(TEXT("Actual imported sprite plane"),Mesh)){return false;}
    auto* Sprite=NewObject<UStaticMeshComponent>();Sprite->SetStaticMesh(Mesh);
    FVector2D UV;double Distance;
    TestTrue(TEXT("Actual plane center intersects"),PlaneUV(*Sprite,FVector(0,0,10),FVector(0,0,-1),UV,Distance));
    TestTrue(TEXT("Center UV is0.5"),UV.Equals(FVector2D(0.5),1e-6));
    TestEqual(TEXT("Ray parameter remains world distance"),Distance,10.0);
    TestFalse(TEXT("Outside plane refuses"),PlaneUV(*Sprite,FVector(51,0,10),FVector(0,0,-1),UV,Distance));
    TestFalse(TEXT("Behind viewer refuses"),PlaneUV(*Sprite,FVector(0,0,10),FVector(0,0,1),UV,Distance));
    const auto& LOD=Mesh->GetRenderData()->LODResources[0];
    for(uint32 I=0;I<LOD.VertexBuffers.PositionVertexBuffer.GetNumVertices();++I)
    {
        const FVector P(LOD.VertexBuffers.PositionVertexBuffer.VertexPosition(I));
        const FVector2f Actual=LOD.VertexBuffers.StaticMeshVertexBuffer.GetVertexUV(I,0);
        TestTrue(TEXT("Picking UV agrees with engine mesh vertexUV"),FVector2D(Actual).Equals(FVector2D((P.X+50)/100,(P.Y+50)/100),1e-6));
    }
    Sprite->SetWorldTransform(FTransform(FRotator(23,41,17),FVector(30,-20,50),FVector(-2,3,1)));
    const auto T=Sprite->GetComponentTransform();const auto O=T.TransformPosition(FVector(25,-25,10));
    const auto D=T.TransformVector(FVector(0,0,-1)).GetSafeNormal();
    TestTrue(TEXT("Translated rotated mirrored scaled plane intersects"),PlaneUV(*Sprite,O,D,UV,Distance));
    TestTrue(TEXT("Transform preserves texture-space selection"),UV.Equals(FVector2D(0.75,0.25),1e-6));
    return true;
}
