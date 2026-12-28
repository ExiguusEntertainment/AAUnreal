#include "NativeWadCharacters.h"
#include "NativeWadCheckpoint.h"
#include "NativeWadPlayer.h"
#include "NativeWadHudData.h"
#include "NativeWadRules.h"
#include "NativeWadPersistenceRetry.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"
#include "Misc/SecureHash.h"

namespace
{
    FString StoragePrefix;
    TSet<FString> TestWrites;
    int32 CreatingSlot = INDEX_NONE;

    bool Printable(const FString& Value, int32 Maximum, bool bAllowEmpty)
    {
        if ((!bAllowEmpty && Value.IsEmpty()) || Value.Len() > Maximum) { return false; }
        for (const TCHAR Character : Value) { if (Character < 32 || Character > 126) { return false; } }
        return true;
    }

    bool Store(USaveGame* Save, const FString& Slot)
    {
        if (!NativeWadPersistenceRetry::SaveGame(Save, Slot)) { return false; }
        if (!StoragePrefix.IsEmpty()) { TestWrites.Add(Slot); }
        return true;
    }

    FString RosterFilename() { return StoragePrefix + NativeWadCharacters::RosterSlot; }
    FString BackupFilename(int32 Slot) { return NativeWadCharacters::CanonicalSlot(Slot) + TEXT("DeletedBackup"); }

    FString PasswordDigest(const FString& Salt, const FString& Password)
    {
        const FTCHARToUTF8 Bytes(*(Salt + TEXT(":") + Password.ToUpper()));
        FSHAHash Hash;
        FSHA1::HashBuffer(Bytes.Get(), Bytes.Length(), Hash.Hash);
        return Hash.ToString();
    }

    bool IsHex(const FString& Value)
    {
        for (const TCHAR Character : Value) { if (!FChar::IsHexDigit(Character)) { return false; } }
        return true;
    }

    FString EncodeName(const FString& Name)
    {
        FString Result;
        for (const TCHAR Character : Name) { Result += FString::Printf(TEXT("%02X"), uint32(Character)); }
        return Result;
    }

    bool DecodeName(const TCHAR* Encoded, FString& Name)
    {
        if (!Encoded) { return false; }
        const FString Hex(Encoded);
        if (Hex.Len() % 2 || Hex.Len() > 58 || !IsHex(Hex)) { return false; }
        Name.Reset();
        for (int32 Index = 0; Index < Hex.Len(); Index += 2)
        {
            const FString Byte = Hex.Mid(Index, 2);
            Name.AppendChar(TCHAR(FCString::Strtoi(*Byte, nullptr, 16)));
        }
        return Printable(Name, 29, false);
    }

    bool CheckEntryPassword(const FNativeWadCharacterEntry& Entry, const FString& Password)
    {
        return Entry.PasswordHash.IsEmpty() ? Password.IsEmpty()
            : PasswordDigest(Entry.PasswordSalt, Password).Equals(Entry.PasswordHash, ESearchCase::IgnoreCase);
    }

    bool SaveRoster(UNativeWadCharacterRoster& Roster, FString& Error)
    {
        if (Store(&Roster, RosterFilename())) { return true; }
        Error = TEXT("Could not save the character list.");
        return false;
    }

    bool RequireEntry(const UNativeWadCharacterRoster* Roster, int32 Slot, FString& Error)
    {
        if (!Roster) { return false; }
        if (!NativeWadCharacters::IsValidSlot(Slot)) { Error = TEXT("Choose one of the five character slots."); return false; }
        if (!Roster->Slots[Slot].bOccupied) { Error = TEXT("Character not available."); return false; }
        return true;
    }

    bool EmptySlot(UNativeWadCharacterRoster* Roster, int32 Slot, FString& Error)
    {
        if (!Roster) { return false; }
        if (!NativeWadCharacters::IsValidSlot(Slot)) { Error = TEXT("Choose one of the five character slots."); return false; }
        if (Roster->Slots[Slot].bOccupied)
        { Error = TEXT("Character slot filled - Delete character first."); return false; }
        if (UGameplayStatics::DoesSaveGameExist(NativeWadCharacters::CanonicalSlot(Slot),0))
        { Error = TEXT("A character checkpoint already occupies this slot. It has been preserved."); return false; }
        return true;
    }

