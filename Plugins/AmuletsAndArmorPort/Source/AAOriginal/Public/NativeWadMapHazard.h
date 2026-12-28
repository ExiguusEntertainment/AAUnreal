#pragma once
#include "NativeWadScenery.h"
#include "NativeWadMapHazard.generated.h"

UCLASS()
class AAORIGINAL_API ANativeWadMapHazard : public ANativeWadScenery
{
    GENERATED_BODY()
public:
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    virtual void Tick(float DeltaSeconds) override;
    double GetSourcePhase() const { return SourcePhase; }
    bool IsConsumed() const { return bConsumed; }
    void RestoreSourcePhase(double Phase, bool Consumed);
    static bool IsInSourceArea(FVector Center, double Radius, FVector Feet, double Height, double TargetRadius);
private:
    double SourcePhase=0;
    UPROPERTY(ReplicatedUsing=OnRep_Consumed, Transient) bool bConsumed=false;
    UFUNCTION() void OnRep_Consumed();
};
