#pragma once
#include "CoreMinimal.h"
#include "NativeWadSpellFeedback.h"
#include "NativeWadHudData.h"

namespace NativeWadItemFeedback
{
    enum class ETrigger : uint8 { Get=1, Use=2, Ready=3, Unready=4, Drop=5 };
    struct FContext { int32 Mana=0; int32 MaxMana=0; int32 Poison=0; int32 WeaponSubtype=0; bool bRebuildingEquipment=false; };
    enum class EUseBarrier : uint8 { None, Experience, TypedDamage, RawHealthDamage };
    struct FPhasedCues
    {
        TArray<NativeWadSpellFeedback::FCue> BeforeAction;
        TArray<NativeWadSpellFeedback::FCue> AfterAction;
        bool IsEmpty() const {return BeforeAction.IsEmpty()&&AfterAction.IsEmpty();}
    };
    // Strict, transactional original71-byte schema. Every slot stays in source order.
    AAORIGINAL_API bool DecodeDescriptor(TConstArrayView<uint8> Bytes,FWadItemFeedbackDescriptor& Out);
    AAORIGINAL_API TArray<NativeWadSpellFeedback::FCue> Resolve(const FWadItemFeedbackDescriptor& Descriptor,
        const TMap<int32,FString>& Messages,ETrigger Trigger,FContext Context={});
    AAORIGINAL_API TArray<NativeWadSpellFeedback::FCue> Capture(const ANativeWadPlayer& Player,int32 Type,ETrigger Trigger);
    AAORIGINAL_API FPhasedCues SplitUse(const FWadItemFeedbackDescriptor& Descriptor,
        const TMap<int32,FString>& Messages,EUseBarrier Barrier,FContext Context={});
    AAORIGINAL_API FPhasedCues CaptureUse(const ANativeWadPlayer& Player,int32 Type,EUseBarrier Barrier);
    AAORIGINAL_API bool Present(ANativeWadPlayer& Player,int32 Type,ETrigger Trigger);
    AAORIGINAL_API NativeWadSpellFeedback::FCue Advancement();
#if WITH_EDITOR
    AAORIGINAL_API bool ImportCatalog(UNativeWadHudData& Catalog,FOutputDevice& Output);
    AAORIGINAL_API bool RefreshCrossbowDing(const FString& ReportPath,bool Apply,FOutputDevice& Output);
#endif
}
