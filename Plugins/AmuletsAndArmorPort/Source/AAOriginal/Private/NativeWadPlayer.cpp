#include "NativeWadOptions.h"
#include "NativeWadCoop.h"
#include "NativeWadGameplayRng.h"
#include "NativeWadWeaponAudio.h"
#include "NativeWadControls.h"
#include "NativeWadEffectClock.h"
#include "NativeWadItemFeedback.h"
#include "NativeWadPlayer.h"
#include "NativeWadEquipmentFeedback.h"
#include "NativeWadDamageFeedback.h"
#include "NativeWadPicking.h"
#include "NativeWadPlayerVoice.h"
#include "NativeWadReviewProgress.h"

#include "Algo/AnyOf.h"
#include "Algo/Count.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"
#include "NativeWadCheckpoint.h"
#include "NativeWadEncounter.h"
#include "NativeWadHudData.h"
#include "NativeWadNightVision.h"
#include "NativeWadLevel.h"
#include "NativeWadImport.h"
#include "NativeWadMovement.h"
#include "NativeWadScenery.h"
#include "NativeWadSpellFeedback.h"
#include "NativeWadTown.h"
#include "TimerManager.h"

namespace
{
    const FKey RuneKeys[] = {EKeys::NumPadOne, EKeys::NumPadTwo, EKeys::NumPadThree, EKeys::NumPadFour, EKeys::NumPadFive,
        EKeys::NumPadSix, EKeys::NumPadSeven, EKeys::NumPadEight, EKeys::NumPadNine};
}

using namespace NativeWadRules;

ANativeWadPlayer::ANativeWadPlayer(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer.SetDefaultSubobjectClass<UNativeWadMovement>(CharacterMovementComponentName))
{
    bReplicates=true;
    bAlwaysRelevant=true;
    SpawnCollisionHandlingMethod=ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
    GetCapsuleComponent()->InitCapsuleSize(CapsuleRadius, CapsuleHalfHeight);
    GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
    GetCapsuleComponent()->SetCollisionResponseToChannel(ANativeWadLevel::WaterSurfaceChannel, ECR_Ignore);
    GetCapsuleComponent()->SetCollisionResponseToChannel(ANativeWadLevel::LavaSurfaceChannel, ECR_Ignore);
    BaseEyeHeight = 22.0f;
    bUseControllerRotationYaw = true;
    GetCharacterMovement()->MaxWalkSpeed = 190.0f;
    GetCharacterMovement()->JumpZVelocity = float(SourceVerticalSpeed(19200));
    // Leave collision tolerance for source sector steps with a full player capsule.
    GetCharacterMovement()->MaxStepHeight = 44.0f;
    ViewCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FirstPersonCamera"));
    ViewCamera->SetupAttachment(GetCapsuleComponent());
    ViewCamera->SetRelativeLocation(FVector(0, 0, BaseEyeHeight));
    ViewCamera->bUsePawnControlRotation = true;
    ConfigureWadExposure(ViewCamera->PostProcessSettings);
    ViewCamera->SetPostProcessBlendWeight(1.0f);
}

void ANativeWadPlayer::CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult)
{
    UpdateNightVisionRendering();
    Super::CalcCamera(DeltaTime, OutResult);
    // VIEW.C's pending smack changes this rendered view only, once per frame.
    OutResult.Rotation.Yaw+=FWadDamageView::Degrees(DamageView.ConsumeForView(GFrameCounter,GetWorld()&&GetWorld()->IsPaused()));
    OutResult.PerspectiveNearClipPlane = 1.0f;
}

void ANativeWadPlayer::BeginPlay()
{
    Super::BeginPlay();
    ReviveTransform = GetActorTransform();
    if (const auto* Catalog=UNativeWadHudData::LoadCatalog();Catalog&&Catalog->NightVisionPostProcess)
    { NativeWadNightVision::PrimeRendering(*Catalog->NightVisionPostProcess); }
    if (auto* Travel = GetGameInstance()->GetSubsystem<UNativeWadTravelState>())
    {
        Travel->UpdateBackgroundMusic(*GetWorld());
    }
    if (TActorIterator<ANativeWadLevel> Level(GetWorld()); Level)
    {
        NativeLevel = *Level;
    }
    if (GetNetMode()!=NM_Standalone)
    {
        bRestoreVisitedOnTick=false;
        if (GetNetMode()==NM_Client)
        {
            // Non-seamless server travel can spend several seconds waiting
            // for the next listen map. The previous server has disconnected
            // and cannot acknowledge any more predicted movement.
            GetGameInstance()->OnNotifyPreClientTravel().AddWeakLambda(this,
                [this](const FString&,ETravelType,bool bSeamless)
                {
                    if (!bSeamless && IsLocallyControlled()) { GetCharacterMovement()->SetComponentTickEnabled(false); }
                });
        }
        GetCharacterMovement()->DisableMovement();
        GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn,ECR_Ignore);
        return;
    }
    ReadTravelOptions(GetWorld()->URL);
    // The player's timed effects and initial concealment roll must be ready
    // before live WAD encounters receive their first Tick after level travel.
    TickItemStatuses(0.0f);
    bRestoreCheckpointOnTick = GetWorld()->URL.HasOption(TEXT("WadLoad")) || GetWorld()->URL.HasOption(TEXT("WadAbortQuest"));
    if (!bRestoreCheckpointOnTick && !GetWorld()->URL.HasOption(TEXT("WadPhysicalCoins")))
    {
        MoveLegacyCoinsToPurse();
    }
    if (IsInWadTown())
    {
        GetCharacterMovement()->DisableMovement();
    }
}

