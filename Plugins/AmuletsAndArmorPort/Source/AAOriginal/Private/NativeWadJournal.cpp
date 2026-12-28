#include "NativeWadPlayer.h"
#include "NativeWadCheckpoint.h"
#include "NativeWadCoop.h"
#include "NativeWadHudData.h"
#include "NativeWadPickupMetadata.h"
#include "NativeWadSpellFeedback.h"
#include "Engine/GameInstance.h"
#include "Engine/Texture2D.h"

bool ANativeWadPlayer::TransferWadJournalPage(int32 PageId)
{
    if(!HasAuthority()){return RequestInventoryAction(EInventoryAction::Journal,PageId);}
    // NOTES.C NotesTransferJournalPage: the page becomes one owned type-373
    // object with its page ID in AccData. This is not a world GET operation.
    auto* Travel=NativeWadCoop::State(*this);
    if(IsDefeated()||!Travel||!EnsureCarriedObjectData()){return false;}
    if(GetMouseHandItem()==0)
    {
        if(!Travel->JournalPages.Contains(PageId)
            ||!CreateWadItemInMouseHandWithAccessoryData(NativeWadPickupMetadata::JournalObjectType,PageId)){return false;}
        Travel->JournalPages.Remove(PageId);
        // NOTES.C uses a local UI sample, independent of the player's exclusive voice.
        NativeWadSpellFeedback::FCue PageSound;PageSound.Sound=6016;PageSound.bAreaSound=false;
        NativeWadSpellFeedback::Present(*this,MakeArrayView(&PageSound,1));
        return true;
    }
    if(GetMouseHandItem()!=NativeWadPickupMetadata::JournalObjectType){return false;}
    const auto* Object=GetCarriedObjectData(SelectedInventorySlot);
    const auto* Catalog=UNativeWadHudData::LoadCatalog();
    UTexture2D* Image=Object&&Object->bAccessoryDataRecorded&&Catalog
        &&Object->AccessoryData<NativeWadPickupMetadata::MaximumJournalPages
        ?Catalog->JournalPageCatalog.FindRef(Object->AccessoryData).Get():nullptr;
    // Do not consume an unresolvable page. Valid duplicate pages follow the
    // source: consume the held object and retain one journal entry.
    if(!Image){return false;}
    const int32 InsertedId=Object->AccessoryData;
    if(!RemoveInventorySlot(SelectedInventorySlot)){return false;}
    Travel->JournalPages.Add(InsertedId,Image);
    return true;
}