    void StampIdentity(UNativeWadCheckpoint& Save, int32 Slot, const FString& Name)
    {
        FURL Options(nullptr, *(Save.LevelPackage + TEXT("?") + Save.PlayerOptions), TRAVEL_Absolute);
        Options.AddOption(*FString::Printf(TEXT("WadCharacterSlot=%d"), Slot));
        Options.AddOption(*(TEXT("WadNameHex=") + EncodeName(Name)));
        Save.PlayerOptions = FString::Join(Options.Op, TEXT("?"));
    }
}

UNativeWadCharacterRoster::UNativeWadCharacterRoster() { Slots.SetNum(NativeWadCharacters::SlotCount); }

bool NativeWadCharacters::IsValidSlot(int32 Slot) { return Slot >= 0 && Slot < SlotCount; }

bool NativeWadCharacters::ValidateName(const FString& Name, FString& Error)
{
    if (Printable(Name,24,false)) { return true; }
    Error = Name.IsEmpty() ? TEXT("Please enter a character name") : TEXT("Use up to 24 printable characters for the name.");
    return false;
}

bool NativeWadCharacters::ValidatePassword(const FString& Password, FString& Error)
{
    if (Printable(Password,12,true)) { return true; }
    Error = TEXT("Use up to 12 printable characters for the password.");
    return false;
}

FString NativeWadCharacters::CanonicalSlot(int32 Slot)
{ return IsValidSlot(Slot) ? StoragePrefix + FString::Printf(TEXT("NativeWadCharacter%d"), Slot) : FString(); }

FString NativeWadCharacters::LegacySlot() { return StoragePrefix + UNativeWadCheckpoint::Slot; }

UNativeWadCharacterRoster* NativeWadCharacters::LoadRoster(FString& Error)
{
    Error.Reset();
    if (!UGameplayStatics::DoesSaveGameExist(RosterFilename(),0)) { return NewObject<UNativeWadCharacterRoster>(); }
    auto* Roster = Cast<UNativeWadCharacterRoster>(UGameplayStatics::LoadGameFromSlot(RosterFilename(),0));
    if (!Roster || Roster->Version != 1 || Roster->Slots.Num() != SlotCount)
    { Error = TEXT("The character list is not compatible. Existing saves have been preserved."); return nullptr; }
    for (const auto& Entry : Roster->Slots)
    {
        if (!Entry.bOccupied)
        {
            if (!Entry.Name.IsEmpty() || !Entry.PasswordHash.IsEmpty() || !Entry.PasswordSalt.IsEmpty())
            { Error = TEXT("The character list contains an invalid empty slot."); return nullptr; }
            continue;
        }
        if (!Printable(Entry.Name,29,false) || Entry.Class < 0 || Entry.Class >= NativeWadRules::CharacterClassCount
            || (Entry.PasswordHash.IsEmpty() != Entry.PasswordSalt.IsEmpty())
            || (!Entry.PasswordHash.IsEmpty() && (Entry.PasswordHash.Len()!=40 || Entry.PasswordSalt.Len()!=32
                || !IsHex(Entry.PasswordHash) || !IsHex(Entry.PasswordSalt))))
        { Error = TEXT("The character list contains invalid character data."); return nullptr; }
    }
    return Roster;
}

UNativeWadCheckpoint* NativeWadCharacters::LoadPreview(int32 Slot, FString& Error)
{
    auto* Roster = LoadRoster(Error);
    if (!RequireEntry(Roster,Slot,Error)) { return nullptr; }
    auto* Save = ReadValidatedCheckpoint(CanonicalSlot(Slot));
    if (!Save) { Error = TEXT("Character not available."); return nullptr; }
    const FURL Options(nullptr, *(Save->LevelPackage + TEXT("?") + Save->PlayerOptions), TRAVEL_Absolute);
    int32 SavedSlot = INDEX_NONE, Class = INDEX_NONE;
    FString Name;
    if (!LexTryParseString(SavedSlot,Options.GetOption(TEXT("WadCharacterSlot="),TEXT(""))) || SavedSlot != Slot
        || !LexTryParseString(Class,Options.GetOption(TEXT("WadClass="),TEXT(""))) || Class != Roster->Slots[Slot].Class
        || !DecodeName(Options.GetOption(TEXT("WadNameHex="),nullptr),Name) || Name != Roster->Slots[Slot].Name)
    { Error = TEXT("The character checkpoint does not match its slot. Existing saves have been preserved."); return nullptr; }
    return Save;
}

