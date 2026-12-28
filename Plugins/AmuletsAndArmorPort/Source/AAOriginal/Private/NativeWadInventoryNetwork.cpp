#include "NativeWadPlayer.h"
#include "NativeWadCheckpoint.h"
#include "NativeWadEncounter.h"
#include "NativeWadPicking.h"
#include "Engine/World.h"

uint32 ANativeWadPlayer::InventoryOwnershipStamp() const
{
    // Slot numbers can be reused after a sale, death or item consumption.
    // This detects stale user input. Authorization always comes from the
    // server's own inventory and action rules, never from the stamp.
    uint32 Stamp = HashCombine(GetTypeHash(SelectedInventorySlot), GetTypeHash(ReadySlot));
    for (const int32 Slot : WornSlots) { Stamp = HashCombine(Stamp, GetTypeHash(Slot)); }
    for (const int32 Slot : JewelrySlots) { Stamp = HashCombine(Stamp, GetTypeHash(Slot)); }
    for (int32 I = 0; I < CarriedItems.Num(); ++I)
    {
        Stamp = HashCombine(Stamp, GetTypeHash(CarriedItems[I]));
        if (const auto* Data = CarriedObjectData.Get(I); Data && Data->bAccessoryDataRecorded)
        {
            Stamp = HashCombine(Stamp, uint32(Data->AccessoryData) + 1);
        }
    }
    return Stamp;
}

bool ANativeWadPlayer::RequestInventoryAction(EInventoryAction Action, int32 Index, FVector2D Point, ANativeWadPickup* Pickup)
{
    if (HasAuthority() || !IsLocallyControlled() || !IsCoopParticipant() || IsDefeated() || Point.ContainsNaN()) { return false; }
    ServerWadInventory(uint8(Action), Index, Point, Pickup, InventoryOwnershipStamp());
    return true; // Queued only. The owner's next snapshot supplies the result.
}

void ANativeWadPlayer::ServerWadInventory_Implementation(uint8 ActionCode, int32 Index, FVector2D Point,
    ANativeWadPickup* Pickup, uint32 ExpectedOwnership)
{
    using E = EInventoryAction;
    if (!HasAuthority() || !IsCoopParticipant() || IsDefeated() || GetWorld()->IsPaused()
        || Point.ContainsNaN() || ActionCode > uint8(E::RentRoom)) { return; }
    // Host inputs call the ordinary actions directly. A remote request must
    // still have its owning controller and a private record at execution time.
    if (GetNetMode() != NM_Standalone && (!GetController() || !GuestState || !AllowCoopCommand())) { return; }
    if (!EnsureCarriedObjectData()) { return; }
    if (ExpectedOwnership != InventoryOwnershipStamp())
    {
        ShowInteractionMessage(TEXT("Your inventory changed. Try again."));
        return;
    }
    const E Action = E(ActionCode);
    const auto InBag = [this, Index]()
    {
        return CarriedItems.IsValidIndex(Index) && GetBagLayout().LeaderOf(Index) == Index;
    };
    switch (Action)
    {
    case E::Pickup:
    case E::PickupEquip:
        if (!IsInWadTown() && IsValid(Pickup))
        {
            NativeWadPicking::CollectRequested(*this, *Pickup, Action == E::PickupEquip);
        }
        break;
    case E::Take:
        if (InBag()) { TakeInventoryItem(Index); }
        break;
    case E::Store:
        StoreMouseHandInInventory();
        break;
    case E::Place:
        TryPlaceMouseHandInBag(Index, Point);
        break;
    case E::Ready:
        SwapMouseAndReady();
        break;
    case E::Armor:
        ClickArmorSlot(Index);
        break;
    case E::Jewelry:
        ClickJewelrySlot(Index);
        break;
    case E::QuickUse:
        // Banner and page selection are local UI state. The server checks the
        // selected object actually occupies a bag and performs ordinary USE.
        if (!IsInWadTown() && InBag()) { UseWadInventorySlot(Index); }
        break;
    case E::UseReady:
        UseReadyHand();
        break;
    case E::SelectAmmo:
        SelectAmmo(Index);
        break;
    case E::RetrieveAmmo:
        RetrieveAmmo(Index);
        break;
    case E::RetrieveCoin:
        if (Index >= 100 && Index <= 107) { RetrieveCoin(Index); }
        break;
    case E::ReturnCoin:
        ReturnSelectedCoin();
        break;
    case E::Drop:
        if (!IsInWadTown()) { DropInventoryItem(); }
        break;
    case E::Throw:
        if (!IsInWadTown() && Point.X >= 0 && Point.X < 212 && Point.Y >= 0 && Point.Y < 140)
        { ThrowWadMouseHand(Point); }
        break;
    case E::Journal:
        TransferWadJournalPage(Index);
        break;
    case E::StoreBuy:
    case E::BankBuy:
        TradeWadTownItem(Index, false, Action == E::BankBuy);
        break;
    case E::StoreSell:
    case E::BankSell:
        if (GetMouseHandItem() ? Index == SelectedInventorySlot : InBag())
        { TradeWadTownItem(Index, true, Action == E::BankSell); }
        break;
    case E::Deposit:
    case E::Withdraw:
        TransferWadBankCoin(Index, Action == E::Withdraw);
        break;
    case E::RentRoom:
        RentWadRoom(Index);
        break;
    }
    ForceNetUpdate();
}
