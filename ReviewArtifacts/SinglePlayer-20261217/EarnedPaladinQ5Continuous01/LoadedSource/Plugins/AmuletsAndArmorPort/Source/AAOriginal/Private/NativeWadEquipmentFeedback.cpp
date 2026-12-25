#include "NativeWadEquipmentFeedback.h"
#include "NativeWadPlayer.h"
#include "NativeWadHudData.h"
#include "NativeWadSpellFeedback.h"

namespace
{
    // Stack lifetime is synchronous on the game thread. No persistent owners,
    // saved flags, audio devices or other viewers are changed by this scope.
    TArray<const ANativeWadPlayer*> RebuildingPlayers;
}
bool NativeWadEquipmentFeedback::IsRebuilding(const ANativeWadPlayer& Player)
{return RebuildingPlayers.Contains(&Player);}
NativeWadEquipmentFeedback::FRebuildScope::FRebuildScope(ANativeWadPlayer& InPlayer):Player(&InPlayer)
{check(IsInGameThread());RebuildingPlayers.Add(Player);}
NativeWadEquipmentFeedback::FRebuildScope::~FRebuildScope()
{check(IsInGameThread());const int32 Index=RebuildingPlayers.FindLast(Player);check(Index!=INDEX_NONE);RebuildingPlayers.RemoveAt(Index);}
int32 NativeWadEquipmentFeedback::SheathSound(int32 Subtype,int32 SourceBaseDamage,bool Rebuilding)
{
    // EFFECT_READY_WEAPON: data2 must be nonzero. Native carried originals do
    // not own an original ScriptHandle (the source guard permits handles<100).
    if(Rebuilding||SourceBaseDamage==0){return 0;}
    return Subtype==2?4011:Subtype==3?4010:Subtype==4?4009:0;
}

TArray<int32> NativeWadEquipmentFeedback::EquippedSlots(const ANativeWadPlayer& Player)
{
    using namespace NativeWadRules;
    TArray<int32> Slots;const auto& Items=Player.GetCarriedItems();const auto* Catalog=UNativeWadHudData::LoadCatalog();
    if(!Catalog){return Slots;}
    const auto Add=[&](int32 Slot){if(Items.IsValidIndex(Slot)&&Player.CanUseWadItem(Items[Slot])){Slots.AddUnique(Slot);}};
    const auto* Ready=Catalog->ItemDetails.Find(Player.GetReadyItem());
    if(!Ready||Ready->ArmorSlot==INDEX_NONE){Add(Player.GetReadySlot());}
    for(int32 I=0;I<EquipmentSlotCount;++I)
    {
        const int32 Slot=Player.GetWornSlot(I);const auto* Rules=Items.IsValidIndex(Slot)?Catalog->ItemDetails.Find(Items[Slot]):nullptr;
        if(Rules&&(Rules->ArmorSlot==I||(I==RightArmSlot&&Rules->ArmorSlot==LeftArmSlot))){Add(Slot);}
    }
    for(int32 I=0;I<JewelrySlotCount;++I){Add(Player.GetJewelryInventorySlot(I));}
    return Slots;
}
void NativeWadEquipmentFeedback::PresentUnready(ANativeWadPlayer& Player,TConstArrayView<int32> Removing,
    TConstArrayView<int32> SuppressedFlight)
{
    const auto* Catalog=UNativeWadHudData::LoadCatalog();if(!Catalog||Player.CanChooseWadClass()){return;}
    struct FOwner{int32 Slot,Type,Power;};TArray<FOwner> Owners;TMap<int32,int32> Totals;
    for(const auto& Effect:Player.GetOwnedEffects().GetEffects())
    {const int32 Type=NativeWadSpellFeedback::SourcePlayerEffectType(Effect);if(Type!=INDEX_NONE){Totals.FindOrAdd(Type)+=Effect.Power;}}
    for(const int32 Slot:EquippedSlots(Player))
    {
        const auto* Descriptor=Catalog->ItemFeedback.Find(Player.GetCarriedItems()[Slot]);if(!Descriptor){continue;}
        // One source effect per equipped object owner; require its UNREADY remove.
        if(!Descriptor->Records.ContainsByPredicate([](const auto& R){return R.Trigger==4&&R.Opcode==6;})){continue;}
        for(const auto& R:Descriptor->Records)
        {
            if(R.Trigger!=3||R.Opcode!=5){continue;}
            if(R.Data.X==2&&SuppressedFlight.Contains(Slot)){break;}
            // EffectAddPlayerEffect normalizes zero to minimum power1 before
            // storing the owner and incrementing G_playerEffectPowers.
            const int32 RawPower=int16(uint16(R.Data.Z));const int32 Power=RawPower==0?1:RawPower;
            Owners.Add({Slot,R.Data.X,Power});Totals.FindOrAdd(R.Data.X)+=Power;break;
        }
    }
    for(const int32 Slot:Removing)
    {
        const auto* Owner=Owners.FindByPredicate([&](const auto& O){return O.Slot==Slot;});if(!Owner){continue;}
        int32& Total=Totals.FindChecked(Owner->Type);
        const FString Message=NativeWadSpellFeedback::PlayerEffectStopped(Owner->Type,Owner->Power,Total);
        if(!Message.IsEmpty()){Player.ShowInteractionMessage(Message);}Total-=Owner->Power;
    }
}
