#include "NativeWadReviewProgress.h"
#include "NativeWadEncounter.h"
#include "NativeWadPlayer.h"
#include "NativeWadPersistenceRetry.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "InputCoreTypes.h"
#include "Json.h"
#include "Misc/CommandLine.h"
#include "Misc/DateTime.h"
#include "Misc/Guid.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"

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