bool NativeWadCharacters::InitializeRosterFromLegacy(FString& Error)
{
    Error.Reset();
    // The roster's existence is the migration marker, including an empty roster
    // left by confirmed deletion. Never recreate that character from its backup.
    if (UGameplayStatics::DoesSaveGameExist(RosterFilename(),0)) { return LoadRoster(Error)!=nullptr; }
    if (!UGameplayStatics::DoesSaveGameExist(LegacySlot(),0)) { return true; }
    const auto* Legacy=ReadValidatedCheckpoint(LegacySlot());
    if (!Legacy)
    { Error=TEXT("The legacy checkpoint is not compatible. Its original file has been preserved.");return false; }
    const FURL Options(nullptr,*(Legacy->LevelPackage+TEXT("?")+Legacy->PlayerOptions),TRAVEL_Absolute);
    FString Name=TEXT("Adventurer");
    const FString Encoded=Options.GetOption(TEXT("WadNameHex="),TEXT(""));
    const FString Plain=Options.GetOption(TEXT("WadName="),TEXT(""));
    if (!Encoded.IsEmpty())
    {
        if (!DecodeName(*Encoded,Name))
        { Error=TEXT("The legacy character name is not compatible. Its original file has been preserved.");return false; }
    }
    else if (!Plain.IsEmpty())
    {
        if (!Printable(Plain,29,false))
        { Error=TEXT("The legacy character name is not compatible. Its original file has been preserved.");return false; }
        Name=Plain;
    }
    // AdoptLegacy copies the full checkpoint and stamps identity without calling
    // class creation, granting equipment, or rewriting the source legacy file.
    return AdoptLegacy(0,Name,Error);
}

