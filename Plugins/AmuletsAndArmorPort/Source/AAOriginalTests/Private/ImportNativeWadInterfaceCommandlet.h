#pragma once

#include "Commandlets/Commandlet.h"
#include "ImportNativeWadInterfaceCommandlet.generated.h"

// Editor only. One small package, independent of the map import pipeline.
UCLASS()
class UImportNativeWadInterfaceCommandlet : public UCommandlet
{
    GENERATED_BODY()

public:
    UImportNativeWadInterfaceCommandlet();
    virtual int32 Main(const FString& Params) override;
};
