#pragma once
#include "CoreMinimal.h"
class UWorld;
// Modes: equipmentmapping[reload], equipmenttraction[reload], optional l31.
bool StartNativeWadEquipmentJourneyReview(UWorld* World,const FString& OutputPath,const FString& Mode);
