#include "NativeWadCharacterMiniature.h"
#include "NativeWadCharacters.h"
#include "NativeWadTown.h"
#include "NativeWadArt.h"
#include "NativeWadRules.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "CanvasItem.h"
#include "TextureResource.h"

FName NativeWadCharacterMiniature::PictureKey(int32 PackedBodyPart)
{ return FName(*FString::Printf(TEXT("MiniBody%05d"),PackedBodyPart)); }

TArray<int32> NativeWadCharacterMiniature::ResolveParts(const UNativeWadTownData& Catalog,const FNativeWadCharacterPreview& Preview)
{
    using namespace NativeWadRules;
    constexpr int32 EmptyColor=14<<12;
    TArray<int32> Result{520|EmptyColor,521|EmptyColor,522|EmptyColor,523|EmptyColor,524|EmptyColor,515|EmptyColor,526|EmptyColor};
    const auto TypeAt=[&](int32 Slot)->int32
    { return Preview.CarriedItems.IsValidIndex(Slot)?Preview.CarriedItems[Slot]:0; };
    const int32 ReadyType=TypeAt(Preview.ReadySlot);
    if(ReadyType>0&&ReadyType<=MAX_uint16)
    {
        // Source only uses the weapon subtype table for TYPE WEAPON. A readied
        // potion/wand/etc uses standard515, colorized with that object's high bits.
        const int32* Part=Catalog.MiniatureWeaponParts.Find(ReadyType);
        Result[Weapon]=(Part?*Part:515)|(ReadyType&0xf000);
    }
    struct FLocation { int32 Slot;EPart Part;bool bOtherArm; };
    const FLocation Locations[]={{HeadSlot,Head,false},{ChestSlot,Chest,false},{RightArmSlot,LeftArm,false},
        {LeftArmSlot,RightArm,true},{LegsSlot,Legs,false},{ShieldSlot,Shield,false}};
    TSet<int32> UsedSlots;
    for(const auto& Location:Locations)
    {
        if(!Preview.WornSlots.IsValidIndex(Location.Slot)){continue;}
        const int32 Slot=Preview.WornSlots[Location.Slot];
        if(UsedSlots.Contains(Slot)){continue;}
        const int32 Type=TypeAt(Slot);const int32* Part=Catalog.MiniatureArmorParts.Find(Type);
        if(!Part||*Part==0||Type<=0||Type>MAX_uint16){continue;}
        UsedSlots.Add(Slot);
        Result[Location.Part]=(*Part+(Location.bOtherArm?1:0))|(Type&0xf000);
    }
    return Result;
}

void DrawWadCharacterMiniature(UCanvas& Canvas,const UNativeWadTownData& Catalog,
    const FNativeWadCharacterPreview& Preview,FVector2D ScreenOrigin,double ScreenScale)
{
    if(!Canvas.Canvas||ScreenScale<=0){return;}
    for(int32 Part:NativeWadCharacterMiniature::ResolveParts(Catalog,Preview))
    {
        const auto* Picture=Catalog.Pictures.FindRef(NativeWadCharacterMiniature::PictureKey(Part)).Get();
        const auto* Provenance=Picture?NativeWadArt::GetSource(*Picture):nullptr;
        if(!Picture||!Provenance||!Picture->GetResource()){continue;}
        const FIntPoint Size=Provenance->OriginalSize;
        const FVector2D At(32-(Size.X>>1),64-Size.Y);
        FCanvasTileItem Tile(ScreenOrigin+At*ScreenScale,Picture->GetResource(),FVector2D(Size)*ScreenScale,FLinearColor::White);
        Tile.BlendMode=SE_BLEND_Translucent;Canvas.DrawItem(Tile);
    }
}
