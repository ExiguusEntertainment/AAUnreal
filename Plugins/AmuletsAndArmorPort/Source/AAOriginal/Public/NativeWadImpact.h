#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NativeWadScenery.h"
#include "NativeWadImpact.generated.h"

struct FWadProjectileImpact
{
    int32 Sound=0;
    int32 ObjectType=0;
    int32 ZOffset=0;
};
AAORIGINAL_API FWadProjectileImpact GetWadProjectileImpact(int32 Type);

UCLASS()
class AAORIGINAL_API ANativeWadImpact : public AActor
{
    GENERATED_BODY()
public:
    ANativeWadImpact();
    static void Present(UWorld& World, int32 Type, const FVector& Position, UStaticMesh* Plane);
    void Configure(UStaticMesh* Plane,const FWadSceneryDefinition& Art);
    void ConfigureFlame(const FVector& InVelocity);
    FVector GetFlameVelocity() const { return Velocity; }
    static FVector SourceShrapnelVelocity(int32 A,int32 B,int32 C,int32 D,int32 E);
    virtual void Tick(float DeltaSeconds) override;
    int32 GetFrame() const { return Frame; }
private:
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Sprite;
    UPROPERTY() FWadSceneryDefinition Definition;
    FVector Velocity=FVector::ZeroVector;
    bool bFlame=false;
    double Age=0;
    int32 Frame=INDEX_NONE;
};
