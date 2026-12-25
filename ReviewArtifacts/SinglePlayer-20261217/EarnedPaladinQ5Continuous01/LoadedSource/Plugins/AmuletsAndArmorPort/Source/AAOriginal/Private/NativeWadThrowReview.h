#pragma once
#include "CoreMinimal.h"
class UWorld;
bool StartNativeWadThrowReview(UWorld* World,const FString& Output,bool Reload);

// New collection modes retain the earlier throw/trajectory verification scope.
bool StartNativeWadThrowCollectReview(UWorld* World,const FString& Output,bool CollectedReload);
