#pragma once

#include "GameFramework/Character.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "NativeWadRules.h"
#include "NativeWadPlayerEffects.h"
#include "NativeWadMagicMap.h"
#include "NativeWadBagLayout.h"
#include "NativeWadCarriedObjectData.h"
#include "NativeWadColorFlash.h"
#include "NativeWadDamageView.h"
#include "NativeWadEffectIcons.h"
#include "NativeWadMessageHistory.h"
#include "NativeWadTextScrollbar.h"
#include "NativeWadCoopTypes.h"
#include "NativeWadPlayer.generated.h"

class UPrimitiveComponent;
class UCameraComponent;
class UAudioComponent;
class UMaterialInstanceDynamic;
class ANativeWadLevel;
class UNativeWadHudData;
class FNativeWadNotesEditor;
class SWidget;
class UMaterialInterface;
struct FWadInventoryDetails;

UCLASS()
class AAORIGINAL_API ANativeWadPlayer : public ACharacter
{
    GENERATED_BODY()

public:
    explicit ANativeWadPlayer(const FObjectInitializer& ObjectInitializer);
    virtual void BeginPlay() override;
    virtual void UnPossessed() override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
    bool IsCoopParticipant() const { return GetNetMode() == NM_Standalone || bCoopReady; }
    class UNativeWadTravelState* GetCoopState() const;
    FWadCoopOwnerState CaptureCoopState(bool bForSave = false) const;
    void ApplyCoopState(const FWadCoopOwnerState& State, bool bForSave);
    void RememberCoopMember(bool bTravelling);
    void SendCoopChat(const FString& Text, int32 Phrase);
    bool IsCoopReadyForInput() const { return IsCoopParticipant() && (HasAuthority() || bReceivedCoopState); }
    void SyncCoopNotes(const FString& Notes);
    bool SaveCoopCampaign() const;
    void CoopQuestReward(int32 Gold, int32 XP);
    virtual void CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult) override;
    virtual void SetupPlayerInputComponent(UInputComponent* Input) override;
    virtual void Tick(float DeltaSeconds) override;
    virtual FVector GetPawnViewLocation() const override;
    virtual void Jump() override;
    int32 GetWadJumpPower() const;
    bool TryWadLeap(int32 ExtraPower);
    bool BlinkWadForward(int32 Distance);
    int32 GetWadGroundFriction(const UPrimitiveComponent* Support) const;
    bool HasLowGravity() const { return !CanFly() && GetStatusPower(NativeWadRules::LowGravityStatus) > 0; }

    UFUNCTION(BlueprintCallable, Category="WAD|Runtime")
    bool Use();
    int32 GetHealth() const { return Health; }
    bool IsDefeated() const { return bDefeated; }
    int32 GetMana() const { return Mana; }
    int32 GetFood() const { return Food; }
    int32 GetWater() const { return Water; }
    int32 GetExperience() const { return Experience; }
    int32 GetEquippedWeapon() const;
    uint8 GetMeleeDamageMask() const;
    int32 GetArmorRating() const;
    int32 GetMagicShieldPower() const;
    int32 GetWornSlot(int32 Location) const
    { return Location >= 0 && Location < NativeWadRules::EquipmentSlotCount ? WornSlots[Location] : INDEX_NONE; }
    int32 GetArmorClass(int32 Location) const;
    uint8 GetResistanceMask() const;
    bool IsWornInventorySlot(int32 Slot) const;
    int32 GetJewelryInventorySlot(int32 Location) const;
    bool HasEquippedItem(int32 Type) const;
    bool CanUseWadItem(int32 Type) const;
    bool QuickUseBagSlot(int32 Slot);
    int32 GetSuccessfulCasts() const { return SuccessfulCasts; }
    int32 GetMaxHealth() const { return MaxHealth; }
    int32 GetMaxMana() const { return MaxMana; }
    int32 GetCharacterLevel() const { return CharacterLevel; }
    int32 GetExperienceNeeded() const { return ExperienceNeeded; }
    TConstArrayView<int32> GetAttributes() const { return Attributes; }
    int32 GetEffectiveAttribute(int32 Attribute) const;
    int32 GetHealthRegeneration() const;
    int32 GetManaRegeneration() const;
    int32 GetLastMeleeRawDamage() const { return LastMeleeRawDamage; }
    bool WasLastMeleeCritical() const { return bLastMeleeCritical; }
    int32 GetCharacterClass() const { return CharacterClass; }
    const FString& GetCharacterName() const { return CharacterName; }
    int32 GetCharacterSlot() const { return CharacterSlot; }
    FString GetCharacterTitle() const;
    bool CreateNamedWadCharacter(int32 Slot, int32 Class, const FString& Name);
    void ForgetDeletedWadCharacter(int32 Slot);
    void AddWadColorFlash(FIntVector RGB);
    UFUNCTION(NetMulticast,Unreliable) void MulticastCoopAudio(int32 Sample,uint8 Volume,int32 AreaRadius,FVector_NetQuantize10 At);
    UFUNCTION(Client,Unreliable) void ClientCoopVoice(int32 Sample);
    UFUNCTION(Client,Unreliable) void ClientCoopFlash(FIntVector RGB);
    UFUNCTION(Client,Unreliable) void ClientCoopRune(bool bAccepted);
    const FWadColorFlash& GetWadColorFlash() const { return ColorFlash; }
    const FWadDamageView& GetWadDamageView() const { return DamageView; }
    const FWadPlayerEffects& GetOwnedEffects() const { return TimedEffects; }
    void NotifyWadRuneEntry(bool Accepted);
    FColor GetWadManaBackColor() const { return ManaFeedback.GetColor(); }
    TArray<FWadActiveEffectIcon> GetWadEffectIcons() const;
    bool CanChooseWadClass() const;
    bool ChooseWadClass(int32 Index);
    int32 GetItemCount(int32 Type) const;
    int32 GetAmmoCount(int32 Index) const;
    int32 GetSelectedAmmo() const { return SelectedAmmo; }
    int32 GetAmmoReserve(int32 Index) const { return AmmoReserve[Index]; }
    void SelectAmmo(int32 Index);
    bool CollectAmmo(int32 Index, int32 Quantity);
    void RetrieveAmmo(int32 Index);
    const TArray<int32>& GetCarriedItems() const { return CarriedItems; }
    const FWadCarriedObjectData* GetCarriedObjectData(int32 Slot) const;
    bool HasValidCarriedObjectData() const;
    bool CollectItemWithAccessoryData(int32 Type, int32 AccessoryData);
    bool TryEquipPickup(int32 Type, bool bRecorded, int32 AccessoryData);
    bool CreateWadItemInMouseHandWithAccessoryData(int32 Type, int32 AccessoryData);
    TArray<FWadBagItem> GetBagItems() const;
    const FWadBagLayout& GetBagLayout() const;
    // A passive inventory observer must never initialize, place or detach items.
    const TArray<FWadBagPlacement>& GetRecordedBagPlacements() const { return BagLayout.GetPlacements(); }
    int32 GetBagPage() const;
    void SetBagPage(int32 Page);
    int32 BagItemAt(int32 Page,FVector2D Point) const;
    bool TryPlaceMouseHandInBag(int32 Page,FVector2D Point);
    int32 GetReadySlot() const { return ReadySlot; }
    int32 GetReadyItem() const;
    FString GetInventoryItemDescription(int32 Type, bool bMerchantPreview = false) const;
    bool HasIdentifiedItemType(int32 Type) const;
    bool IdentifyItemType(int32 Type);
    void IdentifyEquippedItems();
    void IdentifyAllCarriedItems();
    void InitializeItemIdentification(bool bKnowCarriedItems);
    void RestoreItemIdentification(const TSet<int32>& Types, bool bRecorded);
    const TSet<int32>& GetIdentifiedItemTypes() const { return IdentifiedItemTypes; }
    bool HasItemIdentificationState() const { return bItemIdentificationInitialized; }
    int32 GetSelectedInventorySlot() const { return SelectedInventorySlot; }
    // One owned object may live in the mouse hand even when every banner is closed.
    int32 GetMouseHandSlot() const { return SelectedInventorySlot; }
    int32 GetMouseHandItem() const { return CarriedItems.IsValidIndex(SelectedInventorySlot) ? CarriedItems[SelectedInventorySlot] : 0; }
    // The owning client sends intent only. The server resolves ownership, costs,
    // reachability and effects against this pawn and its own character record.
    enum class EInventoryAction : uint8
    {
        Pickup, PickupEquip, Take, Store, Place, Ready, Armor, Jewelry, QuickUse, UseReady,
        SelectAmmo, RetrieveAmmo, RetrieveCoin, ReturnCoin, Drop, Throw, Journal,
        StoreBuy, StoreSell, BankBuy, BankSell, Deposit, Withdraw, RentRoom
    };
    bool RequestInventoryAction(EInventoryAction Action, int32 Index = INDEX_NONE, FVector2D Point = FVector2D::ZeroVector,
        class ANativeWadPickup* Pickup = nullptr);
    uint32 InventoryOwnershipStamp() const;
    UFUNCTION(Server, Reliable)
    void ServerWadInventory(uint8 ActionCode, int32 Index, FVector2D Point, class ANativeWadPickup* Pickup, uint32 ExpectedOwnership);
    bool TransferWadBankCoin(int32 Row, bool bWithdraw);
    bool TakeInventoryItem(int32 Slot);
    bool CreateWadItemInMouseHand(int32 Type);
    void StoreMouseHandInInventory();
    bool SwapMouseAndReady();
    void ClickArmorSlot(int32 Location);
    bool IsInventoryOpen() const { return bInventoryOpen; }
    bool IsMouseLook() const { return bMouseLook; }
    void ClickInventorySlot(int32 Slot);
    void ClickJewelrySlot(int32 Location);
    FString GetRunes() const { return Runes; }
    bool HasRune(int32 Rune) const;
    bool ShouldShowEncounterHUD() const;
    FString GetInteractionMessage() const;
    void ShowInteractionMessage(FString Message);
    bool MakeWadVoiceSound(int32 Sound);
    TConstArrayView<FString> GetMessageHistory() const { return MessageHistory.Visible(); }
    void ScrollMessagesUp() { MessageHistory.Up(); }
    void ScrollMessagesDown() { MessageHistory.Down(); }
    void ReceiveEncounterHit(int32 Damage);
    void ReceivePhysicalHit(int32 Damage);
    void ReceiveTypedHit(int32 Damage, uint8 DamageMask);
    void ReceiveTrapPoison(int32 Damage);
    int32 GetPoisonLevel() const { return PoisonLevel; }
    void ReceiveTrapParalysis();
    void RestoreWadVital(int32 Effect, int32 Amount);
    bool IsParalyzed() const { return ParalysisSeconds > 0.0; }
    int32 GetNightVisionPower() const;
    bool CanFly() const { return FlightSeconds > 0.0 || HasActiveFlightEquipment(); }
    bool HasFeatherfall() const { return FeatherfallSeconds > 0.0 || HasEquippedItem(NativeWadRules::FeatherfallAmulet); }
    bool IsWaterWalking() const { return bOnWaterSurface; }
    bool IsConcealed() const { return bConcealed; }
    int32 GetStatusPower(NativeWadRules::EItemStatus Status) const;
    int32 GetOwnedEffectCount() const { return TimedEffects.Num(); }
    const FWadMagicMap& GetMagicMap() const { return MagicMap; }
    const TArray<FWadMagicMap::FLine>& GetMagicMapLines() const { return MagicMapLines; }
    FString GetMagicMapName() const;
    TArray<FWadMagicMap::FMarker> GetMagicMapMarkers() const;
    void MagicMapCommand(FKey Key);
    double GetOwnedEffectRemaining(const FString& EffectOwner) const { return TimedEffects.Remaining(EffectOwner); }
    // Shared by the normal player tick and deterministic native-world regressions.
    void AdvanceWadCrushDamage(const ANativeWadLevel& Level, double DeltaSeconds);
    void StartWadEarthquake(double Duration);
    bool IsWadEarthquakeActive() const { return QuakeTime > 0.0; }
    bool SaveWadCheckpoint(const FString& Slot = FString()) const;
    bool HasRestoredWadCheckpoint() const { return bCheckpointRestored; }
    bool HasCompletedWadLevel(const FString& Name) const;
    void TravelToWadLevel(const TSoftObjectPtr<UWorld>& Destination);
    UFUNCTION(Exec)
    void WadSave();
    UFUNCTION(Exec)
    void WadLoad();
    bool CollectItem(int32 Type);
    bool ConsumeItem(int32 Type);
    bool TradeWadTownItem(int32 Selection, bool bSelling, bool bBank);
    bool RentWadRoom(int32 Room);
    bool TransferWadJournalPage(int32 PageId);
    bool ThrowWadMouseHand(FVector2D ViewPoint);
    void RefreshWadKeyBindings();
    int32 GetAcidDamageCount() const {return AcidDamageCount;}
    void AwardExperience(int32 Amount);
    bool TryWadThieving();

    static constexpr float CapsuleRadius = 10.0f;
    static constexpr float CapsuleHalfHeight = 27.0f;

