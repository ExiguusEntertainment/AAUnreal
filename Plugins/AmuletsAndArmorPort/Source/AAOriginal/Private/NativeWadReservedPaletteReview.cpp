#include "NativeWadReservedPaletteReview.h"
#include "NativeWadShippingReview.h"
#include "NativeWadReservedPalette.h"
#include "NativeWadArt.h"
#include "NativeWadLevel.h"
#include "NativeWadNightVision.h"
#include "NativeWadShaderReadiness.h"
#include "NativeWadImport.h"
#include "Engine/World.h"
#include "Engine/Texture2D.h"
#include "Engine/StaticMesh.h"
#include "Engine/SceneCapture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "EngineUtils.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/Material.h"
#include "Kismet/GameplayStatics.h"
#include "Containers/Ticker.h"
#include "HAL/IConsoleManager.h"
#include "HAL/FileManager.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/Parse.h"
#include "Misc/CommandLine.h"
#include "Serialization/JsonSerializer.h"
#include "RenderingThread.h"
#include "TextureResource.h"
namespace
{
struct FReview
{
 TWeakObjectPtr<UWorld> World;FString Output;double Began=FPlatformTime::Seconds();int32 Stage=0,Frames=0,W=0,H=0,Scale=4;
 TWeakObjectPtr<AActor> Fixture,Wall;
 TWeakObjectPtr<UStaticMeshComponent> Face,Depth;
 TWeakObjectPtr<ASceneCapture2D> Camera,NightCamera;
 TWeakObjectPtr<UMaterialInstanceDynamic> ViewMID,NightMID;
 FWadReservedPaletteBinding Binding;bool Surface=false,WasPaused=false,Paused=false;
 TMap<FString,int32> PriorCVars;
 TArray<FColor> Full,Dark,Night,Occluded,OccludedWithoutDepth;
 TWeakObjectPtr<UMaterialInstanceDynamic> LodColorMID,LodDepthMID;
 FLinearColor AuthoredMipInfo;
 int32 LodIndex=0;
 TArray<FColor> LodZeroFull,LodFull,LodDark,LodOffset;
 TArray<TSharedPtr<FJsonValue>> LodRows;
 bool SawDifferentAuthoredMip=false;
 TSharedPtr<FJsonObject> Report=MakeShared<FJsonObject>();
 bool Finish(const FString& Error=FString())
 {
  if(Fixture.IsValid()){Fixture->Destroy();}if(Wall.IsValid()){Wall->Destroy();}
  if(Camera.IsValid()){Camera->Destroy();}if(NightCamera.IsValid()){NightCamera->Destroy();}
  if(Paused&&World.IsValid()){UGameplayStatics::SetGamePaused(World.Get(),WasPaused);}
  for(const auto& P:PriorCVars){if(auto* C=IConsoleManager::Get().FindConsoleVariable(*P.Key)){C->Set(P.Value,ECVF_SetByCode);}}
  Report->SetStringField(TEXT("error"),Error);Report->SetBoolField(TEXT("passed"),Error.IsEmpty());Report->SetBoolField(TEXT("complete"),true);
  Report->SetStringField(TEXT("scope"),TEXT("Declared isolated original-art clone fixture; actual runtime mask companion, final per-view postprocess and original authored mask provenance. No campaign progress, source assets or saved maps changed. RGB animation roles are native approximations."));
  FString Text;FJsonSerializer::Serialize(Report.ToSharedRef(),TJsonWriterFactory<>::Create(&Text));IFileManager::Get().MakeDirectory(*FPaths::GetPath(Output),true);FFileHelper::SaveStringToFile(Text,*FPaths::ChangeExtension(Output,TEXT("json")));
  UE_LOG(LogTemp,Display,TEXT("Reserved palette GPU review %s: %s"),Error.IsEmpty()?TEXT("passed"):TEXT("failed"),*Error);
  NativeWadShippingReview::Complete(nullptr,Error.IsEmpty()?nullptr:*Error);
  UE_LOG(LogTemp,Display,TEXT("Native WAD port review finished"));return false;
 }
 bool Read(bool Vision,TArray<FColor>& Pixels,const TCHAR* Name)
 {
  auto* A=Vision?NightCamera.Get():Camera.Get();auto* C=A?A->GetCaptureComponent2D():nullptr;if(!C){return false;}
  C->CaptureScene();FlushRenderingCommands();auto* Resource=C->TextureTarget->GameThread_GetRenderTargetResource();
  if(!Resource||!Resource->ReadPixels(Pixels)||Pixels.Num()!=W*H){return false;}
  TArray64<uint8> PNG;FImageUtils::PNGCompressImageArray(W,H,Pixels,PNG);
  const FString Path=FPaths::GetPath(Output)/(FPaths::GetBaseFilename(Output)+TEXT("-")+Name+TEXT(".png"));
  IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path),true);return !PNG.IsEmpty()&&FFileHelper::SaveArrayToFile(PNG,*Path);
 }
 ASceneCapture2D* MakeCamera(bool Vision)
 {
  auto* A=World->SpawnActor<ASceneCapture2D>();if(!A){return nullptr;}
  A->SetActorLocation(Fixture->GetActorLocation()+FVector(0,0,100));A->SetActorRotation(FRotator(-90,-90,0));
  auto* C=A->GetCaptureComponent2D();auto* RT=NewObject<UTextureRenderTarget2D>(C);RT->InitCustomFormat(W,H,PF_B8G8R8A8,false);RT->ClearColor=FLinearColor::Black;RT->UpdateResourceImmediate(true);
  C->TextureTarget=RT;C->bCaptureEveryFrame=false;C->bCaptureOnMovement=false;C->bAlwaysPersistRenderingState=true;
  C->ProjectionType=ECameraProjectionMode::Orthographic;C->OrthoWidth=float(W)/Scale;C->CaptureSource=SCS_FinalColorLDR;
  C->PrimitiveRenderMode=ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;C->ShowOnlyComponents.Add(Face.Get());C->ShowOnlyComponents.Add(Depth.Get());
  ConfigureWadExposure(C->PostProcessSettings);C->PostProcessSettings.bOverride_MotionBlurAmount=true;C->PostProcessSettings.MotionBlurAmount=0;
  auto* MID=NativeWadNightVision::ConfigureView(C->PostProcessSettings,*C,nullptr,Vision?127:0,true);
  if(Vision){NightMID=MID;}else{ViewMID=MID;}return A;
 }
 void SetShade(int32 Shade)
 {
  auto* P=Face.Get();P->SetCustomPrimitiveDataFloat(5,.35f);P->SetCustomPrimitiveDataFloat(6,1);
  P->SetCustomPrimitiveDataFloat(4,Shade?.975f:0.f);
  if(!Surface){P->SetRenderCustomDepth(true);P->SetCustomDepthStencilValue(32+Shade);}
 }
 bool PrepareLodReview()
 {
  // The original shader intentionally pins 256-wide horizontal planes to mip
  // zero. Use a real wall normal for this wall-material fixture, rather than
  // bypassing that rule or replacing its authored LOD expression.
  if(Wall.IsValid()){Wall->Destroy();Wall=nullptr;}
  Face->SetWorldRotation(FRotator(0,0,90));Depth->SetVisibility(true);
  auto* ColorParent=Face->GetMaterial(0);auto* DepthParent=Depth->GetMaterial(0);
  if(!ColorParent||!DepthParent||!ColorParent->GetVectorParameterValue(FMaterialParameterInfo(TEXT("WadSourceMipInfo")),AuthoredMipInfo)
    ||int32(AuthoredMipInfo.R)*Scale!=W||int32(AuthoredMipInfo.G)*Scale!=H
    ||AuthoredMipInfo.B<4||Binding.MaskMipSHA1.Num()!=5){return false;}
  LodColorMID=UMaterialInstanceDynamic::Create(ColorParent,Face.Get());
  LodDepthMID=UMaterialInstanceDynamic::Create(DepthParent,Depth.Get());
  if(!LodColorMID.IsValid()||!LodDepthMID.IsValid()||LodColorMID==LodDepthMID){return false;}
  Face->SetMaterial(0,LodColorMID.Get());Depth->SetMaterial(0,LodDepthMID.Get());
  for(auto* A:{Camera.Get(),NightCamera.Get()})
  {
   if(!A){return false;}
   const auto& T=Face->GetComponentTransform();
   A->SetActorLocation(T.TransformPosition(FVector(0,0,100)));
   A->SetActorRotation(FRotationMatrix::MakeFromXY(-T.GetUnitAxis(EAxis::Z),T.GetUnitAxis(EAxis::X)).Rotator());
  }
  Report->SetStringField(TEXT("gpu_authored_lod_selection_basis"),TEXT("Original connected authored-LOD expression retained. Wall normal avoids the source horizontal-plane exclusions. UV scale 64 at four output pixels per source texel produces G=16 source texels/pixel; original unclamped formula requests level 4. Private color/depth MIDs set the SAME max-level bound 0..4, exercising each original authored level without modifying its pixels or expression."));
  Report->SetBoolField(TEXT("gpu_lod_camera_distance_sweep"),false);
  Report->SetStringField(TEXT("gpu_lod_coverage_limit"),TEXT("Controlled wall-fixture minification through the normal source UV scale/offset CPD, not a campaign camera-distance route. Near fixture uses the original unmodified material; minified fixture uses only private max-mip bounds. Empty reserved masks in later original levels are recorded rather than inventing fullbright texels."));
  return ApplyLod(0,false);
 }
 bool ApplyLod(int32 Level,bool Offset)
 {
  if(!LodColorMID.IsValid()||!LodDepthMID.IsValid()){return false;}
  FLinearColor Info=AuthoredMipInfo;Info.B=float(Level);
  LodColorMID->SetVectorParameterValue(TEXT("WadSourceMipInfo"),Info);
  LodDepthMID->SetVectorParameterValue(TEXT("WadSourceMipInfo"),Info);
  const float Shift=Offset?64.f*4.f/W:0.f;
  for(auto* M:{Face.Get(),Depth.Get()}){M->SetCustomPrimitiveDataVector4(0,FVector4(64,64,Shift,0));}
  FLinearColor ColorInfo,DepthInfo;
  return LodColorMID->GetVectorParameterValue(FMaterialParameterInfo(TEXT("WadSourceMipInfo")),ColorInfo)
   &&LodDepthMID->GetVectorParameterValue(FMaterialParameterInfo(TEXT("WadSourceMipInfo")),DepthInfo)
   &&ColorInfo==Info&&DepthInfo==Info;
 }
 bool MeasureLod()
 {
  auto Row=MakeShared<FJsonObject>();Row->SetNumberField(TEXT("authored_lod"),LodIndex);
  Row->SetStringField(TEXT("mask_mip_sha1"),Binding.MaskMipSHA1[LodIndex]);
  Row->SetNumberField(TEXT("uv_scale"),64);Row->SetNumberField(TEXT("u_offset"),64.*4./W);
  Row->SetNumberField(TEXT("offset_expected_physical_pixel_shift"),4);
  Row->SetBoolField(TEXT("color_and_mask_max_lod_parameters_equal"),true);
  double Error=0,Maximum=0,Difference=0;int32 Samples=0,StableBright=0;
  // Camera axes map local U right and local V down. A positive U offset must
  // sample the same source color+mask as the unshifted image four pixels right.
  // Exclude the rasterized plane edge and compare all three RGB channels.
  for(int32 Y=8;Y<H-8;++Y)for(int32 X=8;X<W-12;++X)
  {
   const int32 I=Y*W+X,J=I+4;
   const uint8* B=reinterpret_cast<const uint8*>(&LodDark[J]);
   const uint8* O=reinterpret_cast<const uint8*>(&LodOffset[I]);
   const uint8* F=reinterpret_cast<const uint8*>(&LodFull[I]);
   const uint8* D=reinterpret_cast<const uint8*>(&LodDark[I]);
   const uint8* Z=reinterpret_cast<const uint8*>(&LodZeroFull[I]);
   int32 Bright=0,ShadeError=0;
   for(int32 K=0;K<3;++K)
   {
    const double E=FMath::Abs(int(B[K])-int(O[K]))/255.;Error+=E;Maximum=FMath::Max(Maximum,E);
    Difference+=FMath::Abs(int(F[K])-int(Z[K]))/255.;++Samples;
    Bright+=D[K];ShadeError=FMath::Max(ShadeError,FMath::Abs(int(F[K])-int(D[K])));
   }
   StableBright+=Bright>9&&ShadeError<=4;
  }
  if(Samples==0){return false;}Error/=Samples;Difference/=Samples;
  Row->SetNumberField(TEXT("uv_offset_alignment_mean_rgb_error"),Error);
  Row->SetNumberField(TEXT("uv_offset_alignment_max_rgb_error"),Maximum);
  Row->SetNumberField(TEXT("full_rgb_difference_from_same_uv_lod_zero"),Difference);
  Row->SetNumberField(TEXT("zero_shade_stable_bright_pixels"),StableBright);
  Row->SetStringField(TEXT("stable_bright_pixel_limit"),TEXT("Observed GPU color stability only; not relabeled as a source-index count. Original reserved mask may be empty in this authored level."));
  const bool Passed=Error<=3./255;
  Row->SetBoolField(TEXT("passed"),Passed);LodRows.Add(MakeShared<FJsonValueObject>(Row));
  SawDifferentAuthoredMip|=LodIndex>0&&Difference>1./255;
  return Passed;
 }
 bool Tick()
 {
  if(!World.IsValid()){return Finish(TEXT("World disappeared"));}
  if(FPlatformTime::Seconds()-Began>180){return Finish(TEXT("Bounded fixture timeout"));}
  if(Stage==0)
  {
   auto* Data=LoadObject<UNativeWadReservedPaletteData>(nullptr,UNativeWadReservedPaletteData::ObjectPath);if(!Data){return Finish(TEXT("Cooked mask binding library missing"));}
   Surface=World->URL.HasOption(TEXT("WadReservedPaletteSurface"));
   UMaterialInterface* Material=nullptr;int64 Best=0;
   for(const auto& Pair:Data->Materials)
   {
    const auto& B=Pair.Value;if(B.bSprite==Surface||!B.Color||B.ReservedLevelZeroBits.IsEmpty()){continue;}
    const auto* S=NativeWadArt::GetSource(*B.Color);if(!S||S->OriginalSize.X<8||S->OriginalSize.Y<8||S->OriginalSize.X>256||S->OriginalSize.Y>256){continue;}
    int64 Count=0;for(uint8 Bits:B.ReservedLevelZeroBits){for(int32 K=0;K<8;++K){Count+=(Bits>>K)&1;}}
    if(Count>Best){auto* M=LoadObject<UMaterialInterface>(nullptr,*Pair.Key);if(M&&NativeWadReservedPalette::Binding(*M)){Best=Count;Binding=B;Material=M;}}
   }
   if(!Material||Best<2){return Finish(TEXT("No exact migrated original binding with visible reserved texels"));}
   const auto* S=NativeWadArt::GetSource(*Binding.Color);W=S->OriginalSize.X*Scale;H=S->OriginalSize.Y*Scale;
   Report->SetStringField(TEXT("material"),Material->GetPathName());Report->SetStringField(TEXT("source"),S->ResourcePath);Report->SetStringField(TEXT("entry"),S->ArchiveEntry);
   Report->SetStringField(TEXT("source_sha1"),Binding.SourceSHA1);Report->SetStringField(TEXT("variant_sha1"),Binding.VariantSHA1);Report->SetBoolField(TEXT("surface"),Surface);
   TArray<TSharedPtr<FJsonValue>> Hashes;for(const auto& Hash:Binding.MaskMipSHA1){Hashes.Add(MakeShared<FJsonValueString>(Hash));}Report->SetArrayField(TEXT("authored_mask_mip_sha1"),Hashes);
   Fixture=World->SpawnActor<AActor>();if(!Fixture.IsValid()){return Finish(TEXT("Fixture actor failed"));}
   Fixture->SetActorLocation(FVector(0,0,10000));auto* M=NewObject<UStaticMeshComponent>(Fixture.Get());Fixture->SetRootComponent(M);
   M->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane")));M->SetMaterial(0,Material);M->SetCollisionEnabled(ECollisionEnabled::NoCollision);M->SetCastShadow(false);M->SetAffectDistanceFieldLighting(false);M->SetVisibleInRayTracing(false);
   M->SetWorldLocation(FVector(0,0,10000));M->SetWorldScale3D(FVector(S->OriginalSize.X/100.f,S->OriginalSize.Y/100.f,1));M->RegisterComponent();Face=M;
   M->SetCustomPrimitiveDataVector4(0,FVector4(1,1,0,0));SetShade(63);
   for(const auto& P:TArray<TPair<const TCHAR*,int32>>{{TEXT("r.CustomDepth"),3},{TEXT("r.Test.FreezeTemporalSequences"),1},{TEXT("r.Tonemapper.GrainQuantization"),0}})
   {if(auto* C=IConsoleManager::Get().FindConsoleVariable(P.Key)){PriorCVars.Add(P.Key,C->GetInt());C->Set(P.Value,ECVF_SetByCode);}}
   Stage=1;return true;
  }
  if(Stage==1)
  {
   auto* System=World->GetSubsystem<UNativeWadReservedPaletteWorld>();auto* C=System?System->FindCompanion(Face.Get()):nullptr;
   if(!C){return true;}Depth=C;
   if(C->GetCollisionEnabled()!=ECollisionEnabled::NoCollision||C->bRenderInMainPass||C->CastShadow||C->bAffectDistanceFieldLighting||C->bVisibleInRayTracing){return Finish(TEXT("Companion has forbidden physical/main-pass/shadow/GI/ray-tracing flags"));}
   Report->SetNumberField(TEXT("runtime_companion_count"),System->GetCompanionCount());
   if(!NativeWadShaderReadiness::Prepare(*Face->GetMaterial(0))||!NativeWadShaderReadiness::Prepare(*Depth->GetMaterial(0))){return Finish(TEXT("Actual material shaders not ready"));}
   WasPaused=UGameplayStatics::IsGamePaused(World.Get());UGameplayStatics::SetGamePaused(World.Get(),true);Paused=true;
   Camera=MakeCamera(false);NightCamera=MakeCamera(true);
   if(!Camera.IsValid()||!NightCamera.IsValid()||!ViewMID.IsValid()||!NightMID.IsValid()||ViewMID==NightMID){return Finish(TEXT("Independent per-view postprocess setup failed"));}
   Stage=2;Frames=0;return true;
  }
  if(++Frames<3){return true;}Frames=0;
  if(Stage==2){if(!Read(false,Full,TEXT("full"))){return Finish(TEXT("Full capture failed"));}SetShade(0);Stage=3;return true;}
  if(Stage==3){if(!Read(false,Dark,TEXT("zero-shade"))||!Read(true,Night,TEXT("private-night"))){return Finish(TEXT("Dark/two-view capture failed"));}Stage=4;return true;}
  if(Stage==4)
  {
   const auto* S=NativeWadArt::GetSource(*Binding.Color);int32 N=0,O=0;double MaxReserved=0,MaxNight=0,OrdFull=0,OrdDark=0;
   for(int32 Y=0;Y<S->OriginalSize.Y;++Y)for(int32 X=0;X<S->OriginalSize.X;++X)
   {
    const int32 I=Y*S->OriginalSize.X+X,At=(Y*Scale+Scale/2)*W+X*Scale+Scale/2;
    const bool Reserved=(Binding.ReservedLevelZeroBits[I/8]&(1u<<(I%8)))!=0;
    const auto L=[](FColor C){return double(C.R+C.G+C.B)/(3*255);};
    if(Reserved&&L(Full[At])>.005)
    {++N;for(int32 K=0;K<3;++K){const uint8* F=reinterpret_cast<const uint8*>(&Full[At]);const uint8* D=reinterpret_cast<const uint8*>(&Dark[At]);const uint8* V=reinterpret_cast<const uint8*>(&Night[At]);MaxReserved=FMath::Max(MaxReserved,FMath::Abs(int(F[K])-int(D[K]))/255.0);MaxNight=FMath::Max(MaxNight,FMath::Abs(int(D[K])-int(V[K]))/255.0);}}
    else if(!Reserved&&NativeWadArt::IsOpaque(*Binding.Color,X,Y)&&L(Full[At])>.02){++O;OrdFull+=L(Full[At]);OrdDark+=L(Dark[At]);}
   }
   Report->SetNumberField(TEXT("reserved_source_texels_measured"),N);Report->SetNumberField(TEXT("ordinary_source_texels_measured"),O);
   Report->SetNumberField(TEXT("reserved_zero_full_max_error"),MaxReserved);Report->SetNumberField(TEXT("reserved_private_views_max_error"),MaxNight);
   Report->SetNumberField(TEXT("ordinary_full_mean"),O?OrdFull/O:0);Report->SetNumberField(TEXT("ordinary_zero_mean"),O?OrdDark/O:0);
   if(N<2||MaxReserved>4./255||MaxNight>4./255||(!Surface&&(O<2||OrdDark>=OrdFull*.1))){return Finish(TEXT("Original source texel shade exemption / private views comparison failed"));}
   Wall=World->SpawnActor<AActor>();auto* Plane=NewObject<UStaticMeshComponent>(Wall.Get());Wall->SetRootComponent(Plane);Plane->SetStaticMesh(Face->GetStaticMesh());
   auto* Parent=LoadObject<UMaterialInterface>(nullptr,NativeWadNightVision::SwatchMaterialPath);auto* Mat=Parent?UMaterialInstanceDynamic::Create(Parent,Plane):nullptr;if(!Mat){return Finish(TEXT("Native opaque foreground swatch unavailable"));}
   Mat->SetVectorParameterValue(TEXT("SwatchColor"),FLinearColor(.02f,.02f,.02f));Plane->SetMaterial(0,Mat);Plane->SetCollisionEnabled(ECollisionEnabled::NoCollision);Plane->SetCastShadow(false);
   Plane->SetWorldLocation(Face->GetComponentLocation()+FVector(0,0,.1));Plane->SetWorldScale3D(Face->GetComponentScale());Plane->RegisterComponent();
   Camera->GetCaptureComponent2D()->ShowOnlyComponents.Add(Plane);NightCamera->GetCaptureComponent2D()->ShowOnlyComponents.Add(Plane);Stage=5;return true;
  }
  if(Stage==5){if(!Read(true,Occluded,TEXT("foreground-night"))){return Finish(TEXT("Foreground capture failed"));}Depth->SetVisibility(false);Stage=6;return true;}
  if(Stage==6)
  {
   if(!Read(true,OccludedWithoutDepth,TEXT("foreground-control"))){return Finish(TEXT("Foreground control capture failed"));}
   int32 MaxError=0;for(int32 I=0;I<Occluded.Num();++I){MaxError=FMath::Max(MaxError,FMath::Abs(int(Occluded[I].R)-int(OccludedWithoutDepth[I].R)));}
   Report->SetNumberField(TEXT("foreground_0_1_units_occlusion_max_error"),MaxError/255.0);
   if(MaxError>2){return Finish(TEXT("Reserved companion incorrectly affected an opaque foreground surface"));}
   if(!Surface){return Finish();}
   if(!PrepareLodReview()){return Finish(TEXT("Original five-level wall LOD fixture setup failed"));}
   SetShade(63);Stage=7;return true;
  }
  if(Stage==7)
  {
   const FString Name=FString::Printf(TEXT("authored-lod-%d-full"),LodIndex);
   if(!Read(false,LodFull,*Name)){return Finish(TEXT("Authored mip full capture failed"));}
   if(LodIndex==0){LodZeroFull=LodFull;}
   SetShade(0);Stage=8;return true;
  }
  if(Stage==8)
  {
   const FString Name=FString::Printf(TEXT("authored-lod-%d-zero"),LodIndex);
   if(!Read(false,LodDark,*Name)||!ApplyLod(LodIndex,true)){return Finish(TEXT("Authored mip zero/offset setup failed"));}
   Stage=9;return true;
  }
  if(Stage==9)
  {
   const FString Name=FString::Printf(TEXT("authored-lod-%d-offset"),LodIndex);
   if(!Read(false,LodOffset,*Name)||!MeasureLod()){Report->SetArrayField(TEXT("gpu_authored_lods"),LodRows);return Finish(TEXT("Actual color/mask UV-offset alignment failed"));}
   if(++LodIndex<5)
   {if(!ApplyLod(LodIndex,false)){return Finish(TEXT("Matching authored mip bound update failed"));}SetShade(63);Stage=7;return true;}
   Report->SetArrayField(TEXT("gpu_authored_lods"),LodRows);
   Report->SetBoolField(TEXT("gpu_all_five_authored_lods_exercised"),LodRows.Num()==5);
   Report->SetBoolField(TEXT("gpu_minification_differs_from_same_uv_lod_zero"),SawDifferentAuthoredMip);
   if(!SawDifferentAuthoredMip){return Finish(TEXT("Minified authored mip captures never differed from mip zero control"));}
   return Finish();
  }
  return Finish(TEXT("Unexpected fixture stage"));
 }
};
}
bool StartNativeWadReservedPaletteReview(UWorld* World,const FString& Output)
{
 if(!World||!World->URL.HasOption(TEXT("WadReservedPaletteFixture"))||FParse::Param(FCommandLine::Get(),TEXT("nullrhi"))||Output.IsEmpty()){return false;}
 bool Active=false;for(TActorIterator<ANativeWadLevel> L(World);L;++L){Active=L->IsSourceLightFeedbackEnabled();break;}if(!Active){return false;}
 auto R=MakeShared<FReview>();R->World=World;R->Output=Output;
 FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([R](float){return R->Tick();}));return true;
}
