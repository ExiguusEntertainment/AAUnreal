#include "Misc/AutomationTest.h"
#include "Misc/OutputDeviceNull.h"
#include "Misc/Paths.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "NativeWadEncounter.h"
#include "NativeWadLevel.h"
#include "NativeWadScript.h"
#include "UObject/UnrealType.h"
#include "../../AAOriginal/Private/NativeWadDayNight.h"
#include "../../AAOriginal/Private/NativeWadCheckpoint.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalDayNightClock,"AAOriginal.WAD.Gameplay.DayNightSourceClock",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalDayNightClock::RunTest(const FString&)
{
    using namespace NativeWadDayNight;
    constexpr uint32 Boundary=(0x7ffffu*14u*60u+1439u)/1440u;
    TestTrue(TEXT("Source phase zero is 06:00 daytime"),IsDayAtSourceTicks(0));
    TestTrue(TEXT("Last tick before source dusk remains day"),IsDayAtSourceTicks(Boundary-1));
    TestFalse(TEXT("Source dusk tick begins night"),IsDayAtSourceTicks(Boundary));
    TestFalse(TEXT("Last masked source tick remains night"),IsDayAtSourceTicks(0x7ffffu));
    TestTrue(TEXT("Source mask rolls over at 06:00"),IsDayAtSourceTicks(0x80000u));
    TestFalse(TEXT("Source offset participates in the same mask"),IsDayAtSourceTicks(0,Boundary));
    TestFalse(TEXT("Actual source retains night at 04:00 despite misleading comment"),IsDayAtCivilHour(4));
    TestTrue(TEXT("Civil 06:00 is daytime"),IsDayAtCivilHour(6));
    TestTrue(TEXT("Civil time just before20 is daytime"),IsDayAtCivilHour(19.999));
    TestFalse(TEXT("Civil 20:00 is nighttime"),IsDayAtCivilHour(20));
    TestTrue(TEXT("Ordinary maps retain every creature"),PlaceAuthoredObject(false,true,1,true));
    TestTrue(TEXT("Special maps never filter scenery or items"),PlaceAuthoredObject(true,false,65535,true));
    TestTrue(TEXT("AccData zero selects daytime creatures"),PlaceAuthoredObject(true,true,0,true));
    TestFalse(TEXT("Any nonzero AccData is excluded during day"),PlaceAuthoredObject(true,true,65535,true));
    TestTrue(TEXT("Any nonzero AccData selects nighttime creatures"),PlaceAuthoredObject(true,true,32768,false));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalDayNightArrival,"AAOriginal.WAD.Gameplay.DayNightArrivalPersistence",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalDayNightArrival::RunTest(const FString&)
{
    UWorld* W=UWorld::CreateWorld(EWorldType::Game,false);if(!W){return false;}
    W->SetGameInstance(NewObject<UGameInstance>());
    auto* Level=W->SpawnActor<ANativeWadLevel>();
    auto* Day=W->SpawnActor<ANativeWadGuardian>();auto* Night=W->SpawnActor<ANativeWadGuardian>();
    if(!Level||!Day||!Night){W->DestroyWorld(false);return false;}
    Day->Tags.Add(TEXT("AuthoredDay"));Night->Tags.Add(TEXT("AuthoredNight"));
    FWadEncounterProfile Profile;Profile.MaxHealth=1000;
    Day->Configure(nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,Profile);
    Night->Configure(nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,Profile);
    Level->ConfigureSourceDayNightCreatures(true,{{TEXT("AuthoredDay"),0},{TEXT("AuthoredNight"),1}});
    Level->SetTimeOfDayHours(12);Level->InitializeSourceDayNightSelection();
    TestFalse(TEXT("Day creature remains active"),Day->IsHidden());
    TestTrue(TEXT("Excluded source creature has no visible/collision/tick presence"),Night->IsHidden()&&!Night->GetActorEnableCollision()&&!Night->IsActorTickEnabled());
    TestTrue(TEXT("Excluded actor identity remains reserved for native checkpoints"),Night->ActorHasTag(TEXT("AuthoredNight")));
    Night->SetSpawned(true);
    TestTrue(TEXT("Generator reuse cannot resurrect source-excluded placement"),Night->IsHidden());
    Level->SetTimeOfDayHours(22);Level->InitializeSourceDayNightSelection();
    TestTrue(TEXT("Clock advance never changes the original arrival census"),Night->IsHidden()&&!Day->IsHidden());
    FWadLevelCheckpoint State;
    TestTrue(TEXT("Actual level records arrival selection"),Level->WriteCheckpoint(State,true));
    TestEqual(TEXT("New checkpoint records typed selection version"),State.DayNightSelectionVersion,1);
    TestTrue(TEXT("Dusk clock with day arrival retains day selection"),State.bSourceArrivalDay&&State.DayNightExcludedCreatures.Contains(TEXT("AuthoredNight")));
    auto Bad=State;Bad.DayNightSelectionVersion=2;
    TestFalse(TEXT("Unknown selection version rejected"),Level->RestoreCheckpoint(Bad));
    Bad=State;Bad.DayNightExcludedCreatures.Add(TEXT("Unknown"));
    TestFalse(TEXT("Unknown excluded identity rejected"),Level->RestoreCheckpoint(Bad));
    Bad=State;Bad.Encounters.Add(TEXT("AuthoredNight"),{});
    TestFalse(TEXT("Excluded/live contradictory ownership rejected"),Level->RestoreCheckpoint(Bad));
    TestTrue(TEXT("Recorded original arrival survives restore at opposite clock"),Level->RestoreCheckpoint(State));
    TestTrue(TEXT("Restored excluded creature remains absent"),Night->IsHidden());
    auto AbsentLegacy=State;AbsentLegacy.DayNightSelectionVersion=0;AbsentLegacy.DayNightExcludedCreatures.Reset();
    TestTrue(TEXT("Legacy checkpoint can omit a life absent from its recorded census"),Level->RestoreCheckpoint(AbsentLegacy));
    TestTrue(TEXT("Removing the new filter never resurrects an absent legacy life"),Night->IsHidden());
    TestFalse(TEXT("Absent legacy life no longer carries the new arrival filter tag"),Night->ActorHasTag(NativeWadDayNight::ExcludedTag));
    FWadLevelCheckpoint AbsentSaved;
    TestTrue(TEXT("Legacy absent census can be saved again"),Level->WriteCheckpoint(AbsentSaved,true));
    TestTrue(TEXT("Legacy omission survives another checkpoint generation"),AbsentSaved.DayNightSelectionVersion==0&&!AbsentSaved.Encounters.Contains(TEXT("AuthoredNight")));
    TestTrue(TEXT("Restore recorded day arrival before testing legacy present life"),Level->RestoreCheckpoint(State));
    auto Legacy=State;Legacy.DayNightSelectionVersion=0;Legacy.DayNightExcludedCreatures.Reset();
    Legacy.Encounters.Add(TEXT("AuthoredNight"),{});Legacy.Encounters.FindChecked(TEXT("AuthoredNight")).Health=1000;
    TestTrue(TEXT("Legacy world restores its own actor census"),Level->RestoreCheckpoint(Legacy));
    TestFalse(TEXT("Legacy living nighttime actor is not retroactively removed"),Night->IsHidden());
    W->DestroyWorld(false);return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalStoredDoorUnlock,"AAOriginal.WAD.Gameplay.StoredDoorUnlock",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalStoredDoorUnlock::RunTest(const FString&)
{
    TArray<FWadScriptActivity> Activities;FOutputDeviceNull Output;const int32 Entries[]={2};
    const FString Path=FPaths::ProjectDir()/TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Exe/S44.SRP");
    if(!TestTrue(TEXT("Actual unreferenced S44 activity2 now decodes"),ImportWadScriptActivities(Path,Entries,4096,4096,Activities,Output))){return false;}
    const auto* Activity=Activities.FindByPredicate([](const auto& A){return A.Id==2;});
    if(!Activity){AddError(TEXT("Missing original activity2"));return false;}
    if(!TestEqual(TEXT("Exact S44 activity2 contains unlock plus its original message"),Activity->Commands.Num(),2)){return false;}
    TestEqual(TEXT("First original command remains opcode18"),Activity->Commands[0].Operation,EWadScriptOperation::UnlockDoor);
    TestEqual(TEXT("Second original command remains the authored message"),Activity->Commands[1].Operation,EWadScriptOperation::Message);
    TestEqual(TEXT("Original message is retained rather than discarded"),Activity->Commands[1].Text,FString(TEXT("You somehow feel less burdened.")));
    TestEqual(TEXT("Original unlock byte offset is retained"),Activity->Commands[0].SourceOffset,0);
    TestEqual(TEXT("Original message byte offset is retained"),Activity->Commands[1].SourceOffset,3);
    auto Edited=*Activity;Edited.Commands[1].Text=TEXT("User edit");
    TestFalse(TEXT("Full-body idempotence comparison rejects a user message edit"),FWadScriptActivity::StaticStruct()->CompareScriptStruct(Activity,&Edited,0));
    Edited=*Activity;
    TestTrue(TEXT("Unmodified full source body passes the import idempotence comparison"),FWadScriptActivity::StaticStruct()->CompareScriptStruct(Activity,&Edited,0));
    const auto* Unlock=Activity->Commands.FindByPredicate([](const auto& C){return C.Operation==EWadScriptOperation::UnlockDoor;});
    if(!Unlock){AddError(TEXT("Missing original opcode18"));return false;}
    TestTrue(TEXT("Original instruction is literal DoorUnlock43"),!Unlock->Left.bVariable&&Unlock->Left.Value==43);
    UWorld* W=UWorld::CreateWorld(EWorldType::Game,false);if(!W){return false;}
    W->SetGameInstance(NewObject<UGameInstance>());
    auto* Level=W->SpawnActor<ANativeWadLevel>();
    const auto* DoorProperty=FindFProperty<FArrayProperty>(ANativeWadLevel::StaticClass(),TEXT("Doors"));
    const auto* ActivityProperty=FindFProperty<FArrayProperty>(ANativeWadLevel::StaticClass(),TEXT("ImportedActivities"));
    auto& Door=DoorProperty->ContainerPtrToValuePtr<TArray<FAAWadNativeDoor>>(Level)->AddDefaulted_GetRef();
    Door.Sector=43;Door.LockStrength=NativeWadRules::AbsoluteDoorLock;Door.RequiredItem=4;
    *ActivityProperty->ContainerPtrToValuePtr<TArray<FWadScriptActivity>>(Level)=Activities;
    TestEqual(TEXT("Stored activity alone does not unlock or invent trigger"),Level->GetDoorLockStrength(43),int32(NativeWadRules::AbsoluteDoorLock));
    TestTrue(TEXT("Explicit script call executes stored opcode"),Level->RunWadActivity(2,nullptr));
    TestEqual(TEXT("Script unlock directly clears absolute lock"),Level->GetDoorLockStrength(43),0);
    FWadLevelCheckpoint Saved;TestTrue(TEXT("Script-unlocked state persists"),Level->WriteCheckpoint(Saved,true));
    TestTrue(TEXT("Required-key gate is explicitly unlocked in saved state"),Saved.UnlockedItemDoors.Contains(43));
    TestTrue(TEXT("Script lock result restores"),Level->RestoreCheckpoint(Saved));
    TestEqual(TEXT("Reload does not relock door"),Level->GetDoorLockStrength(43),0);
    W->DestroyWorld(false);return true;
}