void ANativeWadPlayer::ReadTravelOptions(const FURL& URL,bool bLiveUpdate)
{
    Runes.Reset();
    bClearRunesOnNextEntry=false;
    if (!bLiveUpdate)
    {
        ColorFlash.Reset();
        DamageView.Reset();
        ManaFeedback.Reset();
        ColorFlash.UpdateClock(GetWorld()->GetTimeSeconds());
        ManaFeedback.UpdateClock(GetWorld()->GetTimeSeconds());
    }
    CharacterName.Reset();
    CharacterSlot = INDEX_NONE;
    if (const TCHAR* Hex = URL.GetOption(TEXT("WadNameHex="), nullptr))
    {
        const FString Encoded(Hex);
        if (Encoded.Len() <= 58 && Encoded.Len() % 2 == 0)
        {
            for (int32 I = 0; I < Encoded.Len(); I += 2)
            {
                if (!FChar::IsHexDigit(Encoded[I]) || !FChar::IsHexDigit(Encoded[I+1])) { CharacterName.Reset(); break; }
                const int32 Ch = FParse::HexDigit(Encoded[I])*16 + FParse::HexDigit(Encoded[I+1]);
                if (Ch < 32 || Ch > 126) { CharacterName.Reset(); break; }
                CharacterName.AppendChar(TCHAR(Ch));
            }
        }
    }
    if (const TCHAR* Slot = URL.GetOption(TEXT("WadCharacterSlot="), nullptr))
    {
        int32 Parsed;
        if (LexTryParseString(Parsed, Slot) && Parsed >= 0 && Parsed < 5) { CharacterSlot = Parsed; }
    }
    if (!bLiveUpdate)
    {
        MagicMap = FWadMagicMap();
        MagicMapLines.Reset();
        MagicMapGeometryRevision = MAX_uint32;
        MagicMapObserverLine = MagicMapObserverSample = 0;
    }
    TravelHour.Reset();
    double Hour;
    if (const TCHAR* Option = URL.GetOption(TEXT("WadHour="), nullptr);
        Option && LexTryParseString(Hour, Option) && FMath::IsFinite(Hour))
    {
        TravelHour = Hour;
    }
    const auto ReadStat = [&URL](const TCHAR* Key, int32& Stat, int32 Low, int32 High)
    {
        int32 Value = 0;
        if (const TCHAR* Option = URL.GetOption(Key, nullptr); Option && LexTryParseString(Value, Option))
        {
            Stat = FMath::Clamp(Value, Low, High);
        }
    };
    CharacterClass = PriestClass;
    ReadStat(TEXT("WadClass="), CharacterClass, 0, UE_ARRAY_COUNT(CharacterClasses) - 1);
    const FWadCharacterClass& Class = CharacterClasses[CharacterClass];
    FMemory::Memcpy(Attributes, Class.Base, sizeof(Attributes));
    const int32 ClassHealth = (10 + Class.Base[ConstitutionAttribute] / 2) * 100;
    const int32 ClassMana = Class.Base[MagicAttribute] * 100;
    MaxHealth = Health = ClassHealth;
    MaxMana = Mana = ClassMana;
    ReadStat(TEXT("WadLevel="), CharacterLevel, 1, 100);
    ReadStat(TEXT("WadNextXP="), ExperienceNeeded, FirstLevelThreshold, MAX_int32);
    ReadStat(TEXT("WadMaxHealth="), MaxHealth, ClassHealth, 30000);
    ReadStat(TEXT("WadMaxMana="), MaxMana, ClassMana, 30000);
    ReadStat(TEXT("WadHealth="), Health, 0, MaxHealth);
    const TCHAR* DefeatedOption = URL.GetOption(TEXT("WadDefeated="), nullptr);
    // Older saves could not represent a living zero-health player. Modern state
    // is authoritative even after a ward expired while the player stayed alive.
    bDefeated = DefeatedOption ? FCString::Strcmp(DefeatedOption, TEXT("0")) != 0 : Health == 0;
    ReadStat(TEXT("WadMana="), Mana, 0, MaxMana);
    ReadStat(TEXT("WadFood="), Food, 0, MaxFood);
    ReadStat(TEXT("WadWater="), Water, 0, MaxFood);
    ReadStat(TEXT("WadXP="), Experience, 0, MAX_int32);
    ReadStat(TEXT("WadCasts="), SuccessfulCasts, 0, MAX_int32);
    ReadStat(TEXT("WadPoison="), PoisonLevel, 0, MAX_int16);
    int32 SavedAcid=0;ReadStat(TEXT("WadAcidCount="),SavedAcid,0,MAX_uint16);AcidDamageCount=uint16(SavedAcid);
    SelectedAmmo = 0;
    FMemory::Memzero(AmmoReserve);
    ReadStat(TEXT("WadAmmo="), SelectedAmmo, 0, UE_ARRAY_COUNT(CrossbowAmmo) - 1);
    if (const TCHAR* Value = URL.GetOption(TEXT("WadAmmoReserve="), nullptr))
    {
        TArray<FString> Values;
        FString(Value).ParseIntoArray(Values, TEXT(","));
        for (int32 Index = 0; Index < FMath::Min(Values.Num(), int32(UE_ARRAY_COUNT(AmmoReserve))); ++Index)
        {
            AmmoReserve[Index] = FMath::Clamp(FCString::Atoi(*Values[Index]), 0, int32(MAX_uint16));
        }
    }
    const auto ReadDuration = [&URL](const TCHAR* Key, double Limit)
    {
        double Seconds = 0.0;
        if (const TCHAR* Option = URL.GetOption(Key, nullptr);
            Option && LexTryParseString(Seconds, Option) && FMath::IsFinite(Seconds))
        {
            return FMath::Clamp(Seconds, 0.0, Limit);
        }
        return 0.0;
    };
    FlightSeconds = ReadDuration(TEXT("WadFlight="), FlyingScrollSeconds);
    WaterWalkSeconds = ReadDuration(TEXT("WadWaterWalk="), 8400.0 / TicksPerSecond);
    FeatherfallSeconds = ReadDuration(TEXT("WadFeatherfall="), FeatherfallPotionSeconds);
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(ShieldSeconds); ++Index)
    {
        ShieldSeconds[Index] = ReadDuration(*FString::Printf(TEXT("WadShield%d="), Index), ShieldPotionSeconds);
    }
    for (int32 Index = 0; Index < ItemStatusCount; ++Index)
    {
        ItemStatusSeconds[Index] = ReadDuration(*FString::Printf(TEXT("WadEffect%d="), Index), 1200.0);
        const int32 PowerLimit = Index == HealthRegenStatus || Index == ManaRegenStatus ? 28000 : 120;
        ReadStat(*FString::Printf(TEXT("WadEffectPower%d="), Index), ItemStatusPower[Index], -PowerLimit, PowerLimit);
    }
    if (const TCHAR* Option = URL.GetOption(TEXT("WadParalysis="), nullptr))
    {
        double Seconds = 0.0;
        if (LexTryParseString(Seconds, Option) && FMath::IsFinite(Seconds))
        {
            ParalysisSeconds = FMath::Clamp(Seconds, 0.0, 10.0);
        }
    }
    if (const TCHAR* Value = URL.GetOption(TEXT("WadAttributes="), nullptr))
    {
        TArray<FString> Values;
        FString(Value).ParseIntoArray(Values, TEXT(","));
        if (Values.Num() == AttributeCount)
        {
            for (int32 Index = 0; Index < AttributeCount; ++Index)
            {
                int32 Attribute = 0;
                if (LexTryParseString(Attribute, *Values[Index]))
                {
                    Attributes[Index] = FMath::Clamp(Attribute, Class.Base[Index], 100);
                }
            }
        }
    }
    SelectedInventorySlot = INDEX_NONE; // Old saves had no retained mouse-hand location.
    if (const TCHAR* Value = URL.GetOption(TEXT("WadItems="), nullptr))
    {
        CarriedItems.Reset();
        TArray<FString> Items;
        FString(Value).ParseIntoArray(Items, TEXT(","));
        for (const FString& Entry : Items)
        {
            int32 Type;
            if (LexTryParseString(Type, *Entry) && Type > 0 && Type <= MAX_uint16)
            {
                CarriedItems.Add(Type);
            }
        }
    }
    ReadStat(TEXT("WadReady="), ReadySlot, INDEX_NONE, CarriedItems.Num() - 1);
    if (ReadySlot == INDEX_NONE && URL.GetOption(TEXT("WadReady="), nullptr) == nullptr)
    {
        int32 OldWeapon = 0;
        ReadStat(TEXT("WadWeapon="), OldWeapon, 0, IronDagger);
        if (OldWeapon == IronDagger)
        {
            ReadySlot = CarriedItems.Find(IronDagger);
        }
    }
    if (CarriedItems.IsValidIndex(ReadySlot) && !CanUseWadItem(CarriedItems[ReadySlot]))
    {
        ReadySlot = INDEX_NONE;
    }
    const TCHAR* Created = URL.GetOption(TEXT("WadCreated="), nullptr);
    bWadCharacterCreated = Created ? FCString::Atoi(Created) != 0
        : URL.HasOption(TEXT("WadCreated")) || !CarriedItems.IsEmpty() || Experience > 0 || CharacterLevel > 1;
    if (bWadCharacterCreated && !URL.HasOption(TEXT("WadRuneRules")))
    {
        // Earlier port saves assumed unrestricted rune access. Install only the original class's starter runes once.
        if (const UNativeWadHudData* Catalog = UNativeWadHudData::LoadCatalog(); Catalog && Catalog->StartingEquipment.IsValidIndex(CharacterClass))
        {
            for (const int32 Type : Catalog->StartingEquipment[CharacterClass].Items)
            {
                if (IsRuneItem(Type) && GetItemCount(Type) == 0) { CarriedItems.Add(Type); }
            }
        }
    }
    if (CarriedItems.IsValidIndex(ReadySlot) && IsRuneItem(CarriedItems[ReadySlot])) { ReadySlot = INDEX_NONE; }
    for (int32& Worn : WornSlots)
    {
        Worn = INDEX_NONE;
    }
    for (int32& Worn : JewelrySlots) { Worn = INDEX_NONE; }
    if (const TCHAR* Option = URL.GetOption(TEXT("WadWorn="), nullptr))
    {
        TArray<FString> Parsed;
        FString(Option).ParseIntoArray(Parsed, TEXT(","));
        for (int32 Location = 0; Location < FMath::Min(Parsed.Num(), int32(EquipmentSlotCount)); ++Location)
        {
            int32 Slot;
            if (LexTryParseString(Slot, *Parsed[Location]) && CarriedItems.IsValidIndex(Slot) && Slot != ReadySlot
                && !IsWornInventorySlot(Slot))
            {
                const FWadInventoryDetails* Details = GetItemRules(CarriedItems[Slot]);
                if (Details && CanUseWadItem(CarriedItems[Slot])
                    && (Details->ArmorSlot == Location || (Location == RightArmSlot && Details->ArmorSlot == LeftArmSlot)))
                {
                    WornSlots[Location] = Slot;
                }
            }
        }
    }
    if (const TCHAR* Option = URL.GetOption(TEXT("WadJewelry="), nullptr))
    {
        TArray<FString> Parsed;
        FString(Option).ParseIntoArray(Parsed, TEXT(","));
        for (int32 Location = 0; Location < FMath::Min(Parsed.Num(), int32(JewelrySlotCount)); ++Location)
        {
            int32 Slot;
            if (!LexTryParseString(Slot, *Parsed[Location]) || !CarriedItems.IsValidIndex(Slot)
                || Slot == ReadySlot || IsWornInventorySlot(Slot)) { continue; }
            const FWadInventoryDetails* Details = GetItemRules(CarriedItems[Slot]);
            const int32 Required = Location == NeckSlot ? NeckSlot : Ring1Slot;
            if (Details && Details->JewelrySlot == Required && CanUseWadItem(CarriedItems[Slot]))
            {
                JewelrySlots[Location] = Slot;
            }
        }
    }
    if (const TCHAR* Option = URL.GetOption(TEXT("WadMouseHand="), nullptr))
    {
        int32 Slot = INDEX_NONE;
        if (LexTryParseString(Slot, Option) && FString(Option) == LexToString(Slot)
            && CarriedItems.IsValidIndex(Slot) && Slot != ReadySlot
            && !IsWornInventorySlot(Slot) && !IsRuneItem(CarriedItems[Slot]))
        { SelectedInventorySlot = Slot; }
    }
    RestoreCarriedObjectData(URL);
    RestoreFlightEquipmentOwners(URL);
    const TCHAR* BagPayload=URL.GetOption(TEXT("WadBagLayout="),nullptr);
    if(!BagPayload&&URL.HasOption(TEXT("WadBagLayout"))){BagPayload=TEXT("");}
    RestoreBagLayout(BagPayload);
    ReadStat(TEXT("WadBagPage="),BagPage,0,BagLayout.PageCount()-1);
    RestoreTimedEffects(URL.GetOption(TEXT("WadOwnedEffects="), nullptr));
    if (const TCHAR* MapState = URL.GetOption(TEXT("WadMagicMap="), nullptr))
    { if (!MagicMap.Decode(MapState)) { UE_LOG(LogTemp, Warning, TEXT("Rejected invalid character magic-map state.")); } }
    SynchronizeMagicMapOwners();
    if (IsDefeated()) { GetCharacterMovement()->DisableMovement(); }
    else if (!IsInWadTown() && GetCharacterMovement()->MovementMode == MOVE_None)
    { GetCharacterMovement()->SetMovementMode(MOVE_Falling); }
}

