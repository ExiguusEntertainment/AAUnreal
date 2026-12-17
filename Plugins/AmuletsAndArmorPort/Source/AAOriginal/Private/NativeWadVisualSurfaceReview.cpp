#include "NativeWadVisualSurfaceReview.h"
#include "NativeWadReview.h"
#include "NativeWadArt.h"
#include "WadSurfaceTextures.h"
#include "Engine/World.h"
#include "UObject/Package.h"
#include "NativeWadLevel.h"
#include "NativeWadShaderReadiness.h"
#include "Engine/SceneCapture2D.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "EngineUtils.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "Containers/Ticker.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/Material.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "ImageUtils.h"
#include "RenderingThread.h"
#include "TextureResource.h"
#include "UObject/UnrealType.h"
#if WITH_EDITOR
#include "Materials/MaterialExpressionTextureSampleParameter2D.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionMultiply.h"

namespace
{
TSharedPtr<FJsonValue> VisualVec(const FVector& V)
{
 TArray<TSharedPtr<FJsonValue>> A;for(double X:{V.X,V.Y,V.Z}){A.Add(MakeShared<FJsonValueNumber>(X));}
 return MakeShared<FJsonValueArray>(A);
}
TArray<float> UV(const UStaticMeshComponent& C)
{
 auto A=C.GetDefaultCustomPrimitiveData().Data;const auto& B=C.GetCustomPrimitiveData().Data;
 if(A.Num()<B.Num()){A.SetNumZeroed(B.Num());}for(int32 I=0;I<B.Num();++I){A[I]=B[I];}return A;
}
TSharedPtr<FJsonValue> UVJson(const TArray<float>& V)
{
 TArray<TSharedPtr<FJsonValue>> A;for(float X:V){A.Add(MakeShared<FJsonValueNumber>(X));}return MakeShared<FJsonValueArray>(A);
}
struct FTarget
{
 TWeakObjectPtr<UStaticMeshComponent> Actual,Albedo;
 FString Role;TSharedPtr<FJsonObject> Row=MakeShared<FJsonObject>();
};
struct FReview
{
 TWeakObjectPtr<UWorld> World;TWeakObjectPtr<ANativeWadLevel> Level;
 TWeakObjectPtr<ASceneCapture2D> Camera;TWeakObjectPtr<AActor> Clones;
 TArray<FTarget> Targets;TArray<TSharedPtr<FJsonValue>> Shots;
 FString Output,Error;int32 Size=512,Stage=0,Frame=0;
 bool River=false;double Began=FPlatformTime::Seconds(),RiverTime=0;TArray<float> RiverUV;
 TArray<FColor> RiverPixels;FVector InitialPosition;FRotator InitialRotation;
 TOptional<double> OffsetFixtureOriginalFloor;
 TSharedPtr<FJsonObject> OffsetFixture=MakeShared<FJsonObject>();
 bool Finish(FString Why=FString())
 {
  if(!Why.IsEmpty()){Error=Why;}
  if(OffsetFixtureOriginalFloor.IsSet()&&Level.IsValid())
  {
   Level->SetSectorFloorZ(159,float(OffsetFixtureOriginalFloor.GetValue()));
   FVector2D Heights;const bool Restored=Level->GetSectorSurfaceHeights(159,Heights)
     &&FMath::IsNearlyEqual(Heights.X,OffsetFixtureOriginalFloor.GetValue());
   OffsetFixture->SetBoolField(TEXT("original_floor_restored"),Restored);
   if(!Restored&&Error.IsEmpty()){Error=TEXT("Controlled offset exposure did not restore its original floor height.");}
  }
  auto R=MakeShared<FJsonObject>();R->SetBoolField(TEXT("passed"),Error.IsEmpty());R->SetBoolField(TEXT("complete"),true);
  R->SetStringField(TEXT("error"),Error);R->SetStringField(TEXT("map"),World.IsValid()?World->GetMapName():FString());
  R->SetStringField(TEXT("scope"),TEXT("Declared controlled same-view isolated ACTUAL saved components/materials versus transient source-sample unlit albedo projection. Geometry, original UV graph, parameter overrides and CPD retained. Final RGB tonemapping remains native; not original indexed renderer parity, an earned route or player-current motion proof. No asset saves or canonical material mutation."));
  R->SetObjectField(TEXT("controlled_offset_exposure"),OffsetFixture);
  R->SetBoolField(TEXT("asset_saves_performed"),false);R->SetArrayField(TEXT("captures"),Shots);
  TArray<TSharedPtr<FJsonValue>> Rows;for(const auto& T:Targets){Rows.Add(MakeShared<FJsonValueObject>(T.Row));}R->SetArrayField(TEXT("targets"),Rows);
  FString Text;const FString Path=FPaths::ChangeExtension(Output,TEXT("json"));IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path),true);
  const bool Saved=FJsonSerializer::Serialize(R,TJsonWriterFactory<>::Create(&Text))&&FFileHelper::SaveStringToFile(Text,*Path);
  if(Camera.IsValid()){Camera->Destroy();}if(Clones.IsValid()){Clones->Destroy();}
  UE_LOG(LogTemp,Display,TEXT("Native visual surface audit %s: %s"),Error.IsEmpty()&&Saved?TEXT("passed"):TEXT("failed"),*Error);
  if(!Saved){UE_LOG(LogTemp,Error,TEXT("Native visual surface audit could not write %s."),*Path);}
  UE_LOG(LogTemp,Display,TEXT("Native WAD port review finished"));return false;
 }
 UMaterialInstanceDynamic* AlbedoMaterial(UMaterialInterface& Existing,UTexture2D& Texture,bool Sky)
 {
  auto* Base=Existing.GetMaterial();if(!Base){return nullptr;}
  auto* M=DuplicateObject<UMaterial>(Base,GetTransientPackage());M->ClearFlags(RF_Public|RF_Standalone);M->SetFlags(RF_Transient);
  UMaterialExpressionTextureSample* Sample=nullptr;
  for(const auto& E:M->GetExpressionCollection().Expressions)
  {
   auto* S=Cast<UMaterialExpressionTextureSample>(E);if(!S){continue;}
   const auto* P=Cast<UMaterialExpressionTextureSampleParameter2D>(S);
   if((!Sky&&P&&P->ParameterName==TEXT("SurfaceTexture"))||(Sky&&S->Texture==&Texture))
   {if(Sample){return nullptr;}Sample=S;}
  }
  if(!Sample){return nullptr;}
  // Keep the actual source sample's coordinates/mip logic, not a guessed UV graph.
  M->SetShadingModel(MSM_Unlit);auto* Data=M->GetEditorOnlyData();
  Data->BaseColor.Expression=nullptr;Data->Normal.Expression=nullptr;Data->Roughness.Expression=nullptr;
  Data->Metallic.Expression=nullptr;Data->Specular.Expression=nullptr;
  Data->EmissiveColor.Connect(0,Sample);M->PostEditChange();
  auto* MID=UMaterialInstanceDynamic::Create(M,Clones.Get());
  TArray<FMaterialParameterInfo> Info;TArray<FGuid> Ids;
  Existing.GetAllScalarParameterInfo(Info,Ids);for(const auto& P:Info){float V;if(Existing.GetScalarParameterValue(P,V)){MID->SetScalarParameterValue(P.Name,V);}}
  Info.Reset();Ids.Reset();Existing.GetAllVectorParameterInfo(Info,Ids);for(const auto& P:Info){FLinearColor V;if(Existing.GetVectorParameterValue(P,V)){MID->SetVectorParameterValue(P.Name,V);}}
  Info.Reset();Ids.Reset();Existing.GetAllTextureParameterInfo(Info,Ids);for(const auto& P:Info){UTexture* V=nullptr;if(Existing.GetTextureParameterValue(P,V)){MID->SetTextureParameterValue(P.Name,V);}}
  return NativeWadShaderReadiness::Prepare(*MID)?MID:nullptr;
 }
 bool Add(UStaticMeshComponent& Component,const FString& Role,bool Sky=false)
 {
  auto* Material=Component.GetMaterial(0);UTexture* Raw=nullptr;
  if(!Material||!Component.IsVisible()||Component.bHiddenInGame||!Component.GetStaticMesh()){Error=TEXT("Actual component is missing or hidden.");return false;}
  if(Sky)
  {
   for(const auto& E:Material->GetMaterial()->GetExpressionCollection().Expressions)
   {if(const auto* S=Cast<UMaterialExpressionTextureSample>(E);S&&S->Texture){if(Raw&&Raw!=S->Texture){return false;}Raw=S->Texture;}}
  }
  else{Material->GetTextureParameterValue(FMaterialParameterInfo(TEXT("SurfaceTexture")),Raw);}
  auto* Texture=Cast<UTexture2D>(Raw);const auto* Source=Texture?NativeWadArt::GetSource(*Texture):nullptr;
  if(!Source||!Source->IsValid()||Source->Palette!=EWadArtPalette::WorldStandard){Error=TEXT("Actual sampled texture lacks original WorldStandard provenance; artist asset preserved.");return false;}
  TArray<uint8> Original;
  if(Source->Encoding==EWadArtEncoding::Surface)
  {
   FString Resolved;if(!ReadWadSurfaceResource(Source->ArchiveEntry,Resolved,Original)||Resolved!=Source->ArchiveEntry){Error=TEXT("Original surface entry cannot be independently loaded.");return false;}
  }
  else if(!FFileHelper::LoadFileToArray(Original,*(FPaths::ProjectDir()/TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Resources/ArtFinal")/Source->ResourcePath)))
  {Error=TEXT("Original backdrop resource cannot be independently loaded.");return false;}
  if(NativeWadArt::SHA1(Original)!=Source->SourceSHA1){Error=TEXT("Saved source provenance differs from actual original resource bytes.");return false;}
  for(int32 I=0;I<Source->MipSHA1.Num();++I)
  {TArray64<uint8> B;if(!Texture->Source.GetMipData(B,I)||NativeWadArt::SHA1(MakeArrayView(B.GetData(),int32(B.Num())))!=Source->MipSHA1[I]){Error=TEXT("Saved sampled mip pixels differ from their original source provenance.");return false;}}
  auto* Clone=NewObject<UStaticMeshComponent>(Clones.Get());Clone->SetStaticMesh(Component.GetStaticMesh());
  Clone->SetWorldTransform(Component.GetComponentTransform());Clone->SetCollisionEnabled(ECollisionEnabled::NoCollision);Clone->SetCastShadow(false);
  const auto Data=UV(Component);for(int32 I=0;I<Data.Num();++I){Clone->SetCustomPrimitiveDataFloat(I,Data[I]);}
  auto* MID=AlbedoMaterial(*Material,*Texture,Sky);if(!MID){Error=TEXT("Actual source sample UV graph could not produce a ready transient albedo shader.");return false;}
  Clone->SetMaterial(0,MID);Clone->RegisterComponent();
  auto& T=Targets.AddDefaulted_GetRef();T.Actual=&Component;T.Albedo=Clone;T.Role=Role;
  T.Row->SetStringField(TEXT("role"),Role);T.Row->SetStringField(TEXT("actual_component"),Component.GetPathName());
  T.Row->SetStringField(TEXT("actual_material"),Material->GetPathName());T.Row->SetStringField(TEXT("actual_texture"),Texture->GetPathName());
  T.Row->SetStringField(TEXT("source_resource"),Source->ResourcePath);T.Row->SetStringField(TEXT("source_entry"),Source->ArchiveEntry);
  T.Row->SetStringField(TEXT("source_sha1"),Source->SourceSHA1);T.Row->SetBoolField(TEXT("saved_mips_match_source"),true);
  T.Row->SetField(TEXT("uv_primitive_data"),UVJson(Data));T.Row->SetField(TEXT("component_location"),VisualVec(Component.GetComponentLocation()));
  return true;
 }
 void Show(bool Albedo,int32 Only=INDEX_NONE)
 {
  auto* C=Camera->GetCaptureComponent2D();C->ShowOnlyComponents.Reset();C->PrimitiveRenderMode=ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
  for(int32 I=0;I<Targets.Num();++I){if(Only==INDEX_NONE||Only==I){C->ShowOnlyComponents.Add(Albedo?Targets[I].Albedo.Get():Targets[I].Actual.Get());}}
  C->bCameraCutThisFrame=true;
 }
 bool Read(const FString& Name,TArray<FColor>* Return=nullptr)
 {
  auto* C=Camera->GetCaptureComponent2D();C->CaptureScene();FlushRenderingCommands();
  auto* Resource=C->TextureTarget->GameThread_GetRenderTargetResource();TArray<FColor> Pixels;
  if(!Resource||!Resource->ReadPixels(Pixels)||Pixels.Num()!=Size*Size){Error=TEXT("Native RHI readback failed.");return false;}
  int32 Visible=0;TSet<uint32> Colors;
  for(const auto& P:Pixels){if(P.R>2||P.G>2||P.B>2){++Visible;Colors.Add(P.ToPackedARGB());}}
  TArray64<uint8> PNG;FImageUtils::PNGCompressImageArray(Size,Size,Pixels,PNG);
  const FString Path=FPaths::GetPath(Output)/(FPaths::GetBaseFilename(Output)+TEXT("-")+Name+TEXT(".png"));
  IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path),true);
  const bool Saved=!PNG.IsEmpty()&&FFileHelper::SaveArrayToFile(PNG,*Path)&&IFileManager::Get().FileSize(*Path)>0;
  auto Row=MakeShared<FJsonObject>();Row->SetStringField(TEXT("name"),Name);Row->SetStringField(TEXT("image"),Path);
  Row->SetNumberField(TEXT("nonblack_pixels"),Visible);Row->SetNumberField(TEXT("distinct_nonblack_colors"),Colors.Num());Row->SetBoolField(TEXT("image_saved"),Saved);
  Row->SetNumberField(TEXT("game_time"),World->GetTimeSeconds());Row->SetField(TEXT("camera_location"),VisualVec(Camera->GetActorLocation()));
  Row->SetField(TEXT("camera_rotation"),VisualVec(FVector(Camera->GetActorRotation().Pitch,Camera->GetActorRotation().Yaw,Camera->GetActorRotation().Roll)));
  Shots.Add(MakeShared<FJsonValueObject>(Row));
  if(Return){*Return=Pixels;}return Saved&&Visible>=64&&Colors.Num()>=4;
 }
 bool Setup()
 {
  auto* W=World.Get();auto* L=Level.Get();if(!W||!L){return false;}
  FActorSpawnParameters P;P.ObjectFlags|=RF_Transient;Clones=W->SpawnActor<AActor>(P);
  const bool IsL301=W->GetMapName().EndsWith(TEXT("L301"));River=IsL301;
  auto* SidesProperty=FindFProperty<FArrayProperty>(ANativeWadLevel::StaticClass(),TEXT("Sides"));
  const auto& Sides=*SidesProperty->ContainerPtrToValuePtr<TArray<FAAWadNativeSide>>(L);
  if(!IsL301)
  {
   // The sole authored Y 23 strip is the initially hidden BACK lower band
   // of line 1102. Sector 159 starts below sector 66, so there is no 1513
   // surface at startup. Match the existing source-wall smoke fixture by
   // exposing that exact band through the ordinary public floor operation.
   FVector2D Neighbor,Owner;
   if(!Sides.IsValidIndex(1513)||Sides[1513].Sector!=66||Sides[1513].TextureOffset.Y!=23
     ||!Sides[1513].Textures.IsValidIndex(0)||Sides[1513].Textures[0]!=TEXT("HLYGY2")
     ||!Sides[1513].Bands.IsValidIndex(0)||!Sides[1513].Bands[0]
     ||!L->GetSectorSurfaceHeights(159,Neighbor)||!L->GetSectorSurfaceHeights(66,Owner)
     ||!FMath::IsNearlyEqual(Neighbor.X,-340.0)||!FMath::IsNearlyEqual(Owner.X,-300.0))
   {Error=TEXT("Canonical L30 line 1102 / side 1513 hidden-offset fixture identity changed.");return false;}
   OffsetFixture->SetNumberField(TEXT("side"),1513);OffsetFixture->SetNumberField(TEXT("line"),1102);
   OffsetFixture->SetNumberField(TEXT("owner_sector"),66);OffsetFixture->SetNumberField(TEXT("neighbor_sector"),159);
   OffsetFixture->SetNumberField(TEXT("original_neighbor_floor"),Neighbor.X);
   OffsetFixture->SetNumberField(TEXT("owner_floor"),Owner.X);
   OffsetFixture->SetBoolField(TEXT("initial_band_visible"),Sides[1513].Bands[0]->IsVisible());
   if(Sides[1513].Bands[0]->IsVisible()){Error=TEXT("Expected authored offset band was not initially hidden.");return false;}
   OffsetFixtureOriginalFloor=Neighbor.X;
   L->SetSectorFloorZ(159,-260.0f);
   FVector2D Exposed;
   if(!L->GetSectorSurfaceHeights(159,Exposed)||!FMath::IsNearlyEqual(Exposed.X,-260.0)
     ||!Sides[1513].Bands[0]->IsVisible())
   {Error=TEXT("Normal public floor relocation did not expose the actual offset band.");return false;}
   OffsetFixture->SetNumberField(TEXT("controlled_neighbor_floor"),Exposed.X);
   OffsetFixture->SetBoolField(TEXT("exposed_band_visible"),true);
   OffsetFixture->SetStringField(TEXT("scope"),TEXT("Declared transient geometry fixture, matching existing source-wall automation. The canonical hidden startup band is exposed without changing source offsets/materials; not an earned route or claim that this surface is initially visible."));
  }
  UStaticMeshComponent* Wall=nullptr;int32 SelectedSide=INDEX_NONE;double Score=DBL_MAX;
  for(int32 I=0;I<Sides.Num();++I)
  {
   const auto& S=Sides[I];
   if(!IsL301&&S.TextureOffset.Y!=23){continue;}
   for(int32 B=0;B<S.Bands.Num();++B)
   {
    if(!S.Textures.IsValidIndex(B)||S.Textures[B]!=(IsL301?TEXT("FART3"):TEXT("HLYGY2"))||(!IsL301&&B!=int32(EWadWallBand::Lower))){continue;}
    auto* C=S.Bands[B].Get();if(!C||!C->IsVisible()||C->Bounds.BoxExtent.Z<4){continue;}
    const double D=IsL301?FVector::DistSquared(C->Bounds.Origin,FVector(2256,3168,64)):double(I);
    if(D<Score){Score=D;Wall=C;SelectedSide=I;}
   }
  }
  if(!Wall||!Add(*Wall,IsL301?TEXT("cliff"):TEXT("lower-offset-strip"))){return false;}
  if(!IsL301 && !Targets[0].Row->GetStringField(TEXT("source_entry")).Contains(TEXT("HLYGY2")))
  {Error=TEXT("Selected lower strip source identity is not HLYGY2.");return false;}
  Targets[0].Row->SetNumberField(TEXT("side"),SelectedSide);
  Targets[0].Row->SetNumberField(TEXT("authored_offset_y"),Sides[SelectedSide].TextureOffset.Y);
  if(IsL301)
  {
   UStaticMeshComponent* Sky=nullptr;TInlineComponentArray<UStaticMeshComponent*> Meshes(L);for(auto* M:Meshes){if(M->GetName()==TEXT("AuthoredBackdrop")){Sky=M;break;}}
   if(!Sky||!Add(*Sky,TEXT("sky"),true)){return false;}
   if(Targets[0].Row->GetStringField(TEXT("source_sha1"))!=TEXT("908AEF48EC611A2CEA1BDBA771D029B5845C179A")
     ||Targets[1].Row->GetStringField(TEXT("source_sha1"))!=TEXT("7E67DE6FC6B142850A85FA50A0A1E6B316B5A6E6")){Error=TEXT("Selected L301 cliff/backdrop does not match the independently audited source identity.");return false;}
  }
  else
  {
   bool Matched=false;auto* LP=FindFProperty<FArrayProperty>(ANativeWadLevel::StaticClass(),TEXT("Lines"));
   const int32 Count=LP->ContainerPtrToValuePtr<TArray<FAAWadNativeLine>>(L)->Num();
   const auto Data=UV(*Wall);UTexture* Tex=nullptr;Wall->GetMaterial(0)->GetTextureParameterValue(FMaterialParameterInfo(TEXT("SurfaceTexture")),Tex);
   const double Height=CastChecked<UTexture2D>(Tex)->Source.GetSizeY();
   for(int32 I=0;I<Count;++I){FWadWallLine Line;if(!L->GetWallLine(I,Line)){continue;}
    for(const auto& S:Line.Surfaces){if(S.SideIndex!=SelectedSide||S.Band!=EWadWallBand::Lower){continue;}
     const double Expected=(23.0+S.VOrigin-S.Bottom)/Height;
     Targets[0].Row->SetNumberField(TEXT("expected_uv_y"),Expected);Targets[0].Row->SetNumberField(TEXT("actual_uv_y"),Data.IsValidIndex(3)?Data[3]:DBL_MAX);
     Matched=Data.IsValidIndex(3)&&FMath::IsNearlyEqual(double(Data[3]),Expected,0.00001);
    }}
   if(!Matched){Error=TEXT("Actual lower strip does not retain the exact authored Y 23 UV origin.");return false;}
  }
  // FWadMeshDescription::AddTriangle stores CrossProduct(Other, Edge).
  // The imported A(0,0,0),B(0,0,128),C(128,0,128) textured face
  // therefore points toward local -Y, not GetRightVector (+Y). The
  // +Y slab is the deliberately black LightingShell. Another valid map
  // sector can exist behind that shell, so sector containment cannot pick
  // the textured side. Use the actual face plane rather than slab bounds.
  const FTransform WallTransform=Wall->GetComponentTransform();
  const FVector Center=WallTransform.TransformPosition(FVector(64,0,64));
  const FVector Normal=WallTransform.TransformVectorNoScale(FVector(0,-1,0)).GetSafeNormal();
  const double Distance=FMath::Clamp(FMath::Max(Wall->Bounds.BoxExtent.X,Wall->Bounds.BoxExtent.Y)*1.5,64.0,256.0);
  const FVector Position=Center+Normal*Distance;
  Targets[0].Row->SetField(TEXT("textured_face_center"),VisualVec(Center));
  Targets[0].Row->SetField(TEXT("textured_face_outward_normal"),VisualVec(Normal));
  Targets[0].Row->SetField(TEXT("slab_bounds_center"),VisualVec(Wall->Bounds.Origin));
  Targets[0].Row->SetNumberField(TEXT("camera_front_distance"),FVector::DotProduct(Position-Center,Normal));
  Targets[0].Row->SetNumberField(TEXT("camera_source_sector"),L->FindWadSector(FVector2D(L->GetActorTransform().InverseTransformPosition(Position))));
  Targets[0].Row->SetStringField(TEXT("camera_placement_basis"),TEXT("Generated textured A/B/C quad has local -Y outward normal; no back-side flip based on neighboring sector containment."));
  InitialPosition=Position;InitialRotation=(Center-Position).Rotation();
  Camera=SpawnWadReviewCamera(*W,Size,Position,InitialRotation);if(!Camera.IsValid()){return false;}
  Camera->GetCaptureComponent2D()->ShowFlags.SetEyeAdaptation(false);
  Camera->GetCaptureComponent2D()->ShowFlags.SetMotionBlur(false);
  Show(false);return true;
 }
 bool Tick()
 {
  if(!World.IsValid()||!Level.IsValid()||FPlatformTime::Seconds()-Began>240){return Finish(TEXT("Missing world or bounded 240 second timeout."));}
  if(Stage==0){if(!Setup()){return Finish(Error.IsEmpty()?TEXT("Required actual authored component selection failed."):Error);}Stage=1;return true;}
  auto* C=Camera.IsValid()?Camera->GetCaptureComponent2D():nullptr;if(!C){return Finish(TEXT("Capture actor disappeared."));}
  C->CaptureScene();
  if(++Frame<30){return true;}Frame=0;
  if(Stage==1){if(!Read(TEXT("actual-final"))){return Finish(TEXT("Actual final material is not visibly sampled by the RHI view."));}Show(true);Stage=2;return true;}
  if(Stage==2){if(!Read(TEXT("source-albedo"))){return Finish(TEXT("Source albedo is not visibly sampled by the same RHI view."));}Show(true,0);Stage=3;return true;}
  if(Stage==3){if(!Read(TEXT("target-0-visibility"))){return Finish(TEXT("Selected cliff/strip is absent from the projected view."));}
   if(!River){return Finish();}Show(true,1);Stage=4;return true;}
  if(Stage==4)
  {
   if(!Read(TEXT("target-1-sky-visibility"))){return Finish(TEXT("Authored sky is absent from the same-view projection."));}
   const auto& S=Level->GetSectors();if(!S.IsValidIndex(37)||!S[37].Floor||S[37].FloorScrollRate!=FVector2D(-87.5,-87.5)||S[37].FlowImpulse.IsNearlyZero()){return Finish(TEXT("Actual L301 sector 37 lacks the source southwest scrolling/current fields."));}
   // Add the real river after the composition views. Its clone is never substituted in temporal final captures.
   if(!Add(*S[37].Floor,TEXT("river"))){return Finish(Error);}
   const FVector Surface=Level->GetActorTransform().TransformPosition(FVector(2256,3168,32));
   if(Level->FindWadSector(FVector2D(2256,3168))!=37){return Finish(TEXT("Declared river view is outside its original source sector."));}
   Camera->SetActorLocation(Surface+FVector(0,0,160));Camera->SetActorRotation(FRotator(-90,0,0));Show(false,2);Stage=5;return true;
  }
  if(Stage==5)
  {
   if(!Read(TEXT("river-first"),&RiverPixels)){return Finish(TEXT("Actual river first RHI sample is absent."));}
   RiverTime=World->GetTimeSeconds();RiverUV=UV(*Targets[2].Actual);Stage=6;return true;
  }
  if(Stage==6)
  {
   if(World->GetTimeSeconds()-RiverTime<1.03){return true;}
   TArray<FColor> Next;if(!Read(TEXT("river-next"),&Next)){return Finish(TEXT("Actual river next RHI sample is absent."));}
   const auto Current=UV(*Targets[2].Actual);const double Delta=World->GetTimeSeconds()-RiverTime;
   UTexture* Raw=nullptr;Targets[2].Actual->GetMaterial(0)->GetTextureParameterValue(FMaterialParameterInfo(TEXT("SurfaceTexture")),Raw);
   const auto* Texture=CastChecked<UTexture2D>(Raw);const auto Rate=Level->GetSectors()[37].FloorScrollRate;
   bool UVMatches=RiverUV.IsValidIndex(3)&&Current.IsValidIndex(3);
   for(int32 Axis=0;Axis<2&&UVMatches;++Axis)
   {const double SizeAxis=Axis?Texture->Source.GetSizeY():Texture->Source.GetSizeX();const double R=Axis?Rate.Y:Rate.X;
    const double Difference=(Current[Axis+2]-RiverUV[Axis+2])+R*Delta/SizeAxis;
    UVMatches&=FMath::Abs(Difference-FMath::RoundToDouble(Difference))<0.002;}
   int32 Changed=0;for(int32 I=0;I<Next.Num();++I){Changed+=Next[I]!=RiverPixels[I];}
   const FVector Feet=Level->GetActorTransform().TransformPosition(FVector(2256,3168,12));
   const auto Flow=Level->GetCurrentInput(Feet),Above=Level->GetCurrentInput(Feet+FVector(0,0,64));
   auto& R=Targets[2].Row;R->SetNumberField(TEXT("temporal_seconds"),Delta);R->SetField(TEXT("first_uv"),UVJson(RiverUV));R->SetField(TEXT("next_uv"),UVJson(Current));
   R->SetBoolField(TEXT("uv_rate_matches_source"),UVMatches);R->SetNumberField(TEXT("changed_rendered_pixels"),Changed);
   R->SetField(TEXT("below_surface_current_input"),VisualVec(FVector(Flow,0)));R->SetField(TEXT("above_surface_current_input"),VisualVec(FVector(Above,0)));
   if(!UVMatches||Changed<64||Flow.X>=0||Flow.Y>=0||!Above.IsNearlyZero()){return Finish(TEXT("River source UV timing, rendered motion or liquid-height current gate failed."));}
   return Finish();
  }
  return Finish(TEXT("Unknown visual audit stage."));
 }
};
}
#endif
bool StartNativeWadVisualSurfaceReview(UWorld* World,const FString& Output,int32 ImageSize)
{
#if WITH_EDITOR
 if(!World||Output.IsEmpty()||FParse::Param(FCommandLine::Get(),TEXT("nullrhi"))
   ||!(World->GetMapName().EndsWith(TEXT("L301"))||World->GetMapName().EndsWith(TEXT("L30")))){return false;}
 auto R=MakeShared<FReview>();R->World=World;R->Output=Output;R->Size=FMath::Clamp(ImageSize,256,1024);
 for(TActorIterator<ANativeWadLevel> L(World);L;++L){R->Level=*L;break;}if(!R->Level.IsValid()){return false;}
 FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([R](float){return R->Tick();}));return true;
#else
 return false;
#endif
}
