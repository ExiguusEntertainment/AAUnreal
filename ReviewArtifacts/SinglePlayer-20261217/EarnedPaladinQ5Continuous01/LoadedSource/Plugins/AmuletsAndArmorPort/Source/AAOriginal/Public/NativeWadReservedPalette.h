#pragma once
#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Subsystems/WorldSubsystem.h"
#include "NativeWadReservedPalette.generated.h"
class UTexture2D;
class UMaterialInterface;
class UStaticMeshComponent;
class UMaterial;

USTRUCT()
struct AAORIGINAL_API FWadReservedPaletteBinding
{
 GENERATED_BODY()
 UPROPERTY() TObjectPtr<UTexture2D> Color;
 UPROPERTY() TObjectPtr<UTexture2D> Mask;
 UPROPERTY() TObjectPtr<UMaterialInterface> Companion;
 UPROPERTY() FString SourceSHA1;
 UPROPERTY() FString VariantSHA1;
 UPROPERTY() TArray<FString> ColorMipSHA1;
 UPROPERTY() TArray<FString> MaskMipSHA1;
 UPROPERTY() TArray<uint8> ReservedLevelZeroBits;
 UPROPERTY() int64 ReservedPixels=0;
 UPROPERTY() bool bSprite=false;
 UPROPERTY() int32 EncodingVersion=1;
 UPROPERTY() FGuid MaterialState;
};
UCLASS()
class AAORIGINAL_API UNativeWadReservedPaletteData : public UDataAsset
{
 GENERATED_BODY()
public:
 UPROPERTY() TMap<FString,FWadReservedPaletteBinding> Materials;
 // Transparent mask used for mesh sections which are not source-art faces.
 UPROPERTY() TObjectPtr<UMaterialInterface> EmptyCompanion;
 static constexpr const TCHAR* ObjectPath=TEXT("/Game/WadInterface/Metadata/WorldReservedPalette.WorldReservedPalette");
};

// Transient per-world companions. These never become map/save actors, collision
// or picking targets, and carry no gameplay or shared camera state.
UCLASS()
class AAORIGINAL_API UNativeWadReservedPaletteWorld : public UTickableWorldSubsystem
{
 GENERATED_BODY()
public:
 virtual void Tick(float DeltaTime) override;
 virtual TStatId GetStatId() const override;
 virtual bool IsTickable() const override;
 virtual void Deinitialize() override;
 int32 GetCompanionCount() const {return Companions.Num();}
 UStaticMeshComponent* FindCompanion(UStaticMeshComponent* Source) const {const auto* Found=Companions.Find(Source);return Found?Found->Get():nullptr;}
private:
 UPROPERTY(Transient) TMap<TObjectPtr<UStaticMeshComponent>,TObjectPtr<UStaticMeshComponent>> Companions;
 UPROPERTY(Transient) TObjectPtr<UNativeWadReservedPaletteData> Data;
 bool bTriedLoad=false;
 double NextScan=0;
};
namespace NativeWadReservedPalette
{
 AAORIGINAL_API const TCHAR* RGBCode();
 AAORIGINAL_API const FWadReservedPaletteBinding* Binding(UMaterialInterface& Material);
 // Exact known graph check. Unknown artist modifications remain unsupported.
 AAORIGINAL_API bool IsKnownGraph(UMaterial& Material,UTexture2D*& Color);
#if WITH_EDITOR
 AAORIGINAL_API bool Refresh(const FString& MapPackage,const FString& ReportPath,bool bApply,FOutputDevice& Output);
 AAORIGINAL_API void InstallCache(UNativeWadReservedPaletteData& Data);
#endif
}
