#pragma once
#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "NativeWadSpriteLighting.generated.h"
class ANativeWadLevel;
class UPrimitiveComponent;
class UMaterial;
class UWorld;
USTRUCT()
struct AAORIGINAL_API FWadSourceObjectDescriptor
{
 GENERATED_BODY()
 UPROPERTY() int32 Radius=0;
 UPROPERTY() uint16 Attributes=0;
 UPROPERTY() uint16 MoveAttributes=0;
 UPROPERTY() FString HeaderPath;
 UPROPERTY() FString HeaderSha1;
 UPROPERTY() bool bHasDeathFrames=false;
 UPROPERTY() uint16 DeathFinalAttributes=0;
 UPROPERTY() TMap<FString,int32> DeathPictureAttributes;
 UPROPERTY() FString FrameListSha1;
};
namespace NativeWadObjectMetadata
{
 AAORIGINAL_API const FWadSourceObjectDescriptor* Find(int32 FullType);
 AAORIGINAL_API const FWadSourceObjectDescriptor* FindDeath(int32 FullType);
}
UCLASS()
class AAORIGINAL_API UNativeWadSpriteLightingData : public UDataAsset
{
 GENERATED_BODY()
public:
 UPROPERTY() TMap<int32,int32> ObjectAttributes;
 UPROPERTY() int32 ObjectDescriptorVersion=0;
 UPROPERTY() int32 DeathDescriptorVersion=0;
 UPROPERTY() TMap<int32,FWadSourceObjectDescriptor> ObjectDescriptors;
 UPROPERTY() FString ObjectListSha1;
 static constexpr const TCHAR* ObjectPath=TEXT("/Game/WadInterface/Metadata/WorldSpriteLighting.WorldSpriteLighting");
};
namespace NativeWadSpriteLighting
{
 inline constexpr int32 EmissionIndex=5;
 inline constexpr int32 EnableIndex=6;
 inline constexpr uint16 NoShading=0x0040;
 inline constexpr int32 ShadeStencilMin=32;
 inline constexpr int32 ShadeStencilMax=95;
 AAORIGINAL_API int32 ShadeStencil(int32 SectorLight,uint16 Attributes);
 // Returns original 0..63 shade start, or -1 for UI, sky and other stencil owners.
 AAORIGINAL_API int32 DecodeShadeStencil(int32 Stencil);
 AAORIGINAL_API int32 UnsupportedDepthOwners(const UWorld* World);
 AAORIGINAL_API float Emission(int32 SectorLight,uint16 Attributes);
 AAORIGINAL_API uint16 Attributes(int32 FullType);
 AAORIGINAL_API bool Apply(UPrimitiveComponent& Primitive,const ANativeWadLevel& Level,const FVector& Position,uint16 ObjectAttributes,int32 AuthoredSector=INDEX_NONE);
 AAORIGINAL_API bool Apply(UPrimitiveComponent& Primitive,int32 FullType,TOptional<uint16> ExplicitAttributes={},int32 AuthoredSector=INDEX_NONE);
#if WITH_EDITOR
 AAORIGINAL_API bool RefreshObjectMetadata(const FString& OutputPath,bool Apply,FOutputDevice& Output);
 // Preflight and migrate only canonical world-sprite graphs. Artist overrides
 // are retained and reported. Legacy maps retain fixed0.35 emission.
 AAORIGINAL_API void InstallMetadataCache(UNativeWadSpriteLightingData& Data);
 AAORIGINAL_API bool UpgradeMaterial(UMaterial& Material,FString& Reason,bool& Changed);
 AAORIGINAL_API bool Refresh(const FString& MapPackage,const FString& OutputPath,FOutputDevice& Output);
 // Cook original lookup payload only; never enables feedback or refreshes lights.
 AAORIGINAL_API bool PrepareLookup(const FString& MapPackage,const FString& SourceWadPath,const FString& OutputPath,FOutputDevice& Output);
 AAORIGINAL_API bool Promote(const FString& MapPackage,const FString& SourceWadPath,const FString& OutputPath,FOutputDevice& Output);
#endif
}