bool NativeWadCharacters::ReadPreview(int32 Slot, FNativeWadCharacterPreview& Preview, FString& Error)
{
    const auto* Save = LoadPreview(Slot,Error);
    if (!Save) { return false; }
    const FURL Options(nullptr, *(Save->LevelPackage + TEXT("?") + Save->PlayerOptions), TRAVEL_Absolute);
    const auto Stat = [&Options](const TCHAR* Key, int32& Value)
    { return LexTryParseString(Value,Options.GetOption(Key,TEXT(""))); };
    FNativeWadCharacterPreview Result;
    if (!DecodeName(Options.GetOption(TEXT("WadNameHex="),nullptr),Result.Name)
        || !Stat(TEXT("WadClass="),Result.Class) || !Stat(TEXT("WadLevel="),Result.Level)
        || !Stat(TEXT("WadXP="),Result.Experience) || !Stat(TEXT("WadNextXP="),Result.NextExperience)
        || !Stat(TEXT("WadHealth="),Result.Health) || !Stat(TEXT("WadMaxHealth="),Result.MaxHealth)
        || !Stat(TEXT("WadMana="),Result.Mana) || !Stat(TEXT("WadMaxMana="),Result.MaxMana))
    { Error = TEXT("The saved character statistics are not compatible."); return false; }
    if (Result.Level<1 || Result.Level>255 || Result.Experience<0 || Result.NextExperience<NativeWadRules::FirstLevelThreshold
        || Result.MaxHealth<1 || Result.MaxHealth>30000 || Result.Health<0 || Result.Health>Result.MaxHealth
        || Result.MaxMana<0 || Result.MaxMana>30000 || Result.Mana<0 || Result.Mana>Result.MaxMana)
    { Error = TEXT("The saved character statistics are outside their supported range."); return false; }
    TArray<FString> Attributes;
    FString(Options.GetOption(TEXT("WadAttributes="),TEXT(""))).ParseIntoArray(Attributes,TEXT(","));
    if (Attributes.Num()!=NativeWadRules::AttributeCount) { Error=TEXT("The saved character attributes are not compatible."); return false; }
    for (const auto& Attribute : Attributes)
    {
        int32 Value = 0;
        if (!LexTryParseString(Value,*Attribute) || Value < 0 || Value > 100)
        { Error = TEXT("The saved character attributes are not compatible."); return false; }
        Result.Attributes.Add(Value);
    }
    TArray<FString> ItemTypes;
    FString(Options.GetOption(TEXT("WadItems="),TEXT(""))).ParseIntoArray(ItemTypes,TEXT(","));
    for (const auto& ItemType:ItemTypes)
    {
        int32 Type=0;
        if (!LexTryParseString(Type,*ItemType)||Type<=0||Type>MAX_uint16)
        { Error=TEXT("The saved character inventory is not compatible.");return false; }
        Result.CarriedItems.Add(Type);
    }
    if (!Stat(TEXT("WadReady="),Result.ReadySlot) || Result.ReadySlot<INDEX_NONE
        || Result.ReadySlot>=Result.CarriedItems.Num())
    { Error=TEXT("The saved ready-hand slot is not compatible.");return false; }
    // Empty inventories omit all three lists in MakeTravelOptions. Match the
    // player's empty-slot defaults without granting a starter kit or rewriting
    // the save. A partially missing equipment record must still fail below.
    if (!Options.HasOption(TEXT("WadItems")) && !Options.HasOption(TEXT("WadWorn"))
        && !Options.HasOption(TEXT("WadJewelry")))
    {
        Result.WornSlots.Init(INDEX_NONE, NativeWadRules::EquipmentSlotCount);
        Preview = MoveTemp(Result);
        return true;
    }
    TArray<FString> Worn;
    FString(Options.GetOption(TEXT("WadWorn="),TEXT(""))).ParseIntoArray(Worn,TEXT(","));
    if (Worn.Num()!=NativeWadRules::EquipmentSlotCount)
    { Error=TEXT("The saved character equipment is not compatible.");return false; }
    for (const auto& Index:Worn)
    {
        int32 Value=INDEX_NONE;
        if (!LexTryParseString(Value,*Index)||Value<INDEX_NONE||Value>=Result.CarriedItems.Num())
        { Error=TEXT("The saved character equipment is not compatible.");return false; }
        Result.WornSlots.Add(Value);
    }
    Preview = MoveTemp(Result);
    return true;
}

bool NativeWadCharacters::CheckPassword(int32 Slot, const FString& Password, FString& Error)
{
    if (!ValidatePassword(Password,Error)) { return false; }
    const auto* Roster = LoadRoster(Error);
    if (!RequireEntry(Roster,Slot,Error)) { return false; }
    if (CheckEntryPassword(Roster->Slots[Slot],Password)) { return true; }
    Error = TEXT("Incorrect password. Try again.");
    return false;
}

bool NativeWadCharacters::ChangePassword(int32 Slot, const FString& OldPassword, const FString& NewPassword, FString& Error)
{
    if (!ValidatePassword(NewPassword,Error) || !CheckPassword(Slot,OldPassword,Error)) { return false; }
    auto* Roster = LoadRoster(Error);
    if (!RequireEntry(Roster,Slot,Error)) { return false; }
    auto& Entry = Roster->Slots[Slot];
    Entry.PasswordSalt = NewPassword.IsEmpty() ? FString() : FGuid::NewGuid().ToString(EGuidFormats::Digits);
    Entry.PasswordHash = NewPassword.IsEmpty() ? FString() : PasswordDigest(Entry.PasswordSalt,NewPassword);
    return SaveRoster(*Roster,Error);
}