void ANativeWadPlayer::SetupPlayerInputComponent(UInputComponent* Input)
{
    Super::SetupPlayerInputComponent(Input);
    const auto BindAction=[this,Input](FName Action,void(ANativeWadPlayer::*Method)(),bool bAlt=false)
    {
        const FKey Key=NativeWadOptions::GetGameplayKey(Action);
        if(Key.IsValid()){Input->BindKey(FInputChord(Key,bAlt?EModifierKey::Alt:EModifierKey::None),IE_Pressed,this,Method);}
    };
    for(int32 I=0;I<UE_ARRAY_COUNT(RuneKeys);++I)
    {
        const FKey Key=NativeWadOptions::GetGameplayKey(*FString::Printf(TEXT("Rune%d"),I+1));
        if(!Key.IsValid()){continue;}
        FInputKeyBinding Binding(FInputChord(Key),IE_Pressed);
        Binding.KeyDelegate.GetDelegateForManualSet().BindWeakLambda(this,[this,I]
        {
            auto* PC = GetController<APlayerController>();
            if (PC && (PC->IsInputKeyDown(EKeys::LeftAlt) || PC->IsInputKeyDown(EKeys::RightAlt))) { return; }
            if (auto* HUD = PC ? PC->GetHUD<ANativeWadHUD>() : nullptr; HUD && !HUD->AllowsBannerInput()) { return; }
            EnterRuneKey(RuneKeys[I]);
        });
        Input->KeyBindings.Add(MoveTemp(Binding));
    }
    FInputKeyBinding RightMouse(FInputChord(EKeys::RightMouseButton), IE_Pressed);
    RightMouse.KeyDelegate.GetDelegateForManualSet().BindWeakLambda(this, [this]
    {
        if(bMouseLook){CastRejuvenate();return;}
        if(auto* PC=GetController<APlayerController>()){if(auto* HUD=PC->GetHUD<ANativeWadHUD>()){HUD->BeginPointerLook();}}
    });
    Input->KeyBindings.Add(MoveTemp(RightMouse));
    FInputKeyBinding RightRelease(FInputChord(EKeys::RightMouseButton),IE_Released);
    RightRelease.KeyDelegate.GetDelegateForManualSet().BindWeakLambda(this,[this]
    {
        if(auto* PC=GetController<APlayerController>())
        {
            FVector2D Point(-1,-1);PC->GetMousePosition(Point.X,Point.Y);
            if(auto* HUD=PC->GetHUD<ANativeWadHUD>()){HUD->EndPointerLook(Point);}
        }
    });
    Input->KeyBindings.Add(MoveTemp(RightRelease));
    FInputKeyBinding LeftRelease(FInputChord(EKeys::LeftMouseButton), IE_Released);
    LeftRelease.bExecuteWhenPaused = true;
    LeftRelease.KeyDelegate.GetDelegateForManualSet().BindWeakLambda(this,[this]
    {
        if (auto* PC = GetController<APlayerController>())
        {
            FVector2D Point(-1,-1);
            PC->GetMousePosition(Point.X, Point.Y);
            if (auto* HUD = PC->GetHUD<ANativeWadHUD>()) { HUD->ReleasePointer(Point); }
        }
    });
    Input->KeyBindings.Add(MoveTemp(LeftRelease));
    BindAction(TEXT("AbortSpell"), &ANativeWadPlayer::RuneBackspace);
    if (!IsInWadTown() || NativeWadOptions::GetGameplayKey(TEXT("CastSpell")) != EKeys::Enter)
    {
        BindAction(TEXT("CastSpell"), &ANativeWadPlayer::CastRejuvenate);
    }
    if (IsInWadTown())
    {
        SetMouseLook(false);
        Input->BindKey(EKeys::F5, IE_Pressed, this, &ANativeWadPlayer::WadSave);
        Input->BindKey(EKeys::F9, IE_Pressed, this, &ANativeWadPlayer::WadLoad);
        Input->BindKey(EKeys::Left, IE_Pressed, this, &ANativeWadPlayer::TownSelectPrevious);
        Input->BindKey(EKeys::Right, IE_Pressed, this, &ANativeWadPlayer::TownSelectNext);
        Input->BindKey(EKeys::Up, IE_Pressed, this, &ANativeWadPlayer::TownScrollUp);
        Input->BindKey(EKeys::Down, IE_Pressed, this, &ANativeWadPlayer::TownScrollDown);
        Input->BindKey(EKeys::MouseScrollUp, IE_Pressed, this, &ANativeWadPlayer::TownScrollUp);
        Input->BindKey(EKeys::MouseScrollDown, IE_Pressed, this, &ANativeWadPlayer::TownScrollDown);
        Input->BindKey(FInputChord(EKeys::Q, EModifierKey::Alt), IE_Pressed, this, &ANativeWadPlayer::TownQuest);
        Input->BindKey(FInputChord(EKeys::N, EModifierKey::Alt), IE_Pressed, this, &ANativeWadPlayer::TownCharacter);
        Input->BindKey(FInputChord(EKeys::I, EModifierKey::Alt), IE_Pressed, this, &ANativeWadPlayer::TownInn);
        Input->BindKey(FInputChord(EKeys::C, EModifierKey::Alt), IE_Pressed, this, &ANativeWadPlayer::TownInnCommons);
        Input->BindKey(FInputChord(EKeys::L, EModifierKey::Alt), IE_Pressed, this, &ANativeWadPlayer::TownInnLarge);
        Input->BindKey(FInputChord(EKeys::U, EModifierKey::Alt), IE_Pressed, this, &ANativeWadPlayer::TownInnSuite);
        Input->BindKey(FInputChord(EKeys::S, EModifierKey::Alt), IE_Pressed, this, &ANativeWadPlayer::TownStore);
        Input->BindKey(FInputChord(EKeys::B, EModifierKey::Alt), IE_Pressed, this, &ANativeWadPlayer::TownBank);
        Input->BindKey(EKeys::Enter, IE_Pressed, this, &ANativeWadPlayer::TownConfirm);
        Input->BindKey(EKeys::Escape, IE_Pressed, this, &ANativeWadPlayer::TownCancel);
        Input->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &ANativeWadPlayer::TownClick);
        return;
    }
    const FKey MapKeys[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six,EKeys::Seven};
    for(int32 I=0;I<UE_ARRAY_COUNT(MapKeys);++I)
    {
        const FKey Key=NativeWadOptions::GetGameplayKey(*FString::Printf(TEXT("Map%d"),I+1));
        if(!Key.IsValid()){continue;}
        FInputKeyBinding Binding(FInputChord(Key),IE_Pressed);
        Binding.KeyDelegate.GetDelegateForManualSet().BindWeakLambda(this,[this,I,MapKeys]{MagicMapCommand(MapKeys[I]);});
        Input->KeyBindings.Add(MoveTemp(Binding));
    }
    BindAction(TEXT("Use"),&ANativeWadPlayer::UsePressed);
    Input->BindKey(EKeys::F5,IE_Pressed,this,&ANativeWadPlayer::WadSave);
    Input->BindKey(EKeys::F9,IE_Pressed,this,&ANativeWadPlayer::WadLoad);
    Input->BindKey(EKeys::Escape,IE_Pressed,this,&ANativeWadPlayer::EscapePressed).bExecuteWhenPaused=true;
    Input->BindKey(EKeys::LeftMouseButton,IE_Pressed,this,&ANativeWadPlayer::ClickPressed).bExecuteWhenPaused=true;
    BindAction(TEXT("Attack"),&ANativeWadPlayer::UseReadyHand);
    BindAction(TEXT("InventoryAlt"),&ANativeWadPlayer::ToggleInventory,true);
    BindAction(TEXT("FinancesAlt"),&ANativeWadPlayer::ToggleFinances,true);
    BindAction(TEXT("Inventory"),&ANativeWadPlayer::ToggleInventory);
    BindAction(TEXT("Drop"),&ANativeWadPlayer::DropInventoryItem);
    BindAction(TEXT("MessagesUp"),&ANativeWadPlayer::ScrollMessagesUp);
    BindAction(TEXT("MessagesDown"),&ANativeWadPlayer::ScrollMessagesDown);
    if(const FKey Key=NativeWadOptions::GetGameplayKey(TEXT("MessagesUp"));Key.IsValid()){Input->BindKey(Key,IE_Repeat,this,&ANativeWadPlayer::ScrollMessagesUp);}
    if(const FKey Key=NativeWadOptions::GetGameplayKey(TEXT("MessagesDown"));Key.IsValid()){Input->BindKey(Key,IE_Repeat,this,&ANativeWadPlayer::ScrollMessagesDown);}
    Input->BindKey(EKeys::MouseScrollUp,IE_Pressed,this,&ANativeWadPlayer::InventoryPageUp);
    Input->BindKey(EKeys::MouseScrollDown,IE_Pressed,this,&ANativeWadPlayer::InventoryPageDown);
    BindAction(TEXT("MouseLook"),&ANativeWadPlayer::ToggleMouseLook);
    if(const FKey Key=NativeWadOptions::GetGameplayKey(TEXT("Pause"));Key.IsValid()){Input->BindKey(Key,IE_Pressed,this,&ANativeWadPlayer::EscapePressed).bExecuteWhenPaused=true;}
    Input->BindAxisKey(EKeys::MouseX, this, &ANativeWadPlayer::LookYaw);
    Input->BindAxisKey(EKeys::MouseY, this, &ANativeWadPlayer::LookPitch);
    if(const FKey Key=NativeWadOptions::GetGameplayKey(TEXT("Jump"));Key.IsValid())
    {
        Input->BindKey(Key,IE_Pressed,this,&ANativeWadPlayer::PressWadJump);
        Input->BindKey(Key,IE_Released,this,&ANativeWadPlayer::ReleaseWadJump);
    }
}

void ANativeWadPlayer::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
#if WITH_EDITOR
    if (IsLocallyControlled()) { NativeWadCoop::ReviewTick(*this); }
#endif
    if (GetNetMode()!=NM_Standalone)
    {
        TickCoop();
        if (!bCoopReady || (!HasAuthority() && !IsLocallyControlled())) { return; }
        const auto* Session=GetGameInstance()->GetSubsystem<UNativeWadCoopSession>();
        if (Session->bDeparting || Session->bLeaving || NativeWadCoop::WaitingForParty(GetWorld())) { return; }
    }
    // AddAdditiveOffset composes, it does not replace: rebuild this frame's bob/quake once.
    ViewCamera->ClearAdditiveOffset();
    ColorFlash.UpdateClock(GetWorld()->GetTimeSeconds());
    ManaFeedback.UpdateClock(GetWorld()->GetTimeSeconds());
    if (bRestoreVisitedOnTick && GetController())
    {
        bRestoreVisitedOnTick = false;
        if (bRestoreCheckpointOnTick)
        {
            RestoreWadCheckpoint();
            // Checkpoint effects override the URL state; seed concealment from
            // that restored state before encounter actors can react to the player.
            TickItemStatuses(0.0f);
        }
        else
        {
            RestoreVisitedLevel();
        }
    }
    if (IsInWadTown())
    {
        if (GetNetMode()==NM_Standalone) { CompleteTownArrival(); }
        return;
    }
    TickMagicMap(DeltaSeconds); // Observation runs independently of display/effect activation.
    if (QuakeTime > 0.0)
    {
        QuakeTime = FMath::Max(0.0, QuakeTime - DeltaSeconds);
        const double Phase = GetWorld()->GetTimeSeconds() * 22.0;
        if (QuakeTime > 0.0)
        {
            ViewCamera->AddAdditiveOffset(FTransform(FVector(5 * FMath::Sin(Phase), 5 * FMath::Sin(1.3 * Phase),
                5 * FMath::Cos(0.8 * Phase))), 0.0f);
        }
    }
    if (const APlayerController* Player = Cast<APlayerController>(GetController()); Player && Player->IsLocalController())
    {
        if(!bInventoryOpen&&!IsDefeated())
        {
            const auto& Preferences=NativeWadOptions::GetGameplayPreferences();
            const float Turn=float(Player->IsInputKeyDown(NativeWadOptions::GetGameplayKey(TEXT("TurnRight"))))-float(Player->IsInputKeyDown(NativeWadOptions::GetGameplayKey(TEXT("TurnLeft"))));
            const bool bSidestep=Player->IsInputKeyDown(NativeWadOptions::GetGameplayKey(TEXT("Sidestep")));
            const bool bSlower=Player->IsInputKeyDown(NativeWadOptions::GetGameplayKey(TEXT("Slower")));
            FRotator Rotation=Player->GetControlRotation();bool bChanged=false;
            if(Turn!=0&&!bSidestep){Rotation.Yaw+=Turn*Preferences.KeyboardTurnDegrees*DeltaSeconds*(bSlower?0.5f:1.0f);bChanged=true;}
            const float Look=float(Player->IsInputKeyDown(NativeWadOptions::GetGameplayKey(TEXT("LookUp"))))-float(Player->IsInputKeyDown(NativeWadOptions::GetGameplayKey(TEXT("LookDown"))));
            const bool bCenter=Player->IsInputKeyDown(NativeWadOptions::GetGameplayKey(TEXT("CenterView")));
            if(Look!=0||bCenter){Rotation.Pitch=NativeWadControls::KeyboardLookPitch(Rotation.Pitch,Look,DeltaSeconds,bCenter);bChanged=true;}
            if(bChanged){const_cast<APlayerController*>(Player)->SetControlRotation(Rotation);}
            if(Preferences.bHeadBob&&QuakeTime<=0&&GetCharacterMovement()->IsMovingOnGround())
            { ViewCamera->AddAdditiveOffset(FTransform(FVector(0,0,FMath::Sin(GetWorld()->GetTimeSeconds()*12.0)*FMath::Min(2.0,GetVelocity().Size2D()/100.0))),0.0f); }
        }
    }
    if (const auto* Player=GetController<APlayerController>(); Player && (HasAuthority() || IsLocallyControlled()))
    {
        // UPDATE.C continues EffectUpdate while dead. Timed ownership must not
        // freeze until revival, but a defeated pawn must remain immobile.
        if (HasAuthority()) { TickItemStatuses(float(NativeWadEffectClock::ModeDelta(DeltaSeconds,IsInWadTown(),UGameplayStatics::IsGamePaused(this)))); }
        if (IsDefeated()) { return; }
        const float Forward = float(Player->IsInputKeyDown(NativeWadOptions::GetGameplayKey(TEXT("Forward")))) - float(Player->IsInputKeyDown(NativeWadOptions::GetGameplayKey(TEXT("Backward"))));
        float Right = float(Player->IsInputKeyDown(NativeWadOptions::GetGameplayKey(TEXT("StrafeRight")))) - float(Player->IsInputKeyDown(NativeWadOptions::GetGameplayKey(TEXT("StrafeLeft"))));
        if(Player->IsInputKeyDown(NativeWadOptions::GetGameplayKey(TEXT("Sidestep"))))
        {
            Right=FMath::Clamp(Right+float(Player->IsInputKeyDown(NativeWadOptions::GetGameplayKey(TEXT("TurnRight"))))
                -float(Player->IsInputKeyDown(NativeWadOptions::GetGameplayKey(TEXT("TurnLeft")))),-1.0f,1.0f);
        }
        UCharacterMovementComponent* Movement = GetCharacterMovement();
        const bool bFlying = CanFly();
        if (bFlying && !Movement->IsFlying())
        {
            Movement->SetMovementMode(MOVE_Flying);
        }
        else if (!bFlying && Movement->IsFlying())
        {
            Movement->SetMovementMode(MOVE_Falling);
        }
        if (IsLocallyControlled() && !bInventoryOpen)
        {
            MoveInViewDirection(Forward, Right);
        }
        if (IsLocallyControlled() && bFlying)
        {
            // The original jump input thrusts upward while the effect is active.
            const bool bAscending = !bInventoryOpen && Player->IsInputKeyDown(NativeWadOptions::GetGameplayKey(TEXT("Jump")));
            AddMovementInput(FVector::UpVector, bAscending ? 1.0f : -0.35f);
        }
        if (const ANativeWadLevel* Level = NativeLevel.Get())
        {
            UpdateWaterWalking(*Level);
            UpdateLavaWalking(*Level, HasAuthority() ? DeltaSeconds : 0.0f);
            if (HasAuthority() && !IsDefeated()) { TickAcidTerrain(*Level, DeltaSeconds); }
            if (HasAuthority() && !IsDefeated()) { AdvanceWadCrushDamage(*Level, DeltaSeconds); }
            if (IsDefeated())
            {
                return;
            }
            const FVector Feet = GetActorLocation() - FVector(0, 0, CapsuleHalfHeight);
            const FVector2D CurrentInput = Level->GetCurrentInput(Feet, bOnWaterSurface, bOnLavaSurface);
            AddMovementInput(FVector(CurrentInput.GetSafeNormal(), 0), CurrentInput.Size());
        }
        if (!HasAuthority()) { return; }
        if (ShouldShowEncounterHUD())
        {
            TickNeeds(DeltaSeconds);
        }
        if (IsDefeated()) { return; }
        if (ANativeWadLevel* Level = NativeLevel.Get())
        {
            Level->CheckActivitySector(*this, LastActivitySector);
        }
        CheckLevelLink();
    }
}

