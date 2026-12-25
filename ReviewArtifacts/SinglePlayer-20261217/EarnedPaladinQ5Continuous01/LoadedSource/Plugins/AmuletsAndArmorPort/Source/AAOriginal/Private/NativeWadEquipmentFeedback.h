#pragma once
#include "CoreMinimal.h"
class ANativeWadPlayer;

namespace NativeWadEquipmentFeedback
{
    // INVENTOR.C turns off EFFECT.C's equipment startup cues while rebuilding
    // READY owners. Scope belongs to this player, not a global audio setting.
    AAORIGINAL_API bool IsRebuilding(const ANativeWadPlayer& Player);
    struct AAORIGINAL_API FRebuildScope
    {
        explicit FRebuildScope(ANativeWadPlayer& InPlayer);
        ~FRebuildScope();
        FRebuildScope(const FRebuildScope&)=delete;
        FRebuildScope& operator=(const FRebuildScope&)=delete;
    private:
        ANativeWadPlayer* Player;
    };
    AAORIGINAL_API int32 SheathSound(int32 WeaponSubtype,int32 SourceBaseDamage,bool Rebuilding=false);
    AAORIGINAL_API TArray<int32> EquippedSlots(const ANativeWadPlayer& Player);
    AAORIGINAL_API void PresentUnready(ANativeWadPlayer& Player,TConstArrayView<int32> RemovingSlots,
        TConstArrayView<int32> SuppressedFlightSlots={});
}
