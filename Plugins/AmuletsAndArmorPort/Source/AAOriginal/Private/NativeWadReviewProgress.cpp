#include "NativeWadReviewProgress.h"
#include "NativeWadEncounter.h"
#include "NativeWadPlayer.h"
#include "NativeWadRules.h"
#include "NativeWadPersistenceRetry.h"
#include "CoreGlobals.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "HAL/PlatformProcess.h"
#include "InputCoreTypes.h"
#include "Json.h"
#include "Misc/CommandLine.h"
#include "Misc/DateTime.h"
#include "Misc/Guid.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Serialization/Archive.h"

namespace NativeWadReviewProgress
{
namespace
{
TSharedRef<FJsonObject> Vector(const FVector& Value)
{
    auto Object=MakeShared<FJsonObject>();
    Object->SetNumberField(TEXT("x"),Value.X);Object->SetNumberField(TEXT("y"),Value.Y);Object->SetNumberField(TEXT("z"),Value.Z);
    return Object;
}

bool DamageJournalPath(FString& Path)
{
    if(!FParse::Param(FCommandLine::Get(),TEXT("WadReviewProgress"))){return false;}
    FString UserDir;
    if(!FParse::Value(FCommandLine::Get(),TEXT("UserDir="),UserDir)||UserDir.IsEmpty()){return false;}
    FPaths::NormalizeDirectoryName(UserDir);
    const FString Leaf=FPaths::GetCleanFilename(UserDir);
    if(!Leaf.StartsWith(TEXT("Loop13"),ESearchCase::CaseSensitive)
        ||!Leaf.Contains(TEXT("ShippingRehearsal"),ESearchCase::CaseSensitive)){return false;}
    FString ExpectedSaved=FPaths::ConvertRelativePathToFull(UserDir/TEXT("Saved"));
    FString ActualSaved=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir());
    FPaths::NormalizeDirectoryName(ExpectedSaved);FPaths::NormalizeDirectoryName(ActualSaved);
    if(!ExpectedSaved.Equals(ActualSaved,ESearchCase::IgnoreCase)){return false;}
    Path=ExpectedSaved/TEXT("ReviewDamage.jsonl");
    return true;
}

TSharedRef<FJsonObject> DamageSnapshot(const ANativeWadPlayer& Player,const TCHAR* Event,double FlightSeconds)
{
    using namespace NativeWadRules;
    auto Root=MakeShared<FJsonObject>();
    Root->SetNumberField(TEXT("schema"),1);Root->SetStringField(TEXT("event"),Event);
    Root->SetStringField(TEXT("scope"),TEXT("Opt-in immediate damage stage only; no owner attribution, grants or gameplay changes. Typed and raw-health stages may describe one hit; do not sum them."));
    Root->SetStringField(TEXT("utc"),FDateTime::UtcNow().ToIso8601());
    Root->SetNumberField(TEXT("process_id"),FPlatformProcess::GetCurrentProcessId());
    Root->SetNumberField(TEXT("frame"),double(GFrameCounter));
    Root->SetNumberField(TEXT("real_monotonic_seconds"),FPlatformTime::Seconds());
    const UWorld* World=Player.GetWorld();
    Root->SetStringField(TEXT("map"),World->GetMapName());Root->SetStringField(TEXT("world"),World->GetPathName());
    Root->SetNumberField(TEXT("world_seconds"),World->GetTimeSeconds());
    Root->SetStringField(TEXT("player"),Player.GetPathName());
    Root->SetStringField(TEXT("owner"),TEXT("unknown"));Root->SetBoolField(TEXT("owner_known"),false);
    Root->SetObjectField(TEXT("position"),Vector(Player.GetActorLocation()));
    Root->SetObjectField(TEXT("velocity"),Vector(Player.GetVelocity()));
    if(const auto* Movement=Player.GetCharacterMovement())
    {Root->SetNumberField(TEXT("movement_mode"),int32(Movement->MovementMode));Root->SetBoolField(TEXT("grounded"),Movement->IsMovingOnGround());}
    Root->SetBoolField(TEXT("can_fly"),Player.CanFly());Root->SetNumberField(TEXT("flight_seconds"),FlightSeconds);
    Root->SetNumberField(TEXT("spirit_shield_seconds"),Player.GetOwnedEffectRemaining(TEXT("spell:97")));
    Root->SetNumberField(TEXT("health"),Player.GetHealth());Root->SetNumberField(TEXT("mana"),Player.GetMana());
    Root->SetNumberField(TEXT("max_health"),Player.GetMaxHealth());Root->SetNumberField(TEXT("max_mana"),Player.GetMaxMana());
    Root->SetNumberField(TEXT("poison"),Player.GetPoisonLevel());Root->SetBoolField(TEXT("defeated"),Player.IsDefeated());
    Root->SetNumberField(TEXT("class"),Player.GetCharacterClass());Root->SetNumberField(TEXT("character_slot"),Player.GetCharacterSlot());
    Root->SetStringField(TEXT("character_name"),Player.GetCharacterName());
    Root->SetNumberField(TEXT("resistance_mask"),Player.GetResistanceMask());
    auto Powers=MakeShared<FJsonObject>();
    const EItemStatus Statuses[]={FireResistStatus,AcidResistStatus,PoisonResistStatus,
        ElectricityResistStatus,PiercingResistStatus,ManaDrainResistStatus,InvulnerableStatus,DeathWardStatus};
    const TCHAR* Names[]={TEXT("fire"),TEXT("acid"),TEXT("poison"),TEXT("electricity"),
        TEXT("piercing"),TEXT("mana_drain"),TEXT("invulnerable"),TEXT("death_ward")};
    for(int32 Index=0;Index<UE_ARRAY_COUNT(Statuses);++Index){Powers->SetNumberField(Names[Index],Player.GetStatusPower(Statuses[Index]));}
    Root->SetObjectField(TEXT("resistance_powers"),Powers);
    Root->SetNumberField(TEXT("ready_slot"),Player.GetReadySlot());Root->SetNumberField(TEXT("ready_item"),Player.GetReadyItem());
    Root->SetNumberField(TEXT("mouse_hand_slot"),Player.GetMouseHandSlot());Root->SetNumberField(TEXT("mouse_hand_item"),Player.GetMouseHandItem());
    Root->SetBoolField(TEXT("inventory_open"),Player.IsInventoryOpen());Root->SetStringField(TEXT("entered_runes"),Player.GetRunes());
    return Root;
}

void AppendDamage(const FString& Path,const TSharedRef<FJsonObject>& Root)
{
    FString Text;
    const auto Writer=TJsonWriterFactory<TCHAR,TCondensedJsonPrintPolicy<TCHAR>>::Create(&Text);
    if(!FJsonSerializer::Serialize(Root,Writer)){UE_LOG(LogTemp,Warning,TEXT("Could not serialize the opt-in damage journal."));return;}
    Text+=TEXT("\n");
    // One append-only handle per immediate event; no rewrite, background task,
    // retries, gameplay-RNG use or assumption that a failed append was saved.
    const FTCHARToUTF8 Bytes(*Text);
    TUniquePtr<FArchive> File(IFileManager::Get().CreateFileWriter(*Path,FILEWRITE_Append|FILEWRITE_AllowRead));
    if(!File){UE_LOG(LogTemp,Warning,TEXT("Could not open the opt-in damage journal: %s"),*Path);return;}
    File->Serialize(const_cast<ANSICHAR*>(Bytes.Get()),Bytes.Length());File->Flush();
    const bool Closed=File->Close();
    if(!Closed||File->IsError()){UE_LOG(LogTemp,Warning,TEXT("Could not append the opt-in damage journal: %s"),*Path);}
}
}

