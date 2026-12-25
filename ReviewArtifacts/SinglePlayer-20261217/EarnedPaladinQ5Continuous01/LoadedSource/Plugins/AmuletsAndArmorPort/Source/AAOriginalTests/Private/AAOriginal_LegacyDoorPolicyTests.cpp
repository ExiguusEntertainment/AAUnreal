#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "NativeWadLevel.h"
#include "NativeWadRules.h"
#include "../../AAOriginal/Private/NativeWadCheckpoint.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/UnrealType.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalLegacyDoorPolicy,"AAOriginal.WAD.Gameplay.LegacyBooleanDoorPolicy",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalLegacyDoorPolicy::RunTest(const FString&)
{
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);if(!World){return false;}
    ON_SCOPE_EXIT{World->DestroyWorld(false);};World->SetGameInstance(NewObject<UGameInstance>());
    auto* Level=World->SpawnActor<ANativeWadLevel>();if(!Level){return false;}
    auto* Property=FindFProperty<FArrayProperty>(ANativeWadLevel::StaticClass(),TEXT("Doors"));
    if(!Property){return false;}
    auto& Door=Property->ContainerPtrToValuePtr<TArray<FAAWadNativeDoor>>(Level)->AddDefaulted_GetRef();
    Door.Sector=43;Door.LockStrength=0;Door.RequiredItem=0;
    FWadLevelCheckpoint Legacy;if(!Level->WriteCheckpoint(Legacy,true)){return false;}
    Legacy.ScriptLockedDoors.Add(43); // Old saves contain no numeric-hit history.
    TestTrue(TEXT("An original boolean-only checkpoint restores"),Level->RestoreCheckpoint(Legacy));
    TestEqual(TEXT("Missing numeric data cannot invent one strengthening hit"),Level->GetDoorLockStrength(43),int32(NativeWadRules::AbsoluteDoorLock));
    auto Both=Legacy;Both.DoorLockStrengths.Add(43,20);
    TestTrue(TEXT("Both stored fields restore without weakening old authority"),Level->RestoreCheckpoint(Both));
    TestEqual(TEXT("Legacy absolute flag takes precedence over numeric20"),Level->GetDoorLockStrength(43),int32(NativeWadRules::AbsoluteDoorLock));
    FWadLevelCheckpoint Saved;if(!Level->WriteCheckpoint(Saved,true)){return false;}
    TestTrue(TEXT("Resave retains the legacy flag"),Saved.ScriptLockedDoors.Contains(43));
    TestEqual(TEXT("Resave does not alter separately recorded numeric state"),Saved.DoorLockStrengths.FindRef(43),20);
    auto* Object=NewObject<UNativeWadCheckpoint>();Object->Level=Saved;TArray<uint8> Bytes;
    if(!UGameplayStatics::SaveGameToMemory(Object,Bytes)){return false;}
    auto* Loaded=Cast<UNativeWadCheckpoint>(UGameplayStatics::LoadGameFromMemory(Bytes));
    if(!Loaded||!Level->RestoreCheckpoint(Loaded->Level)){return false;}
    TestEqual(TEXT("Actual SaveGame codec retains conservative lock state"),Level->GetDoorLockStrength(43),int32(NativeWadRules::AbsoluteDoorLock));
    auto Invalid=Saved;Invalid.ScriptLockedDoors.Add(9999);
    TestFalse(TEXT("Invalid legacy door refuses before live mutation"),Level->RestoreCheckpoint(Invalid));
    TestEqual(TEXT("Rejected legacy record leaves actual lock intact"),Level->GetDoorLockStrength(43),int32(NativeWadRules::AbsoluteDoorLock));
    for(int32 Value:{-1,256})
    {
        Invalid=Saved;Invalid.DoorLockStrengths.Add(43,Value);
        TestFalse(TEXT("Out-of-range numeric strength refuses atomically"),Level->RestoreCheckpoint(Invalid));
        TestEqual(TEXT("Refused numeric migration cannot unlock legacy door"),Level->GetDoorLockStrength(43),int32(NativeWadRules::AbsoluteDoorLock));
    }
    TestTrue(TEXT("A real source-supported pick action can clear absolute lock"),Level->PickDoorLock(43));
    TestEqual(TEXT("Successful action produces a genuine unlocked state"),Level->GetDoorLockStrength(43),0);
    TestTrue(TEXT("Changed state saves after the real action"),Level->WriteCheckpoint(Saved,true));
    TestFalse(TEXT("Only the action removes the old flag"),Saved.ScriptLockedDoors.Contains(43));
    TestEqual(TEXT("New exact strength is zero"),Saved.DoorLockStrengths.FindRef(43),0);
    return true;
}