FString NativeWadCharacters::ResolveCheckpointSlot(const ANativeWadPlayer& Player, const FString& Requested)
{
    if (Requested.IsEmpty()) { return IsValidSlot(Player.GetCharacterSlot()) ? CanonicalSlot(Player.GetCharacterSlot()) : LegacySlot(); }
    // Explicit review saves are plain filenames. Reject filesystem aliases
    // before the numeric-profile guard, including Windows trailing-dot/space
    // normalization and directory/drive-relative paths.
    if (Requested != Requested.TrimStartAndEnd() || Requested.Contains(TEXT("/"))
        || Requested.Contains(TEXT("\\")) || Requested.Contains(TEXT(":")) || Requested.Contains(TEXT(".")))
    { return FString(); }
    for (const TCHAR Character : Requested) { if (Character < 32) { return FString(); } }
    if (Requested.Equals(RosterFilename(),ESearchCase::IgnoreCase)) { return FString(); }
    for (int32 Slot=0;Slot<SlotCount;++Slot)
    {
        if (Requested.Equals(BackupFilename(Slot),ESearchCase::IgnoreCase)) { return FString(); }
        if (Requested.Equals(CanonicalSlot(Slot),ESearchCase::IgnoreCase))
        { return Player.GetCharacterSlot()==Slot ? CanonicalSlot(Slot) : FString(); }
    }
    return Requested;
}

bool NativeWadCharacters::WriteCanonical(const ANativeWadPlayer& Player, UNativeWadCheckpoint& Save, FString& Error)
{
    const int32 Slot = Player.GetCharacterSlot();
    if (!IsValidSlot(Slot) || !Printable(Player.GetCharacterName(),29,false))
    { Error = TEXT("The active character identity is not compatible."); return false; }
    auto* Roster = LoadRoster(Error);
    if (!Roster) { return false; }
    auto& Entry = Roster->Slots[Slot];
    const FNativeWadCharacterEntry OldEntry=Entry;
    if (!Entry.bOccupied && CreatingSlot!=Slot)
    { Error=TEXT("This character slot is no longer active. Choose or create a character first.");return false; }
    if (Entry.bOccupied && (Entry.Name!=Player.GetCharacterName() || Entry.Class!=Player.GetCharacterClass()))
    { Error = TEXT("A different character already owns this slot."); return false; }
    const FString Filename = CanonicalSlot(Slot);
    const bool bPrevious = UGameplayStatics::DoesSaveGameExist(Filename,0);
    auto* Previous = bPrevious ? ReadValidatedCheckpoint(Filename) : nullptr;
    if ((!Entry.bOccupied && bPrevious) || (bPrevious && !Previous))
    { Error = TEXT("An existing character checkpoint has been preserved instead of overwritten."); return false; }
    StampIdentity(Save,Slot,Player.GetCharacterName());
    if (!Store(&Save,Filename)) { Error = TEXT("Could not save the character checkpoint."); return false; }
    Entry.bOccupied = true; Entry.Name=Player.GetCharacterName(); Entry.Class=Player.GetCharacterClass();
    if (SaveRoster(*Roster,Error)) { return true; }
    if (Previous) { Store(Previous,Filename); }
    else { UGameplayStatics::DeleteGameInSlot(Filename,0); }
    Entry=OldEntry;
    Store(Roster,RosterFilename());
    return false;
}

bool NativeWadCharacters::Delete(int32 Slot, const FString& Password, bool bConfirmed, FString& Error)
{
    if (!bConfirmed) { Error = TEXT("Character deletion canceled."); return false; }
    if (!CheckPassword(Slot,Password,Error)) { return false; }
    auto* Roster = LoadRoster(Error);
    if (!RequireEntry(Roster,Slot,Error)) { return false; }
    const FString Filename = CanonicalSlot(Slot);
    auto* Previous = ReadValidatedCheckpoint(Filename);
    if (!Previous || !Store(Previous,BackupFilename(Slot)))
    { Error = TEXT("Could not preserve the character before deleting it."); return false; }
    if (!UGameplayStatics::DeleteGameInSlot(Filename,0)) { Error = TEXT("Could not delete the character checkpoint."); return false; }
    const FNativeWadCharacterEntry OldEntry = Roster->Slots[Slot];
    Roster->Slots[Slot] = FNativeWadCharacterEntry();
    if (SaveRoster(*Roster,Error)) { return true; }
    Store(Previous,Filename);
    Roster->Slots[Slot]=OldEntry;
    Store(Roster,RosterFilename());
    return false;
}