void RecordTypedDamage(const ANativeWadPlayer& Player,int32 RawDamage,uint8 Mask,
    int32 HealthDamage,int32 ManaDamage,int32 PoisonDamage,int32 ArmorClass,double FlightSeconds,const TCHAR* Resolution)
{
    FString Path;if(!Player.GetWorld()||!DamageJournalPath(Path)){return;}
    auto Root=DamageSnapshot(Player,TEXT("typed_damage"),FlightSeconds);
    Root->SetStringField(TEXT("resolution"),Resolution);Root->SetNumberField(TEXT("incoming_raw"),RawDamage);
    Root->SetNumberField(TEXT("incoming_mask"),Mask);Root->SetNumberField(TEXT("resolved_health_damage"),HealthDamage);
    Root->SetNumberField(TEXT("resolved_mana_damage"),ManaDamage);Root->SetNumberField(TEXT("resolved_poison"),PoisonDamage);
    Root->SetNumberField(TEXT("rolled_armor_class"),ArmorClass);
    Root->SetBoolField(TEXT("before_mana_and_health_application"),true);
    AppendDamage(Path,Root);
}

void RecordEncounterDamage(const ANativeWadPlayer& Player,int32 Damage,int32 HealthBefore,int32 ManaBefore,double FlightSeconds)
{
    FString Path;if(!Player.GetWorld()||!DamageJournalPath(Path)){return;}
    auto Root=DamageSnapshot(Player,TEXT("encounter_health"),FlightSeconds);
    Root->SetNumberField(TEXT("incoming_raw"),Damage);Root->SetBoolField(TEXT("incoming_mask_known"),false);
    Root->SetNumberField(TEXT("health_before"),HealthBefore);Root->SetNumberField(TEXT("health_after"),Player.GetHealth());
    Root->SetNumberField(TEXT("actual_health_loss"),FMath::Max(0,HealthBefore-Player.GetHealth()));
    Root->SetNumberField(TEXT("mana_before"),ManaBefore);Root->SetNumberField(TEXT("mana_after"),Player.GetMana());
    Root->SetBoolField(TEXT("before_defeat_priming"),true);
    AppendDamage(Path,Root);
}

