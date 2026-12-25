#pragma once
#include "CoreMinimal.h"
class UNativeWadTownData;
#if WITH_EDITOR
// Pure source lookup: OBJS.FL full resource association then that resource's FL32000.
AAORIGINAL_API bool ReadWadCharacterMiniaturePicture(int32 BasePart,FString& OutPicture);
AAORIGINAL_API bool ReadWadCharacterMiniatureItems(TMap<int32,int32>& Armor,TMap<int32,int32>& Weapons);
AAORIGINAL_API bool ImportWadCharacterMiniatureArt(UNativeWadTownData& Catalog,FOutputDevice& Output);
#endif