private:
    UPROPERTY(Replicated) bool bCoopReady = false;
    UPROPERTY(Replicated) FString CoopLabel;
    UPROPERTY(Replicated) TArray<int32> CoopParts;
    UPROPERTY(Transient) TObjectPtr<class UNativeWadTravelState> GuestState;
    UPROPERTY(Transient) TArray<TObjectPtr<class UBillboardComponent>> CoopSprites;
    TArray<int32> DrawnCoopParts;
    FWadCoopOwnerState LastCoopState;
    bool bSentHello = false;
    bool bReceivedCoopState = false;
    bool bCreatingCoopCharacter = false;
    friend struct FWadCoopReview;
    double NextCoopSync = 0;
    double NextCoopChat = 0;
    double NextCoopNotes = 0;
    double NextCoopCast = 0;
    double NextCoopUse = 0;
    double CoopWindow = 0;
    int32 CoopCommands = 0;
    FString LastCoopNotes;
    FGuid CoopKey;
    bool AllowCoopCommand();
    void TickCoop();
    void UpdateCoopAvatar();
    void RegisterCoopHero(const FString& Name, int32 ClassIndex, const FGuid& Key);
    UFUNCTION(Server,Reliable) void ServerCoopJoin(const FString& Name, int32 ClassIndex, FGuid Key);
    UFUNCTION(Server,Reliable) void ServerCoopAction(EWadCoopCommand Command, int32 Value);
    UFUNCTION(Server,Reliable) void ServerCoopSay(const FString& Text, int32 Phrase);
    UFUNCTION(Server,Reliable) void ServerCoopNotes(const FString& Notes);
    UFUNCTION(Client,Reliable) void ClientCoopMessage(const FString& Text);
    UFUNCTION(Client,Reliable) void ClientCoopReject(const FString& Reason);
    UFUNCTION(Client,Reliable) void ClientCoopState(const FWadCoopOwnerState& State);
    UFUNCTION(NetMulticast,Reliable) void MulticastCoopSay(const FString& Label, const FString& Text, int32 Voice);
    uint16 AcidDamageCount=0;
    void ApplyAcidInventoryDamage(int32 Amount,uint8 Mask);
    friend class ANativeWadHUD;
    friend class ANativeWadTownHUD;
    bool bWadCharacterCreated = false;
    bool bDefeated = false;
    void DefeatWadPlayer(int32 Damage);
    void ToggleFinances();
    void RetrieveCoin(int32 Type);
    void ReturnSelectedCoin();
    void MoveInViewDirection(float Forward, float Right);
    void JumpOrRevive();
    void PressWadJump();
    void ReleaseWadJump();
    void EnterRuneKey(FKey Key);
    void EnterRune(int32 Rune);
    void DropDefeatedItems();
    void UsePressed();
    void AttackPressed();
    void FireCrossbow();
    void FireWand(const NativeWadRules::FWadWandProjectile& Projectile, int32 ManaCost,int32 ItemType=0);
    void ResolveMeleeHit(int32 Damage);
    const FWadInventoryDetails* GetItemRules(int32 Type) const;
    bool RemoveInventorySlot(int32 Slot);
    void EnsureBagLayout();
    void RestoreBagLayout(const TCHAR* Payload);
    void InitializeCreationBagLayout();
    bool AppendBagItem(int32 Type, bool bRecorded = false, int32 AccessoryData = 0);
    FWadBagLayout BagLayout;
    bool bBagLayoutInitialized=false;
    bool bModernBagLayout=false;
    int32 BagPage=0;
    void EquipArmor(int32 Slot, const FWadInventoryDetails& Details);
    bool EquipJewelry(int32 Slot, const FWadInventoryDetails& Details, int32 Location = INDEX_NONE);
    void UseConsumable(const FWadInventoryDetails& Details,int32 Slot);
    bool UseWadInventorySlot(int32 Slot);
    void ApplyTimedEffect(const FString& EffectOwner, EWadTimedEffectKind Kind, int32 Status, int32 Power, double Seconds);
    void RefreshTimedEffectCache();
    void UpdateNightVisionRendering();
    void SynchronizeMagicMapOwners();
    void ReadyMagicMapRing();
    void TickMagicMap(float DeltaSeconds);
    FWadMagicMap MagicMap;
    TArray<FWadMagicMap::FLine> MagicMapLines;
    uint32 MagicMapGeometryRevision = MAX_uint32;
    int32 MagicMapObserverLine = 0;
    int32 MagicMapObserverSample = 0;
    void ApplyReadiedDefenseOrbEffect();
    void ApplyReadiedTypedItemEffect();
    bool IsFlightEquipmentOwner(int32 Slot) const;
    bool HasActiveFlightEquipment() const;
    void PruneFlightEquipmentOwners();
    void ActivateFlightEquipmentOwner(int32 Slot);
    void SuppressFlightEquipmentOwners();
    void RestoreFlightEquipmentOwners(const FURL& URL);
    FString EncodeFlightEquipmentOwners() const;
    bool bApplyingDefenseOrbReady = false;
    void RestoreTimedEffects(const TCHAR* Payload);
    void DropInventoryItem();
    void UseReadyHand();
    void ClickPressed();
    void ToggleInventory();
    void InventoryPageUp();
    void InventoryPageDown();
    void ToggleMouseLook();
    void SetMouseLook(bool bEnabled);
    bool IsInWadTown() const;
    bool OpenWadTown();
    void TownSelectPrevious();
    void TownSelectNext();
    void TownQuest();
    void TownConfirm();
    void TownCancel();
    void TownScrollUp();
    void TownScrollDown();
    void TownInn();
    void TownCharacter();
    void TownInnCommons();
    void TownInnLarge();
    void TownInnSuite();
    void TownStore();
    void TownBank();
    void TownClick();
    void CompleteTownArrival();
    void LookYaw(float Axis);
    void LookPitch(float Axis);
    void RuneBackspace();
    void CastRejuvenate();
    void TickNeeds(float DeltaSeconds);
    void CheckLevelLink();
    bool LaunchWadProjectile(const NativeWadRules::FWadWandProjectile& Projectile);
    void ReadTravelOptions(const FURL& URL, bool bLiveUpdate = false);
    void MoveLegacyCoinsToPurse();
    bool AddCoinsToPurse(int32 Type);
    void UpdateWaterWalking(const ANativeWadLevel& Level);
    void TickItemStatuses(float DeltaSeconds);
    void UpdateLavaWalking(const ANativeWadLevel& Level, float DeltaSeconds);
    void TickAcidTerrain(const ANativeWadLevel& Level, float DeltaSeconds);
    FString MakeTravelOptions(bool bLiveUpdate = false) const;
    void RestoreWadCheckpoint();
    class UNativeWadCheckpoint* CaptureWadCheckpoint() const;
    bool RememberQuestStart();
    bool AbortWadQuest();
    void EscapePressed();
    bool ArchiveDeparture();
    void RestoreVisitedLevel();

    TWeakObjectPtr<ANativeWadLevel> NativeLevel;
    FTransform ReviveTransform;
    int32 CharacterClass = NativeWadRules::PriestClass;
    int32 LastLevelLink = INDEX_NONE;
    bool bCheckedLevelLink = false;
    int32 LastActivitySector = INDEX_NONE;
    int32 Health = NativeWadRules::MaxHealth;
    int32 Mana = NativeWadRules::MaxMana;
    int32 MaxHealth = NativeWadRules::MaxHealth;
    int32 MaxMana = NativeWadRules::MaxMana;
    int32 Food = NativeWadRules::MaxFood;
    int32 Water = NativeWadRules::MaxFood;
    int32 CharacterLevel = 1;
    int32 ExperienceNeeded = NativeWadRules::FirstLevelThreshold;
    int32 Attributes[NativeWadRules::AttributeCount] = {15, 20, 35, 15, 20, 25};
    int32 ReadySlot = INDEX_NONE;
    int32 WornSlots[NativeWadRules::EquipmentSlotCount] = {INDEX_NONE, INDEX_NONE, INDEX_NONE, INDEX_NONE, INDEX_NONE, INDEX_NONE};
    int32 JewelrySlots[NativeWadRules::JewelrySlotCount] = {INDEX_NONE, INDEX_NONE, INDEX_NONE, INDEX_NONE, INDEX_NONE};
    int32 SelectedInventorySlot = INDEX_NONE;
    int32 SelectedAmmo = 0;
    int32 AmmoReserve[UE_ARRAY_COUNT(NativeWadRules::CrossbowAmmo)] = {};
    double ItemStatusSeconds[NativeWadRules::ItemStatusCount] = {};
    FWadPlayerEffects TimedEffects;
    int32 ItemStatusPower[NativeWadRules::ItemStatusCount] = {};
    bool bConcealed = false;
    bool bOnLavaSurface = false;
    double NextConcealmentRoll = 0.0;
    double LavaDamageTime = 0.0;
    // VIEW.C checks the sector deadline even on dry ground; leaving acid does
    // not restart a fresh grace period. Its initial zero deadline is immediately due.
    double AcidSectorDamageTime = NativeWadRules::SourceSectorDamageTicks / double(NativeWadRules::TicksPerSecond);
    bool bInventoryOpen = false;
    bool bMouseLook = true;
    bool bRestoreLookAfterInventory = true;
    int32 Experience = 0;
    int32 SuccessfulCasts = 0;
    int32 PoisonLevel = 0;
    double ParalysisSeconds = 0.0;
    double FlightSeconds = 0.0;
    // Carried indices identify individual objects and are remapped together on removal.
    // Only currently equipped Earthbound owners live here; a new READY clears that owner alone.
    TArray<int32> SuppressedFlightEquipment;
    double WaterWalkSeconds = 0.0;
    double FeatherfallSeconds = 0.0;
    double ShieldSeconds[NativeWadRules::ShieldPotionLast - NativeWadRules::ShieldPotionFirst + 1] = {};
    bool bOnWaterSurface = false;
    double QuakeTime = 0.0;
    double LastWadThievingTime = 0.0;
    bool bRestoreCheckpointOnTick = false;
    bool bRestoreVisitedOnTick = true;
    bool bCheckpointRestored = false;
    TOptional<double> TravelHour;
    double NeedsTime = 0.0;
    double CrushTickFraction = 0.0;
    TArray<int32> CarriedItems;
    FWadCarriedObjectState CarriedObjectData;
    bool bCarriedObjectDataInitialized = false;
    bool bCarriedObjectDataValid = true;
    bool EnsureCarriedObjectData();
    bool AppendCarriedObject(int32 Type, bool bRecorded = false, int32 AccessoryData = 0);
    bool RemoveCarriedObjectAt(int32 Slot);
    bool CollectCarriedItem(int32 Type, bool bRecorded, int32 AccessoryData);
    bool CreateCarriedItemInMouseHand(int32 Type, bool bRecorded, int32 AccessoryData);
    void RestoreCarriedObjectData(const FURL& URL);
    // Full uint16 source type IDs: colored item variants have independent knowledge.
    TSet<int32> IdentifiedItemTypes;
    bool bItemIdentificationInitialized = false;
    void StoreItemIdentification();
    void RecordItemUseIdentification(int32 Type);
    bool UseIdentificationItem(int32 Slot);
    FString InteractionMessage;
    FWadMessageHistory MessageHistory;
    TWeakObjectPtr<UAudioComponent> WadVoice;
    bool bSuppressNextHurtVoice = false;
    FString Runes;
    bool bClearRunesOnNextEntry = false;
    FWadColorFlash ColorFlash;
    FWadDamageView DamageView;
    FWadManaFeedback ManaFeedback;
    FString CharacterName;
    int32 CharacterSlot = INDEX_NONE;
    double NextMeleeTime = 0.0;
    int32 LastMeleeRawDamage = 0;
    bool bLastMeleeCritical = false;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UCameraComponent> ViewCamera;
    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> NightVisionMaterial;
    bool bNightVisionAssetWarning = false;
};

