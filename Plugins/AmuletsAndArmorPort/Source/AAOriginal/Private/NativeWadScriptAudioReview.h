#pragma once
#include "CoreMinimal.h"
class UWorld;
// Controlled runtime fixture copies the saved S30 activity15 sound+PCM only.
// Requires explicit ?WadScriptAudioReview; always mutes the application master.
bool StartNativeWadScriptAudioReview(UWorld* World,const FString& OutputPath);
