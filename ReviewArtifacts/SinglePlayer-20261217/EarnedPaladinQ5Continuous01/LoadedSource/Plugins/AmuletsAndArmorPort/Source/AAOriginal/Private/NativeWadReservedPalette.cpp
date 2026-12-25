#include "NativeWadReservedPalette.h"
#include "NativeWadArt.h"
#include "NativeWadLevel.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Engine/Texture2D.h"
#include "EngineUtils.h"
#include "Materials/Material.h"
#include "Materials/MaterialInterface.h"
#include "UObject/StrongObjectPtr.h"
#if WITH_EDITOR
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionTextureSample.h"
#endif
namespace
{
 TStrongObjectPtr<UNativeWadReservedPaletteData> Library;
 bool Tried=false;
 UNativeWadReservedPaletteData* LoadLibrary()
 {
  if(!Tried){Tried=true;Library.Reset(LoadObject<UNativeWadReservedPaletteData>(nullptr,UNativeWadReservedPaletteData::ObjectPath,nullptr,LOAD_NoWarn|LOAD_Quiet));}
  return Library.Get();
 }
}
const TCHAR* NativeWadReservedPalette::RGBCode()
{
 // Native RGB approximation of the independent original palette roles. This
 // does not reproduce DAC values, TRANSLUC tables, or consume gameplay RNG.
 return TEXT("float R=round(Mask.g*255),P=round(Mask.b*255); float T=floor(Clock*70/8); "
 "float N=frac(sin((T+P*17+1)*12.9898)*43758.5453); float F=(32+floor(N*32))/63; "
 "float3 C=Color; float3 G=.5+.5*sin(Clock*float3(1.7,1.3,1.1)+float3(0,2,4)); "
 "if(R==1)C=float3(.35+.65*(.5+.5*sin((T+P)*.785398)),0,0); "
 "else if(R==2)C=float3(F,0,0); else if(R==3)C=float3(F,F*.5,0); "
 "else if(R==4)C=float3(F,max(0,F-10.0/63),0); else if(R==5)C=F.xxx; "
 "else if(R==6)C=float3(0,F,0); else if(R==7)C=float3(0,0,F); "
 "else if(R==8||R==9){float S=pow(frac(sin((floor(T/8)+P*17+1)*12.9898)*43758.5453),2)*(1-frac(T/8));C=R==9?S.xxx:float3(S,S,0);} "
 "else if(R==10)C=G; else if(R==11)C=G.z.xxx; else if(R==12)C=float3(G.x,0,G.x); "
 "else if(R==13)C=float3(G.x,0,0); else if(R==14)C=float3(G.z,0,G.x); "
 "else if(R==15)C=float3(0,G.y,0); else if(R==16)C=float3(0,G.y,G.z); else if(R==17)C=float3(0,0,G.z); "
 "return lerp(Shaded,C*Strength,Mask.r);");
}
const FWadReservedPaletteBinding* NativeWadReservedPalette::Binding(UMaterialInterface& Material)
{
 const auto* D=LoadLibrary();const auto* B=D?D->Materials.Find(Material.GetPathName()):nullptr;
 if(!B||!Material.GetMaterial()||Material.GetMaterial()->StateId!=B->MaterialState||B->EncodingVersion!=1||B->ReservedPixels<=0||!B->Color||!B->Mask||!B->Companion){return nullptr;}
 const auto* S=NativeWadArt::GetSource(*B->Color);
 return S&&S->SourceSHA1==B->SourceSHA1&&S->MipSHA1==B->ColorMipSHA1
  &&(S->ColorTable.IsEmpty()?FString():NativeWadArt::SHA1(S->ColorTable))==B->VariantSHA1?B:nullptr;
}
bool NativeWadReservedPalette::IsKnownGraph(UMaterial& M,UTexture2D*& Color)
{
 Color=nullptr;
#if WITH_EDITOR
 auto* C=Cast<UMaterialExpressionCustom>(M.GetEditorOnlyData()->EmissiveColor.Expression);
 if(!C||C->Code!=RGBCode()||C->Description!=TEXT("WAD reserved native RGB v1")||C->Inputs.Num()!=5
  ||C->Inputs[0].InputName!=TEXT("Shaded")||C->Inputs[1].InputName!=TEXT("Color")
  ||C->Inputs[2].InputName!=TEXT("Mask")||C->Inputs[3].InputName!=TEXT("Clock")||C->Inputs[4].InputName!=TEXT("Strength")){return false;}
 auto* S=Cast<UMaterialExpressionTextureSample>(C->Inputs[1].Input.Expression);
 auto* Mask=Cast<UMaterialExpressionTextureSample>(C->Inputs[2].Input.Expression);
 if(!S||!Mask||S==Mask||!Mask->Texture||M.GetEditorOnlyData()->WorldPositionOffset.Expression
  ||M.GetEditorOnlyData()->PixelDepthOffset.Expression){return false;}
 // Mask and color always use the same UV and explicit authored-mip decision.
 if(S->Coordinates.Expression!=Mask->Coordinates.Expression||S->Coordinates.OutputIndex!=Mask->Coordinates.OutputIndex
  ||S->MipValueMode!=Mask->MipValueMode||S->MipValue.Expression!=Mask->MipValue.Expression){return false;}
 int32 Samples=0;for(const auto& E:M.GetExpressionCollection().Expressions){if(auto* T=Cast<UMaterialExpressionTextureSample>(E)){if(T!=S&&T!=Mask){return false;}++Samples;}}
 if(Samples!=2||Mask->Texture->SRGB||!Mask->Texture->GetPathName().StartsWith(TEXT("/Game/WadWorldArt/ReservedPalette/T_"))){return false;}
 Color=Cast<UTexture2D>(S->Texture);return Color!=nullptr;
#else
 return false;
#endif
}
bool UNativeWadReservedPaletteWorld::IsTickable() const
{return !IsTemplate()&&GetWorld()&&GetWorld()->IsGameWorld();}
TStatId UNativeWadReservedPaletteWorld::GetStatId() const
{RETURN_QUICK_DECLARE_CYCLE_STAT(UNativeWadReservedPaletteWorld,STATGROUP_Tickables);}
void UNativeWadReservedPaletteWorld::Deinitialize()
{for(const auto& P:Companions){if(IsValid(P.Value)){P.Value->DestroyComponent();}}Companions.Empty();Data=nullptr;Super::Deinitialize();}
void UNativeWadReservedPaletteWorld::Tick(float DeltaTime)
{
 bool Active=false;for(TActorIterator<ANativeWadLevel> L(GetWorld());L;++L){Active=L->IsSourceLightFeedbackEnabled();break;}
 if(!Active){for(const auto& P:Companions){if(IsValid(P.Value)){P.Value->DestroyComponent();}}Companions.Empty();return;}
 if(!bTriedLoad){bTriedLoad=true;Data=LoadLibrary();}if(!Data){return;}
 const double Now=GetWorld()->GetTimeSeconds();
 if(Now>=NextScan)
 {
  NextScan=Now+.25;
  for(TActorIterator<AActor> Actor(GetWorld());Actor;++Actor)
  {
   TInlineComponentArray<UStaticMeshComponent*> Meshes(*Actor);
   for(auto* Mesh:Meshes)
   {
    if(!Mesh||Mesh->ComponentHasTag(TEXT("WadReservedCompanion"))||!Mesh->GetStaticMesh()||Companions.Contains(Mesh)){continue;}
    bool Affected=false;for(int32 Slot=0;Slot<Mesh->GetNumMaterials();++Slot){auto* M=Mesh->GetMaterial(Slot);Affected|=M&&NativeWadReservedPalette::Binding(*M);}
    if(!Affected|| (Mesh->bRenderCustomDepth&&(Mesh->CustomDepthStencilValue<32||Mesh->CustomDepthStencilValue>95))){continue;}
    auto* C=NewObject<UStaticMeshComponent>(*Actor,NAME_None,RF_Transient);
    C->ComponentTags.Add(TEXT("WadReservedCompanion"));C->SetMobility(EComponentMobility::Movable);
    C->SetupAttachment(Mesh);C->SetStaticMesh(Mesh->GetStaticMesh());C->SetRelativeTransform(FTransform::Identity);
    C->SetCollisionEnabled(ECollisionEnabled::NoCollision);C->SetGenerateOverlapEvents(false);C->SetCanEverAffectNavigation(false);
    C->SetRenderInMainPass(false);C->SetRenderInDepthPass(false);C->SetCastShadow(false);
    C->SetAffectDistanceFieldLighting(false);C->SetAffectDynamicIndirectLighting(false);C->SetVisibleInRayTracing(false);C->bVisibleInReflectionCaptures=false;
    C->SetRenderCustomDepth(true);C->SetCustomDepthStencilValue(95);C->SetCustomDepthStencilWriteMask(ERendererStencilMask::ERSM_Default);
    C->RegisterComponent();Companions.Add(Mesh,C);
   }
  }
 }
 for(auto It=Companions.CreateIterator();It;++It)
 {
  auto* P=It.Key().Get();auto* C=It.Value().Get();
  if(!IsValid(P)||!IsValid(C)||!P->GetStaticMesh())
  {if(IsValid(C)){C->DestroyComponent();}It.RemoveCurrent();continue;}
  C->SetStaticMesh(P->GetStaticMesh());bool Any=false;
  for(int32 Slot=0;Slot<P->GetNumMaterials();++Slot)
  {
   auto* M=P->GetMaterial(Slot);const auto* B=M?NativeWadReservedPalette::Binding(*M):nullptr;
   C->SetMaterial(Slot,B?B->Companion.Get():Data->EmptyCompanion.Get());Any|=B!=nullptr;
  }
  C->SetVisibility(P->IsVisible()&&Any);C->SetHiddenInGame(P->bHiddenInGame);
  // Relative attachment follows billboarding, moving floors/ceilings and UV CPD
  // without CPU camera-facing transforms or a second source animation clock.
  const auto& Values=P->GetCustomPrimitiveData().Data;
  if(C->GetCustomPrimitiveData().Data!=Values){C->ResetCustomPrimitiveData();for(int32 I=0;I<Values.Num();++I){C->SetCustomPrimitiveDataFloat(I,Values[I]);}}
 }
}
#if WITH_EDITOR
void NativeWadReservedPalette::InstallCache(UNativeWadReservedPaletteData& D){Library.Reset(&D);Tried=true;}
#endif