UCLASS()
class ANativeWadHUD : public AHUD
{
    GENERATED_BODY()

public:
    ANativeWadHUD();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void DrawHUD() override;
    AAORIGINAL_API virtual void ClickHUD(const FVector2D& Position);
    void PressPointer(const FVector2D& Position);
    void ReleasePointer(const FVector2D& Position);
    bool IsDraggingScrollbar() const { return TextScrollbars.Dragging(); }
    void DragPointer(const FVector2D& Position);
    void CancelPointerDrag() { TextScrollbars.Cancel(); DraggedOptionSlider = INDEX_NONE; }
    // Classic controls register their actual drawn bounds each frame.
    bool DrawButtonDown(FName Picture, FVector2D At, FVector2D Size, bool bOnPress = false);
    virtual bool AllowsBannerInput() const { return true; }
    AAORIGINAL_API FVector2D InventorySlotCenter(int32 Slot) const;
    bool HasClassicHud() const { return ClassicData != nullptr; }
    AAORIGINAL_API FName GetOpenBanner() const;
    bool IsNotesOpen() const;
    bool IsComOpen() const;
    void HandleNotesCharacter(TCHAR Character);
    void HandleNotesKey(const FKey& Key, bool bControl = false, bool bAlt = false);
    void ScrollNotes(int32 Delta);
    int32 GetNotesCursor() const;
    int32 GetNotesScroll() const;
    bool IsOptionsOpen() const;
    bool IsControlsOpen() const;
    void RefreshControlBindings();
    int32 GetControlPage() const { return ControlPage; }
    int32 GetControlCapturePolls() const { return ControlCapturePolls; }
    FName GetPendingControlAction() const { return PendingControlAction; }
    int32 GetEscapeMenuPage() const { return int32(EscapePage); }
    int32 GetOptionsScroll() const { return OptionsScroll; }
    int32 GetControlsScroll() const { return ControlsScroll; }
    bool ExamineAt(const FVector2D& ViewportPoint);
    void BeginPointerLook();
    void EndPointerLook(const FVector2D& ViewportPoint);
    bool IsPointerLookHeld() const { return bPointerLookHeld; }
    bool IsLookOpen() const;
    void ShowJournalPage(int32 PageId);
    AAORIGINAL_API int32 GetJournalPageId() const;
    int32 GetLookSourceType() const { return LookSourceType; }
    const FString& GetLookName() const { return LookName; }
    const FString& GetLookDescription() const { return LookDescription; }
    int32 GetLookScroll() const { return LookScroll; }

private:
    friend class ANativeWadPlayer;
    friend class ANativeWadTownHUD;
    void DrawClassicHUD(bool bTown);
    void DrawPointer();
    void ClickBanner(ANativeWadPlayer& OwnerPlayer, FVector2D Point, const FVector2D& Position, bool bTown);
    int32 InspectSlot(ANativeWadPlayer& OwnerPlayer, FVector2D Point) const;
    virtual int32 InspectStock(FVector2D Point) const { return INDEX_NONE; }
    struct FDrawnButton
    {
        FName Picture;
        FBox2D Bounds;
        bool bOnPress;
    };
    TArray<FDrawnButton> DrawnButtons;
    TOptional<FDrawnButton> PressedButton;
    FWadTextScrollbars TextScrollbars;
    void DrawTextScrollbar(FIntPoint At, int32 Height, int32 Total, int32 Rows, int32 First,
        TFunction<void(int32)> SetFirst);
    enum class EForm : uint8 { Inventory, Equipment, Statistics, Journal, Ammo, Finances, Notes, Options, Controls, Look, Communicate };
    void ToggleForm(EForm Requested);
    void ToggleNotes();
    void ToggleCom();
    void SayComLine();
    void SelectComLine(int32 Line);
    void ScrollCom(int32 Delta);
    int32 ComSelection = 0;
    int32 ComScroll = 0;
    FString ComDraft;
    void ToggleJournal();
    void ToggleOptions();
    void ToggleControls();
    void ToggleEquipment();
    void ToggleStatistics();
    void ToggleAmmo();
    void ScrollClassicText(int32 Delta);
    void UpdateOptionsSlider(FVector2D ViewportPoint);
    void ChangeInventoryPage(int32 Offset);
    void SyncNotesInput();
    void ReleaseNotesInput(bool bRestoreInput);
    void StoreNotes();
    void DrawFallbackHUD(const ANativeWadPlayer& Player);
    void EscapePressed();
    void CloseEscapeMenu();
    void ClickEscapeMenu(const FVector2D& Point);
    void ClickFallbackInventory(const FVector2D& Position);
    FVector2D FallbackInventorySlotCenter(int32 Slot) const;

