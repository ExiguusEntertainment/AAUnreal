#include "Misc/AutomationTest.h"
#if WITH_EDITOR
#include "NativeWadReservedPalette.h"
#include "Engine/Texture2D.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionTextureSample.h"
#include "Materials/MaterialExpressionTextureSampleParameter2D.h"
#include "Materials/MaterialExpressionMultiply.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionTime.h"
#include "Materials/MaterialExpressionCameraVectorWS.h"
#include "Materials/MaterialExpressionNormalize.h"
namespace NativeWadReservedPalette
{
 AAORIGINAL_API bool RepairGeneratedMaterial(UMaterial& Material,const FWadReservedPaletteBinding& Binding,
  bool Companion,bool Apply,int32& Changes,FString& Error);
}
namespace
{
 UMaterial* BrokenMaterial(FWadReservedPaletteBinding& B,bool Companion,bool Sprite)
 {
  auto* M=NewObject<UMaterial>();M->SetShadingModel(MSM_Unlit);M->BlendMode=BLEND_Masked;M->OpacityMaskClipValue=.5f;
  B.bSprite=Sprite;B.Color=UTexture2D::CreateTransient(2,2);B.Mask=UTexture2D::CreateTransient(2,2);
  UMaterialExpressionTextureSample* Color=nullptr;
  if(Sprite){Color=NewObject<UMaterialExpressionTextureSample>(M);}
  else {auto* P=NewObject<UMaterialExpressionTextureSampleParameter2D>(M);P->ParameterName=TEXT("SurfaceTexture");Color=P;}
  Color->Texture=B.Color;auto* Mask=NewObject<UMaterialExpressionTextureSample>(M);Mask->Texture=B.Mask;
  auto* Shaded=NewObject<UMaterialExpressionMultiply>(M);Shaded->A.Connect(0,Color);Shaded->ConstB=.35f;
  auto* Clock=NewObject<UMaterialExpressionTime>(M);auto* Strength=NewObject<UMaterialExpressionConstant>(M);Strength->R=Sprite?.35f:.975f;
  auto* RGB=NewObject<UMaterialExpressionCustom>(M);RGB->Description=TEXT("WAD reserved native RGB v1");RGB->Code=NativeWadReservedPalette::RGBCode();RGB->OutputType=CMOT_Float3;
  for(const FName& Name:{FName(TEXT("Shaded")),FName(TEXT("Color")),FName(TEXT("Mask")),FName(TEXT("Clock")),FName(TEXT("Strength"))}){FCustomInput I;I.InputName=Name;RGB->Inputs.Add(I);}
  // Recreate the exact old constructor-default + appended-name bug.
  RGB->Inputs[0].Input.Connect(0,Shaded);RGB->Inputs[1].Input.Connect(0,Color);RGB->Inputs[2].Input.Connect(0,Mask);
  RGB->Inputs[3].Input.Connect(0,Clock);RGB->Inputs[4].Input.Connect(0,Strength);
  auto& E=M->GetExpressionCollection();E.AddExpression(Color);E.AddExpression(Mask);E.AddExpression(Shaded);E.AddExpression(Clock);E.AddExpression(Strength);E.AddExpression(RGB);
  if(!Sprite)
  {
   auto* Base=NewObject<UMaterialExpressionCustom>(M);Base->Description=TEXT("WAD reserved native base v1");Base->Code=TEXT("return Base*(1-Mask.r);");Base->OutputType=CMOT_Float3;
   FCustomInput I;I.InputName=TEXT("Base");I.Input.Connect(0,Color);Base->Inputs.Add(I);I.InputName=TEXT("Mask");I.Input.Connect(0,Mask);Base->Inputs.Add(I);E.AddExpression(Base);
   if(!Companion){M->GetEditorOnlyData()->BaseColor.Connect(0,Base);}
  }
  if(!Companion){M->GetEditorOnlyData()->EmissiveColor.Connect(0,RGB);M->GetEditorOnlyData()->OpacityMask.Connect(4,Color);}
  else
  {
   auto* Alpha=NewObject<UMaterialExpressionCustom>(M);Alpha->Description=TEXT("WAD reserved coverage v1");Alpha->Code=TEXT("return Mask.r;");Alpha->OutputType=CMOT_Float1;
   FCustomInput I;I.InputName=TEXT("Mask");I.Input.Connect(0,Mask);Alpha->Inputs.Add(I);
   auto* Camera=NewObject<UMaterialExpressionCameraVectorWS>(M);auto* Bias=NewObject<UMaterialExpressionMultiply>(M);Bias->A.Connect(0,Camera);Bias->ConstB=.005f;
   E.AddExpression(Alpha);E.AddExpression(Camera);E.AddExpression(Bias);M->GetEditorOnlyData()->OpacityMask.Connect(0,Alpha);M->GetEditorOnlyData()->WorldPositionOffset.Connect(0,Bias);
  }
  return M;
 }
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAReservedGeneratedRepair,"AAOriginal.WAD.Art.ReservedPalette.GeneratedGraphRepair",
 EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAReservedGeneratedRepair::RunTest(const FString& Parameters)
{
 for(bool Sprite:{true,false})for(bool Companion:{false,true})
 {
  FWadReservedPaletteBinding B;auto* M=BrokenMaterial(B,Companion,Sprite);int32 Changes=0;FString Error;
  TestTrue(TEXT("Exact old generated signature is recognized read-only"),NativeWadReservedPalette::RepairGeneratedMaterial(*M,B,Companion,false,Changes,Error));
  const int32 Planned=1+int32(!Sprite)+2*int32(Companion);TestEqual(TEXT("Every broken custom input list and camera bias counted"),Changes,Planned);
  TestTrue(TEXT("Apply repairs only the recognized signature"),NativeWadReservedPalette::RepairGeneratedMaterial(*M,B,Companion,true,Changes,Error));
  for(const auto& Entry:M->GetExpressionCollection().Expressions)
  {
   auto* C=Cast<UMaterialExpressionCustom>(Entry);if(!C){continue;}
   if(C->Description==TEXT("WAD reserved native RGB v1"))
   {TestEqual(TEXT("RGB has exactly five named connected inputs"),C->Inputs.Num(),5);TestEqual(TEXT("Strength is the final connected input"),C->Inputs[4].InputName,FName(TEXT("Strength")));TestNotNull(TEXT("Strength connection preserved"),Cast<UMaterialExpressionConstant>(C->Inputs[4].Input.Expression));}
   if(C->Description==TEXT("WAD reserved native base v1")){TestEqual(TEXT("Base has exactly two inputs"),C->Inputs.Num(),2);}
   if(C->Description==TEXT("WAD reserved coverage v1")){TestEqual(TEXT("Coverage has exactly one input"),C->Inputs.Num(),1);}
  }
  if(Companion){auto* Bias=Cast<UMaterialExpressionMultiply>(M->GetEditorOnlyData()->WorldPositionOffset.Expression);TestNotNull(TEXT("Vertex-supported normalized camera-position direction"),Bias?Cast<UMaterialExpressionNormalize>(Bias->A.Expression):nullptr);}
  TestTrue(TEXT("Second repair is idempotent"),NativeWadReservedPalette::RepairGeneratedMaterial(*M,B,Companion,true,Changes,Error));TestEqual(TEXT("No second writes needed"),Changes,0);
 }
 FWadReservedPaletteBinding B;auto* Artist=BrokenMaterial(B,true,true);
 auto* RGB=Cast<UMaterialExpressionCustom>(Artist->GetExpressionCollection().Expressions[5]);RGB->Code+=TEXT(" // artist change");
 const int32 Before=RGB->Inputs.Num();int32 Changes=0;FString Error;
 TestFalse(TEXT("Modified generated shader is preserved"),NativeWadReservedPalette::RepairGeneratedMaterial(*Artist,B,true,true,Changes,Error));
 TestEqual(TEXT("Refusal does not partially repair inputs"),RGB->Inputs.Num(),Before);
 return true;
}
#endif
