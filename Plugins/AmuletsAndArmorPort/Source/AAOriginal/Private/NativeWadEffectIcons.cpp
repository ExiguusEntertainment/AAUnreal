#include "NativeWadEffectIcons.h"

#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "TextureResource.h"
#include "NativeWadHudData.h"
#include "NativeWadArt.h"
#include "NativeWadPlayer.h"
#include "NativeWadSpellFeedback.h"

namespace NativeWadEffectIcons
{
    int32 RemainingTicks(double Seconds)
    {
        if (!FMath::IsFinite(Seconds)||Seconds<=0) { return 0; }
        return int32(FMath::CeilToDouble(FMath::Min(double(MAX_int32),Seconds*70.0)-1.e-7));
    }
    FName PictureKey(int32 SourceType,EVariant Variant)
    {
        if (SourceType<1||SourceType>SourceTypeCount) { return NAME_None; }
        const TCHAR* Suffix=Variant==EVariant::Dim?TEXT("_Dim"):Variant==EVariant::Shadow?TEXT("_Shadow"):TEXT("");
        return FName(*FString::Printf(TEXT("ICO%05d%s"),SourceType-1,Suffix));
    }
    TArray<FWadPlacedEffectIcon> Layout(TConstArrayView<FWadActiveEffectIcon> Effects,bool bBannerOpen,TConstArrayView<int32> AvailableTypes)
    {
        const int32 Right=bBannerOpen?208:315,Top=3,Bottom=150;
        int32 X=Right-26,Y=Bottom-22;TArray<FWadPlacedEffectIcon> Out;
        for (const auto& Effect:Effects)
        {
            if (Effect.SourceType<1||Effect.SourceType>SourceTypeCount||!AvailableTypes.Contains(Effect.SourceType)) { continue; }
            // Source does not clip to the supplied bottom: the25px icon can
            // overlap the next row/bottom. Retain that and the fixed21px spacing.
            // Only overflowing left columns are safely omitted by the native view.
            if (X>=4&&Y>=Top)
            { Out.Add({Effect,{X,Y},NativeWadSpellFeedback::IsIconBright(Effect.RemainingTicks)}); }
            Y-=21;if (Y<Top) { Y=Bottom-22;X-=25; }
        }
        return Out;
    }
    bool PictureSize(TConstArrayView<uint8> Picture,FIntPoint& OutSize)
    {
        if(Picture.Num()<4){return false;}
        const FIntPoint Size(int32(Picture[2])+(int32(Picture[3])<<8),int32(Picture[0])+(int32(Picture[1])<<8));
        // Exact finished resources referenced by EFICONS.FL:39 ordinary icons,
        // ICO00026 is21x25, ICO00038 is19x20. Editor .PIC drafts are not loaded.
        if((Size!=FIntPoint(19,21)&&Size!=FIntPoint(21,25)&&Size!=FIntPoint(19,20))
            ||Picture.Num()!=4+Size.X*Size.Y){return false;}
        OutSize=Size;return true;
    }
    bool DecodePicture(TConstArrayView<uint8> Picture,TConstArrayView<FColor> Palette,TConstArrayView<uint8> ShadeIndex,EVariant Variant,TArray<FColor>& Out)
    {
        FIntPoint Size;
        if (!PictureSize(Picture,Size)||Palette.Num()!=256||ShadeIndex.Num()!=16384
            ||uint8(Variant)>uint8(EVariant::Shadow)) { return false; }
        TArray<FColor> Pixels;Pixels.Reserve(Size.X*Size.Y);
        const int32 Row=Variant==EVariant::Shadow?0:25;
        for (int32 I=4;I<Picture.Num();++I)
        {
            const uint8 Original=Picture[I];const uint8 Index=Variant==EVariant::Bright?Original:ShadeIndex[Row*256+Original];
            FColor Color=Palette[Index];Color.A=Original?255:0;Pixels.Add(Color);
        }
        Out=MoveTemp(Pixels);return true;
    }
}

