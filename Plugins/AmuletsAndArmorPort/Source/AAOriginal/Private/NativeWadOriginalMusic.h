#pragma once
#include "CoreMinimal.h"
#if WITH_EDITOR
// Read-only imported source verification. Does not use SoundExporterWAV's
// transformation/cue float conversion and never writes asset data.
bool VerifyNativeOriginalMusicPCM(const FString& AssetPath,const FString& SourcePCM,
 const FString& ReportPath,FOutputDevice& Output);
// Separate strict candidate-WAV verifier; leaves original seven .MUS rules unchanged.
bool VerifyNativeRenderedMusicPCM(const FString& AssetPath,const FString& SourceWAV,
 const FString& ReportPath,FOutputDevice& Output);
#endif
