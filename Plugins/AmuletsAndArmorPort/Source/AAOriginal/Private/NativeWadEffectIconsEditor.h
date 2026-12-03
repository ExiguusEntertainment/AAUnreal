#pragma once
#include "CoreMinimal.h"
class UNativeWadHudData;
#if WITH_EDITOR
// Original41 icons + exact indexed dim/shadow variants. Does not save the catalog;
// the owning SaveNativeWadHud transaction must save it after this succeeds.
bool ImportWadEffectIconArt(UNativeWadHudData& Catalog,FOutputDevice& Output);
#endif