TArray<FWadActiveEffectIcon> ANativeWadPlayer::GetWadEffectIcons() const
{
    using namespace NativeWadRules;
    TArray<FWadActiveEffectIcon> Icons;
    TArray<int32,TInlineAllocator<16>> Slots;
    const auto AddEquipment=[&](int32 Slot,bool bArmorLocation)
    {
        if (!CarriedItems.IsValidIndex(Slot)||Slots.Contains(Slot)||!CanUseWadItem(CarriedItems[Slot])) { return; }
        const auto* Item=GetItemRules(CarriedItems[Slot]);if (!Item) { return; }
        if (!bArmorLocation&&Item->ArmorSlot!=INDEX_NONE) { return; } // Source skips armor READY in Ready hand.
        Slots.Add(Slot);int32 Type=INDEX_NONE;
        if (CarriedItems[Slot]==FlyingAmulet)
        { if (IsFlightEquipmentOwner(Slot)&&!SuppressedFlightEquipment.Contains(Slot)) { Type=2; } }
        else if (CarriedItems[Slot]==FeatherfallAmulet) { Type=5; }
        else if (CarriedItems[Slot]==WaterWalkRing) { Type=4; }
        else if (Item->Status>=0&&Item->Status<ItemStatusCount&&Item->StatusTicks==0)
        {
            FWadTimedPlayerEffect E;E.Kind=EWadTimedEffectKind::Status;E.Status=Item->Status;
            Type=NativeWadSpellFeedback::SourcePlayerEffectType(E);
        }
        if (Type>0) { Icons.Add({FString::Printf(TEXT("equipment:%d"),Slot),Type,0}); }
    };
    // Historical mixed equipment/spell chronology is not saved. Keep equipment
    // location order stable, then the existing source-like timed owner list.
    if (!IsWornInventorySlot(ReadySlot)) { AddEquipment(ReadySlot,false); }
    for (int32 Location=0;Location<EquipmentSlotCount;++Location)
    {
        const int32 Slot=WornSlots[Location];
        const auto* Item=CarriedItems.IsValidIndex(Slot)?GetItemRules(CarriedItems[Slot]):nullptr;
        if (Item&&(Item->ArmorSlot==Location||(Location==RightArmSlot&&Item->ArmorSlot==LeftArmSlot))) { AddEquipment(Slot,true); }
    }
    for (int32 Slot:JewelrySlots) { AddEquipment(Slot,false); }
    for (const auto& Effect:TimedEffects.GetEffects())
    {
        const int32 Type=NativeWadSpellFeedback::SourcePlayerEffectType(Effect);
        if (Type>0&&Effect.Seconds>0) { Icons.Add({Effect.Owner,Type,NativeWadEffectIcons::RemainingTicks(Effect.Seconds)}); }
    }
    return Icons;
}

void DrawWadEffectIcons(UCanvas& Canvas,const ANativeWadPlayer& Player,const UNativeWadHudData& Catalog,FVector2D Origin,double Scale)
{
    using namespace NativeWadEffectIcons;
    if (!Canvas.Canvas||Scale<=0) { return; }
    TArray<int32,TInlineAllocator<41>> Available;
    for (int32 Type=1;Type<=SourceTypeCount;++Type)
    {
        if (Catalog.Pictures.FindRef(PictureKey(Type))&&Catalog.Pictures.FindRef(PictureKey(Type,EVariant::Dim))
            &&Catalog.Pictures.FindRef(PictureKey(Type,EVariant::Shadow))) { Available.Add(Type); }
    }
    for (const auto& Icon:Layout(Player.GetWadEffectIcons(),Player.IsInventoryOpen(),Available))
    {
        const auto Draw=[&](EVariant Variant,FIntPoint At)
        {
            const auto* Image=Catalog.Pictures.FindRef(PictureKey(Icon.Effect.SourceType,Variant)).Get();
            const auto* Source=Image?NativeWadArt::GetSource(*Image):nullptr;
            if (!Image||!Source||!Image->GetResource()) { return; }
            FCanvasTileItem Tile(Origin+FVector2D(At)*Scale,Image->GetResource(),FVector2D(Source->OriginalSize)*Scale,FLinearColor::White);
            Tile.BlendMode=SE_BLEND_Translucent;Canvas.DrawItem(Tile);
        };
        Draw(EVariant::Shadow,Icon.Position+FIntPoint(3,2));
        Draw(Icon.bBright?EVariant::Bright:EVariant::Dim,Icon.Position);
    }
}
