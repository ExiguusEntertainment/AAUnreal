#include "NativeWadEquipmentView.h"
#include "NativeWadCharacterMiniature.h"
#include "NativeWadFormField.h"
#include "NativeWadInventoryView.h"
#include "NativeWadPlayer.h"
#include "NativeWadTown.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "CanvasItem.h"
#include "TextureResource.h"
#include "UObject/StrongObjectPtr.h"

NativeWadEquipmentView::FPresentation NativeWadEquipmentView::Build(const ANativeWadPlayer& Player)
{
    using namespace NativeWadRules;
    FPresentation Result;
    const auto* Catalog=UNativeWadHudData::LoadCatalog();
    Result.Miniature.CarriedItems=Player.GetCarriedItems();Result.Miniature.ReadySlot=Player.GetReadySlot();
    for(int32 Location=0;Location<EquipmentSlotCount;++Location){Result.Miniature.WornSlots.Add(Player.GetWornSlot(Location));}
    const auto Armor=[&](int32 Location)
    {
        const int32 Slot=Player.GetWornSlot(Location);
        const int32 Type=Result.Miniature.CarriedItems.IsValidIndex(Slot)?Result.Miniature.CarriedItems[Slot]:0;
        const auto* Rules=Catalog?Catalog->ItemDetails.Find(Type):nullptr;
        return Rules&&Player.CanUseWadItem(Type)?Rules->ArmorValue:0;
    };
    Result.Percentages={Armor(HeadSlot),Armor(ChestSlot),Armor(LeftArmSlot),Armor(RightArmSlot),
        Armor(LegsSlot),Armor(LegsSlot),Player.GetMagicShieldPower(),Player.GetArmorRating()};
    return Result;
}

FVector2D NativeWadEquipmentView::JewelryOrigin(int32 Location,FIntPoint NaturalSize)
{
    if(Location<0||Location>=UE_ARRAY_COUNT(NativeWadInventoryView::JewelryBoxes)){return FVector2D::ZeroVector;}
    const FBox2D& Box=NativeWadInventoryView::JewelryBoxes[Location];
    // INVENTOR.C centers using integer division and inclusive right/bottom.
    return {Box.Min.X+(int32(Box.GetSize().X)-1)/2-NaturalSize.X/2,
        Box.Min.Y+(int32(Box.GetSize().Y)-1)/2-NaturalSize.Y/2};
}

const UNativeWadTownData* NativeWadEquipmentView::LoadArt()
{
    static TStrongObjectPtr<UNativeWadTownData> Art;
    if(!Art.IsValid())
    {Art.Reset(LoadObject<UNativeWadTownData>(nullptr,TEXT("/Game/Maps/WadTown_Assets/Town/TownData.TownData")));}
    return Art.Get();
}

void NativeWadEquipmentView::Draw(UCanvas& Canvas,const UNativeWadHudData& Catalog,const UNativeWadTownData& Art,
    const ANativeWadPlayer& Player,FVector2D Origin,double Scale,TConstArrayView<FColor> Palette)
{
    if(!Canvas.Canvas||Scale<=0||Catalog.Palette.Num()!=256){return;}
    const auto Fill=[&](FVector2D At,FVector2D Size)
    {
        FCanvasTileItem Tile(Origin+At*Scale,Size*Scale,FLinearColor::FromSRGBColor(Catalog.Palette[77]));
        Canvas.DrawItem(Tile);
    };
    const FPresentation View=Build(Player);
    Fill({217,19},{64,64});
    DrawWadCharacterMiniature(Canvas,Art,View.Miniature,Origin+FVector2D(217,19)*Scale,Scale);
    for(int32 Location=0;Location<UE_ARRAY_COUNT(NativeWadInventoryView::JewelryBoxes);++Location)
    {
        const auto& Box=NativeWadInventoryView::JewelryBoxes[Location];Fill(Box.Min,Box.GetSize());
        const int32 Slot=Player.GetJewelryInventorySlot(Location);
        if(!View.Miniature.CarriedItems.IsValidIndex(Slot)){continue;}
        const int32 Type=View.Miniature.CarriedItems[Slot];const auto* Image=Catalog.Items.FindRef(Type).Get();
        if(!Image||!Image->GetResource()){continue;}
        const FIntPoint Size=Catalog.GetItemBitmapSize(Type);
        const FVector2D At=Origin+JewelryOrigin(Location,Size)*Scale;
        FCanvasTileItem Tile(At,Image->GetResource(),FVector2D(Size)*Scale,FLinearColor::White);
        Tile.BlendMode=SE_BLEND_Translucent;Canvas.DrawItem(Tile);
        NativeWadItemGlow::Draw(Canvas,Type,Size,At,Scale,Palette);
    }
    for(int32 Index=0;Index<UE_ARRAY_COUNT(NativeWadForm::Percentages) && View.Percentages.IsValidIndex(Index);++Index)
    {
        NativeWadForm::Percentages[Index].Draw(Canvas,Catalog.Tiny,Catalog.Palette,
            FString::Printf(TEXT("%d%%"),View.Percentages[Index]),Origin,Scale);
    }
}