bool NativeWadCharacters::BeginSlot(ANativeWadPlayer& Player, int32 Slot, const FString& Password, FString& Error)
{
    if (!CheckPassword(Slot,Password,Error)) { return false; }
    const auto* Save = LoadPreview(Slot,Error);
    if (!Save || !FPackageName::DoesPackageExist(Save->LevelPackage)) { Error=TEXT("Character not available."); return false; }
    if (IsValidSlot(Player.GetCharacterSlot()) || !Player.CanChooseWadClass())
    {
        const FString Preserve = IsValidSlot(Player.GetCharacterSlot()) ? FString()
            : StoragePrefix + TEXT("NativeWadLegacyBeforeCharacterSwitch-") + FGuid::NewGuid().ToString(EGuidFormats::Digits);
        if (!Player.SaveWadCheckpoint(Preserve)) { Error=TEXT("Could not save the current character before switching."); return false; }
    }
    // Saving the current avatar may have just replaced this same canonical
    // slot with a newer map (for example, returning from L30 to Town). Never
    // travel using the detached pre-save preview's stale destination.
    Save = LoadPreview(Slot,Error);
    if (!Save || !FPackageName::DoesPackageExist(Save->LevelPackage))
    { Error=TEXT("Character not available.");return false; }
    UGameplayStatics::OpenLevel(&Player,FName(Save->LevelPackage),true,TEXT("WadLoad=")+CanonicalSlot(Slot));
    return true;
}

bool NativeWadCharacters::AdoptLegacy(int32 Slot, const FString& Name, FString& Error)
{
    if (!Printable(Name,29,false)) { Error=TEXT("The legacy character name is not compatible."); return false; }
    auto* Roster=LoadRoster(Error);
    if (!EmptySlot(Roster,Slot,Error)) { return false; }
    auto* Save=ReadValidatedCheckpoint(LegacySlot());
    if (!Save) { Error=TEXT("No compatible legacy checkpoint was found."); return false; }
    FURL Options(nullptr,*(Save->LevelPackage+TEXT("?")+Save->PlayerOptions),TRAVEL_Absolute);
    int32 Class=INDEX_NONE;
    if (!LexTryParseString(Class,Options.GetOption(TEXT("WadClass="),TEXT(""))) || Class<0 || Class>=NativeWadRules::CharacterClassCount)
    { Error=TEXT("The legacy character class is not compatible."); return false; }
    // Adoption copies already owned state. It must never run class creation or
    // migrate a historical character into another common starter grant.
    Options.AddOption(TEXT("WadCreated=1"));
    Save->PlayerOptions=FString::Join(Options.Op,TEXT("?"));
    StampIdentity(*Save,Slot,Name);
    if (!Store(Save,CanonicalSlot(Slot))) { Error=TEXT("Could not copy the legacy character."); return false; }
    auto& Entry=Roster->Slots[Slot];Entry.bOccupied=true;Entry.Name=Name;Entry.Class=Class;
    if (SaveRoster(*Roster,Error)) { return true; }
    UGameplayStatics::DeleteGameInSlot(CanonicalSlot(Slot),0);
    return false;
}