void RecordDefeat(const ANativeWadPlayer& Player,int32 Damage,double FlightSeconds)
{
    FString Path;if(!Player.GetWorld()||!DamageJournalPath(Path)){return;}
    auto Root=DamageSnapshot(Player,TEXT("defeat_entry"),FlightSeconds);
    Root->SetNumberField(TEXT("incoming_raw"),Damage);Root->SetBoolField(TEXT("incoming_mask_known"),false);
    Root->SetBoolField(TEXT("before_defeat_priming"),true);
    AppendDamage(Path,Root);
}

void FHeartbeat::Tick(ANativeWadPlayer& Player,const FDriver& Driver,const FString& ReviewOutput)
{
    static const bool Enabled=FParse::Param(FCommandLine::Get(),TEXT("WadReviewProgress"));
    if(!Enabled||!Player.GetWorld()){return;}
    const double Now=FPlatformTime::Seconds();
    if(Now-LastPublished<2.0){return;}
    LastPublished=Now;
    const FString Map=Player.GetWorld()->GetMapName();
    const FString Key=FString::Printf(TEXT("%s|%d|%d|%d|%d|%d"),*Map,Driver.Stage,Driver.NamedStage,Driver.RiverStage,Driver.NextPoint,Driver.RouteMap);
    const ANativeWadGuardian* Target=IsValid(Driver.Target)?Driver.Target:nullptr;
    const FString TargetId=Target?Target->GetPathName():FString();
    const int32 TargetHP=Target?Target->GetEncounterHealth():INDEX_NONE;
    const FVector Position=Player.GetActorLocation();
    const int32 XP=Player.GetExperience();
    const bool Advanced=Key!=ProgressKey||TargetId!=ProgressTarget||XP>ProgressXP
        ||FVector::DistSquared(Position,ProgressPosition)>=FMath::Square(8.0)
        ||(Target&&ProgressTargetHP!=INDEX_NONE&&TargetHP<ProgressTargetHP);
    if(Advanced)
    {
        LastProgress=Now;ProgressPosition=Position;ProgressXP=XP;
        ProgressKey=Key;ProgressTarget=TargetId;ProgressTargetHP=TargetHP;
    }
    if(Now-LastProgress>=60.0&&!AttemptedStages.Contains(Key))
    {
        AttemptedStages.Add(Key); // One attempt even if the ordinary save guard refuses.
        if(RunToken.IsEmpty()){RunToken=FGuid::NewGuid().ToString(EGuidFormats::Digits);}
        FCheckpoint Entry;Entry.Key=Key;Entry.RealTime=Now;
        Entry.Slot=FString::Printf(TEXT("NativeWadProgress_%s_%04d"),*RunToken,++CheckpointSequence);
        Entry.bSaved=Player.SaveWadCheckpoint(Entry.Slot);
        Entry.Path=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("SaveGames")/(Entry.Slot+TEXT(".sav")));
        Entry.bFileExists=IFileManager::Get().FileExists(*Entry.Path);
        Checkpoints.Add(MoveTemp(Entry));
    }
    auto Root=MakeShared<FJsonObject>();
    Root->SetNumberField(TEXT("schema"),1);
    Root->SetStringField(TEXT("scope"),TEXT("Opt-in review telemetry only; no screenshot, rendered completion, grants, reset or automatic resume claim."));
    Root->SetStringField(TEXT("utc"),FDateTime::UtcNow().ToIso8601());
    Root->SetStringField(TEXT("map"),Map);Root->SetStringField(TEXT("context"),Key);
    Root->SetNumberField(TEXT("real_monotonic_seconds"),Now);Root->SetNumberField(TEXT("world_seconds"),Player.GetWorld()->GetTimeSeconds());
    Root->SetNumberField(TEXT("seconds_without_progress"),Now-LastProgress);
    Root->SetObjectField(TEXT("position"),Vector(Position));Root->SetObjectField(TEXT("velocity"),Vector(Player.GetVelocity()));
    Root->SetObjectField(TEXT("pending_input"),Vector(Player.GetPendingMovementInputVector()));
    Root->SetObjectField(TEXT("last_input"),Vector(Player.GetLastMovementInputVector()));
    Root->SetNumberField(TEXT("actor_yaw"),Player.GetActorRotation().Yaw);
    Root->SetNumberField(TEXT("health"),Player.GetHealth());Root->SetNumberField(TEXT("mana"),Player.GetMana());
    Root->SetNumberField(TEXT("max_health"),Player.GetMaxHealth());Root->SetNumberField(TEXT("max_mana"),Player.GetMaxMana());
    Root->SetNumberField(TEXT("food"),Player.GetFood());Root->SetNumberField(TEXT("water"),Player.GetWater());
    Root->SetNumberField(TEXT("poison"),Player.GetPoisonLevel());Root->SetNumberField(TEXT("level"),Player.GetCharacterLevel());
    Root->SetNumberField(TEXT("xp"),XP);Root->SetNumberField(TEXT("class"),Player.GetCharacterClass());
    Root->SetBoolField(TEXT("defeated"),Player.IsDefeated());Root->SetBoolField(TEXT("inventory_open"),Player.IsInventoryOpen());
    Root->SetBoolField(TEXT("paralyzed"),Player.IsParalyzed());
    Root->SetNumberField(TEXT("stage"),Driver.Stage);Root->SetNumberField(TEXT("named_stage"),Driver.NamedStage);
    Root->SetNumberField(TEXT("river_stage"),Driver.RiverStage);Root->SetNumberField(TEXT("next_point"),Driver.NextPoint);
    Root->SetNumberField(TEXT("campaign_route_map"),Driver.RouteMap);
    Root->SetBoolField(TEXT("named_combat_returning"),Driver.bReturning);Root->SetNumberField(TEXT("named_combat_trail_count"),Driver.TrailCount);
    Root->SetBoolField(TEXT("walking"),Driver.bWalking);Root->SetBoolField(TEXT("backing"),Driver.bBacking);
    Root->SetNumberField(TEXT("strafe"),Driver.Strafe);Root->SetStringField(TEXT("held_key"),Driver.HeldKey);
    if(const auto* Movement=Player.GetCharacterMovement())
    {Root->SetNumberField(TEXT("movement_mode"),int32(Movement->MovementMode));Root->SetBoolField(TEXT("grounded"),Movement->IsMovingOnGround());}
    if(const auto* Controller=Player.GetController<APlayerController>())
    {
        Root->SetNumberField(TEXT("control_yaw"),Controller->GetControlRotation().Yaw);
        Root->SetBoolField(TEXT("key_w"),Controller->IsInputKeyDown(EKeys::W));Root->SetBoolField(TEXT("key_a"),Controller->IsInputKeyDown(EKeys::A));
        Root->SetBoolField(TEXT("key_s"),Controller->IsInputKeyDown(EKeys::S));Root->SetBoolField(TEXT("key_d"),Controller->IsInputKeyDown(EKeys::D));
        Root->SetBoolField(TEXT("key_attack"),Controller->IsInputKeyDown(EKeys::LeftControl));
    }
    Root->SetBoolField(TEXT("has_named_combat_target"),Target!=nullptr);
    if(Target)
    {
        auto Enemy=MakeShared<FJsonObject>();Enemy->SetStringField(TEXT("actor"),TargetId);
        Enemy->SetNumberField(TEXT("source_type"),Target->GetSourceType());Enemy->SetNumberField(TEXT("health"),TargetHP);
        Enemy->SetObjectField(TEXT("position"),Vector(Target->GetActorLocation()));Root->SetObjectField(TEXT("named_combat_target"),Enemy);
    }
    Root->SetNumberField(TEXT("ready_slot"),Player.GetReadySlot());Root->SetNumberField(TEXT("ready_item"),Player.GetReadyItem());
    Root->SetNumberField(TEXT("mouse_hand_slot"),Player.GetMouseHandSlot());
    TArray<TSharedPtr<FJsonValue>> Inventory,Runes,Saves;
    for(int32 Type:Player.GetCarriedItems()){Inventory.Add(MakeShared<FJsonValueNumber>(Type));}
    for(int32 Rune=0;Rune<=9;++Rune){if(Player.HasRune(Rune)){Runes.Add(MakeShared<FJsonValueNumber>(Rune));}}
    Root->SetArrayField(TEXT("inventory_types"),Inventory);Root->SetArrayField(TEXT("owned_rune_indices"),Runes);
    Root->SetStringField(TEXT("entered_runes"),Player.GetRunes());
    for(const auto& Entry:Checkpoints)
    {
        auto Save=MakeShared<FJsonObject>();Save->SetStringField(TEXT("context"),Entry.Key);Save->SetStringField(TEXT("slot"),Entry.Slot);
        Save->SetStringField(TEXT("path"),Entry.Path);Save->SetBoolField(TEXT("saved"),Entry.bSaved);
        Save->SetBoolField(TEXT("file_exists"),Entry.bFileExists);Save->SetNumberField(TEXT("real_monotonic_seconds"),Entry.RealTime);
        Saves.Add(MakeShared<FJsonValueObject>(Save));
    }
    Root->SetArrayField(TEXT("stall_checkpoint_attempts"),Saves);
    FString Text;FJsonSerializer::Serialize(Root,TJsonWriterFactory<>::Create(&Text));
    if(!NativeWadPersistenceRetry::SaveText(Text,FPaths::GetPath(ReviewOutput)/TEXT("ReviewProgress.json")))
    {UE_LOG(LogTemp,Warning,TEXT("Could not persist the opt-in review heartbeat."));}
}
}
