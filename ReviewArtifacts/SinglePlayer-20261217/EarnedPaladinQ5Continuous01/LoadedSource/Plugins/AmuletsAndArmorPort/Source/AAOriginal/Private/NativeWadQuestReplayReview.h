#pragma once
#include "CoreMinimal.h"
class UWorld;
// Observe a normal earlier-quest launch and its actual authored replay.
bool StartNativeWadQuestReplayJourney(UWorld* World,const FString& Output);
bool StartNativeWadPreparationJourney(UWorld* World,const FString& Output);