void ANativeWadPlayer::CheckLevelLink()
{
    const ANativeWadLevel* Level = NativeLevel.Get();
    if (!Level || Level->GetLevelLinks().IsEmpty())
    {
        return;
    }
    const int32 LinkIndex = Level->FindLevelLinkAt(FVector2D(GetActorLocation()));
    const bool bEntered = bCheckedLevelLink && LinkIndex != INDEX_NONE && LinkIndex != LastLevelLink;
    LastLevelLink = LinkIndex;
    bCheckedLevelLink = true;
    if (!bEntered)
    {
        return;
    }
    const FAAWadNativeLevelLink& Link = Level->GetLevelLinks()[LinkIndex];
    if (Link.CampaignForm == NativeWadTown::Form)
    {
        if (!OpenWadTown())
        {
            ShowInteractionMessage(TEXT("Town is unavailable."));
        }
        return;
    }
    if (Link.CampaignForm != 0)
    {
        ShowInteractionMessage(FString::Printf(TEXT("The exit leads to campaign form %d."), Link.CampaignForm));
        UE_LOG(LogTemp, Display, TEXT("Entered sector %d for WAD campaign form %d. Native form handling is pending."),
            Link.Sector, Link.CampaignForm);
        return;
    }
    const FString Package = Link.Destination.ToSoftObjectPath().GetLongPackageName();
    if (!FPackageName::DoesPackageExist(Package))
    {
        UE_LOG(LogTemp, Warning, TEXT("WAD level link in sector %d needs the native destination %s."), Link.Sector, *Package);
        return;
    }
    UE_LOG(LogTemp, Display, TEXT("Entered WAD level link sector %d (thing %d), loading %s."),
        Link.Sector, Link.SourceThing, *Package);
    TravelToWadLevel(Link.Destination);
}

void ANativeWadPlayer::TravelToWadLevel(const TSoftObjectPtr<UWorld>& Destination)
{
    if (!HasAuthority()) { return; }
    if (IsDefeated()) { return; }
    if (UNativeWadTravelState* Travel = GetGameInstance()->GetSubsystem<UNativeWadTravelState>();
        Travel && Travel->Quest.Active != INDEX_NONE)
    {
        const int32 Map = NativeWadTown::MapNumber(Destination.ToSoftObjectPath().GetLongPackageName());
        if (Map > 0)
        {
            Travel->Quest.ResumeMaps.Add(Travel->Quest.Active, Map);
        }
    }
    ArchiveDeparture();
    if (GetNetMode()!=NM_Standalone)
    {
        NativeWadCoop::Travel(*this,Destination.ToSoftObjectPath().GetLongPackageName());
        return;
    }
    UGameplayStatics::OpenLevelBySoftObjectPtr(this, Destination, true, MakeTravelOptions());
}

FString ANativeWadPlayer::MakeTravelOptions(bool bLiveUpdate) const
{
    FString Options = FString::Printf(TEXT("WadHealth=%d?WadMana=%d?WadFood=%d?WadWater=%d?WadXP=%d?WadReady=%d?WadCasts=%d")
        TEXT("?WadLevel=%d?WadNextXP=%d?WadMaxHealth=%d?WadMaxMana=%d?WadPoison=%d?WadParalysis=%.6f?WadAttributes=%s"),
        Health, Mana, Food, Water, Experience, ReadySlot, SuccessfulCasts, CharacterLevel, ExperienceNeeded, MaxHealth, MaxMana,
        PoisonLevel, ParalysisSeconds, *FString::JoinBy(GetAttributes(), TEXT(","), [](int32 Value) { return LexToString(Value); }));
    Options += FString::Printf(TEXT("?WadDefeated=%d"), int32(bDefeated));
    Options += TEXT("?WadDeathTiming=1");
    const auto WriteDuration = [&Options](const TCHAR* Key, double Seconds)
    {
        if (Seconds > 0.0)
        {
            Options += FString::Printf(TEXT("?%s=%.6f"), Key, Seconds);
        }
    };
    Options += FString::Printf(TEXT("?WadClass=%d"), CharacterClass);
    FString NameHex;
    for (TCHAR Ch : CharacterName) { NameHex += FString::Printf(TEXT("%02X"), int32(Ch)); }
    Options += TEXT("?WadNameHex=") + NameHex;
    Options += FString::Printf(TEXT("?WadCharacterSlot=%d"), CharacterSlot);
    WriteDuration(TEXT("WadFlight"), FlightSeconds);
    Options += TEXT("?WadFlightOwners=") + EncodeFlightEquipmentOwners();
    // Older native readers conservatively suppress all gear if any owner is Earthbound.
    if (!SuppressedFlightEquipment.IsEmpty()) { Options += TEXT("?WadFlightSuppressed=1"); }
    if (SelectedAmmo != 0)
    {
        Options += FString::Printf(TEXT("?WadAmmo=%d"), SelectedAmmo);
    }
    if (Algo::AnyOf(AmmoReserve, [](int32 Quantity) { return Quantity > 0; }))
    {
        Options += TEXT("?WadAmmoReserve=") + FString::JoinBy(MakeArrayView(AmmoReserve), TEXT(","),
            [](int32 Quantity) { return LexToString(Quantity); });
    }
    WriteDuration(TEXT("WadWaterWalk"), WaterWalkSeconds);
    WriteDuration(TEXT("WadFeatherfall"), FeatherfallSeconds);
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(ShieldSeconds); ++Index)
    {
        WriteDuration(*FString::Printf(TEXT("WadShield%d"), Index), ShieldSeconds[Index]);
    }
    for (int32 Index = 0; Index < ItemStatusCount; ++Index)
    {
        if (ItemStatusSeconds[Index] > 0.0)
        {
            WriteDuration(*FString::Printf(TEXT("WadEffect%d"), Index), ItemStatusSeconds[Index]);
            Options += FString::Printf(TEXT("?WadEffectPower%d=%d"), Index, ItemStatusPower[Index]);
        }
    }
    Options += TEXT("?WadObjectData=") + (HasValidCarriedObjectData() ? CarriedObjectData.Encode(CarriedItems) : FString());
    Options += TEXT("?WadBagLayout=") + GetBagLayout().Encode(GetBagItems());
    Options += FString::Printf(TEXT("?WadBagPage=%d"),GetBagPage());
    Options += TEXT("?WadOwnedEffects=") + TimedEffects.Encode();
    if (!bLiveUpdate) { Options += TEXT("?WadMagicMap=") + MagicMap.Encode(); }
    if (const ANativeWadLevel* Level = NativeLevel.Get(); !bLiveUpdate && Level && Level->HasDaySky())
    {
        Options += FString::Printf(TEXT("?WadHour=%.9f"), Level->GetTimeOfDayHours());
    }
    else if (!bLiveUpdate && TravelHour.IsSet())
    {
        Options += FString::Printf(TEXT("?WadHour=%.9f"), TravelHour.GetValue());
    }
    if (!CarriedItems.IsEmpty())
    {
        Options += TEXT("?WadItems=") + FString::JoinBy(CarriedItems, TEXT(","), [](int32 Type) { return LexToString(Type); });
        Options += TEXT("?WadWorn=") + FString::JoinBy(MakeArrayView(WornSlots), TEXT(","), [](int32 Slot) { return LexToString(Slot); });
        Options += TEXT("?WadJewelry=") + FString::JoinBy(MakeArrayView(JewelrySlots), TEXT(","), [](int32 Slot) { return LexToString(Slot); });
        if (CarriedItems.ContainsByPredicate([](int32 Type) { return CoinValueCopper(Type) > 0; }))
        {
            Options += TEXT("?WadPhysicalCoins");
        }
    }
    Options += FString::Printf(TEXT("?WadCreated=%d?WadRuneRules=1"), bWadCharacterCreated);
    Options += FString::Printf(TEXT("?WadMouseHand=%d"), SelectedInventorySlot);
    Options+=FString::Printf(TEXT("?WadAcidCount=%d"),int32(AcidDamageCount));
    return Options;
}

