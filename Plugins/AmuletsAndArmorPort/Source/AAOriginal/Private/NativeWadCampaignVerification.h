#pragma once
#include "CoreMinimal.h"
class UWorld;
// observe attaches before NamedCampaignChain. reload requires its actual final
// alias in a fresh process. Both require an isolated Loop13 UserDir.
bool StartNativeWadCampaignVerification(UWorld* World,const FString& OutputPath,const FString& Mode);
