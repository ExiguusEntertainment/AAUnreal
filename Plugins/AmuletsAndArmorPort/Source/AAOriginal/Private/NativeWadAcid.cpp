#include "NativeWadPlayer.h"
#include "NativeWadItemFeedback.h"
#include "NativeWadSpellFeedback.h"

void ANativeWadPlayer::ApplyAcidInventoryDamage(int32 Amount,uint8 Mask)
{
    using namespace NativeWadRules;
    if(!(Mask&DamageFlag(EProjectileDamage::Acid))||(GetResistanceMask()&DamageFlag(EProjectileDamage::Acid))) { return; }
    // STATS.C handles Fire before Acid, and Poison/Electricity afterward.
    // Acid count is uint16; a positive chance consumes the complete count.
    int64 AcidAmount=Amount;
    if((Mask&DamageFlag(EProjectileDamage::Fire))&&!(GetResistanceMask()&DamageFlag(EProjectileDamage::Fire)))
    { AcidAmount+=AcidAmount>>2; }
    AcidDamageCount=uint16(uint64(AcidDamageCount)+uint64(AcidAmount));
    const int32 Chance=AcidDamageCount/50;
    if(Chance==0) { return; }
    AcidDamageCount=0;
    if(FMath::Rand()%100>=Chance||!EnsureCarriedObjectData()) { return; }
    const bool Equipped=(FMath::Rand()%2)==1;
    TArray<int32> Candidates;
    if(Equipped)
    {
        // EQUIP.H order, including ready hand and jewelry, excluding mouse hand.
        Candidates.Add(ReadySlot);
        for(int32 Location:{HeadSlot,LeftArmSlot,RightArmSlot,ChestSlot,LegsSlot,ShieldSlot}) { Candidates.Add(WornSlots[Location]); }
        for(int32 Location=0;Location<JewelrySlotCount;++Location) { Candidates.Add(JewelrySlots[Location]); }
        Candidates.RemoveAll([&](int32 Slot){return !CarriedItems.IsValidIndex(Slot);});
    }
    else
    {
        EnsureBagLayout();
        for(int32 Slot:BagLayout.LeadersInOrder())
        {
            bool Jewelry=false;for(int32 Worn:JewelrySlots) { Jewelry|=Worn==Slot; }
            if(!CarriedItems.IsValidIndex(Slot)||Slot==SelectedInventorySlot||Slot==ReadySlot||IsWornInventorySlot(Slot)
                ||Jewelry) { continue; }
            const int32 BaseType=CarriedItems[Slot]%1000;
            if(IsRuneItem(BaseType)||(BaseType>=257&&BaseType<=268)) { continue; }
            Candidates.Add(Slot);
        }
    }
    // EFFECT.C chooses one branch only; an empty branch has no fallback.
    if(Candidates.IsEmpty()) { return; }
    const int32 Slot=Candidates[FMath::Rand()%Candidates.Num()];
    const int32 Type=CarriedItems[Slot];
    const auto Cues=NativeWadItemFeedback::Capture(*this,Type,Equipped?NativeWadItemFeedback::ETrigger::Unready:NativeWadItemFeedback::ETrigger::Drop);
    // Each native carried slot owns one physical unit. Removing a stored stack
    // leader decrements it by one, preserving the other units and their AccData.
    if(!RemoveInventorySlot(Slot)) { return; }
    NativeWadSpellFeedback::Present(*this,Cues);
    if(Equipped)
    {
        const NativeWadSpellFeedback::FCue Flash{TEXT("You are blinded by a flash of light!"),FIntVector(60,60,60),6005};
        NativeWadSpellFeedback::Present(*this,MakeArrayView(&Flash,1));
    }
    else
    {
        const NativeWadSpellFeedback::FCue Cue{TEXT("Your pack feels lighter for some reason"),FIntVector::ZeroValue,6006};
        NativeWadSpellFeedback::Present(*this,MakeArrayView(&Cue,1));
    }
}
