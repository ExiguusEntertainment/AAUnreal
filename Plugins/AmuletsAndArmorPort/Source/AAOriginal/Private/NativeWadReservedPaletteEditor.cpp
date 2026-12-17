#include "NativeWadReservedPalette.h"
#if WITH_EDITOR
#include "NativeWadArt.h"
#include "NativeWadHudData.h"
#include "NativeWadArtEditor.h"
#include "NativeWadSpriteLighting.h"
#include "WadSurfaceTextures.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetRegistry/AssetData.h"
#include "AssetCompilingManager.h"
#include "Engine/Texture2D.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceConstant.h"
#include "Materials/MaterialExpressionTextureSample.h"
#include "Materials/MaterialExpressionTextureSampleParameter2D.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionTime.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionCameraVectorWS.h"
#include "Materials/MaterialExpressionCameraPositionWS.h"
#include "Materials/MaterialExpressionWorldPosition.h"
#include "Materials/MaterialExpressionSubtract.h"
#include "Materials/MaterialExpressionNormalize.h"
#include "Materials/MaterialExpressionMultiply.h"
#include "Materials/MaterialExpressionLinearInterpolate.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Misc/PackageName.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/FeedbackContext.h"
#include "HAL/FileManager.h"
#include "Serialization/JsonSerializer.h"
#include "UObject/SavePackage.h"
namespace
{
 const FString ReservedMaskAssetRoot=TEXT("/Game/WadWorldArt/ReservedPalette");
 FString HashPixels(TConstArrayView<FColor> P)
 {return NativeWadArt::SHA1(MakeArrayView(reinterpret_cast<const uint8*>(P.GetData()),P.Num()*int32(sizeof(FColor))));}
 struct FSaveErrors : FOutputDevice
 {bool Failed=false;virtual void Serialize(const TCHAR* V,ELogVerbosity::Type L,const FName& C) override {if(L<=ELogVerbosity::Error){Failed=true;}GLog->Serialize(V,L,C);}};
 bool Save(UObject& A)
 {
  auto* P=A.GetOutermost();FSaveErrors E;FSavePackageArgs Args;Args.TopLevelFlags=RF_Public|RF_Standalone;
  Args.SaveFlags=SAVE_NoError;Args.Error=&E;
  const FString Path=FPackageName::LongPackageNameToFilename(P->GetName(),FPackageName::GetAssetPackageExtension());
  return IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path),true)&&UPackage::SavePackage(P,&A,*Path,Args)&&!E.Failed;
 }
 template<class T>T* NewAsset(const FString& Name)
 {
  const FString Package=ReservedMaskAssetRoot/Name;
  if(FPackageName::DoesPackageExist(Package)){return LoadObject<T>(nullptr,*(Package+TEXT(".")+Name));}
  auto* P=CreatePackage(*Package);auto* A=NewObject<T>(P,*Name,RF_Public|RF_Standalone);
  FAssetRegistryModule::AssetCreated(A);return A;
 }
 UMaterial* CopyMaterial(UMaterial& From,const FString& Name)
 {
  const FString Package=ReservedMaskAssetRoot/Name;
  if(FPackageName::DoesPackageExist(Package)){return LoadObject<UMaterial>(nullptr,*(Package+TEXT(".")+Name));}
  auto* P=CreatePackage(*Package);auto* M=DuplicateObject<UMaterial>(&From,P,*Name);M->SetFlags(RF_Public|RF_Standalone);
  FAssetRegistryModule::AssetCreated(M);return M;
 }
 bool ReadMasks(UTexture2D& Color,const FWadArtProvenance& S,FWadIndexedMipChain& Chain,TArray<TArray<FColor>>& Masks,int64& Count,FString& Error)
 {
  TArray<uint8> Raw;
  if(S.Encoding==EWadArtEncoding::Surface)
  {FString Name;if(!ReadWadSurfaceResource(S.ArchiveEntry,Name,Raw)||Name!=S.ArchiveEntry||!NativeWadArt::DecodeSurfaceMips(Raw,Chain)){Error=TEXT("Original authored surface resource missing");return false;}}
  else if(S.Encoding==EWadArtEncoding::Sprite)
  {const auto Root=FPaths::ProjectDir()/TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Resources/ArtFinal");if(!FFileHelper::LoadFileToArray(Raw,*(Root/S.ResourcePath))||!NativeWadArt::DecodeSpriteIndices(Raw,Chain)){Error=TEXT("Original CPC resource missing or malformed");return false;}}
  else{Error=TEXT("Not source world sprite or surface art");return false;}
  if(NativeWadArt::SHA1(Raw)!=S.SourceSHA1||Chain.OriginalSize!=S.OriginalSize||Color.Source.GetNumMips()!=S.MipSHA1.Num())
  {Error=TEXT("Source identity or authored mip count changed; artist pixels preserved");return false;}
  for(int32 I=0;I<S.MipSHA1.Num();++I)
  {TArray64<uint8> Bytes;if(!Color.Source.GetMipData(Bytes,I)||NativeWadArt::SHA1(MakeArrayView(Bytes.GetData(),int32(Bytes.Num())))!=S.MipSHA1[I]){Error=TEXT("Artist source texture changes preserved");return false;}}
  if(!NativeWadArt::BuildReservedMasks(Chain,S.bZeroTransparent,S.ColorTable,Masks,Count)){Error=TEXT("Source semantic mask could not be decoded");return false;}
  return true;
 }
 UTexture2D* MakeMask(const FString& Name,const FWadIndexedMipChain& Chain,const TArray<TArray<FColor>>& Mips)
 {
  auto* T=NewAsset<UTexture2D>(TEXT("T_")+Name);if(!T){return nullptr;}
  TArray<uint8> Bytes;for(const auto& M:Mips){Bytes.Append(reinterpret_cast<const uint8*>(M.GetData()),M.Num()*sizeof(FColor));}
  T->Source.Init(Chain.OriginalSize.X,Chain.OriginalSize.Y,1,Mips.Num(),TSF_BGRA8,Bytes.GetData());
  T->SRGB=false;T->CompressionSettings=TC_EditorIcon;T->MipGenSettings=TMGS_LeaveExistingMips;
  T->Filter=TF_Nearest;T->NeverStream=true;T->AddressX=Mips.Num()>1?TA_Wrap:TA_Clamp;T->AddressY=T->AddressX;
  T->PostEditChange();return Save(*T)?T:nullptr;
 }
 bool CanonicalSprite(UMaterial& M,UTexture2D& Color)
 {
  if(!M.GetShadingModels().HasOnlyShadingModel(MSM_Unlit)||!M.TwoSided||M.BlendMode!=BLEND_Masked){return false;}
  const auto* Multiply=Cast<UMaterialExpressionMultiply>(M.GetEditorOnlyData()->EmissiveColor.Expression);
  const auto* Sample=Multiply?Cast<UMaterialExpressionTextureSample>(Multiply->A.Expression):nullptr;
  if(!Sample||Sample->Texture!=&Color||Multiply->A.OutputIndex!=0){return false;}
  if(!Multiply->B.Expression){return Multiply->ConstB==.35f;}
  const auto* Lerp=Cast<UMaterialExpressionLinearInterpolate>(Multiply->B.Expression);
  const auto* Value=Lerp?Cast<UMaterialExpressionScalarParameter>(Lerp->B.Expression):nullptr;
  const auto* Enable=Lerp?Cast<UMaterialExpressionScalarParameter>(Lerp->Alpha.Expression):nullptr;
  return Lerp&&!Lerp->A.Expression&&Lerp->ConstA==.35f&&Value&&Enable&&Value->ParameterName==TEXT("WadSpriteSectorEmission")
   &&Enable->ParameterName==TEXT("WadSpriteSectorEnabled")&&Value->bUseCustomPrimitiveData&&Enable->bUseCustomPrimitiveData
   &&Value->PrimitiveDataIndex==5&&Enable->PrimitiveDataIndex==6;
 }
 UMaterialExpressionTextureSample* ColorSample(UMaterial& M,UTexture2D& Color,bool Sprite)
 {
  UMaterialExpressionTextureSample* Found=nullptr;
  for(const auto& E:M.GetExpressionCollection().Expressions)
  {
   auto* S=Cast<UMaterialExpressionTextureSample>(E);if(!S){continue;}
   if(Sprite&&S->Texture==&Color){if(Found){return nullptr;}Found=S;}
   if(!Sprite){auto* P=Cast<UMaterialExpressionTextureSampleParameter2D>(S);if(P&&P->ParameterName==TEXT("SurfaceTexture")){if(Found){return nullptr;}Found=S;}}
  }
  return Found;
 }
 bool CanonicalSurface(UMaterial& M,UTexture2D& Color)
 {
  auto* S=ColorSample(M,Color,false);const auto* D=M.GetEditorOnlyData();
  auto* E=Cast<UMaterialExpressionMultiply>(D->EmissiveColor.Expression);
  auto* A=E?Cast<UMaterialExpressionScalarParameter>(E->B.Expression):nullptr;
  return S&&E&&E->A.Expression==S&&E->A.OutputIndex==0&&A&&A->ParameterName==TEXT("SectorAmbient")
   &&A->bUseCustomPrimitiveData&&A->PrimitiveDataIndex==4
   &&(!D->BaseColor.Expression||(D->BaseColor.Expression==S&&D->BaseColor.OutputIndex==0));
 }
 UMaterialExpressionTextureSample* MaskSample(UMaterial& M,UMaterialExpressionTextureSample& Color,UTexture2D& Texture)
 {
  auto* Mask=NewObject<UMaterialExpressionTextureSample>(&M);Mask->Texture=&Texture;Mask->SamplerType=SAMPLERTYPE_LinearColor;
  Mask->Coordinates=Color.Coordinates;Mask->ConstCoordinate=Color.ConstCoordinate;
  Mask->MipValueMode=Color.MipValueMode;Mask->MipValue=Color.MipValue;
  M.GetExpressionCollection().AddExpression(Mask);return Mask;
 }
 bool PatchRGB(UMaterial& M,UTexture2D& Color,UTexture2D& Mask,bool Sprite)
 {
  auto* Sample=ColorSample(M,Color,Sprite);if(!Sample){return false;}
  auto* Old=M.GetEditorOnlyData()->EmissiveColor.Expression;if(!Old){return false;}
  auto* C=NewObject<UMaterialExpressionCustom>(&M);C->Description=TEXT("WAD reserved native RGB v1");C->Code=NativeWadReservedPalette::RGBCode();C->OutputType=CMOT_Float3;C->Inputs.Reset();
  auto* MaskNode=MaskSample(M,*Sample,Mask);auto* Clock=NewObject<UMaterialExpressionTime>(&M);
  auto* Strength=NewObject<UMaterialExpressionConstant>(&M);Strength->R=Sprite?.35f:.975f;
  const FName Names[]={TEXT("Shaded"),TEXT("Color"),TEXT("Mask"),TEXT("Clock"),TEXT("Strength")};
  for(const auto& N:Names){FCustomInput I;I.InputName=N;C->Inputs.Add(I);}
  C->Inputs[0].Input=M.GetEditorOnlyData()->EmissiveColor;
  C->Inputs[1].Input.Connect(0,Sample);C->Inputs[2].Input.Connect(0,MaskNode);C->Inputs[3].Input.Connect(0,Clock);C->Inputs[4].Input.Connect(0,Strength);
  M.GetExpressionCollection().AddExpression(Clock);M.GetExpressionCollection().AddExpression(Strength);M.GetExpressionCollection().AddExpression(C);
  M.GetEditorOnlyData()->EmissiveColor.Connect(0,C);
  if(!Sprite&&M.GetEditorOnlyData()->BaseColor.Expression)
  {
   auto* Base=NewObject<UMaterialExpressionCustom>(&M);Base->Description=TEXT("WAD reserved native base v1");
   Base->Code=TEXT("return Base*(1-Mask.r);");Base->OutputType=CMOT_Float3;Base->Inputs.Reset();
   FCustomInput B;B.InputName=TEXT("Base");B.Input=M.GetEditorOnlyData()->BaseColor;Base->Inputs.Add(B);
   FCustomInput K;K.InputName=TEXT("Mask");K.Input.Connect(0,MaskNode);Base->Inputs.Add(K);
   M.GetExpressionCollection().AddExpression(Base);M.GetEditorOnlyData()->BaseColor.Connect(0,Base);
  }
  M.PostEditChange();return true;
 }
 UMaterialExpressionNormalize* CameraDirection(UMaterial& M)
 {
  auto* Camera=NewObject<UMaterialExpressionCameraPositionWS>(&M);
  auto* Position=NewObject<UMaterialExpressionWorldPosition>(&M);Position->WorldPositionShaderOffset=WPT_ExcludeAllShaderOffsets;
  auto* Delta=NewObject<UMaterialExpressionSubtract>(&M);Delta->A.Connect(0,Camera);Delta->B.Connect(0,Position);
  auto* Unit=NewObject<UMaterialExpressionNormalize>(&M);Unit->VectorInput.Connect(0,Delta);
  auto& E=M.GetExpressionCollection();E.AddExpression(Camera);E.AddExpression(Position);E.AddExpression(Delta);E.AddExpression(Unit);return Unit;
 }
 UMaterial* MakeCompanion(UMaterial& Patched,UTexture2D& Color,UTexture2D& Mask,bool Sprite,const FString& Name)
 {
  auto* M=CopyMaterial(Patched,TEXT("M_Depth_")+Name);if(!M){return nullptr;}
  auto* Sample=ColorSample(*M,Color,Sprite);if(!Sample){return nullptr;}
  auto* MaskNode=MaskSample(*M,*Sample,Mask);auto* Alpha=NewObject<UMaterialExpressionCustom>(M);
  Alpha->Description=TEXT("WAD reserved coverage v1");Alpha->Code=TEXT("return Mask.r;");Alpha->OutputType=CMOT_Float1;Alpha->Inputs.Reset();
  FCustomInput I;I.InputName=TEXT("Mask");I.Input.Connect(0,MaskNode);Alpha->Inputs.Add(I);
  auto* Unit=CameraDirection(*M);auto* Bias=NewObject<UMaterialExpressionMultiply>(M);Bias->A.Connect(0,Unit);Bias->ConstB=.005f;
  M->GetExpressionCollection().AddExpression(Alpha);M->GetExpressionCollection().AddExpression(Bias);
  // Disconnected legacy graph is retained only to preserve all UV/mip inputs.
  M->GetEditorOnlyData()->BaseColor.Expression=nullptr;M->GetEditorOnlyData()->EmissiveColor.Expression=nullptr;
  M->GetEditorOnlyData()->Opacity.Expression=nullptr;M->GetEditorOnlyData()->OpacityMask.Connect(0,Alpha);M->GetEditorOnlyData()->WorldPositionOffset.Connect(0,Bias);
  M->SetShadingModel(MSM_Unlit);M->BlendMode=BLEND_Masked;M->OpacityMaskClipValue=.5f;
  M->PostEditChange();return Save(*M)?M:nullptr;
 }
 UMaterial* EmptyCompanion()
 {
  auto* M=NewAsset<UMaterial>(TEXT("M_EmptyDepth"));if(!M){return nullptr;}
  M->SetShadingModel(MSM_Unlit);M->BlendMode=BLEND_Masked;
  M->GetExpressionCollection().Empty();auto* Zero=NewObject<UMaterialExpressionConstant>(M);Zero->R=0;
  M->GetExpressionCollection().AddExpression(Zero);M->GetEditorOnlyData()->OpacityMask.Connect(0,Zero);M->PostEditChange();return Save(*M)?M:nullptr;
 }
}
// Shared by the bounded saved-asset repair and its graph regression fixture.
// No source texture or arbitrary artist graph is rewritten.
namespace NativeWadReservedPalette
{
AAORIGINAL_API bool RepairGeneratedMaterial(UMaterial& M,const FWadReservedPaletteBinding& B,
 bool Companion,bool Apply,int32& Changes,FString& Error)
{
 Changes=0;Error.Reset();
 if(!B.Color||!B.Mask||M.GetEditorOnlyData()->PixelDepthOffset.Expression){Error=TEXT("Unknown generated graph inputs");return false;}
 TArray<TPair<UMaterialExpressionCustom*,int32>> Fixes;
 int32 RGBCount=0,AlphaCount=0;UMaterialExpressionCustom* RGB=nullptr;UMaterialExpressionCustom* Alpha=nullptr;
 for(const auto& Entry:M.GetExpressionCollection().Expressions)
 {
  auto* C=Cast<UMaterialExpressionCustom>(Entry);if(!C){continue;}
  if(C->Description==TEXT("WAD reserved native RGB v1"))
  {
   ++RGBCount;RGB=C;
   const bool Bad=C->Inputs.Num()==6&&C->Inputs[0].InputName.IsNone();
   if(C->Code!=RGBCode()||C->OutputType!=CMOT_Float3||(!Bad&&C->Inputs.Num()!=5)){Error=TEXT("Changed reserved RGB custom graph preserved");return false;}
   const FName Names[]={TEXT("Shaded"),TEXT("Color"),TEXT("Mask"),TEXT("Clock"),TEXT("Strength")};
   for(int32 I=0;I<5;++I){if(C->Inputs[I+(Bad?1:0)].InputName!=Names[I]){Error=TEXT("Changed reserved RGB input names preserved");return false;}}
   auto* Shaded=Cast<UMaterialExpressionMultiply>(C->Inputs[0].Input.Expression);
   auto* Color=Cast<UMaterialExpressionTextureSample>(C->Inputs[1].Input.Expression);
   auto* Mask=Cast<UMaterialExpressionTextureSample>(C->Inputs[2].Input.Expression);
   auto* Clock=Cast<UMaterialExpressionTime>(C->Inputs[3].Input.Expression);
   auto* Strength=Cast<UMaterialExpressionConstant>(C->Inputs[4].Input.Expression);
   auto* Parameter=Cast<UMaterialExpressionTextureSampleParameter2D>(Color);
   const bool ColorMatches=Color&&(B.bSprite?Color->Texture==B.Color:Parameter&&Parameter->ParameterName==TEXT("SurfaceTexture"));
   if(!Shaded||!ColorMatches||Shaded->A.Expression!=Color||!Mask||Mask->Texture!=B.Mask||!Clock||!Strength
    ||Strength->R!=(B.bSprite?.35f:.975f)||(Bad&&C->Inputs[5].Input.Expression))
   {Error=TEXT("Changed reserved RGB connections preserved");return false;}
   if(Bad){Fixes.Add({C,1});}
  }
  else if(C->Description==TEXT("WAD reserved native base v1"))
  {
   const bool Bad=C->Inputs.Num()==3&&C->Inputs[0].InputName.IsNone()&&!C->Inputs[0].Input.Expression;
   const int32 Offset=Bad?1:0;
   if(C->Code!=TEXT("return Base*(1-Mask.r);")||C->OutputType!=CMOT_Float3||(!Bad&&C->Inputs.Num()!=2)
    ||C->Inputs[Offset].InputName!=TEXT("Base")||C->Inputs[Offset+1].InputName!=TEXT("Mask")
    ||!C->Inputs[Offset].Input.Expression)
   {Error=TEXT("Changed reserved base graph preserved");return false;}
   auto* Mask=Cast<UMaterialExpressionTextureSample>(C->Inputs[Offset+1].Input.Expression);
   if(!Mask||Mask->Texture!=B.Mask){Error=TEXT("Changed reserved base mask preserved");return false;}
   if(Bad){Fixes.Add({C,2});}
  }
  else if(C->Description==TEXT("WAD reserved coverage v1"))
  {
   ++AlphaCount;Alpha=C;
   const bool Bad=C->Inputs.Num()==2&&C->Inputs[0].InputName.IsNone()&&!C->Inputs[0].Input.Expression;
   const int32 Offset=Bad?1:0;
   if(C->Code!=TEXT("return Mask.r;")||C->OutputType!=CMOT_Float1||(!Bad&&C->Inputs.Num()!=1)||C->Inputs[Offset].InputName!=TEXT("Mask"))
   {Error=TEXT("Changed reserved coverage graph preserved");return false;}
   auto* Mask=Cast<UMaterialExpressionTextureSample>(C->Inputs[Offset].Input.Expression);
   if(!Mask||Mask->Texture!=B.Mask){Error=TEXT("Changed reserved coverage mask preserved");return false;}
   if(Bad){Fixes.Add({C,2});}
  }
 }
 if(RGBCount!=1||(!Companion&&M.GetEditorOnlyData()->EmissiveColor.Expression!=RGB)
  ||(Companion&&(AlphaCount!=1||M.GetEditorOnlyData()->OpacityMask.Expression!=Alpha||M.BlendMode!=BLEND_Masked||M.OpacityMaskClipValue!=.5f)))
 {Error=TEXT("Changed generated material outputs preserved");return false;}
 if(Companion&&(M.GetEditorOnlyData()->EmissiveColor.Expression||M.GetEditorOnlyData()->BaseColor.Expression||M.GetEditorOnlyData()->Opacity.Expression))
 {Error=TEXT("Artist companion main-pass outputs preserved");return false;}
 UMaterialExpressionMultiply* Bias=nullptr;bool RepairBias=false;
 if(Companion)
 {
  Bias=Cast<UMaterialExpressionMultiply>(M.GetEditorOnlyData()->WorldPositionOffset.Expression);
  if(!Bias||Bias->B.Expression||Bias->ConstB!=.005f){Error=TEXT("Changed companion bias preserved");return false;}
  RepairBias=Cast<UMaterialExpressionCameraVectorWS>(Bias->A.Expression)!=nullptr;
  if(!RepairBias)
  {
   auto* Unit=Cast<UMaterialExpressionNormalize>(Bias->A.Expression);auto* Delta=Unit?Cast<UMaterialExpressionSubtract>(Unit->VectorInput.Expression):nullptr;
   auto* Camera=Delta?Cast<UMaterialExpressionCameraPositionWS>(Delta->A.Expression):nullptr;
   auto* Position=Delta?Cast<UMaterialExpressionWorldPosition>(Delta->B.Expression):nullptr;
   if(!Camera||!Position||Position->WorldPositionShaderOffset!=WPT_ExcludeAllShaderOffsets)
   {Error=TEXT("Changed companion camera-position bias preserved");return false;}
  }
 }
 else if(M.GetEditorOnlyData()->WorldPositionOffset.Expression){Error=TEXT("Artist WPO preserved");return false;}
 Changes=Fixes.Num()+int32(RepairBias);
 if(!Apply||Changes==0){return true;}M.Modify();
 for(const auto& Fix:Fixes)
 {
  auto* C=Fix.Key;
  if(Fix.Value==1)
  {const FName Names[]={TEXT("Shaded"),TEXT("Color"),TEXT("Mask"),TEXT("Clock"),TEXT("Strength")};for(int32 I=0;I<5;++I){C->Inputs[I].InputName=Names[I];}C->Inputs.RemoveAt(5);}
  else {C->Inputs.RemoveAt(0);}
 }
 if(RepairBias){Bias->A.Connect(0,CameraDirection(M));}
 M.PostEditChange();return true;
}
}
bool NativeWadReservedPalette::Refresh(const FString& Package,const FString& ReportPath,bool Apply,FOutputDevice& Output)
{
 if(!Package.StartsWith(TEXT("/Game/Maps/"))||!FPackageName::DoesPackageExist(Package)||ReportPath.IsEmpty()){return false;}
 auto& R=FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
 TSet<UMaterialInterface*> Materials;
 for(const FString& Folder:{Package+TEXT("_Assets"),FString(TEXT("/Game/WadWorldArt/Items")),FString(TEXT("/Game/WadInterface/Inventory/Things"))})
 {TArray<FAssetData> Assets;R.GetAssetsByPath(*Folder,Assets,true);for(const auto& A:Assets){if(auto* M=Cast<UMaterialInterface>(A.GetAsset())){Materials.Add(M);}}}
 if(auto* Hud=LoadObject<UNativeWadHudData>(nullptr,UNativeWadHudData::ObjectPath))
 {
  if(Hud->PlasmaProjectile){Materials.Add(Hud->PlasmaProjectile);}
  for(const auto& P:Hud->AmmoProjectiles){if(P.Value){Materials.Add(P.Value);}}
  for(const auto& P:Hud->WandProjectileMaterials){if(P.Value){Materials.Add(P.Value);}}
  for(const auto& P:Hud->ProjectileImpactArt){for(const auto& F:P.Value.Frames){for(const auto& V:F.Views){if(V.Material){Materials.Add(V.Material);}}}}
 }
 bool DataChanged=false;
 auto* Data=LoadObject<UNativeWadReservedPaletteData>(nullptr,UNativeWadReservedPaletteData::ObjectPath,nullptr,LOAD_NoWarn|LOAD_Quiet);
 if(Apply&&!Data){auto* P=CreatePackage(TEXT("/Game/WadInterface/Metadata/WorldReservedPalette"));Data=NewObject<UNativeWadReservedPaletteData>(P,TEXT("WorldReservedPalette"),RF_Public|RF_Standalone);FAssetRegistryModule::AssetCreated(Data);DataChanged=true;}
 if(Apply&&!Data->EmptyCompanion){Data->EmptyCompanion=EmptyCompanion();DataChanged=true;if(!Data->EmptyCompanion){return false;}}
 TArray<TSharedPtr<FJsonValue>> Rows;int32 Affected=0,Preserved=0,Installed=0,Repaired=0;int64 MaskBytes=0;
 for(auto* Interface:Materials)
 {
  auto Row=MakeShared<FJsonObject>();Row->SetStringField(TEXT("material"),Interface->GetPathName());Rows.Add(MakeShared<FJsonValueObject>(Row));
  if(Data)
  {
   if(auto* Existing=Data->Materials.Find(Interface->GetPathName());Existing&&Binding(*Interface))
   {
    auto* Main=Interface->GetMaterial();auto* Companion=Existing->Companion?Existing->Companion->GetMaterial():nullptr;
    const bool MainOwned=Existing->bSprite||Main->GetPathName().StartsWith(ReservedMaskAssetRoot+TEXT("/M_RGB_"));
    const bool DepthOwned=Companion&&Companion->GetPathName().StartsWith(ReservedMaskAssetRoot+TEXT("/M_Depth_"));
    Row->SetStringField(TEXT("binding_material_state_before"),Existing->MaterialState.ToString());Row->SetStringField(TEXT("companion"),Existing->Companion->GetPathName());
    int32 MainFixes=0,DepthFixes=0;FString Reason;
    // Validate BOTH materials before mutating either. Unknown changes stay intact.
    if(!MainOwned||!DepthOwned||!RepairGeneratedMaterial(*Main,*Existing,false,false,MainFixes,Reason)
      ||!RepairGeneratedMaterial(*Companion,*Existing,true,false,DepthFixes,Reason))
    {Row->SetStringField(TEXT("status"),TEXT("modified generated graph preserved"));Row->SetStringField(TEXT("reason"),Reason);++Preserved;continue;}
    Row->SetNumberField(TEXT("main_graph_fixes"),MainFixes);Row->SetNumberField(TEXT("companion_graph_fixes"),DepthFixes);
    if(MainFixes+DepthFixes>0)
    {
     if(Apply)
     {
      if(!RepairGeneratedMaterial(*Main,*Existing,false,true,MainFixes,Reason)||!RepairGeneratedMaterial(*Companion,*Existing,true,true,DepthFixes,Reason)
        ||(MainFixes&&!Save(*Main))||(DepthFixes&&!Save(*Companion))){Output.Log(TEXT("Generated reserved palette graph repair failed"));return false;}
      Existing->MaterialState=Main->StateId;DataChanged=true;
     }
     ++Repaired;Row->SetStringField(TEXT("status"),Apply?TEXT("repaired exact generated shader graph"):TEXT("planned exact generated shader repair"));
    }
    else {Row->SetStringField(TEXT("status"),TEXT("already bound; generated shader graph valid"));}
    Row->SetStringField(TEXT("binding_material_state_after"),Existing->MaterialState.ToString());
    ++Installed;continue;
   }
  }
  UTexture2D* Color=nullptr;auto* M=Interface->GetMaterial();auto* MI=Cast<UMaterialInstanceConstant>(Interface);
  const bool Sprite=MI==nullptr;
  if(Sprite){Color=NativeWadArt::PickingTexture(*Interface);}
  else {UTexture* T=nullptr;if(MI->GetTextureParameterValue(FMaterialParameterInfo(TEXT("SurfaceTexture")),T)){Color=Cast<UTexture2D>(T);}}
  const auto* S=Color?NativeWadArt::GetSource(*Color):nullptr;FString Error;
  if(!M||!S||!S->IsValid()||S->Palette!=EWadArtPalette::WorldStandard||S->Encoding!=(Sprite?EWadArtEncoding::Sprite:EWadArtEncoding::Surface))
  {Row->SetStringField(TEXT("status"),TEXT("noncanonical or artist material preserved"));++Preserved;continue;}
  FWadIndexedMipChain Chain;TArray<TArray<FColor>> Masks;int64 Count=0;
  if(!ReadMasks(*Color,*S,Chain,Masks,Count,Error)){Row->SetStringField(TEXT("status"),Error);++Preserved;continue;}
  Row->SetNumberField(TEXT("reserved_pixels"),double(Count));Row->SetStringField(TEXT("source_sha1"),S->SourceSHA1);
  Row->SetStringField(TEXT("variant_sha1"),S->ColorTable.IsEmpty()?FString():NativeWadArt::SHA1(S->ColorTable));
  if(Count==0){Row->SetStringField(TEXT("status"),TEXT("unaffected; no material or component added"));continue;}
  if(Sprite&&!CanonicalSprite(*M,*Color)){Row->SetStringField(TEXT("status"),TEXT("artist sprite emission preserved"));++Preserved;continue;}
  if(!Sprite&&(!M->GetPathName().StartsWith(TEXT("/Game/AAReview/M_AANative"))||M->GetEditorOnlyData()->WorldPositionOffset.Expression||M->GetEditorOnlyData()->PixelDepthOffset.Expression||!CanonicalSurface(*M,*Color)))
  {Row->SetStringField(TEXT("status"),TEXT("artist surface parent preserved"));++Preserved;continue;}
  ++Affected;for(const auto& Pixels:Masks){MaskBytes+=Pixels.Num()*sizeof(FColor);}
  if(!Apply){Row->SetStringField(TEXT("status"),TEXT("planned source-index mask and native RGB material"));continue;}
  const FString Identity=Interface->GetPathName();FTCHARToUTF8 IdentityBytes(*Identity);
  const FString Key=NativeWadArt::SHA1(MakeArrayView(reinterpret_cast<const uint8*>(IdentityBytes.Get()),IdentityBytes.Length())).Left(16);
  auto* Mask=MakeMask(Key,Chain,Masks);if(!Mask){Output.Log(TEXT("Reserved palette mask save failed; migration is incomplete."));return false;}
  if(Sprite){FString Reason;bool Changed=false;if(!NativeWadSpriteLighting::UpgradeMaterial(*M,Reason,Changed)){return false;}}
  UMaterial* Patched=M;
  if(!Sprite){Patched=CopyMaterial(*M,TEXT("M_RGB_")+Key);if(!Patched){return false;}}
  if(!PatchRGB(*Patched,*Color,*Mask,Sprite)){return false;}
  auto* Companion=MakeCompanion(*Patched,*Color,*Mask,Sprite,Key);if(!Companion||!Save(*Patched)){return false;}
  if(MI){MI->SetParentEditorOnly(Patched);MI->PostEditChange();if(!Save(*MI)){return false;}}
  UMaterialInterface* DepthBinding=Companion;
  if(MI)
  {
   auto* DepthMI=NewAsset<UMaterialInstanceConstant>(TEXT("MI_Depth_")+Key);if(!DepthMI){return false;}
   DepthMI->SetParentEditorOnly(Companion);DepthMI->CopyMaterialUniformParametersEditorOnly(MI);
   DepthMI->PostEditChange();if(!Save(*DepthMI)){return false;}DepthBinding=DepthMI;
  }
  FWadReservedPaletteBinding B;B.Color=Color;B.Mask=Mask;B.Companion=DepthBinding;B.SourceSHA1=S->SourceSHA1;
  B.VariantSHA1=S->ColorTable.IsEmpty()?FString():NativeWadArt::SHA1(S->ColorTable);B.ColorMipSHA1=S->MipSHA1;B.ReservedPixels=Count;B.bSprite=Sprite;B.MaterialState=Patched->StateId;
  for(const auto& Pixels:Masks){B.MaskMipSHA1.Add(HashPixels(Pixels));}
  B.ReservedLevelZeroBits.SetNumZeroed((Masks[0].Num()+7)/8);for(int32 I=0;I<Masks[0].Num();++I){if(Masks[0][I].R){B.ReservedLevelZeroBits[I/8]|=uint8(1u<<(I%8));}}
  Data->Materials.Add(Interface->GetPathName(),B);DataChanged=true;++Installed;Row->SetStringField(TEXT("status"),TEXT("installed"));
 }
 if(Apply){if(DataChanged&&!Save(*Data)){return false;}InstallCache(*Data);FAssetCompilingManager::Get().FinishAllCompilation();}
 auto Report=MakeShared<FJsonObject>();Report->SetStringField(TEXT("map"),Package);Report->SetBoolField(TEXT("apply"),Apply);
 Report->SetStringField(TEXT("semantics"),TEXT("Source index masks; RGB cycle/flicker/spark/channel approximations; no DAC, palette lookup, TRANSLUC or gameplay RNG emulation"));
 Report->SetNumberField(TEXT("affected_materials"),Affected);Report->SetNumberField(TEXT("installed_or_existing_bindings"),Installed);Report->SetNumberField(TEXT("preserved_materials"),Preserved);Report->SetNumberField(TEXT("repaired_generated_bindings"),Repaired);Report->SetBoolField(TEXT("binding_library_saved"),Apply&&DataChanged);
 Report->SetNumberField(TEXT("uncompressed_mask_bytes"),double(MaskBytes));Report->SetBoolField(TEXT("original_color_textures_unchanged"),true);Report->SetBoolField(TEXT("map_not_saved"),true);
 Report->SetArrayField(TEXT("materials"),Rows);Report->SetBoolField(TEXT("passed"),true);
 FString Text;return FJsonSerializer::Serialize(Report,TJsonWriterFactory<>::Create(&Text))&&IFileManager::Get().MakeDirectory(*FPaths::GetPath(ReportPath),true)&&FFileHelper::SaveStringToFile(Text,*ReportPath);
}
#endif
