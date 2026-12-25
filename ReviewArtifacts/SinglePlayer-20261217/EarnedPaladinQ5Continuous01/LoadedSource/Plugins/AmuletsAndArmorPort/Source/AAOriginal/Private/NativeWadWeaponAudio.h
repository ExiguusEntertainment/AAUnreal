#pragma once
#include "CoreMinimal.h"
#include "NativeWadSpellFeedback.h"
class ANativeWadPlayer;
namespace NativeWadWeaponAudio
{
    // INDEX_NONE is the empty hand; zero/unknown source subtypes are invalid weapons.
    AAORIGINAL_API int32 Subtype(int32 FullType);
    AAORIGINAL_API TArray<NativeWadSpellFeedback::FCue> Attack(int32 Subtype,int32 Variation,int32 CryRoll,int32 CryVariation);
    AAORIGINAL_API TArray<NativeWadSpellFeedback::FCue> Hit(int32 Subtype,int32 Variation);
    AAORIGINAL_API TSet<int32> Samples();
    AAORIGINAL_API void AttackStarted(ANativeWadPlayer& Player);
    AAORIGINAL_API void MeleeContact(ANativeWadPlayer& Player);
#if WITH_EDITOR
    AAORIGINAL_API bool RefreshCatalog(const FString& ReportPath,bool Apply,FOutputDevice& Output);
#endif
}