int32 ANativeWadPlayer::GetWadGroundFriction(const UPrimitiveComponent* Support) const
{
    if (GetStatusPower(StickyFeetStatus) > 0) { return SourceNormalFriction; }
    if (const ANativeWadLevel* Level = NativeLevel.Get())
    { return Level->GetSupportingWadFriction(Support, GetActorLocation()); }
    return SourceNormalFriction;
}

void ANativeWadPlayer::MoveInViewDirection(float Forward, float Right)
{
    const FRotator Yaw(0.0, GetControlRotation().Yaw, 0.0);
    const FRotationMatrix Basis(Yaw);
    AddMovementInput(Basis.GetUnitAxis(EAxis::X), Forward);
    AddMovementInput(Basis.GetUnitAxis(EAxis::Y), Right);
}

FVector ANativeWadPlayer::GetPawnViewLocation() const
{
    return ViewCamera->GetComponentLocation();
}

bool ANativeWadPlayer::Use()
{
    if (!HasAuthority()) { if (bCoopReady) { ServerCoopAction(EWadCoopCommand::Use,0); } return bCoopReady; }
    if (IsDefeated() || bInventoryOpen)
    {
        return false;
    }
    const FVector Start = GetPawnViewLocation();
    const FVector Direction = GetControlRotation().Vector();
    if(NativeWadPicking::CollectFromView(*this)){return true;}
    for (TActorIterator<ANativeWadLevel> Level(GetWorld()); Level; ++Level)
    {
        if (Level->UseActivityFromView(*this) || Level->UseDoorFromView(Start, Direction, 112.0, this))
        {
            return true;
        }
    }
    return false;
}

void ANativeWadPlayer::UsePressed()
{
    Use();
}

void ANativeWadPlayer::AttackPressed()
{
    if (!HasAuthority()) { if (bCoopReady) { ServerCoopAction(EWadCoopCommand::Attack,0); } return; }
    const double Now = GetWorld()->GetTimeSeconds();
    if (IsDefeated() || Now < NextMeleeTime)
    {
        return;
    }
    const int32 Weapon = GetEquippedWeapon();
    const FWadInventoryDetails* Details = GetItemRules(Weapon);
    const bool bAuthored = Details && Details->HitFrame > 0 && Details->SwingFrames >= Details->HitFrame;
    const bool bDagger = Weapon == IronDagger;
    const int32 BaseDamage = bAuthored ? Details->WeaponDamage : bDagger ? DaggerWeaponDamage : 2;
    const int32 BaseSpeed = bAuthored ? Details->WeaponSpeed : bDagger ? DaggerWeaponSpeed : 0;
    const int32 HitFrame = bAuthored ? Details->HitFrame : bDagger ? 30 : 32;
    const int32 SwingFrames = bAuthored ? Details->SwingFrames : bDagger ? 50 : 46;
    const int32 Damage = MeleeBaseDamage(GetEffectiveAttribute(StrengthAttribute), BaseDamage, CharacterClass);
    // STATS.C supplies the 16.16 overlay speed, and the weapon's ANI supplies the timing.
    const int32 FrameSpeed = 40000 + FMath::Clamp(GetEffectiveAttribute(SpeedAttribute) + BaseSpeed, 0, 100) * 1100;
    const auto SecondsToFrame = [FrameSpeed](int32 Frame)
    {
        return FMath::DivideAndRoundUp(Frame * 65536, FrameSpeed) / TicksPerSecond;
    };
    NextMeleeTime = Now + SecondsToFrame(SwingFrames);
    NativeWadWeaponAudio::AttackStarted(*this);
    FTimerHandle HitTimer;
    GetWorldTimerManager().SetTimer(HitTimer, FTimerDelegate::CreateWeakLambda(this, [this, Damage]
        { ResolveMeleeHit(Damage); }), SecondsToFrame(HitFrame), false);
}

void ANativeWadPlayer::ResolveMeleeHit(int32 Damage)
{
    if(!NativeWadGameplayRng::HasAuthority(this)||NativeWadGameplayRng::IsRestorePending(this)){return;}
    LastMeleeRawDamage = 0;
    bLastMeleeCritical = false;
    if (IsDefeated())
    {
        return;
    }
    FHitResult Hit;
    const FVector Start = GetPawnViewLocation();
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(NativeWadMelee), true, this);
    if (GetWorld()->LineTraceSingleByChannel(Hit, Start,
        Start + GetControlRotation().Vector() * 78.0, ECC_Visibility, Query))
    {
        if (ANativeWadGuardian* Guardian = Cast<ANativeWadGuardian>(Hit.GetActor()))
        {
            const int32 DamageRoll = int32(NativeWadGameplayRng::Draw(this,EWadGameplayRng::Combat)&MAX_int32);
            const int32 CriticalRoll = NativeWadGameplayRng::Range(this,EWadGameplayRng::Combat,0,199);
            const FWadMeleeRoll Roll = ResolveMeleeRoll(Damage, GetEffectiveAttribute(AccuracyAttribute), DamageRoll, CriticalRoll);
            LastMeleeRawDamage = Roll.Damage;
            bLastMeleeCritical = Roll.bCritical;
            Guardian->TakeMeleeHit(*this, Roll.Damage);
            NativeWadWeaponAudio::MeleeContact(*this);
            UE_LOG(LogTemp, Display, TEXT("WAD melee hit: raw damage %d, critical=%d."), Roll.Damage, Roll.bCritical);
        }
    }
}

int32 ANativeWadPlayer::GetItemCount(int32 Type) const
{
    return Algo::Count(CarriedItems, Type);
}

bool ANativeWadPlayer::ShouldShowEncounterHUD() const
{
    const ANativeWadLevel* Level = NativeLevel.Get();
    return bInventoryOpen || !CarriedItems.IsEmpty() || Experience > 0 || (Level && Level->HasWadActivities());
}

FString ANativeWadPlayer::GetInteractionMessage() const
{
    // MESSAGE.C's alternate Town textbox retains its last message too.
    return InteractionMessage;
}

void ANativeWadPlayer::ShowInteractionMessage(FString Message)
{
    if (HasAuthority() && GuestState && bCoopReady) { ClientCoopMessage(Message.Left(512)); }
    MessageHistory.Add(Message);
    InteractionMessage = MoveTemp(Message);
}

void ANativeWadPlayer::ReceiveEncounterHit(int32 Damage)
{
    if (IsDefeated() || Damage <= 0) { return; }
    const int32 ReviewHealthBefore=Health,ReviewManaBefore=Mana;
    const bool bWard = GetStatusPower(DeathWardStatus) > 0;
    if (GetStatusPower(InvulnerableStatus) <= 0)
    {
        if (!bSuppressNextHurtVoice) { MakeWadVoiceSound(NativeWadPlayerVoice::Hurt(Damage,Health,FMath::RandRange(0,3))); }
        bSuppressNextHurtVoice = false;
        // STATS.C charges the FULL health hit only for strict overkill; an
        // exact-lethal hit reaches zero without charging ward mana.
        if (Damage > Health)
        {
            Health = 0;
            if (bWard) { RestoreWadVital(10, -Damage); }
        }
        else { Health -= Damage; }
    }
    NativeWadReviewProgress::RecordEncounterDamage(*this,Damage,ReviewHealthBefore,ReviewManaBefore,FlightSeconds);
    // Source raw health loss checks death even when invulnerability blocked
    // subtraction. Typed damage has its earlier independent invulnerability gate.
    if (Health == 0 && !bWard) { DefeatWadPlayer(Damage); }
}

void ANativeWadPlayer::DefeatWadPlayer(int32 Damage)
{
    if (IsDefeated()) { return; }
    NativeWadReviewProgress::RecordDefeat(*this,Damage,FlightSeconds);
    MakeWadVoiceSound(9032);
    // STATS.C primes vitals before ClientDied drops equipped items. Revival
    // later changes dead state/stance, not vitals or remaining effect owners.
    Health=MaxHealth;
    Mana=MaxMana/2;
    PoisonLevel=0;
    bDefeated = true;
    UE_LOG(LogTemp, Display, TEXT("WAD player defeated at %s by %d damage; poison %d, flight %.2f seconds."),
        *GetActorLocation().ToCompactString(), Damage, PoisonLevel, FlightSeconds);
    GetCharacterMovement()->DisableMovement();
    DropDefeatedItems();
    Runes.Reset();
    if (bInventoryOpen) { ToggleInventory(); }
    ShowInteractionMessage(TEXT("Defeated. Press Space to revive."));
}

void ANativeWadPlayer::PressWadJump()
{
    if(!IsDefeated()) { Jump(); }
}

void ANativeWadPlayer::ReleaseWadJump()
{
    StopJumping();
    if(IsDefeated()) { JumpOrRevive(); }
}

void ANativeWadPlayer::JumpOrRevive()
{
    if (!HasAuthority() && IsDefeated()) { if (bCoopReady) { ServerCoopAction(EWadCoopCommand::Revive,0); } return; }
    if (!IsDefeated())
    {
        Jump();
        return;
    }
    if (!NativeLevel.IsValid() || !GetController())
    {
        return;
    }
    const auto* Level=NativeLevel.Get();
    const int32 Sector=Level->FindWadSector(FVector2D(ReviveTransform.GetLocation()));
    FVector2D Heights;FVector Destination=ReviveTransform.GetLocation();
    if(!Level->GetSectorSurfaceHeights(Sector,Heights))
    {ShowInteractionMessage(TEXT("The level entrance is unavailable. Press Space to retry."));return;}
    Destination.Z=Level->GetActorLocation().Z+Level->GetWalkingHeight(Sector)+GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+2.0;
    const double Head=Destination.Z+GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    // OBJECT.C ObjectTeleport checks the destination's current walking floor
    // and occupancy. Native correction: stay defeated if no safe entrance can
    // be found, rather than reviving in place after four unsuccessful attempts.
    const UCapsuleComponent* Capsule=GetCapsuleComponent();
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(WadReviveEntrance),false,this);
    const FCollisionResponseParams Response(Capsule->GetCollisionResponseToChannels());
    // FindTeleportSpot may push above a blocker/ceiling; source teleportation
    // instead tests the exact destination. Do not allow that Z adjustment to
    // bypass the authored entrance's validated floor and headroom.
    if(Head>Level->GetActorLocation().Z+Heights.Y
        ||GetWorld()->OverlapBlockingTestByChannel(Destination,ReviveTransform.GetRotation(),Capsule->GetCollisionObjectType(),
            Capsule->GetCollisionShape(),Query,Response)
        ||!TeleportTo(Destination,ReviveTransform.Rotator(),false,true))
    {ShowInteractionMessage(TEXT("The level entrance is blocked. Press Space to retry."));return;}
    GetController()->SetControlRotation(ReviveTransform.Rotator());
    GetCharacterMovement()->StopMovementImmediately();
    GetCharacterMovement()->SetMovementMode(MOVE_Falling);
    bDefeated = false;
    LastActivitySector = INDEX_NONE;
    LastLevelLink = INDEX_NONE;
    ShowInteractionMessage(TEXT("Revived at the level entrance."));
}

