#pragma once
#include "CoreMinimal.h"
#include "InputCoreTypes.h"
namespace NativeWadControls
{
    struct FRow { int32 Page; int32 SourceIndex; int32 Y; const TCHAR* Label; FName Action; bool bAlt; };
    AAORIGINAL_API const TArray<FRow>& Rows();
    AAORIGINAL_API bool RequiresAlt(FName Action);
    AAORIGINAL_API FString KeyLabel(FKey Key);
    AAORIGINAL_API void CycleGameplayOption(int32 Row);
    AAORIGINAL_API float KeyboardLookPitch(float Pitch,float Direction,float Seconds,bool bCenter);
    AAORIGINAL_API float MovementScale(bool bSlower);
}
