#pragma once
#include "CoreMinimal.h"
class UWorld;

// Earned CrossingVerified -> original L22 exit/Town result observer, or a
// separate-process reload of the observer's precise FinishTown alias.
bool StartNativeWadL22FinishReview(UWorld* World,const FString& Output,bool Reload);