void ANativeWadPlayer::ReceivePhysicalHit(int32 Damage)
{
    ReceiveTypedHit(Damage, NormalDamage);
}

void ANativeWadPlayer::ReceiveTypedHit(int32 Damage, uint8 DamageMask)
{
    if(!NativeWadGameplayRng::HasAuthority(this)||NativeWadGameplayRng::IsRestorePending(this)){return;}
    if (IsDefeated() || Damage <= 0) { return; }
    if (DamageMask & SpecialDamage)
    {
        NativeWadReviewProgress::RecordTypedDamage(*this,Damage,DamageMask,0,0,0,0,FlightSeconds,TEXT("special_control"));
        if (DamageMask == SpecialDamageFlag(ESpecialDamage::Push) || DamageMask == SpecialDamageFlag(ESpecialDamage::Pull)
            || DamageMask == SpecialDamageFlag(ESpecialDamage::Confuse)) { MakeWadVoiceSound(9031); }
        else if (DamageMask == SpecialDamageFlag(ESpecialDamage::Berserk)) { MakeWadVoiceSound(9034); }
        else if (DamageMask == SpecialDamageFlag(ESpecialDamage::Dispel)) { MakeWadVoiceSound(9030); }
        else if (DamageMask == SpecialDamageFlag(ESpecialDamage::Slow)) { MakeWadVoiceSound(9033); bSuppressNextHurtVoice=true; }
        const TArray<FWadTimedPlayerEffect> EffectsBefore = TimedEffects.GetEffects();
        if (DamageMask == SpecialDamageFlag(ESpecialDamage::Dispel))
        {
            // INVENTOR.C emits unconditional UNREADY stop messages first.
            // Equipped owners are computed separately and are not dispel candidates.
            const auto Equipped=NativeWadEquipmentFeedback::EquippedSlots(*this);
            NativeWadEquipmentFeedback::PresentUnready(*this,Equipped,SuppressedFlightEquipment);
            if (TimedEffects.Num() > 0) { TimedEffects.Dispel(NativeWadGameplayRng::Range(this,EWadGameplayRng::Combat,0,TimedEffects.Num()-1)); }
            RefreshTimedEffectCache();
            NativeWadSpellFeedback::PresentRemovedSpellEffects(*this,EffectsBefore,TimedEffects.GetEffects(),true);
            // Only source-gated startup/sheath/local-sound handlers are silent;
            // raw health charges and their ordinary consequences still occur.
            NativeWadEquipmentFeedback::FRebuildScope QuietReReady(*this);
            ReadyMagicMapRing(); // Source Dispel restores equipped READY effects after removing temporary magic.
            // EFFECT.C restores equipped READY effects after choosing a
            // temporary owner; the defense orb's health cost precedes its buff.
            ApplyReadiedDefenseOrbEffect();
            ApplyReadiedTypedItemEffect();
            // InventoryRestoreEquippedEffects sends a new READY to every surviving
            // equipped owner, even when Dispel found no temporary spell to remove.
            SuppressedFlightEquipment.Reset();
        }
        else if (DamageMask == SpecialDamageFlag(ESpecialDamage::Earthbind))
        {
            TimedEffects.RemoveKind(EWadTimedEffectKind::Flight);
            RefreshTimedEffectCache();
            SuppressFlightEquipmentOwners();
        }
        else if (DamageMask == SpecialDamageFlag(ESpecialDamage::Slow))
        {
            ApplyTimedEffect(FWadPlayerEffects::IncomingControlOwner, EWadTimedEffectKind::Status, SpeedStatus, -20, 30.0);
        }
        else if (DamageMask == SpecialDamageFlag(ESpecialDamage::Paralyze))
        {
            ReceiveTrapParalysis();
        }
        else if (DamageMask == SpecialDamageFlag(ESpecialDamage::Confuse) && GetController())
        {
            // EFFECT_REORIENT turns left by rand() in the original 16-bit angle space.
            FRotator Rotation = GetController()->GetControlRotation();
            Rotation.Yaw -= NativeWadGameplayRng::Range(this,EWadGameplayRng::Combat,0,32767) * (360.0 / 65536.0);
            GetController()->SetControlRotation(Rotation);
            ShowInteractionMessage(TEXT("You feel dizzy"));
        }
        if(DamageMask!=SpecialDamageFlag(ESpecialDamage::Dispel))
        {NativeWadSpellFeedback::PresentRemovedSpellEffects(*this,EffectsBefore,TimedEffects.GetEffects());}
        return;
    }
    // STATS.C handles special controls before invulnerability, but blocks all
    // ordinary damage and its poison/mana/inventory side effects afterward.
    if (GetStatusPower(InvulnerableStatus) > 0)
    {NativeWadReviewProgress::RecordTypedDamage(*this,Damage,DamageMask,0,0,0,0,FlightSeconds,TEXT("invulnerable"));return;}
    ApplyAcidInventoryDamage(Damage,DamageMask);
    // The source rolls one of the six armor locations for electricity, including the shield hand.
    const int32 ArmorClass = DamageMask & DamageFlag(EProjectileDamage::Electricity)
        ? GetArmorClass(NativeWadGameplayRng::Range(this,EWadGameplayRng::Combat,0,EquipmentSlotCount-1)) : 0;
    const FWadPlayerDamage Hit = ResolvePlayerDamage(Damage, DamageMask, GetResistanceMask(), ArmorClass, GetArmorRating());
    NativeWadReviewProgress::RecordTypedDamage(*this,Damage,DamageMask,Hit.Health,Hit.Mana,Hit.Poison,ArmorClass,FlightSeconds);
    if (Hit.Poison > 0)
    {
        // STATS.C warns only on the transition from unpoisoned to poisoned,
        // before the poison count changes. Additional hits do not spam it.
        if(PoisonLevel==0){ShowInteractionMessage(TEXT("^034You've been poisoned!!!"));}
        PoisonLevel = FMath::Min(MAX_int16, PoisonLevel + Hit.Poison);
    }
    if (Hit.Mana > 0) { RestoreWadVital(10, -Hit.Mana); }
    ReceiveEncounterHit(Hit.Health);
    DamageView.NotifyHit(Hit.Health,Health);
    NativeWadDamageFeedback::Present(*this,Hit.Health,DamageMask);
}

void ANativeWadPlayer::ReceiveTrapPoison(int32 Damage)
{
    ReceiveTypedHit(Damage, DamageFlag(EProjectileDamage::Poison));
}

void ANativeWadPlayer::ReceiveTrapParalysis()
{
    MakeWadVoiceSound(9033);
    if (IsDefeated()) { return; }
    // Share the source incoming owner with Slow; the saved legacy kind contributes SPEED_MOD -120, clamped to effective speed10.
    ApplyTimedEffect(FWadPlayerEffects::IncomingControlOwner, EWadTimedEffectKind::Paralysis, INDEX_NONE, 1, 10.0);

    ShowInteractionMessage(TEXT("Paralyzed"));
}

void ANativeWadPlayer::Jump()
{
    TryWadLeap(0);
}

int32 ANativeWadPlayer::GetWadJumpPower() const
{
    return SourceJumpPower(CharacterClass, GetStatusPower(JumpStatus));
}

bool ANativeWadPlayer::TryWadLeap(int32 ExtraPower)
{
    UCharacterMovementComponent* Movement = GetCharacterMovement();
    if (IsDefeated() || bInventoryOpen || ExtraPower < 0 || ExtraPower > 28000
        || (!Movement->IsMovingOnGround() && !CanFly())) { return false; }
    const uint16 Power = SourceLeapPower(GetWadJumpPower(), ExtraPower);
    Movement->JumpZVelocity = float(SourceVerticalSpeed(Power));
    const bool bAirborne = !Movement->IsMovingOnGround();
    if (!bAirborne)
    {
        if (FMath::RandRange(0,1)==0) { MakeWadVoiceSound(NativeWadPlayerVoice::Jump(0,FMath::RandRange(0,2))); }
    }
    const int32 Thrust = bAirborne ? (Power >> 2) + (Power >> 3) : Power;
    Movement->Velocity.Z += SourceVerticalSpeed(Thrust);
    Movement->SetMovementMode(CanFly() ? MOVE_Flying : MOVE_Falling);
    return true;
}

bool ANativeWadPlayer::BlinkWadForward(int32 Distance)
{
    if (IsDefeated() || bInventoryOpen || Distance <= 0 || Distance > 28000) { return false; }
    UCharacterMovementComponent* Movement = GetCharacterMovement();
    const FVector Before = GetActorLocation();
    const FVector Velocity = Movement->Velocity;
    const FVector Direction = FRotator(0.0, GetControlRotation().Yaw, 0.0).Vector();
    FHitResult Hit;
    // Sweep the entire capsule along the horizontal path. Blocked Blink may
    // make partial progress, but never jumps across an intervening wall.
    Movement->SafeMoveUpdatedComponent(Direction * Distance, GetActorQuat(), true, Hit);
    Movement->Velocity = Velocity;
    Movement->bJustTeleported = true;
    Movement->bForceNextFloorCheck = true;
    return !GetActorLocation().Equals(Before);
}

void ANativeWadPlayer::StartWadEarthquake(double Duration)
{
    QuakeTime = Duration;
    ShowInteractionMessage(TEXT("The ground shakes around you!!"));
}

void ANativeWadPlayer::UpdateWaterWalking(const ANativeWadLevel& Level)
{
    const bool bRequested = HasEquippedItem(WaterWalkRing) || WaterWalkSeconds > 0.0;
    if (bRequested == bOnWaterSurface)
    {
        return;
    }
    const FVector Position = GetActorLocation();
    const TOptional<double> Surface = Level.FindWaterSurfaceZ(Position);
    if (bRequested)
    {
        const double StandingZ = Surface.Get(0.0) + GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
        if (Surface.IsSet() && Position.Z < StandingZ)
        {
            // Rise from the submerged floor before enabling the water surface for this pawn.
            SetActorLocation(FVector(Position.X, Position.Y, StandingZ + 1.0), true);
            if (GetActorLocation().Z < StandingZ)
            {
                return;
            }
        }
    }
    bOnWaterSurface = bRequested;
    GetCapsuleComponent()->SetCollisionResponseToChannel(ANativeWadLevel::WaterSurfaceChannel,
        bOnWaterSurface ? ECR_Block : ECR_Ignore);
    if (Surface.IsSet() && GetCharacterMovement()->IsMovingOnGround())
    {
        GetCharacterMovement()->SetMovementMode(MOVE_Falling);
    }
}

