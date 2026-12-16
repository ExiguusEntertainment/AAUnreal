#include "NativeWadSpriteLighting.h"
#include "NativeWadLevel.h"
#include "NativeWadScenerySource.h"
#include "Components/PrimitiveComponent.h"
#include "EngineUtils.h"
#include "NativeWadScenery.h"
#include "NativeWadEncounter.h"
#include "NativeWadMapHazard.h"
#include "UObject/StrongObjectPtr.h"
namespace
{
 struct FSectorCache { TWeakObjectPtr<ANativeWadLevel> Level;FVector2D Local=FVector2D(DBL_MAX,DBL_MAX);int32 Sector=INDEX_NONE; };
 TMap<TWeakObjectPtr<UPrimitiveComponent>,FSectorCache> Cache;
 TStrongObjectPtr<UNativeWadSpriteLightingData> Metadata;
 bool MetadataLoadAttempted=false;
}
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
bool NativeWadSpriteLighting::Apply(UPrimitiveComponent& Primitive,const ANativeWadLevel& Level,const FVector& Position,uint16 Flags,int32 AuthoredSector)
{
 const auto& Before=Primitive.GetCustomPrimitiveData().Data;
 if(!Level.IsSourceLightFeedbackEnabled())
 { if(Before.IsValidIndex(EnableIndex)&&Before[EnableIndex]!=0){Primitive.SetCustomPrimitiveDataFloat(EnableIndex,0);}return false; }
 const FVector2D Local(Level.GetActorTransform().InverseTransformPosition(Position));
 auto& Entry=Cache.FindOrAdd(&Primitive);
 if(Entry.Level.Get()!=&Level||Entry.Local!=Local)
 {
  Entry.Level=const_cast<ANativeWadLevel*>(&Level);Entry.Local=Local;Entry.Sector=Level.FindWadSector(FVector2D(Position));
  if(Entry.Sector==INDEX_NONE) { Entry.Sector=AuthoredSector; }
 }
 const int32 Light=Level.GetSectorLightLevel(Entry.Sector);
 if(Light==INDEX_NONE&&!(Flags&NoShading)) { if(Before.IsValidIndex(EnableIndex)&&Before[EnableIndex]!=0){Primitive.SetCustomPrimitiveDataFloat(EnableIndex,0);}return false; }
 const float Value=Emission(Light,Flags);
 if(!Before.IsValidIndex(EmissionIndex)||Before[EmissionIndex]!=Value){Primitive.SetCustomPrimitiveDataFloat(EmissionIndex,Value);}
 const auto& Current=Primitive.GetCustomPrimitiveData().Data;
 if(!Current.IsValidIndex(EnableIndex)||Current[EnableIndex]!=1){Primitive.SetCustomPrimitiveDataFloat(EnableIndex,1);}
 static double NextCleanup=0;const double Now=FPlatformTime::Seconds();if(Now>=NextCleanup){NextCleanup=Now+1.0;for(auto It=Cache.CreateIterator();It;++It){if(!It.Key().IsValid()||!It.Value().Level.IsValid()){It.RemoveCurrent();}}}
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
 return false;
}

#if WITH_EDITOR
void NativeWadSpriteLighting::InstallMetadataCache(UNativeWadSpriteLightingData& Data)
{ Metadata.Reset(&Data);MetadataLoadAttempted=true; }
#endif