bool ANativeWadPlayer::CreateNamedWadCharacter(int32 Slot, int32 Class, const FString& Name)
{
    FString Error;
    if (!IsInWadTown() || IsDefeated() || Class<0 || Class>=NativeWadRules::CharacterClassCount
        || !NativeWadCharacters::ValidateName(Name,Error))
    { ShowInteractionMessage(Error.IsEmpty()?TEXT("A character must be created from Town."):Error);return false; }
    auto* Roster=NativeWadCharacters::LoadRoster(Error);
    if (!EmptySlot(Roster,Slot,Error)) { ShowInteractionMessage(Error);return false; }
    auto* Travel=GetGameInstance()->GetSubsystem<UNativeWadTravelState>();
    if (!Travel) { return false; }
    const bool bKeepLegacyBackup=CharacterSlot==INDEX_NONE&&bWadCharacterCreated;
    const FString Backup=StoragePrefix+TEXT("NativeWadBeforeCharacterCreation-")+FGuid::NewGuid().ToString(EGuidFormats::Digits);
    if (!SaveWadCheckpoint(Backup)) { ShowInteractionMessage(TEXT("Could not save the current character before creating another."));return false; }
    auto* Before=NativeWadCharacters::ReadValidatedCheckpoint(Backup);
    if (!Before) { return false; }
    const int32 PreviousArrival=Travel->ArrivingFromMap;
    const auto RestoreBefore=[&]()
    {
        Travel->VisitedLevels=Before->VisitedLevels;Travel->CompletedLevels=Before->CompletedLevels;
        Travel->Quest=Before->Quest;Travel->JournalPages=Before->JournalPages;Travel->PlayerNotes=Before->PlayerNotes;
        Travel->IdentifiedItemTypes=Before->IdentifiedItemTypes;Travel->bItemIdentificationRecorded=Before->bItemIdentificationRecorded;
        Travel->ArrivingFromMap=PreviousArrival;
        CarriedItems.Reset();CarriedObjectData=FWadCarriedObjectState();bCarriedObjectDataInitialized=false;bCarriedObjectDataValid=true;
        ReadTravelOptions(FURL(nullptr,*(Before->LevelPackage+TEXT("?")+Before->PlayerOptions),TRAVEL_Absolute));
        RestoreItemIdentification(Before->IdentifiedItemTypes,Before->bItemIdentificationRecorded);
        NeedsTime=Before->NeedsTime;TickItemStatuses(0.0f);
    };
    Travel->VisitedLevels.Reset();Travel->CompletedLevels.Reset();Travel->Quest=FWadQuestProgress();
    Travel->JournalPages.Reset();Travel->PlayerNotes.Reset();Travel->IdentifiedItemTypes.Reset();Travel->bItemIdentificationRecorded=false;
    Travel->ArrivingFromMap=0;
    CarriedItems.Reset();CarriedObjectData=FWadCarriedObjectState();bCarriedObjectDataInitialized=false;bCarriedObjectDataValid=true;
    IdentifiedItemTypes.Reset();bItemIdentificationInitialized=false;
    const auto& Rules=NativeWadRules::CharacterClasses[Class];
    const int32 StartingHealth=(10+Rules.Base[NativeWadRules::ConstitutionAttribute]/2)*100;
    const int32 StartingMana=Rules.Base[NativeWadRules::MagicAttribute]*100;
    const FString Options=FString::Printf(TEXT("/Game/Maps/WadTown?WadClass=%d?WadCreated=0?WadRuneRules=1?WadLevel=1?WadXP=0?WadNextXP=%d")
        TEXT("?WadMaxHealth=%d?WadHealth=%d?WadMaxMana=%d?WadMana=%d?WadFood=2000?WadWater=2000?WadCasts=0?WadDefeated=0")
        TEXT("?WadPoison=0?WadParalysis=0?WadItems=?WadReady=-1?WadMouseHand=-1?WadOwnedEffects=1?WadFlightOwners=1?WadAmmoReserve=0,0,0,0,0,0,0")
        TEXT("?WadHour=14?WadCharacterSlot=%d?WadNameHex=%s"),Class,NativeWadRules::FirstLevelThreshold,StartingHealth,StartingHealth,StartingMana,StartingMana,Slot,*EncodeName(Name));
    ReadTravelOptions(FURL(nullptr,*Options,TRAVEL_Absolute));
    CharacterName=Name;CharacterSlot=Slot;NeedsTime=0.0;QuakeTime=0.0;LastWadThievingTime=0.0;
    bOnWaterSurface=bOnLavaSurface=false;LavaDamageTime=0.0;
    AcidSectorDamageTime=NativeWadRules::SourceSectorDamageTicks/double(NativeWadRules::TicksPerSecond);
    Runes.Reset();bClearRunesOnNextEntry=false;ColorFlash=FWadColorFlash();ManaFeedback=FWadManaFeedback();
    NextMeleeTime=0.0;LastMeleeRawDamage=0;bLastMeleeCritical=false;bInventoryOpen=false;
    NextConcealmentRoll=0.0;bConcealed=false;
    bRestoreCheckpointOnTick=bRestoreVisitedOnTick=false;bCheckpointRestored=false;
    TGuardValue<int32> Creating(CreatingSlot,Slot);
    if (!ChooseWadClass(Class) || !SaveWadCheckpoint())
    {
        RestoreBefore();ShowInteractionMessage(TEXT("Could not save the new character. The previous character has been restored."));
        return false;
    }
    TickItemStatuses(0.0f);
    if (!bKeepLegacyBackup) { UGameplayStatics::DeleteGameInSlot(Backup,0); }
    return true;
}