void ANativeWadPlayer::TickItemStatuses(float DeltaSeconds)
{
    const TArray<FWadTimedPlayerEffect> EffectsBefore = TimedEffects.GetEffects();
    TimedEffects.Tick(DeltaSeconds);
    RefreshTimedEffectCache();
    NativeWadSpellFeedback::PresentRemovedSpellEffects(*this, EffectsBefore, TimedEffects.GetEffects());
    PruneFlightEquipmentOwners();
    if (IsDefeated()) { return; }
    const int32 EffectiveSpeed = GetEffectiveAttribute(SpeedAttribute);
    // Keep the existing native baseline while applying the original MaxVWalking=(Speed/5)+10 modifier ratio.
    const float SpeedRatio = float(EffectiveSpeed / 5 + 10) / float(EffectiveAttribute(Attributes[SpeedAttribute], 0) / 5 + 10);
    const auto* PC=GetController<APlayerController>();
    const float ControlScale=NativeWadControls::MovementScale(PC&&PC->IsInputKeyDown(NativeWadOptions::GetGameplayKey(TEXT("Slower"))));
    GetCharacterMovement()->MaxWalkSpeed = 190.0f * SpeedRatio * ControlScale;
    GetCharacterMovement()->MaxFlySpeed = 600.0f * SpeedRatio * ControlScale;
    const int32 Concealment = ConcealmentThreshold(GetEffectiveAttribute(StealthAttribute),
        GetStatusPower(InvisibleStatus) != 0, GetStatusPower(TranslucentStatus) != 0);
    if (const double Now = GetWorld()->GetTimeSeconds(); NativeWadGameplayRng::HasAuthority(this)
        &&!NativeWadGameplayRng::IsRestorePending(this)&&Now >= NextConcealmentRoll)
    {
        bConcealed = NativeWadGameplayRng::Range(this,EWadGameplayRng::AI,0,199) < Concealment;
        NextConcealmentRoll = Now + (GetVelocity().IsNearlyZero() ? 3.0 : 1.0);
    }
}

void ANativeWadPlayer::UpdateLavaWalking(const ANativeWadLevel& Level, float DeltaSeconds)
{
    const bool bRequested = GetStatusPower(LavaWalkStatus) != 0;
    const FVector Position = GetActorLocation();
    const TOptional<double> Surface = Level.FindLavaSurfaceZ(Position);
    const double HalfHeight = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    if (bRequested != bOnLavaSurface)
    {
        const double StandingZ = Surface.Get(0.0) + HalfHeight;
        if (bRequested && Surface.IsSet() && Position.Z < StandingZ)
        {
            SetActorLocation(FVector(Position.X, Position.Y, StandingZ + 1.0), true);
            if (GetActorLocation().Z < StandingZ)
            {
                return;
            }
        }
        bOnLavaSurface = bRequested;
        GetCapsuleComponent()->SetCollisionResponseToChannel(ANativeWadLevel::LavaSurfaceChannel,
            bOnLavaSurface ? ECR_Block : ECR_Ignore);
        if (!bOnLavaSurface && Surface.IsSet() && GetCharacterMovement()->IsMovingOnGround())
        {
            GetCharacterMovement()->SetMovementMode(MOVE_Falling);
        }
    }
    if (!bOnLavaSurface && Surface.IsSet() && Position.Z - HalfHeight <= Surface.GetValue() + 1.0)
    {
        LavaDamageTime += DeltaSeconds;
        if (LavaDamageTime >= 0.5)
        {
            LavaDamageTime -= 0.5;
            // 3D_IO.C lava defaults to200 NORMAL|FIRE; STATS.C applies fire
            // bonus/resistance before the ordinary armor and health-loss path.
            ReceiveTypedHit(200, NormalDamage | DamageFlag(EProjectileDamage::Fire));
        }
    }
    else
    {
        LavaDamageTime = 0.0;
    }
}

void ANativeWadPlayer::TickAcidTerrain(const ANativeWadLevel& Level, float DeltaSeconds)
{
    AcidSectorDamageTime += FMath::Max(0.0f, DeltaSeconds);
    if (AcidSectorDamageTime <= SourceSectorDamageTicks / double(TicksPerSecond)) { return; }
    // Source VIEW.C assigns nextTime=time+35, rather than replaying a backlog
    // of missed damage pulses after a long frame. Tick on dry ground as well.
    AcidSectorDamageTime = 0.0;
    const TOptional<double> Surface = Level.FindAcidSurfaceZ(GetActorLocation());
    const double Feet = GetActorLocation().Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    // Original PlayerGetZ16 truncates fixed-point position by a signed right
    // shift; floor preserves that contact test for both positive/negative maps.
    if (Surface.IsSet() && FMath::FloorToDouble(Feet) <= Surface.GetValue())
    {
        // Neither WaterWalk nor LavaWalk exempts the acid physical type. Use
        // ordinary typed damage so resistance, armor, Invulnerability and Ward
        // keep their source ordering. Random acid inventory destruction is separate.
        ReceiveTypedHit(SourceAcidDamage, NormalDamage | DamageFlag(EProjectileDamage::Acid));
    }
}

bool ANativeWadPlayer::AddCoinsToPurse(int32 Type)
{
    const int32 Copper = CoinValueCopper(Type);
    UNativeWadTravelState* Travel = NativeWadCoop::State(*this);
    if (Copper == 0 || !Travel || Travel->Quest.GetWalletCopper() > FWadQuestProgress::WalletLimit - Copper)
    {
        return false;
    }
    Travel->Quest.SetWalletCopper(Travel->Quest.GetWalletCopper() + Copper);
    UE_LOG(LogTemp, Display, TEXT("Collected WAD coin %d for %d copper. Purse %lld."), Type, Copper, Travel->Quest.GetWalletCopper());
    return true;
}

void ANativeWadPlayer::MoveLegacyCoinsToPurse()
{
    if(!EnsureCarriedObjectData()){return;}
    for (int32 Slot = CarriedItems.Num() - 1; Slot >= 0; --Slot)
    {
        if (CoinValueCopper(CarriedItems[Slot]) > 0 && AddCoinsToPurse(CarriedItems[Slot]))
        {
            RemoveInventorySlot(Slot);
        }
    }
}

bool ANativeWadPlayer::CollectItem(int32 Type)
{return CollectCarriedItem(Type,false,0);}

bool ANativeWadPlayer::CollectItemWithAccessoryData(int32 Type,int32 AccessoryData)
{return AccessoryData>=0&&AccessoryData<=MAX_uint16&&CollectCarriedItem(Type,true,AccessoryData);}

bool ANativeWadPlayer::CollectCarriedItem(int32 Type,bool bRecorded,int32 AccessoryData)
{
    if (const FWadInventoryDetails* Rules = GetItemRules(Type); Rules && Rules->GetCoinCopper > 0)
    {
        auto* Travel = NativeWadCoop::State(*this);
        if (!Travel || Travel->Quest.GetWalletCopper() > FWadQuestProgress::WalletLimit - Rules->GetCoinCopper)
        { ShowInteractionMessage(TEXT("Your purse cannot hold any more coins.")); return false; }
        Travel->Quest.SetWalletCopper(Travel->Quest.GetWalletCopper() + Rules->GetCoinCopper);
        if (!NativeWadItemFeedback::Present(*this,Type,NativeWadItemFeedback::ETrigger::Get))
        { ShowInteractionMessage(FString::Printf(TEXT("Picked up %d copper worth of coins"), Rules->GetCoinCopper)); }
        return true;
    }
    // Gold pouches perform their GET effect immediately rather than becoming
    // a carried object. Zero AccData means ten gold in EFFECT_MOD_PLAYER_WEALTH.
    if (Type == 60)
    {
        auto* Travel = NativeWadCoop::State(*this);
        const int64 Copper = int64(bRecorded && AccessoryData > 0 ? AccessoryData : 10) * 100;
        if (!Travel || Travel->Quest.GetWalletCopper() > FWadQuestProgress::WalletLimit - Copper)
        { ShowInteractionMessage(TEXT("Your purse cannot hold any more coins.")); return false; }
        Travel->Quest.SetWalletCopper(Travel->Quest.GetWalletCopper() + Copper);
        ShowInteractionMessage(FString::Printf(TEXT("Picked up %lld gold"), Copper / 100));
        return true;
    }
    const bool bCoin = CoinValueCopper(Type) > 0;
    if (bCoin && !AddCoinsToPurse(Type))
    {
        ShowInteractionMessage(TEXT("Your purse cannot hold any more coins."));
        return false;
    }
    if (!bCoin)
    {
        if(!AppendBagItem(Type,bRecorded,AccessoryData))
        {ShowInteractionMessage(TEXT("There is no room in your inventory."));return false;}
        UE_LOG(LogTemp, Display, TEXT("Collected WAD item type %d. Count %d."), Type, GetItemCount(Type));
    }
    const FString Description = GetInventoryItemDescription(Type);
    FString Name;
    if (!NativeWadItemFeedback::Present(*this,Type,NativeWadItemFeedback::ETrigger::Get))
    { ShowInteractionMessage(FString::Printf(TEXT("Picked up %s"),
        Description.Split(TEXT(" ["), &Name, nullptr) ? *Name : *Description)); }
    return true;
}

void ANativeWadPlayer::RestoreWadVital(int32 Effect, int32 Amount)
{
    switch (Effect)
    {
    case 7: Food += FMath::Clamp(Amount, -Food, MaxFood - Food); break;
    case 8: Water += FMath::Clamp(Amount, 0, MaxFood - Water); break;
    case 9: Health += FMath::Clamp(Amount, 0, MaxHealth - Health); break;
    case 10:
    {
        const int32 Before = Mana;
        Mana += FMath::Clamp(Amount, -Mana, MaxMana - Mana);
        if (Amount < 0)
        {
            UE_LOG(LogTemp, Display, TEXT("WAD activity changed mana from %d to %d (authored drain %lld)."), Before, Mana, -int64(Amount));
        }
        break;
    }
    case 11: AwardExperience(Amount); break;
    default: break;
    }
}

void ANativeWadPlayer::AwardExperience(int32 Amount)
{
    if(!NativeWadGameplayRng::HasAuthority(this)||NativeWadGameplayRng::IsRestorePending(this)){return;}
    // STATS.C accepts signed XP changes. Loss clamps to zero but never removes
    // an earned level or recalculates its threshold, attributes, or vitals.
    // Use a widened addition so the largest negative command cannot overflow.
    if (Amount <= 0)
    {
        Experience = int32(FMath::Max(int64(0), int64(Experience) + Amount));
        return;
    }
    Experience = int32(FMath::Min(int64(Experience) + FMath::Max(0, Amount), int64(MAX_int32)));
    while (Experience >= ExperienceNeeded && ExperienceNeeded < MAX_int32)
    {
        ++CharacterLevel;
        const int64 Level = CharacterLevel;
        ExperienceNeeded = int32(FMath::Min(int64(ExperienceNeeded) + 2000 + 10000 * Level + 3000 * Level * Level,
            int64(MAX_int32)));
        for (int32& Attribute : Attributes)
        {
            Attribute += 2;
        }
        for (int32 Point = 0; Point < AttributeCount; ++Point)
        {
            int32 Roll = NativeWadGameplayRng::Range(this,EWadGameplayRng::Character,0,12);
            for (int32 Index = 0; Index < AttributeCount; ++Index)
            {
                Roll -= CharacterClasses[CharacterClass].Advancement[Index];
                if (Roll <= 0)
                {
                    ++Attributes[Index];
                    break;
                }
            }
        }
        for (int32& Attribute : Attributes)
        {
            Attribute = FMath::Min(100, Attribute);
        }
        MaxHealth = FMath::Min(30000, MaxHealth + (Attributes[ConstitutionAttribute] + 10) * 10);
        MaxMana = FMath::Min(30000, MaxMana + (Attributes[MagicAttribute] + 10) * 10);
        const TArray<NativeWadSpellFeedback::FCue> Feedback{NativeWadItemFeedback::Advancement()};
        NativeWadSpellFeedback::Present(*this,Feedback);
        UE_LOG(LogTemp, Display, TEXT("WAD %s reached level %d. XP %d, next %d, max health %d, max mana %d."),
            CharacterClasses[CharacterClass].Name, CharacterLevel, Experience, ExperienceNeeded, MaxHealth, MaxMana);
    }
}

