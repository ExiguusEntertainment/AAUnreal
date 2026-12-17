#include "NativeWadSpriteLighting.h"
#include "NativeWadLevel.h"
#include "NativeWadScenerySource.h"
#include "Components/PrimitiveComponent.h"
#include "EngineUtils.h"
#include "NativeWadScenery.h"
#include "NativeWadEncounter.h"
#include "NativeWadMapHazard.h"
#include "UObject/StrongObjectPtr.h"
#include "Materials/Material.h"
#include "Materials/MaterialInterface.h"
namespace
{
 struct FSectorCache
 {
  TWeakObjectPtr<ANativeWadLevel> Level;FVector2D Local=FVector2D(DBL_MAX,DBL_MAX);int32 Sector=INDEX_NONE;
  bool Owned=false,PriorDepth=false,Unsupported=false,Warned=false;
  int32 PriorStencil=0,WrittenStencil=0;
  ERendererStencilMask PriorMask=ERendererStencilMask::ERSM_Default;
  float PriorEmission=0,PriorEnable=0;
 };
 bool RendererMatches(const UPrimitiveComponent& P,const FSectorCache& C)
 {return P.bRenderCustomDepth&&P.CustomDepthStencilValue==C.WrittenStencil&&P.CustomDepthStencilWriteMask==ERendererStencilMask::ERSM_Default;}
 void Restore(UPrimitiveComponent& P,FSectorCache& C)
 {
  if(!C.Owned){return;}
  if(RendererMatches(P,C))
  {P.SetRenderCustomDepth(C.PriorDepth);P.SetCustomDepthStencilValue(C.PriorStencil);P.SetCustomDepthStencilWriteMask(C.PriorMask);}
  // Restore only values still owned by this pipeline. CPD0..4 and unrelated
  // renderer edits made while active are never overwritten.
  const auto Data=P.GetCustomPrimitiveData().Data;
  if(Data.IsValidIndex(NativeWadSpriteLighting::EmissionIndex)&&Data[NativeWadSpriteLighting::EmissionIndex]==0.35f){P.SetCustomPrimitiveDataFloat(NativeWadSpriteLighting::EmissionIndex,C.PriorEmission);}
  if(Data.IsValidIndex(NativeWadSpriteLighting::EnableIndex)&&Data[NativeWadSpriteLighting::EnableIndex]==1){P.SetCustomPrimitiveDataFloat(NativeWadSpriteLighting::EnableIndex,C.PriorEnable);}
  C.Owned=false;
 }
 void Unsupported(UPrimitiveComponent& P,FSectorCache& C,const TCHAR* Reason=TEXT("existing custom-depth owner"))
 {
  C.Unsupported=true;
  static int32 Warnings=0;
  if(!C.Warned&&Warnings<16)
  {C.Warned=true;++Warnings;UE_LOG(LogTemp,Warning,TEXT("World sprite shading preserves %s on %s (stencil %d); per-view shading is unsupported for this primitive."),Reason,*P.GetPathName(),P.CustomDepthStencilValue);}
 }
 struct FMaterialCompatibility { FGuid State;bool Supported=false; };
 TMap<TWeakObjectPtr<UMaterial>,FMaterialCompatibility> MaterialCompatibility;
 bool OwnedMaterials(const UPrimitiveComponent& Primitive)
 {
  if(Primitive.GetNumMaterials()==0){return false;}
  for(int32 Slot=0;Slot<Primitive.GetNumMaterials();++Slot)
  {
   auto* Interface=Primitive.GetMaterial(Slot);auto* Material=Interface?Interface->GetMaterial():nullptr;
   if(!Material||Interface->GetShadingModels()!=FMaterialShadingModelField(MSM_Unlit)){return false;}
   auto* Existing=MaterialCompatibility.Find(Material);
   if(!Existing||Existing->State!=Material->StateId)
   {
    FMaterialCompatibility Value;Value.State=Material->StateId;
    TArray<FMaterialParameterInfo> Parameters;TArray<FGuid> Ids;Material->GetAllScalarParameterInfo(Parameters,Ids);
    bool Emission=false,Enable=false;
    for(const auto& P:Parameters){Emission|=P.Name==TEXT("WadSpriteSectorEmission");Enable|=P.Name==TEXT("WadSpriteSectorEnabled");}
    Value.Supported=Emission&&Enable;MaterialCompatibility.Add(Material,Value);Existing=MaterialCompatibility.Find(Material);
   }
   if(!Existing->Supported){return false;}
  }
  return true;
 }
 TMap<TWeakObjectPtr<UPrimitiveComponent>,FSectorCache> Cache;
 TStrongObjectPtr<UNativeWadSpriteLightingData> Metadata;
 bool MetadataLoadAttempted=false;
}
int32 NativeWadSpriteLighting::ShadeStencil(int32 Light,uint16 Flags)
{return ShadeStencilMin+((Flags&NoShading)?63:(FMath::Clamp(Light,0,255)>>2));}
int32 NativeWadSpriteLighting::DecodeShadeStencil(int32 Stencil)
{return Stencil>=ShadeStencilMin&&Stencil<=ShadeStencilMax?Stencil-ShadeStencilMin:INDEX_NONE;}
int32 NativeWadSpriteLighting::UnsupportedDepthOwners(const UWorld* World)
{int32 Count=0;for(const auto& Entry:Cache){if(Entry.Key.IsValid()&&Entry.Key->GetWorld()==World&&Entry.Value.Unsupported){++Count;}}return Count;}
float NativeWadSpriteLighting::Emission(int32 Light,uint16 ObjectAttributes)
{
 // 3D_VIEW.C3960 selects sector lighting or255 for OBJECT_ATTR_NO_SHADING;
 // its draw path4068 quantizes to63 shade steps with light>>2.
 const int32 Shade=(ObjectAttributes&NoShading)?63:(FMath::Clamp(Light,0,255)>>2);
 return 0.35f*Shade/63.0f;
}
uint16 NativeWadSpriteLighting::Attributes(int32 Type)
{
 if(Type<=0||Type>MAX_uint16) { return 0; }
 if(!MetadataLoadAttempted)
 {
  MetadataLoadAttempted=true;
  Metadata.Reset(LoadObject<UNativeWadSpriteLightingData>(nullptr,UNativeWadSpriteLightingData::ObjectPath,nullptr,LOAD_NoWarn|LOAD_Quiet));
  if(!Metadata.IsValid()){UE_LOG(LogTemp,Warning,TEXT("World sprite source flags are unavailable; no repeated asset loads will be attempted in this process."));}
 }
 if(const auto* D=Metadata.Get())
 {
  if(const int32* Flags=D->ObjectAttributes.Find(Type)) { return uint16(*Flags); }
  // OBJECT's packed color bits share the low12-bit object resource; retain
  // the full caller identity and resolve only that resource's object flags.
  if(const int32* Flags=D->ObjectAttributes.Find(Type&0x0fff)) { return uint16(*Flags); }
 }
 return 0;
}
const FWadSourceObjectDescriptor* NativeWadObjectMetadata::Find(int32 Type)
{
 if(Type<=0||Type>MAX_uint16){return nullptr;}
 // Reuse the same strong once-loaded cache; marker/physics queries also work
 // in legacy lighting mode and never trigger one package load per actor tick.
 NativeWadSpriteLighting::Attributes(Type);
 if(const auto* Data=Metadata.Get();Data&&Data->ObjectDescriptorVersion==1)
 {
  if(const auto* Entry=Data->ObjectDescriptors.Find(Type)){return Entry;}
  return Data->ObjectDescriptors.Find(Type&0x0fff);
 }
 return nullptr;
}
const FWadSourceObjectDescriptor* NativeWadObjectMetadata::FindDeath(int32 Type)
{
 const auto* Descriptor=Find(Type);
 return Descriptor&&Metadata.IsValid()&&Metadata->DeathDescriptorVersion==1?Descriptor:nullptr;
}
bool NativeWadSpriteLighting::Apply(UPrimitiveComponent& Primitive,const ANativeWadLevel& Level,const FVector& Position,uint16 Flags,int32 AuthoredSector)
{
 const auto& Before=Primitive.GetCustomPrimitiveData().Data;
 if(!Level.IsSourceLightFeedbackEnabled())
 {if(auto* Previous=Cache.Find(&Primitive)){Restore(Primitive,*Previous);}return false;}
 if(!OwnedMaterials(Primitive))
 {auto& Existing=Cache.FindOrAdd(&Primitive);Existing.Level=const_cast<ANativeWadLevel*>(&Level);Restore(Primitive,Existing);Unsupported(Primitive,Existing,TEXT("an artist or non-source material override"));return false;}
 const FVector2D Local(Level.GetActorTransform().InverseTransformPosition(Position));
 auto& Entry=Cache.FindOrAdd(&Primitive);
 if(Entry.Level.Get()!=&Level||Entry.Local!=Local)
 {
  Entry.Level=const_cast<ANativeWadLevel*>(&Level);Entry.Local=Local;Entry.Sector=Level.FindWadSector(FVector2D(Position));
  if(Entry.Sector==INDEX_NONE) { Entry.Sector=AuthoredSector; }
 }
 if(Entry.Owned&&!RendererMatches(Primitive,Entry))
 {Restore(Primitive,Entry);Unsupported(Primitive,Entry);return false;}
 if(!Entry.Owned&&Primitive.bRenderCustomDepth)
 {Unsupported(Primitive,Entry);return false;}
 const int32 Light=Level.GetSectorLightLevel(Entry.Sector);
 if(Light==INDEX_NONE&&!(Flags&NoShading)) {Restore(Primitive,Entry);return false;}
 if(!Entry.Owned)
 {
  Entry.PriorDepth=Primitive.bRenderCustomDepth;Entry.PriorStencil=Primitive.CustomDepthStencilValue;Entry.PriorMask=Primitive.CustomDepthStencilWriteMask;
  Entry.PriorEmission=Before.IsValidIndex(EmissionIndex)?Before[EmissionIndex]:0;Entry.PriorEnable=Before.IsValidIndex(EnableIndex)?Before[EnableIndex]:0;
  Entry.Owned=true;Entry.Unsupported=false;
 }
 // Keep the original texture color available to every camera. Source shade,
 // distance and private Night Vision belong to the per-view postprocess.
 const float Value=0.35f;
 if(!Before.IsValidIndex(EmissionIndex)||Before[EmissionIndex]!=Value){Primitive.SetCustomPrimitiveDataFloat(EmissionIndex,Value);}
 const auto& Current=Primitive.GetCustomPrimitiveData().Data;
 if(!Current.IsValidIndex(EnableIndex)||Current[EnableIndex]!=1){Primitive.SetCustomPrimitiveDataFloat(EnableIndex,1);}
 Entry.WrittenStencil=ShadeStencil(Light,Flags);
 if(!Primitive.bRenderCustomDepth){Primitive.SetRenderCustomDepth(true);}
 if(Primitive.CustomDepthStencilWriteMask!=ERendererStencilMask::ERSM_Default){Primitive.SetCustomDepthStencilWriteMask(ERendererStencilMask::ERSM_Default);}
 if(Primitive.CustomDepthStencilValue!=Entry.WrittenStencil){Primitive.SetCustomDepthStencilValue(Entry.WrittenStencil);}
 static double NextCleanup=0;const double Now=FPlatformTime::Seconds();if(Now>=NextCleanup){NextCleanup=Now+1.0;for(auto It=Cache.CreateIterator();It;++It){if(!It.Key().IsValid()||!It.Value().Level.IsValid()){if(It.Key().IsValid()){Restore(*It.Key().Get(),It.Value());}It.RemoveCurrent();}}for(auto It=MaterialCompatibility.CreateIterator();It;++It){if(!It.Key().IsValid()){It.RemoveCurrent();}}}
 return true;
}
bool NativeWadSpriteLighting::Apply(UPrimitiveComponent& Primitive,int32 Type,TOptional<uint16> Explicit,int32 AuthoredSector)
{
 for(TActorIterator<ANativeWadLevel> It(Primitive.GetWorld());It;++It)
 {
  const FVector Position=Primitive.GetOwner()?Primitive.GetOwner()->GetActorLocation():Primitive.GetComponentLocation();
  // Legacy maps do not need cooked source-object metadata. This gate must run
  // before Attributes(): missing optional assets must never load every frame.
  if(!It->IsSourceLightFeedbackEnabled()){return Apply(Primitive,**It,Position,0,AuthoredSector);}
  return Apply(Primitive,**It,Position,Explicit.IsSet()?Explicit.GetValue():Attributes(Type),AuthoredSector);
 }
 if(auto* Previous=Cache.Find(&Primitive)){Restore(Primitive,*Previous);}
 return false;
}

#if WITH_EDITOR
void NativeWadSpriteLighting::InstallMetadataCache(UNativeWadSpriteLightingData& Data)
{ Metadata.Reset(&Data);MetadataLoadAttempted=true; }
#endif
