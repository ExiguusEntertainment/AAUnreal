#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "NativeWadScript.h"

#if WITH_EDITOR
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalStoredScriptCoverage,"AAOriginal.WAD.Activities.AllStoredSourceBodies",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalStoredScriptCoverage::RunTest(const FString&)
{
    const FString Root=FPaths::ProjectDir()/TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Exe");
    TArray<FString> Files;IFileManager::Get().FindFiles(Files,*(Root/TEXT("S*.SRP")),true,false);Files.Sort();
    TestEqual(TEXT("All 30 original campaign script files are independently scanned"),Files.Num(),30);
    int32 TotalPlaces=0,TotalCommands=0,Unlocks=0;TSet<EWadScriptOperation> Operations;
    for(const auto& File:Files)
    {
        TArray<uint8> Bytes;if(!TestTrue(TEXT("Read original stored script"),FFileHelper::LoadFileToArray(Bytes,*(Root/File)))||Bytes.Num()<64){return false;}
        const auto U16=[&](int32 At){return uint32(Bytes[At])|(uint32(Bytes[At+1])<<8);};
        const uint32 Events=U16(0),Places=U16(2),Size=U16(4)|(U16(6)<<16);
        const uint64 Table=64ull+Size+Events*2ull;
        if(!TestTrue(TEXT("Original place table stays within the actual source bytes"),Table+Places*2ull<=uint64(Bytes.Num()))){return false;}
        TArray<int32> Ids;
        for(uint32 Id=0;Id<Places;++Id)
        {
            const uint32 Offset=U16(int32(Table+Id*2));
            if(Offset==0xffff){continue;}
            if(!TestTrue(TEXT("Every stored source label points into bytecode"),Offset<Size)){return false;}
            Ids.Add(int32(Id));
        }
        struct FDecodeOutput : FOutputDevice
        {
            FString Text;
            virtual void Serialize(const TCHAR* Message,ELogVerbosity::Type,const FName&) override {Text+=Message;Text+=TEXT("\n");}
        } Output;
        TArray<FWadScriptActivity> Decoded;
        // This exercises every stored body, including labels which no map
        // trigger currently references. Geometry bounds are tested separately.
        if(!TestTrue(TEXT("Every stored activity decodes through production parser"),ImportWadScriptActivities(Root/File,Ids,MAX_uint16,MAX_uint16,Decoded,Output)))
        {AddError(File+TEXT(": ")+Output.Text);return false;}
        TestFalse(TEXT("No stored effect or missile is silently deferred"),Output.Text.Contains(TEXT("defers opcode")));
        TestEqual(TEXT("All original stored labels have exactly one imported native body"),Decoded.Num(),Ids.Num());
        TSet<int32> Seen;
        for(const auto& Activity:Decoded)
        {
            TestTrue(TEXT("Native activity preserves an original label identity"),Ids.Contains(Activity.Id)&&!Seen.Contains(Activity.Id));Seen.Add(Activity.Id);
            for(const auto& Command:Activity.Commands)
            {
                ++TotalCommands;Operations.Add(Command.Operation);
                TestTrue(TEXT("Every command retains its source byte offset for checkpoint continuation"),Command.SourceOffset>=0);
                if(Command.Operation==EWadScriptOperation::UnlockDoor){++Unlocks;TestEqual(TEXT("S44 retains its stored absolute door unlock"),File,FString(TEXT("S44.SRP")));}
            }
        }
        TotalPlaces+=Ids.Num();
    }
    TestEqual(TEXT("Original stored scripts contain exactly one DoorUnlock command"),Unlocks,1);
    AddInfo(FString::Printf(TEXT("Stored source coverage: %d files, %d labels, %d native commands, %d native operation variants, no deferred command."),Files.Num(),TotalPlaces,TotalCommands,Operations.Num()));
    return true;
}
#endif