void ANativeWadPlayer::EnterRuneKey(FKey Key)
{
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(RuneKeys); ++Index)
    {
        if (Key == RuneKeys[Index])
        {
            EnterRune(Index + 1);
            return;
        }
    }
}

void ANativeWadPlayer::CastRejuvenate()
{
    if (!HasAuthority()) { if (bCoopReady) { ServerCoopAction(EWadCoopCommand::Cast,0); } return; }
    if(!NativeWadGameplayRng::HasAuthority(this)||NativeWadGameplayRng::IsRestorePending(this)){return;}
    using namespace NativeWadSpellFeedback;
    if (UGameplayStatics::IsGamePaused(this)) { Present(*this, CastResult(ECastResult::Paused)); return; }
    if (IsDefeated()) { Present(*this, CastResult(ECastResult::Defeated)); return; }
    const bool bTown = IsInWadTown();
    if (bInventoryOpen && !bTown) { return; }
    if (bTown)
    {
        const auto* PC = GetController<APlayerController>();
        if (const auto* HUD = PC ? PC->GetHUD<ANativeWadHUD>() : nullptr; HUD && !HUD->AllowsBannerInput()) { return; }
    }
    if (Runes.IsEmpty())
    {
        if (bTown) { ShowInteractionMessage(TEXT("Select runes before casting.")); }
        return;
    }
    for (const TCHAR Rune : Runes)
    {
        if (!HasRune(Rune - TEXT('0')))
        {
            Runes.Reset();
            ShowInteractionMessage(TEXT("You do not have that rune."));
            return;
        }
    }
    const ESpellSchool School = SchoolForClass(CharacterClass);
    if (Runes != TEXT("45") || School != ESpellSchool::Cleric)
    {
        for (const FWadSpell& Spell : SupportedSpells)
        {
            if (Spell.School != School || Runes != Spell.Runes)
            {
                continue;
            }
            bClearRunesOnNextEntry = true;
            if (bTown && (Spell.Effect == ESpellEffect::Projectile || Spell.Effect == ESpellEffect::Leap
                || Spell.Effect == ESpellEffect::Blink))
            {
                ShowInteractionMessage(TEXT("That spell needs a dungeon target."));
                return;
            }
            if (Mana <= Spell.Mana)
            {
                Present(*this, CastResult(ECastResult::Exhausted));
                return;
            }
            if (!SpellRollSucceeds(GetEffectiveAttribute(MagicAttribute), Spell.Hardness, CharacterLevel, NativeWadGameplayRng::Range(this,EWadGameplayRng::Combat,0,99)))
            {
                Mana -= Spell.Mana / 2;
                Present(*this, CastResult(ECastResult::Fizzle));
                return;
            }
            if (Spell.Effect == ESpellEffect::Projectile)
            {
                const FWadWandProjectile* Projectile = FindWandProjectile(Spell.ProjectileIndex);
                if (!Projectile || !LaunchWadProjectile(*Projectile)) { return; }
            }
            Mana -= Spell.Mana;
            const double Duration = Spell.DurationTicks / double(TicksPerSecond);
            const int32 PoisonBefore = PoisonLevel;
            const FString EffectOwner = FWadPlayerEffects::SpellOwner(Spell.SourceDefinition);
            // EFFECT.C removes the old source owner before restarting it.
            // Emit its original stop cue without announcing restore/travel/death.
            if (TimedEffects.Remaining(EffectOwner) > 0.0)
            {
                const TArray<FWadTimedPlayerEffect> EffectsBefore = TimedEffects.GetEffects();
                TimedEffects.RemoveOwner(EffectOwner);
                RefreshTimedEffectCache();
                PresentRemovedSpellEffects(*this, EffectsBefore, TimedEffects.GetEffects());
            }
            bool bCreatedObject = true;
            switch (Spell.Effect)
            {
            case ESpellEffect::CreateObject: bCreatedObject = CreateWadItemInMouseHand(Spell.Power); break;
            case ESpellEffect::Leap: TryWadLeap(Spell.Power); break;
            case ESpellEffect::Blink: BlinkWadForward(Spell.Power); break;
            case ESpellEffect::Projectile: break;
            case ESpellEffect::WaterWalk: ApplyTimedEffect(EffectOwner, EWadTimedEffectKind::WaterWalk, INDEX_NONE, 1, Duration); break;
            case ESpellEffect::FeatherFall: ApplyTimedEffect(EffectOwner, EWadTimedEffectKind::FeatherFall, INDEX_NONE, 1, Duration); break;
            case ESpellEffect::Flight: ApplyTimedEffect(EffectOwner, EWadTimedEffectKind::Flight, INDEX_NONE, 1, Duration); break;
            case ESpellEffect::EternalNourishment:
                ApplyTimedEffect(EffectOwner, EWadTimedEffectKind::Status, EternalNourishmentStatus, Spell.Power, Duration);
                break;
            case ESpellEffect::Status: ApplyTimedEffect(EffectOwner, EWadTimedEffectKind::Status, Spell.Status, Spell.Power, Duration); break;
            case ESpellEffect::IdentifyEquipped:
                IdentifyEquippedItems();
                break;
            case ESpellEffect::IdentifyAll:
                IdentifyAllCarriedItems();
                break;
            case ESpellEffect::Heal: Health = FMath::Min(MaxHealth, Health + Spell.Power); break;
            case ESpellEffect::PurifyBlood:
                // EFFECT.C retains the upper half of odd poison, so one point cannot be removed by this spell.
                PoisonLevel -= PoisonLevel >> 1;
                break;
            case ESpellEffect::Shield:
                ApplyTimedEffect(EffectOwner, EWadTimedEffectKind::Status, SpellShieldStatus, Spell.Power, Duration);
                break;
            }
            ++SuccessfulCasts;
            Present(*this, EffectStarted(Spell, PoisonBefore, bCreatedObject));
            UE_LOG(LogTemp, Display, TEXT("Cast %s for %d mana."), Spell.Name, Spell.Mana);
            return;
        }
        Present(*this, CastResult(ECastResult::Invalid));
        Runes.Reset();
        bClearRunesOnNextEntry = false;
        return;
    }
    bClearRunesOnNextEntry = true;
    const int32 ManaBefore = Mana;
    const int32 HealthBefore = Health;
    const ERejuvenateResult Result = ResolveRejuvenate(Health, Mana, MaxHealth, GetEffectiveAttribute(MagicAttribute), CharacterLevel,
        NativeWadGameplayRng::Range(this,EWadGameplayRng::Combat,0,99));
    if (Result == ERejuvenateResult::InsufficientMana)
    {
        Present(*this, CastResult(ECastResult::Exhausted));
        return;
    }
    if (Result == ERejuvenateResult::Fizzle)
    {
        Present(*this, CastResult(ECastResult::Fizzle));
        UE_LOG(LogTemp, Display, TEXT("Rejuvenate fizzled. Mana %d -> %d."), ManaBefore, Mana);
        return;
    }
    ++SuccessfulCasts;
    const FWadSpell Rejuvenate{TEXT("45"), TEXT("Rejuvenate"), ESpellSchool::Cleric, ESpellEffect::Heal,
        RejuvenateCost, RejuvenateHardness, 0, RejuvenatePower};
    Present(*this, EffectStarted(Rejuvenate));
    UE_LOG(LogTemp, Display, TEXT("Cast Rejuvenate. Mana %d -> %d, health %d -> %d."), ManaBefore, Mana, HealthBefore, Health);
}

void ANativeWadPlayer::TickNeeds(float DeltaSeconds)
{
    NeedsTime += DeltaSeconds;
    while (NeedsTime >= 6.0 && !IsDefeated())
    {
        NeedsTime -= 6.0;
        const int32 HealthRecovery = GetHealthRegeneration();
        const int32 ManaRecovery = GetManaRegeneration();
        Health = FMath::Min(MaxHealth, Health + HealthRecovery);
        Mana = FMath::Min(MaxMana, Mana + ManaRecovery);
        // STATS.C conserves only natural depletion. These effects do not refill
        // food/water or cancel authored costs from food, drink, potions, or scripts.
        if (GetStatusPower(EternalNourishmentStatus) <= 0)
        {
            if (GetStatusPower(FoodConservationStatus) <= 0) { Food = FMath::Max(0, Food - 1); }
            if (GetStatusPower(WaterConservationStatus) <= 0) { Water = FMath::Max(0, Water - 1); }
        }
        if (PoisonLevel > 0)
        {
            // STATS.C prevents periodic poison injury while protected, but the
            // remaining poison still decays normally when the needs tick runs.
            if ((GetResistanceMask() & DamageFlag(EProjectileDamage::Poison)) == 0)
            {
                MakeWadVoiceSound(9033);bSuppressNextHurtVoice=true;
                ReceiveEncounterHit(PoisonLevel * 2);
            }
            PoisonLevel = FMath::Max(0, PoisonLevel - FMath::Max(5, GetEffectiveAttribute(ConstitutionAttribute) >> 2));
        }
    }
}

ANativeWadGameMode::ANativeWadGameMode()
{
    DefaultPawnClass = ANativeWadPlayer::StaticClass();
    HUDClass = ANativeWadHUD::StaticClass();
}

FString ANativeWadPlayer::GetCharacterTitle() const
{
    const auto* Catalog=UNativeWadHudData::LoadCatalog();
    const int32 Index=CharacterClass*20+FMath::Clamp(CharacterLevel-1,0,19);
    return Catalog&&Catalog->CharacterTitles.IsValidIndex(Index)?Catalog->CharacterTitles[Index]:FString();
}

void ANativeWadPlayer::RefreshWadKeyBindings()
{
    if(!InputComponent){return;}
    InputComponent->KeyBindings.Reset();InputComponent->AxisKeyBindings.Reset();
    SetupPlayerInputComponent(InputComponent);
    if(auto* PC=GetController<APlayerController>()){if(auto* HUD=PC->GetHUD<ANativeWadHUD>()){HUD->RefreshControlBindings();}}
}