    UPROPERTY()
    TObjectPtr<UNativeWadHudData> ClassicData;

    UPROPERTY()
    TObjectPtr<UTexture2D> JournalImage;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> LookPortrait;

    EForm Form = EForm::Inventory;
    int32 InventoryPage = 0;
    int32 JournalPage = 0;
    int32 OptionsScroll = 0;
    int32 ControlsScroll = 0;
    int32 LookScroll = 0;
    int32 LookSourceType = 0;
    FString LookName;
    FString LookDescription;
    FVector2D LookPortraitSize = FVector2D::ZeroVector;
    int32 DraggedOptionSlider = INDEX_NONE;
    TSharedPtr<FNativeWadNotesEditor> NotesEditor;
    TSharedPtr<SWidget> NotesInputWidget;
    enum class EEscapePage : uint8 { Closed, Options, ConfirmAbort, Controls, Gameplay };
    bool bPointerLookHeld=false,bPointerLookUsed=false;
    int32 ControlPage=0;
    int32 ControlCapturePolls=0;
    FName PendingControlAction=NAME_None;
    TSet<FKey> ControlKeysDown;
    bool bCaptureControlSnapshot=false;
    EEscapePage EscapePage = EEscapePage::Closed;
    bool bResumeMouseLook = false;
};

UCLASS()
class AAORIGINAL_API ANativeWadGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    ANativeWadGameMode();
};
