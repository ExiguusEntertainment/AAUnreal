#include "NativeWadSpriteLighting.h"
#include "NativeWadCorpseMetadata.h"
#include "NativeWadReservedPalette.h"
#if WITH_EDITOR
#include "NativeWadLevel.h"
#include "NativeWadScenery.h"
#include "NativeWadEncounter.h"
#include "NativeWadLightRules.h"
#include "NativeWadScenerySource.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionTextureSample.h"
#include "Materials/MaterialExpressionMultiply.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionLinearInterpolate.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetRegistry/AssetData.h"
#include "AssetCompilingManager.h"
#include "Dom/JsonObject.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Misc/SecureHash.h"
#include "Serialization/JsonSerializer.h"
#include "UObject/SavePackage.h"
#include "UObject/UnrealType.h"
namespace
{
 const FName EmissionName(TEXT("WadSpriteSectorEmission")),EnableName(TEXT("WadSpriteSectorEnabled"));
 bool Save(UObject& Asset,bool Map=false)
 {auto* P=Asset.GetOutermost();FSavePackageArgs A;A.TopLevelFlags=RF_Public|RF_Standalone;const FString File=FPackageName::LongPackageNameToFilename(P->GetName(),Map?FPackageName::GetMapPackageExtension():FPackageName::GetAssetPackageExtension());return IFileManager::Get().MakeDirectory(*FPaths::GetPath(File),true)&&UPackage::SavePackage(P,&Asset,*File,A);}
 bool Write(TSharedRef<FJsonObject> Report,const FString& Path)
 {FString Text;if(!FJsonSerializer::Serialize(Report,TJsonWriterFactory<>::Create(&Text))){return false;}return IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path),true)&&FFileHelper::SaveStringToFile(Text,*Path);}
 bool LoadFlags(UNativeWadSpriteLightingData& Data,FString& Error)
 {
  const FString Root=FPaths::ProjectDir()/TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Resources/ArtFinal/OBJS");
  FString List;if(!FFileHelper::LoadFileToString(List,*(Root/TEXT("OBJS.FL")))){Error=TEXT("Missing original OBJS.FL");return false;}
  TMap<int32,int32> Flags;TMap<int32,FWadSourceObjectDescriptor> Descriptors;TArray<FString> Lines;List.ParseIntoArrayLines(Lines);
  for(const FString& Row:Lines)
  {
   TArray<FString> Words;Row.ParseIntoArrayWS(Words);
   if(Words.Num()<2||!Words[1].IsNumeric()||!FPaths::GetExtension(Words[0]).Equals(TEXT("res"),ESearchCase::IgnoreCase)){continue;}
   const FString Path=Words[0].Replace(TEXT("\\"),TEXT("/"));const FString Resource=FPaths::GetPath(Path).ToUpper();
   const FString Name=Resource==TEXT("DEAD01")?TEXT("DEAD"):FPaths::GetBaseFilename(Path).ToUpper();
   TArray<FString> Values;FString Text;
   if(!FFileHelper::LoadFileToString(Text,*(Root/Resource/(Name+TEXT(".INF"))))) { Error=FString::Printf(TEXT("Missing original object header: %s/%s.INF"),*Resource,*Name);return false; }
   Text.ParseIntoArrayLines(Values);TArray<int32> Header;
   for(const FString& Line:Values)
   {FString Value=Line.Left(Line.Find(TEXT(";"))==INDEX_NONE?Line.Len():Line.Find(TEXT(";"))).TrimStartAndEnd();if(Value.IsEmpty()){continue;}if(!Value.IsNumeric()){break;}Header.Add(FCString::Atoi(*Value));if(Header.Num()==8){break;}}
   if(Header.Num()!=8||Header[1]<0||Header[1]>MAX_uint16||Header[2]<0||Header[2]>MAX_uint16||Header[7]<0||Header[7]>MAX_uint16){Error=TEXT("Malformed original object header: ")+Resource;return false;}
   const int32 Type=FCString::Atoi(*Words[1]);if(Flags.Contains(Type)&&Flags[Type]!=Header[2]){Error=TEXT("Conflicting original object flags");return false;}Flags.Add(Type,Header[2]);
   FWadSourceObjectDescriptor Descriptor;Descriptor.Radius=Header[1];Descriptor.Attributes=uint16(Header[2]);Descriptor.MoveAttributes=uint16(Header[7]);
   Descriptor.HeaderPath=TEXT("OBJS/")+Resource+TEXT("/")+Name+TEXT(".INF");
   FString FrameList;
   if(!FFileHelper::LoadFileToString(FrameList,*(Root/Resource/(Name+TEXT(".FL"))))||!NativeWadCorpseMetadata::Populate(Type,Text,FrameList,Descriptor,Error)){return false;}
   TArray<uint8> OriginalHeader;if(!FFileHelper::LoadFileToArray(OriginalHeader,*(Root/Resource/(Name+TEXT(".INF"))))){Error=TEXT("Cannot hash original object header");return false;}
   FSHAHash HeaderHash;FSHA1::HashBuffer(OriginalHeader.GetData(),OriginalHeader.Num(),HeaderHash.Hash);Descriptor.HeaderSha1=HeaderHash.ToString();
   if(const auto* Existing=Descriptors.Find(Type);Existing&&(Existing->Radius!=Descriptor.Radius||Existing->Attributes!=Descriptor.Attributes||Existing->MoveAttributes!=Descriptor.MoveAttributes||Existing->HeaderSha1!=Descriptor.HeaderSha1))
   {Error=TEXT("Conflicting original object descriptor");return false;}
   Descriptors.Add(Type,Descriptor);
  }
  if(Flags.IsEmpty()){Error=TEXT("No original object header flags resolved");return false;}
  FTCHARToUTF8 Bytes(*List);FSHAHash Hash;FSHA1::HashBuffer(Bytes.Get(),Bytes.Length(),Hash.Hash);
  Data.Modify();Data.ObjectAttributes=MoveTemp(Flags);Data.ObjectDescriptorVersion=1;Data.DeathDescriptorVersion=1;Data.ObjectDescriptors=MoveTemp(Descriptors);Data.ObjectListSha1=Hash.ToString();Data.MarkPackageDirty();return true;
 }
}
bool NativeWadSpriteLighting::RefreshObjectMetadata(const FString& Path,bool Apply,FOutputDevice& Output)
{
 auto* Expected=NewObject<UNativeWadSpriteLightingData>();FString Error;
 if(!LoadFlags(*Expected,Error)){Output.Log(*Error);return false;}
 auto* Data=LoadObject<UNativeWadSpriteLightingData>(nullptr,UNativeWadSpriteLightingData::ObjectPath);
 if(!Data){Output.Log(TEXT("Existing shared object metadata asset is required"));return false;}
 const bool AttributesUnchanged=Data->ObjectAttributes.OrderIndependentCompareEqual(Expected->ObjectAttributes);
 if(!AttributesUnchanged){Output.Log(TEXT("Original attribute table differs; no automatic overwrite"));return false;}
 if(Apply)
 {
  Data->Modify();Data->ObjectDescriptorVersion=1;Data->DeathDescriptorVersion=1;Data->ObjectDescriptors=Expected->ObjectDescriptors;
  Data->MarkPackageDirty();if(!Save(*Data)){return false;}InstallMetadataCache(*Data);
 }
 bool Exact=Data->ObjectDescriptorVersion==1&&Data->DeathDescriptorVersion==1&&Data->ObjectDescriptors.Num()==Expected->ObjectDescriptors.Num();
 for(const auto& Pair:Expected->ObjectDescriptors)
 {
  const auto* Value=Data->ObjectDescriptors.Find(Pair.Key);const auto& Want=Pair.Value;
  Exact&=Value&&Value->Radius==Want.Radius&&Value->Attributes==Want.Attributes&&Value->MoveAttributes==Want.MoveAttributes&&Value->HeaderPath==Want.HeaderPath&&Value->HeaderSha1==Want.HeaderSha1;
  Exact&=Value&&Value->bHasDeathFrames==Want.bHasDeathFrames&&Value->DeathFinalAttributes==Want.DeathFinalAttributes&&Value->FrameListSha1==Want.FrameListSha1&&Value->DeathPictureAttributes.OrderIndependentCompareEqual(Want.DeathPictureAttributes);
 }
 auto Report=MakeShared<FJsonObject>();Report->SetBoolField(TEXT("passed"),Exact);Report->SetBoolField(TEXT("applied"),Apply);
 Report->SetNumberField(TEXT("death_descriptor_version"),Data->DeathDescriptorVersion);Report->SetNumberField(TEXT("source_object_descriptors"),Expected->ObjectDescriptors.Num());Report->SetBoolField(TEXT("original_attributes_unchanged"),AttributesUnchanged);
 Report->SetBoolField(TEXT("no_maps_materials_or_geometry_saved"),true);Report->SetStringField(TEXT("scope"),TEXT("Only original radius/attribute/movement/header descriptors in the existing shared metadata asset; source flags are preserved. Reopen in a fresh process and Verify."));
 return Write(Report,Path)&&Exact;
}
bool NativeWadSpriteLighting::UpgradeMaterial(UMaterial& Material,FString& Reason,bool& Changed)
{
 Changed=false;
 auto* Emission=Material.GetEditorOnlyData()->EmissiveColor.Expression;UTexture2D* ReservedColor=nullptr;
 if(NativeWadReservedPalette::IsKnownGraph(Material,ReservedColor)){Emission=CastChecked<UMaterialExpressionCustom>(Emission)->Inputs[0].Input.Expression;}
 auto* Multiply=Cast<UMaterialExpressionMultiply>(Emission);
 auto* Sample=Multiply?Cast<UMaterialExpressionTextureSample>(Multiply->A.Expression):nullptr;
 if(!Multiply||!Sample||Material.GetShadingModels()!=FMaterialShadingModelField(MSM_Unlit)||Material.BlendMode!=BLEND_Masked
   ||Material.GetEditorOnlyData()->OpacityMask.Expression!=Sample||Material.GetEditorOnlyData()->OpacityMask.OutputIndex!=4)
 {Reason=TEXT("Artist override or noncanonical material preserved");return false;}
 if(auto* Lerp=Cast<UMaterialExpressionLinearInterpolate>(Multiply->B.Expression))
 {
  auto* Value=Cast<UMaterialExpressionScalarParameter>(Lerp->B.Expression);auto* Enable=Cast<UMaterialExpressionScalarParameter>(Lerp->Alpha.Expression);
  if(Value&&Enable&&Value->ParameterName==EmissionName&&Enable->ParameterName==EnableName&&Value->bUseCustomPrimitiveData&&Enable->bUseCustomPrimitiveData
    &&Value->PrimitiveDataIndex==EmissionIndex&&Enable->PrimitiveDataIndex==EnableIndex&&Lerp->ConstA==0.35f&&!Lerp->A.Expression)
  {Reason=TEXT("Already upgraded");return true;}
 }
 if(Multiply->B.Expression||Multiply->ConstB!=0.35f){Reason=TEXT("Artist emission override preserved");return false;}
 for(const auto& Expression:Material.GetExpressionCollection().Expressions)
 {
  if(const auto* Scalar=Cast<UMaterialExpressionScalarParameter>(Expression);Scalar&&Scalar->bUseCustomPrimitiveData
    &&Scalar->PrimitiveDataIndex>=EmissionIndex&&Scalar->PrimitiveDataIndex<=EnableIndex)
  {Reason=TEXT("Artist scalar primitive-data reservation preserved");return false;}
  if(const auto* Vector=Cast<UMaterialExpressionVectorParameter>(Expression);Vector&&Vector->bUseCustomPrimitiveData
    &&Vector->PrimitiveDataIndex<=EnableIndex&&Vector->PrimitiveDataIndex+3>=EmissionIndex)
  {Reason=TEXT("Artist vector primitive-data reservation preserved");return false;}
  if(const auto* Custom=Cast<UMaterialExpressionCustom>(Expression);Custom&&Custom->Code.Contains(TEXT("CustomPrimitiveData")))
  {Reason=TEXT("Artist raw primitive-data graph preserved");return false;}
 }

 // Keep the original sample, palette, alpha, mip policy and all graph outputs.
 Material.Modify();auto* Value=NewObject<UMaterialExpressionScalarParameter>(&Material);Value->ParameterName=EmissionName;Value->DefaultValue=0.35f;Value->bUseCustomPrimitiveData=true;Value->PrimitiveDataIndex=EmissionIndex;
 auto* Enable=NewObject<UMaterialExpressionScalarParameter>(&Material);Enable->ParameterName=EnableName;Enable->DefaultValue=0;Enable->bUseCustomPrimitiveData=true;Enable->PrimitiveDataIndex=EnableIndex;
 auto* Lerp=NewObject<UMaterialExpressionLinearInterpolate>(&Material);Lerp->ConstA=0.35f;Lerp->B.Connect(0,Value);Lerp->Alpha.Connect(0,Enable);
 auto& Expressions=Material.GetExpressionCollection();Expressions.AddExpression(Value);Expressions.AddExpression(Enable);Expressions.AddExpression(Lerp);Multiply->B.Connect(0,Lerp);
 Material.MarkPackageDirty();Material.PostEditChange();Changed=true;Reason=TEXT("Upgraded only world sprite emission control");return true;
}
bool NativeWadSpriteLighting::Refresh(const FString& Package,const FString& OutputPath,FOutputDevice& Output)
{
 if(!Package.StartsWith(TEXT("/Game/"))||!FPackageName::DoesPackageExist(Package)){return false;}
 auto* World=LoadObject<UWorld>(nullptr,*(Package+TEXT(".")+FPackageName::GetShortName(Package)));
 if(!World||(World->WorldType!=EWorldType::Editor&&World->WorldType!=EWorldType::Inactive)){return false;}
 TSet<UMaterial*> Materials;TSet<FString> Folders;Folders.Add(Package+TEXT("_Assets/Things"));Folders.Add(TEXT("/Game/WadInterface/Inventory/Things"));
 for(TActorIterator<AActor> It(World);It;++It)
 {
  if(!Cast<ANativeWadScenery>(*It)&&!Cast<ANativeWadGuardian>(*It)&&!Cast<ANativeWadPickup>(*It)){continue;}
  TInlineComponentArray<UStaticMeshComponent*> Meshes(*It);
  for(auto* Mesh:Meshes)
  {
   const auto& Default=Mesh->GetDefaultCustomPrimitiveData().Data;
   if((Default.IsValidIndex(EmissionIndex)&&Default[EmissionIndex]!=0)||(Default.IsValidIndex(EnableIndex)&&Default[EnableIndex]!=0))
   {Output.Log(TEXT("Sprite CPD indices already contain authored values; no writes performed."));return false;}
   for(int32 I=0;I<Mesh->GetNumMaterials();++I){if(auto* M=Mesh->GetMaterial(I)){Materials.Add(M->GetMaterial());const FString Folder=FPaths::GetPath(M->GetMaterial()->GetOutermost()->GetName());if(Folder.Contains(TEXT("_Assets/Things"))){Folders.Add(Folder);}}}
  }
 }
 auto& Registry=FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
 for(const FString& Folder:Folders)
 {
  TArray<FAssetData> Assets;Registry.GetAssetsByPath(*Folder,Assets,true);
  for(const auto& Asset:Assets){if(auto* M=Cast<UMaterial>(Asset.GetAsset())){Materials.Add(M);}}
 }
 // Validate the source flags before any material writes.
 auto* Data=LoadObject<UNativeWadSpriteLightingData>(nullptr,UNativeWadSpriteLightingData::ObjectPath,nullptr,LOAD_NoWarn|LOAD_Quiet);
 if(!Data){auto* P=CreatePackage(TEXT("/Game/WadInterface/Metadata/WorldSpriteLighting"));Data=NewObject<UNativeWadSpriteLightingData>(P,TEXT("WorldSpriteLighting"),RF_Public|RF_Standalone);FAssetRegistryModule::AssetCreated(Data);}
 FString Error;if(!LoadFlags(*Data,Error)){Output.Log(*Error);return false;}
 TArray<TSharedPtr<FJsonValue>> Rows;int32 Upgraded=0,Preserved=0;
 for(auto* Material:Materials)
 {
  FString Reason;bool Changed=false;const bool Supported=UpgradeMaterial(*Material,Reason,Changed);
  if(Changed){if(!Save(*Material)){return false;}++Upgraded;}if(!Supported){++Preserved;}
  auto Row=MakeShared<FJsonObject>();Row->SetStringField(TEXT("material"),Material->GetPathName());Row->SetBoolField(TEXT("supported"),Supported);Row->SetBoolField(TEXT("changed"),Changed);Row->SetStringField(TEXT("reason"),Reason);Rows.Add(MakeShared<FJsonValueObject>(Row));
 }
 if(!Save(*Data)){return false;}InstallMetadataCache(*Data);FAssetCompilingManager::Get().FinishAllCompilation();
 auto Report=MakeShared<FJsonObject>();Report->SetStringField(TEXT("map"),Package);Report->SetNumberField(TEXT("materials_upgraded"),Upgraded);Report->SetNumberField(TEXT("artist_or_noncanonical_materials_preserved"),Preserved);Report->SetNumberField(TEXT("object_flag_definitions"),Data->ObjectAttributes.Num());Report->SetArrayField(TEXT("materials"),Rows);Report->SetBoolField(TEXT("map_not_saved"),true);Report->SetBoolField(TEXT("passed"),true);
 return Write(Report,OutputPath);
}
bool NativeWadSpriteLighting::PrepareLookup(const FString& Package,const FString& SourceWadPath,const FString& OutputPath,FOutputDevice& Output)
{
 if(!Package.StartsWith(TEXT("/Game/Maps/"))||!FPackageName::DoesPackageExist(Package)){return false;}
 auto* World=LoadObject<UWorld>(nullptr,*(Package+TEXT(".")+FPackageName::GetShortName(Package)));
 if(!World||(World->WorldType!=EWorldType::Editor&&World->WorldType!=EWorldType::Inactive)){return false;}
 TActorIterator<ANativeWadLevel> It(World);if(!It){return false;}auto* Level=*It;++It;if(It){return false;}
 if(Level->IsSourceLightFeedbackEnabled()){Output.Log(TEXT("Lookup preparation requires unchanged legacy mode."));return false;}
 const auto Metadata=Level->GetSourceLightingMetadata();const auto& Sectors=Level->GetSectors();
 TArray<uint8> Bytes;FString Error;
 if(!FFileHelper::LoadFileToArray(Bytes,*SourceWadPath)||Bytes.Num()<12||Bytes.Num()>16*1024*1024)
 {Output.Log(TEXT("Original lookup bytes are missing or outside bounded size."));return false;}
 FSHAHash Hash;FSHA1::HashBuffer(Bytes.GetData(),Bytes.Num(),Hash.Hash);
 if(Hash.ToString()!=Metadata.SourceMapSha1||!NativeWadLightRules::Validate(Metadata,Error)||Metadata.Sectors.Num()!=Sectors.Num())
 {Output.Logf(TEXT("Lookup preparation metadata/digest mismatch: %s"),*Error);return false;}
 NativeWadLightRules::FPreparedKernel Prepared;
 if(!Prepared.Initialize(Metadata,Error)){Output.Log(*Error);return false;}
 for(const auto& Owner:Metadata.Illuminators)
 {
  if(Owner.SourceType==924){continue;}
  const auto* Prop=Cast<ANativeWadScenery>(Owner.BoundActor);
  if(!Prop||Prop->GetSourceThingId()!=Owner.ThingId||(Prop->GetSourceType()!=0&&Prop->GetSourceType()!=Owner.SourceType))
  {Output.Log(TEXT("Lookup preparation requires original illumination ownership."));return false;}
  const FVector Local=Level->GetActorTransform().InverseTransformPosition(Prop->GetActorLocation());const FVector2D XY(Local.X,Local.Y);
  if(!FMath::IsFinite(XY.X)||!FMath::IsFinite(XY.Y)||XY.X<MIN_int16||XY.X>MAX_int16||XY.Y<MIN_int16||XY.Y>MAX_int16)
  {Output.Log(TEXT("Lookup preparation found an invalid actual illumination center."));return false;}
  if(XY!=Owner.CenterPosition)
  {
   int32 Sector=INDEX_NONE;bool Fallback=false;
   if(!NativeWadScenerySource::ResolveMountSector(Bytes,FIntPoint(FMath::FloorToInt(XY.X),FMath::FloorToInt(XY.Y)),Sector,Fallback,Error)||!Sectors.IsValidIndex(Sector))
   {Output.Log(*Error);return false;}
  }
 }
 for(const auto& Sector:Metadata.Sectors)
 {
  if(Sector.bDoor&&!Level->GetDoors().FindByPredicate([&](const auto& Door){return Door.Sector==Sector.Sector&&Door.OpenZ>Door.ClosedZ;}))
  {Output.Log(TEXT("Lookup preparation lacks a native original door range."));return false;}
 }
 // All fallible source preflight is complete. Only this serialized byte array
 // is copied: no transient mode toggle, kernel installation or light refresh.
 auto* Property=FindFProperty<FArrayProperty>(Level->GetClass(),TEXT("SourceLightLookupBytes"));
 if(!Property||!CastField<FByteProperty>(Property->Inner)){Output.Log(TEXT("Lookup payload schema mismatch."));return false;}
 auto* Destination=Property->ContainerPtrToValuePtr<TArray<uint8>>(Level);
 const bool Changed=*Destination!=Bytes;
 if(Changed){Level->Modify();*Destination=Bytes;Level->MarkPackageDirty();if(!Save(*World,true)){return false;}}
 auto Report=MakeShared<FJsonObject>();Report->SetStringField(TEXT("map"),Package);Report->SetBoolField(TEXT("passed"),true);
 Report->SetStringField(TEXT("source_sha1"),Hash.ToString());Report->SetNumberField(TEXT("lookup_bytes"),Bytes.Num());
 Report->SetBoolField(TEXT("source_feedback_enabled"),Level->IsSourceLightFeedbackEnabled());Report->SetBoolField(TEXT("map_saved"),Changed);
 Report->SetStringField(TEXT("scope"),TEXT("Original lookup payload only; legacy lighting mode and presentation unchanged."));
 return Write(Report,OutputPath);
}
bool NativeWadSpriteLighting::Promote(const FString& Package,const FString& SourceWadPath,const FString& OutputPath,FOutputDevice& Output)
{
 auto* World=LoadObject<UWorld>(nullptr,*(Package+TEXT(".")+FPackageName::GetShortName(Package)));
 if(!World||(World->WorldType!=EWorldType::Editor&&World->WorldType!=EWorldType::Inactive)){return false;}
 TActorIterator<ANativeWadLevel> It(World);if(!It){return false;}auto* Level=*It;++It;if(It){return false;}
 // Promotion reserves a whole stencil byte. Reject conflicts before changing
 // the level mode, generating light data, marking packages dirty or saving.
 for(TActorIterator<AActor> Actor(World);Actor;++Actor)
 {
  TInlineComponentArray<UPrimitiveComponent*> Primitives(*Actor);
  for(const auto* Primitive:Primitives)
  {
   if(!Primitive->bRenderCustomDepth){continue;}
   const bool Reserved=Primitive->CustomDepthStencilValue>=ShadeStencilMin&&Primitive->CustomDepthStencilValue<=ShadeStencilMax;
   const bool FullMask=Primitive->CustomDepthStencilWriteMask==ERendererStencilMask::ERSM_Default
     ||Primitive->CustomDepthStencilWriteMask==ERendererStencilMask::ERSM_255;
   if(Reserved||!FullMask)
   {
    Output.Logf(TEXT("Source lighting promotion rejected: active custom-depth conflict on %s (stencil %d, mask %d). No map changes performed."),
      *Primitive->GetPathName(),Primitive->CustomDepthStencilValue,int32(Primitive->CustomDepthStencilWriteMask));
    return false;
   }
  }
 }
 TArray<uint8> Bytes;FString Error;if(!FFileHelper::LoadFileToArray(Bytes,*SourceWadPath)||!Level->SetSourceLightFeedbackEnabled(true,Bytes,Error)){Output.Log(*Error);return false;}
 if(!Save(*World,true)){return false;}
 auto Report=MakeShared<FJsonObject>();Report->SetBoolField(TEXT("passed"),true);Report->SetStringField(TEXT("map"),Package);Report->SetBoolField(TEXT("source_feedback_enabled"),Level->IsSourceLightFeedbackEnabled());Report->SetStringField(TEXT("scope"),TEXT("Promotion requires prior candidate GPU, route and restart acceptance; native RGB response remains an indexed-shading approximation."));return Write(Report,OutputPath);
}
#endif
