#include "NativeWadSourcePickingReview.h"
#include "NativeWadShippingReview.h"
#include "NativeWadPicking.h"
#include "NativeWadArt.h"
#include "NativeWadBillboard.h"
#include "NativeWadHudData.h"
#include "NativeWadOptions.h"
#include "NativeWadPlayer.h"
#include "NativeWadEncounter.h"
#include "NativeWadLevel.h"
#include "NativeWadScenery.h"
#include "NativeWadSpriteLighting.h"
#include "Components/StaticMeshComponent.h"
#include "Containers/Ticker.h"
#include "Dom/JsonObject.h"
#include "DynamicRHI.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "InputKeyEventArgs.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "Serialization/JsonSerializer.h"
#include "UnrealClient.h"
namespace
{
struct FSourceArt
{
    UMaterialInterface* Material=nullptr;UTexture2D* Texture=nullptr;FIntPoint Size;
    int32 Type=0;FIntPoint Opaque;
};
bool ReadArt(UMaterialInterface* Material,int32 Type,FSourceArt& Out)
{
    if(!Material){return false;}
    UTexture2D* Found=NativeWadArt::PickingTexture(*Material);
    if(!Found){return false;}const auto* P=NativeWadArt::GetSource(*Found);const auto Size=P->OriginalSize;
    double Best=DBL_MAX;FIntPoint Opaque(-1,-1);
    for(int32 Y=0;Y<Size.Y;++Y){for(int32 X=0;X<Size.X;++X){if(!NativeWadArt::IsOpaque(*Found,X,Y)){continue;}
        const double D=FMath::Square(X-Size.X*0.5)+FMath::Square(Y-Size.Y*0.5);if(D<Best){Best=D;Opaque={X,Y};}}}
    if(Opaque.X<0){return false;}Out={Material,Found,Size,Type,Opaque};return true;
}
struct FPickingReview
{
    FName Context;FString Output;int32 Step=0,Wait=0,SetupFrames=0;double Started=FPlatformTime::Seconds();
    TWeakObjectPtr<ANativeWadPlayer> Player;TWeakObjectPtr<APlayerController> Controller;
    struct FState{TWeakObjectPtr<AActor> Actor;bool Hidden,Tick,Collision;};TArray<FState> Original;
    TArray<TWeakObjectPtr<AActor>> Fixtures;FRotator OriginalView;bool OriginalLook=true,OriginalPlayerTick=true,bSetup=false,bLookRecorded=false,bLookPrepared=false,bFinishing=false,bRestoreLookStroke=false;FString EndingError,InitializationError;
    FSourceArt FrontArt,BackArt,DecorArt;FWadSceneryDefinition DecorDefinition;int32 DecorSector=0,DecorSource=0;
    TWeakObjectPtr<ANativeWadLevel> Level;TWeakObjectPtr<ANativeWadPickup> Front,Back;TWeakObjectPtr<ANativeWadScenery> Decor;
    TWeakObjectPtr<AActor> Wall;FVector Forward,Eye,Base;FRotator View;double Scale=1;FVector2D OpaquePoint,HolePoint,FallbackPoint,Center;
    FKey Held;TSharedPtr<FJsonObject> Proof=MakeShared<FJsonObject>();
    FVector2D Classic(FVector2D Point)const
    {int32 W,H;Controller->GetViewportSize(W,H);return (Point-(FVector2D(W,H)-FVector2D(320,200)*Scale)*0.5)/Scale;}
    bool InView(FVector2D Point)const{return FBox2D({6,5},{314,149}).IsInside(Classic(Point));}
    void Key(FKey K,EInputEvent E){Controller->InputKey(FInputKeyEventArgs(nullptr,IPlatformInputDeviceMapper::Get().GetDefaultInputDevice(),K,E,FPlatformTime::Cycles64()));}
    bool Stroke(FKey K)
    {if(Wait==0){Held=K;Key(K,IE_Pressed);}if(++Wait<3){return false;}Key(Held,IE_Released);Held=FKey();Wait=0;return true;}
    bool Click(FVector2D P){Controller->SetMouseLocation(FMath::RoundToInt(P.X),FMath::RoundToInt(P.Y));return Stroke(EKeys::LeftMouseButton);}
    FString ImagePath(const TCHAR* Name)const{return FPaths::GetPath(Output)/(FString(Name)+TEXT(".png"));}
    bool Image(const TCHAR* Name)
    {if(Wait==0){IFileManager::Get().Delete(*ImagePath(Name));FScreenshotRequest::RequestScreenshot(ImagePath(Name),true,false);}if(++Wait<15){return false;}Wait=0;return true;}
    UStaticMeshComponent* Mesh(AActor* A)const{return A?A->FindComponentByClass<UStaticMeshComponent>():nullptr;}
    FVector LocalPixel(const FSourceArt& Art,FIntPoint Pixel)const
    {return {(Pixel.X+0.5)/Art.Size.X*100-50,(Pixel.Y+0.5)/Art.Size.Y*100-50,0};}
    bool RawOpaque(AActor* A,const FSourceArt& Art,FVector2D P)const
    {
        FVector O,D;FVector2D UV;double Distance=0;auto* M=Mesh(A);
        if(!M||!Controller->DeprojectScreenPositionToWorld(P.X,P.Y,O,D)||!NativeWadPicking::PlaneUV(*M,Player->GetPawnViewLocation(),D,UV,Distance)){return false;}
        return NativeWadArt::IsOpaque(*Art.Texture,FMath::Clamp(FMath::FloorToInt(UV.X*Art.Size.X),0,Art.Size.X-1),FMath::Clamp(FMath::FloorToInt(UV.Y*Art.Size.Y),0,Art.Size.Y-1));
    }
    void SetupMesh(AActor& A,const FSourceArt& Art)
    {
        auto* M=Mesh(&A);M->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane")));M->SetMaterial(0,Art.Material);
        // Imported sprites use one world unit per original CPC pixel. Upscaling
        // tiny items changes the relationship between texels and the source 5x5 footprint.
        M->SetRelativeLocation(FVector::ZeroVector);M->SetWorldScale3D(FVector(Art.Size.X*0.01,Art.Size.Y*0.01,1));
        NativeWadBillboard::AlignToCamera(*M,*Controller);M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        M->SetVisibility(true);NativeWadSpriteLighting::Apply(*M,Art.Type,TOptional<uint16>(0x40));
        A.SetActorTickEnabled(false);
    }
    ANativeWadPickup* Spawn(const FSourceArt& Art,FVector Location)
    {
        FActorSpawnParameters Params;Params.ObjectFlags|=RF_Transient;Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        auto* A=Player->GetWorld()->SpawnActor<ANativeWadPickup>(Location,FRotator::ZeroRotator,Params);if(!A){return nullptr;}
        A->ConfigureAuthored(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane")),Art.Material,Art.Type,0,Art.Size,0,true,nullptr);
        SetupMesh(*A,Art);Fixtures.Add(A);return A;
    }
    void Remove(AActor* A){if(A){A->Destroy();}}
    bool ClearOwned()
    {
        for(int32 Type:{FrontArt.Type,BackArt.Type}){while(Player->GetItemCount(Type)>0){if(!Player->ConsumeItem(Type)){return false;}}}
        return Player->GetCarriedItems().IsEmpty()&&Player->GetMouseHandItem()==0;
    }
    bool Finish(const FString& Error=FString())
    {
        if(!bFinishing)
        {
            bFinishing=true;EndingError=Error;
            if(Controller.IsValid()&&Held.IsValid()){Key(Held,IE_Released);}Held=FKey();Wait=0;
            if(Player.IsValid()&&bSetup&&!ClearOwned()&&EndingError.IsEmpty()){EndingError=TEXT("Fixture-owned items could not be removed during cleanup.");}
            for(auto& A:Fixtures){if(A.IsValid()){A->Destroy();}}
            for(const auto& S:Original){if(S.Actor.IsValid()){S.Actor->SetActorHiddenInGame(S.Hidden);S.Actor->SetActorEnableCollision(S.Collision);S.Actor->SetActorTickEnabled(S.Tick);}}
            if(Player.IsValid()&&bSetup){Player->SetActorTickEnabled(OriginalPlayerTick);}
            if(Controller.IsValid()&&bSetup){Controller->SetControlRotation(OriginalView);}
        }
        if(Player.IsValid()&&Controller.IsValid()&&bLookRecorded&&(bRestoreLookStroke||Player->IsMouseLook()!=OriginalLook))
        {
            bRestoreLookStroke=true;
            const FKey Look=NativeWadOptions::GetGameplayKey(TEXT("MouseLook"));
            if(Look.IsValid())
            {
                if(!Stroke(Look)){return true;}
                bRestoreLookStroke=false;
                if(Player->IsMouseLook()!=OriginalLook){EndingError+=TEXT(" MouseLook input did not restore original mode.");}
            }
            else {EndingError+=TEXT(" Configured MouseLook key is missing during cleanup.");}
        }
        Proof->SetStringField(TEXT("collection_destination"),TEXT("bag"));
        Proof->SetBoolField(TEXT("passed"),EndingError.IsEmpty());Proof->SetStringField(TEXT("error"),EndingError);
        Proof->SetStringField(TEXT("scope"),TEXT("Declared isolated original-CPC fixture. Temporary sprites, wall, visibility/collision/ticking and camera are restored/removed; collected fixture ownership is removed. No earned campaign proof or save writes."));
        FString Text;FJsonSerializer::Serialize(Proof.ToSharedRef(),TJsonWriterFactory<>::Create(&Text));FFileHelper::SaveStringToFile(Text,*FPaths::ChangeExtension(Output,TEXT("json")));
        NativeWadShippingReview::Complete(Player.Get(),EndingError.IsEmpty()?nullptr:*EndingError);
        if(!EndingError.IsEmpty()){UE_LOG(LogTemp,Error,TEXT("Source picking review failed at %d: %s"),Step,*EndingError);}UE_LOG(LogTemp,Display,TEXT("Native WAD port review finished"));return false;
    }
    void Point(const TCHAR* Name,FVector2D P)
    {auto J=MakeShared<FJsonObject>();J->SetNumberField(TEXT("x"),P.X);J->SetNumberField(TEXT("y"),P.Y);Proof->SetObjectField(Name,J);}
    bool Initialize()
    {
        auto* P=Player.Get();auto* PC=Controller.Get();auto* Catalog=UNativeWadHudData::LoadCatalog();
        if(!Catalog||!P->GetCarriedItems().IsEmpty()||P->GetMouseHandItem()!=0||P->IsInventoryOpen()||P->IsDefeated())
        {return false;}
        for(TActorIterator<ANativeWadLevel> It(P->GetWorld());It;++It){Level=*It;break;}if(!Level.IsValid()){return false;}
        if(P->GetWorld()->URL.HasOption(TEXT("WadPickingFrontType")))
        {
            const TCHAR* Value=P->GetWorld()->URL.GetOption(TEXT("WadPickingFrontType="),nullptr);int32 Type=0;
            if(!Value||!LexTryParseString(Type,Value)||Type<1||Type>MAX_uint16||FString(Value)!=LexToString(Type))
            {InitializationError=TEXT("WadPickingFrontType requires a canonical full uint16 source type.");return false;}
            const auto* D=Catalog->ItemDetails.Find(Type);
            if(!D||!ReadArt(D->WorldMaterial.LoadSynchronous(),Type,FrontArt))
            {InitializationError=TEXT("Requested full source front type lacks exact catalog world art/coverage; no fallback.");return false;}
            const auto* Source=NativeWadArt::GetSource(*FrontArt.Texture);
            if(!Source||!Source->SourceTypes.Contains(Type)||(Type>255&&Source->ColorTable.Num()!=256))
            {InitializationError=TEXT("Requested front art provenance does not retain its full source type/variant table.");return false;}
            Proof->SetNumberField(TEXT("requested_front_full_type"),Type);Proof->SetBoolField(TEXT("strict_front_override"),true);
        }
        else
        {
            for(int32 Type:{201,200,800,801,825})
            {const auto* D=Catalog->ItemDetails.Find(Type);if(D&&ReadArt(D->WorldMaterial.LoadSynchronous(),Type,FrontArt)){break;}}
        }
        const auto* Berry=Catalog->ItemDetails.Find(243);if(!FrontArt.Material||!Berry||!ReadArt(Berry->WorldMaterial.LoadSynchronous(),243,BackArt)){return false;}
        for(TActorIterator<ANativeWadScenery> It(P->GetWorld());It;++It)
        {
            const auto& D=It->GetSceneryDefinition();
            if(!It->GetPickup()&&!D.Frames.IsEmpty()&&!D.Frames[0].Views.IsEmpty()&&ReadArt(D.Frames[0].Views[0].Material,It->GetSourceType(),DecorArt))
            {DecorDefinition=D;DecorSector=It->GetSourceMountSector();DecorSource=It->GetSourceType();break;}
        }
        if(!DecorArt.Material){return false;}
        OriginalView=PC->GetControlRotation();OriginalPlayerTick=P->IsActorTickEnabled();bSetup=true;
        for(TActorIterator<AActor> It(P->GetWorld());It;++It)
        {
            if(!Cast<ANativeWadScenery>(*It)&&!Cast<ANativeWadPickup>(*It)&&!Cast<ANativeWadGuardian>(*It)&&!Cast<ANativeWadBolt>(*It)&&!Cast<ANativeWadLevel>(*It)){continue;}
            AActor* A=*It;Original.Add({A,A->IsHidden(),A->IsActorTickEnabled(),A->GetActorEnableCollision()});A->SetActorTickEnabled(false);
            if(!Cast<ANativeWadLevel>(A)){A->SetActorHiddenInGame(true);A->SetActorEnableCollision(false);}
        }
        P->SetActorTickEnabled(false);Eye=P->GetPawnViewLocation();Base=P->GetActorLocation();
        double Best=-1;FCollisionQueryParams Query(SCENE_QUERY_STAT(WadPickingFixtureClearance),true,P);
        for(const auto& S:Original){if(S.Actor.IsValid()&&!Cast<ANativeWadLevel>(S.Actor.Get())){Query.AddIgnoredActor(S.Actor.Get());}}
        for(int32 Yaw:{0,90,180,270})
        {
            const FVector D=FRotator(0,Yaw,0).Vector();FHitResult Hit;
            const double Clear=P->GetWorld()->LineTraceSingleByChannel(Hit,Eye,Eye+D*240,ECC_Visibility,Query)?Hit.Distance:240;
            if(Clear>Best){Best=Clear;View=FRotator(0,Yaw,0);Forward=D;}
        }
        if(Best<220){return false;}PC->SetControlRotation(View);
        int32 W,H;PC->GetViewportSize(W,H);Scale=FMath::Min(W/320.0,H/200.0);Center={W*0.5,H*0.5};
        if(Scale<=0){return false;}
        Proof->SetNumberField(TEXT("viewport_width"),W);Proof->SetNumberField(TEXT("viewport_height"),H);
        Proof->SetNumberField(TEXT("classic_pixel_scale"),Scale);Proof->SetNumberField(TEXT("clear_cardinal_units"),Best);Proof->SetNumberField(TEXT("fixture_view_yaw"),View.Yaw);
        for(const auto& Pair:{TPair<const TCHAR*,FSourceArt*>(TEXT("front"),&FrontArt),TPair<const TCHAR*,FSourceArt*>(TEXT("rear"),&BackArt),TPair<const TCHAR*,FSourceArt*>(TEXT("decor"),&DecorArt)})
        {
            const auto* Source=NativeWadArt::GetSource(*Pair.Value->Texture);auto Row=MakeShared<FJsonObject>();
            Row->SetStringField(TEXT("texture"),Pair.Value->Texture->GetPathName());Row->SetStringField(TEXT("material"),Pair.Value->Material->GetPathName());
            Row->SetStringField(TEXT("original_cpc"),Source->ResourcePath);Row->SetStringField(TEXT("source_sha1"),Source->SourceSHA1);
            if(!Source->MipSHA1.IsEmpty()){Row->SetStringField(TEXT("uploaded_mip_sha1"),Source->MipSHA1[0]);}
            Row->SetNumberField(TEXT("palette_domain"),int32(Source->Palette));
            if(!Source->ColorTable.IsEmpty()){Row->SetStringField(TEXT("variant_table_sha1"),NativeWadArt::SHA1(Source->ColorTable));}
            TArray<TSharedPtr<FJsonValue>> Types;for(int32 Type:Source->SourceTypes){Types.Add(MakeShared<FJsonValueNumber>(Type));}Row->SetArrayField(TEXT("provenance_full_types"),Types);
            Row->SetNumberField(TEXT("source_type"),Pair.Value->Type);Proof->SetObjectField(Pair.Key,Row);
        }
        Proof->SetStringField(TEXT("fixture_lighting"),TEXT("Temporary NO_SHADING rule for clear alpha inspection; original texture and material unchanged."));
        return true;
    }
    void AlignOpaque(AActor& A,const FSourceArt& Art,FVector2D Screen)
    {
        FVector O,D;Controller->DeprojectScreenPositionToWorld(Screen.X,Screen.Y,O,D);auto* M=Mesh(&A);
        const double Depth=FVector::DotProduct(A.GetActorLocation()-Eye,Forward);
        const FVector Target=Eye+D*(Depth/FVector::DotProduct(D,Forward));
        const FVector Offset=M->GetComponentTransform().TransformVector(LocalPixel(Art,Art.Opaque));
        M->SetWorldLocation(Target-Offset);
    }
    bool FindPoints()
    {
        auto* M=Mesh(Front.Get());
        const bool Projected=Controller->ProjectWorldLocationToScreen(M->GetComponentTransform().TransformPosition(LocalPixel(FrontArt,FrontArt.Opaque)),OpaquePoint);
        Proof->SetBoolField(TEXT("opaque_projection_success"),Projected);if(!Projected){return false;}
        Point(TEXT("opaque_point"),OpaquePoint);
        const bool Inside=InView(OpaquePoint),Raw=RawOpaque(Front.Get(),FrontArt,OpaquePoint);
        AActor* Selected=NativeWadPicking::FindAt(*Player,OpaquePoint,Scale);
        Proof->SetBoolField(TEXT("opaque_inside_visible_view"),Inside);Proof->SetBoolField(TEXT("opaque_raw_original_pixel"),Raw);
        Proof->SetBoolField(TEXT("opaque_picker_front_match"),Selected==Front.Get());Proof->SetStringField(TEXT("opaque_selected_actor"),GetNameSafe(Selected));
        Proof->SetNumberField(TEXT("front_quad_width_world"),FrontArt.Size.X);Proof->SetNumberField(TEXT("front_quad_height_world"),FrontArt.Size.Y);
        if(!Inside||!Raw||Selected!=Front.Get()){return false;}
        bool Found=false;int32 Candidates=0;
        for(int32 Y=1;Y<FrontArt.Size.Y-1&&!Found;++Y){for(int32 X=1;X<FrontArt.Size.X-1&&!Found;++X)
        {
            if(NativeWadArt::IsOpaque(*FrontArt.Texture,X,Y)){continue;}
            bool Nearby=false;for(int32 DY=-1;DY<=1;++DY){for(int32 DX=-1;DX<=1;++DX){Nearby|=NativeWadArt::IsOpaque(*FrontArt.Texture,X+DX,Y+DY);}}
            if(!Nearby){continue;}FVector2D Point;
            if(!Controller->ProjectWorldLocationToScreen(M->GetComponentTransform().TransformPosition(LocalPixel(FrontArt,{X,Y})),Point)||!InView(Point)||RawOpaque(Front.Get(),FrontArt,Point)){continue;}
            ++Candidates;if(NativeWadPicking::FindAt(*Player,Point,Scale)==Front.Get()){FallbackPoint=Point;HolePoint=Point;Found=true;}
        }}
        Proof->SetNumberField(TEXT("transparent_edge_candidates_tested"),Candidates);
        if(Found){Point(TEXT("transparent_fallback_point"),FallbackPoint);}return Found;
    }
    FVector RangePosition(int32 Distance)const
    {
        FVector At(FMath::FloorToDouble(Base.X),FMath::FloorToDouble(Base.Y),Eye.Z);
        if(Forward.X>0.5){At.X+=Distance;}else if(Forward.X<-0.5){At.X-=Distance;}else if(Forward.Y>0.5){At.Y+=Distance;}else{At.Y-=Distance;}return At;
    }
    bool RangeActor(int32 Distance)
    {
        Remove(Back.Get());Back=Spawn(BackArt,RangePosition(Distance));if(!Back.IsValid()){return false;}
        AlignOpaque(*Back,BackArt,Center);
        const double DX=FMath::FloorToDouble(Back->GetActorLocation().X)-FMath::FloorToDouble(Player->GetActorLocation().X);
        const double DY=FMath::FloorToDouble(Back->GetActorLocation().Y)-FMath::FloorToDouble(Player->GetActorLocation().Y);
        auto Range=MakeShared<FJsonObject>();Range->SetNumberField(TEXT("integer_dx"),DX);Range->SetNumberField(TEXT("integer_dy"),DY);
        Range->SetNumberField(TEXT("integer_xy_distance"),FMath::Sqrt(DX*DX+DY*DY));
        Proof->SetObjectField(*FString::Printf(TEXT("range%d"),Distance),Range);
        return NativeWadPicking::FindAt(*Player,Center,Scale)==Back.Get();
    }
    bool Tick()
    {
        if(bFinishing){return Finish();}
        UWorld* W=nullptr;for(const auto& C:GEngine->GetWorldContexts()){if(C.ContextHandle==Context){W=C.World();}}
        auto* P=W?Cast<ANativeWadPlayer>(UGameplayStatics::GetPlayerPawn(W,0)):nullptr;auto* PC=P?P->GetController<APlayerController>():nullptr;
        if(!P||!PC){return FPlatformTime::Seconds()-Started<120?true:Finish(TEXT("No fixture player/controller before timeout."));}
        Player=P;Controller=PC;if(FPlatformTime::Seconds()-Started>120){return Finish(TEXT("Bounded source picking fixture timeout."));}
        if(Step==0)
        {
            if(++SetupFrames<5){return true;}
            if(!bLookRecorded){OriginalLook=P->IsMouseLook();bLookRecorded=true;}
            if(OriginalLook&&!bLookPrepared)
            {
                const FKey Look=NativeWadOptions::GetGameplayKey(TEXT("MouseLook"));
                if(!Look.IsValid()){return Finish(TEXT("MouseLook must have a configured key for normal fixture setup."));}
                if(!Stroke(Look)){return true;}bLookPrepared=true;
                if(P->IsMouseLook()){return Finish(TEXT("Configured MouseLook input did not release the cursor."));}
            }
            if(!Initialize()){return Finish(InitializationError.IsEmpty()?TEXT("Requires an empty declared fixture, original cooked CPC masks/art and clear 220-unit cardinal view."):InitializationError);}
            Step=1;Wait=0;return true;
        }
        if(Step==1){if(++Wait<5){return true;}Wait=0;Front=Spawn(FrontArt,Eye+Forward*70);if(!Front.IsValid()||!FindPoints()){return Finish(TEXT("Could not bind original opaque and transparent-edge fallback pixels to the rendered viewport."));}Step=2;}
        else if(Step==2){if(!Image(TEXT("Picking-opaque-front"))){return true;}Step=3;}
        else if(Step==3){if(!Click(OpaquePoint)){return true;}if(P->GetItemCount(FrontArt.Type)!=1||P->GetCarriedItems().Num()!=1||P->GetMouseHandItem()!=0){return Finish(TEXT("Actual viewport opaque-pixel click did not collect exactly the front item into the bag."));}Proof->SetBoolField(TEXT("opaque_front_viewport_click_collected"),true);if(!ClearOwned()){return Finish(TEXT("Fixture cleanup failed."));}Remove(Front.Get());Front=Spawn(FrontArt,Eye+Forward*70);Step=4;}
        else if(Step==4)
        {
            if(!Front.IsValid()||RawOpaque(Front.Get(),FrontArt,FallbackPoint)||NativeWadPicking::FindAt(*P,FallbackPoint,Scale)!=Front.Get()){return Finish(TEXT("Actual transparent centre did not reach front object through source 5x5 fallback."));}
            Proof->SetBoolField(TEXT("transparent_center_5x5_fallback"),true);Proof->SetBoolField(TEXT("fallback_center_original_pixel_opaque"),false);
            Back=Spawn(BackArt,Eye+Forward*110);if(!Back.IsValid()){return Finish(TEXT("Rear original fixture spawn failed."));}AlignOpaque(*Back,BackArt,HolePoint);
            if(RawOpaque(Front.Get(),FrontArt,HolePoint)||!RawOpaque(Back.Get(),BackArt,HolePoint)||NativeWadPicking::FindAt(*P,HolePoint,Scale)!=Back.Get()){return Finish(TEXT("Original transparent front pixel failed to reveal opaque rear CPC pixel."));}Proof->SetBoolField(TEXT("rear_test_front_original_pixel_opaque"),false);Proof->SetBoolField(TEXT("rear_test_rear_original_pixel_opaque"),true);Step=5;
        }
        else if(Step==5){if(!Image(TEXT("Picking-transparent-rear"))){return true;}Step=6;}
        else if(Step==6){if(!Click(HolePoint)){return true;}if(P->GetItemCount(BackArt.Type)!=1||P->GetCarriedItems().Num()!=1||P->GetMouseHandItem()!=0||!Front.IsValid()||!Front->IsAvailable()){return Finish(TEXT("Actual transparent-hole click changed wrong bag ownership."));}Proof->SetBoolField(TEXT("transparent_front_actual_click_collected_rear"),true);if(!ClearOwned()){return Finish(TEXT("Fixture cleanup failed."));}Remove(Front.Get());Remove(Back.Get());Step=7;}
        else if(Step==7){if(!RangeActor(199)||!NativeWadPicking::InGrabRange(P->GetActorLocation(),Back->GetActorLocation())){return Finish(TEXT("Exact source 199 fixture is not visible/in range."));}Proof->SetNumberField(TEXT("inside_integer_xy_distance"),199);Step=8;}
        else if(Step==8){if(!Image(TEXT("Picking-range199"))){return true;}Step=9;}
        else if(Step==9){const FKey Use=NativeWadOptions::GetGameplayKey(TEXT("Use"));if(!Use.IsValid()){return Finish(TEXT("Use key must be configured."));}if(!Stroke(Use)){return true;}if(P->GetItemCount(BackArt.Type)!=1||P->GetCarriedItems().Num()!=1||P->GetMouseHandItem()!=0){return Finish(TEXT("Actual Use key failed to collect exactly one bag item inside source XY range."));}Proof->SetBoolField(TEXT("source199_actual_use_collected"),true);if(!ClearOwned()){return Finish(TEXT("Fixture cleanup failed."));}Step=10;}
        else if(Step==10){if(!RangeActor(200)||NativeWadPicking::InGrabRange(P->GetActorLocation(),Back->GetActorLocation())){return Finish(TEXT("Exact source 200 fixture setup failed."));}Step=11;}
        else if(Step==11){if(!Image(TEXT("Picking-range200"))){return true;}Step=12;}
        else if(Step==12){if(!Stroke(NativeWadOptions::GetGameplayKey(TEXT("Use")))){return true;}if(!P->GetCarriedItems().IsEmpty()||P->GetMouseHandItem()!=0||!Back.IsValid()||!Back->IsAvailable()){return Finish(TEXT("Source 200 boundary incorrectly collected."));}Proof->SetBoolField(TEXT("source200_actual_use_refused"),true);Step=13;}
        else if(Step==13)
        {
            if(!RangeActor(199)){return Finish(TEXT("Wall fixture rear setup failed."));}
            auto* A=W->SpawnActor<AActor>();if(!A){return Finish(TEXT("Visible wall fixture spawn failed."));}auto* M=NewObject<UStaticMeshComponent>(A);A->SetRootComponent(M);A->AddInstanceComponent(M);
            M->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube")));M->SetCollisionProfileName(TEXT("BlockAll"));M->RegisterComponent();
            A->SetActorLocation(Eye+Forward*40);A->SetActorRotation(View);A->SetActorScale3D(FVector(0.02,0.8,0.8));Wall=A;Fixtures.Add(A);Step=14;
        }
        else if(Step==14){if(NativeWadPicking::FindAt(*P,Center,Scale)){return Finish(TEXT("Visible wall failed to occlude complete source footprint."));}if(!Image(TEXT("Picking-real-wall"))){return true;}Step=15;}
        else if(Step==15){if(!Stroke(NativeWadOptions::GetGameplayKey(TEXT("Use")))){return true;}if(!P->GetCarriedItems().IsEmpty()||P->GetMouseHandItem()!=0||!Back.IsValid()||!Back->IsAvailable()){return Finish(TEXT("Actual Use key collected through real wall."));}Proof->SetBoolField(TEXT("real_visible_wall_actual_use_refused"),true);Remove(Wall.Get());Step=16;}
        else if(Step==16)
        {
            auto* A=W->SpawnActor<ANativeWadScenery>(Eye+Forward*60,FRotator::ZeroRotator);if(!A){return Finish(TEXT("Scenery fixture spawn failed."));}
            A->Configure(*Level,LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane")),DecorDefinition,DecorSector,INDEX_NONE,false,DecorSource);
            A->SetActorLocation(Eye+Forward*60);A->SetActorEnableCollision(false);SetupMesh(*A,DecorArt);AlignOpaque(*A,DecorArt,Center);Decor=A;Fixtures.Add(A);Step=17;
        }
        else if(Step==17){if(NativeWadPicking::FindAt(*P,Center,Scale)!=Decor.Get()){return Finish(TEXT("Actual non-grabbable original scenery did not occlude rear item."));}if(!Image(TEXT("Picking-nongrab-scenery"))){return true;}Step=18;}
        else if(Step==18)
        {
            if(!Click(Center)){return true;}if(!P->GetCarriedItems().IsEmpty()||P->GetMouseHandItem()!=0||!Back.IsValid()||!Back->IsAvailable()){return Finish(TEXT("Click collected through non-grabbable original scenery."));}
            Proof->SetBoolField(TEXT("nongrab_scenery_actual_click_refused"),true);
            for(const TCHAR* Name:{TEXT("Picking-opaque-front"),TEXT("Picking-transparent-rear"),TEXT("Picking-range199"),TEXT("Picking-range200"),TEXT("Picking-real-wall"),TEXT("Picking-nongrab-scenery")})
            {if(!IFileManager::Get().FileExists(*ImagePath(Name))){return Finish(TEXT("Rendered source picking screenshot missing."));}}
            return Finish();
        }
        return true;
    }
};
}
bool StartNativeWadSourcePickingReview(UWorld* W,const FString& Output)
{
    if(!W||!W->IsGameWorld()||!W->URL.HasOption(TEXT("WadPickingFixture"))||GUsingNullRHI){return false;}
    const auto* C=GEngine->GetWorldContextFromWorld(W);if(!C){return false;}IFileManager::Get().MakeDirectory(*FPaths::GetPath(Output),true);
    auto R=MakeShared<FPickingReview>();R->Context=C->ContextHandle;R->Output=Output;
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([R](float){return R->Tick();}));return true;
}