void NativeWadCharacters::RecordCheckpointWrite(const FString& Slot)
{
    if (!StoragePrefix.IsEmpty() && Slot.StartsWith(StoragePrefix)) { TestWrites.Add(Slot); }
}

void ANativeWadPlayer::ForgetDeletedWadCharacter(int32 Slot)
{
    if (CharacterSlot!=Slot || !NativeWadCharacters::IsValidSlot(Slot)) { return; }
    FString Error;
    const auto* Roster=NativeWadCharacters::LoadRoster(Error);
    if (!Roster || Roster->Slots[Slot].bOccupied) { return; }
    if (auto* Travel=GetGameInstance()->GetSubsystem<UNativeWadTravelState>())
    {
        Travel->VisitedLevels.Reset();Travel->CompletedLevels.Reset();Travel->Quest=FWadQuestProgress();
        Travel->JournalPages.Reset();Travel->PlayerNotes.Reset();Travel->IdentifiedItemTypes.Reset();
        Travel->bItemIdentificationRecorded=false;Travel->ArrivingFromMap=0;
    }
    CarriedItems.Reset();CarriedObjectData=FWadCarriedObjectState();
    bCarriedObjectDataInitialized=false;bCarriedObjectDataValid=true;
    IdentifiedItemTypes.Reset();bItemIdentificationInitialized=false;
    const FString Options=FString::Printf(TEXT("/Game/Maps/WadTown?WadClass=0?WadCreated=0?WadRuneRules=1?WadLevel=1?WadXP=0?WadNextXP=%d")
        TEXT("?WadMaxHealth=2200?WadHealth=2200?WadMaxMana=2500?WadMana=2500?WadFood=2000?WadWater=2000?WadCasts=0?WadDefeated=0")
        TEXT("?WadPoison=0?WadParalysis=0?WadItems=?WadReady=-1?WadMouseHand=-1?WadOwnedEffects=1?WadFlightOwners=1?WadCharacterSlot=-1?WadNameHex="),
        NativeWadRules::FirstLevelThreshold);
    ReadTravelOptions(FURL(nullptr,*Options,TRAVEL_Absolute));
    CharacterName.Reset();CharacterSlot=INDEX_NONE;NeedsTime=0.0;QuakeTime=0.0;LastWadThievingTime=0.0;
    Runes.Reset();bClearRunesOnNextEntry=false;ColorFlash=FWadColorFlash();ManaFeedback=FWadManaFeedback();
    bOnWaterSurface=bOnLavaSurface=false;LavaDamageTime=0.0;NextMeleeTime=0.0;
    bRestoreCheckpointOnTick=bRestoreVisitedOnTick=false;bCheckpointRestored=false;bInventoryOpen=false;
    NextConcealmentRoll=0.0;bConcealed=false;TickItemStatuses(0.0f);
}

#if WITH_DEV_AUTOMATION_TESTS
NativeWadCharacters::FScopedTestStorage::FScopedTestStorage()
    :PreviousPrefix(StoragePrefix),PreviousWrites(MoveTemp(TestWrites))
{
    StoragePrefix=TEXT("NativeCharacterTest-")+FGuid::NewGuid().ToString(EGuidFormats::Digits)+TEXT("-");
    TestWrites.Reset();
}

NativeWadCharacters::FScopedTestStorage::~FScopedTestStorage()
{
    for (const auto& Slot:TestWrites) { UGameplayStatics::DeleteGameInSlot(Slot,0); }
    UGameplayStatics::DeleteGameInSlot(LegacySlot(),0);
    TestWrites=MoveTemp(PreviousWrites);StoragePrefix=PreviousPrefix;
}
#endif
