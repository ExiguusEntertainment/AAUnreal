#include "Misc/AutomationTest.h"
#include "../../AAOriginal/Private/NativeWadCampaignVerification.h"
#include "../../AAOriginal/Private/NativeWadTown.h"
#include "Json.h"
#include "UObject/UObjectGlobals.h"

#if WITH_DEV_AUTOMATION_TESTS
namespace
{
    TSharedRef<FJsonObject> Proof(const UNativeWadTownData& Data)
    {
        auto Result=MakeShared<FJsonObject>();TArray<TSharedPtr<FJsonValue>> Returns,Maps,Entries;
        int64 XP=0,Wallet=0;
        const auto AddRun=[&](int32 Quest,bool Success,bool Early)
        {
            const auto& Rule=Data.Quests[Quest];auto Row=MakeShared<FJsonObject>();
            const int32 Run=Returns.Num();TArray<TSharedPtr<FJsonValue>> Visits;
            const int32 Count=Early?1:Rule.Maps.Num();
            for(int32 I=0;I<Count;++I)
            {
                const int32 Map=Rule.Maps[I];auto Entry=MakeShared<FJsonObject>();
                Entry->SetNumberField(TEXT("map"),Map);Entry->SetNumberField(TEXT("run"),Run);Entry->SetNumberField(TEXT("active_quest"),Quest);
                Visits.Add(MakeShared<FJsonValueNumber>(Map));Maps.Add(MakeShared<FJsonValueNumber>(Map));Entries.Add(MakeShared<FJsonValueObject>(Entry));
            }
            Row->SetNumberField(TEXT("run"),Run);Row->SetNumberField(TEXT("quest"),Quest);Row->SetBoolField(TEXT("succeeded"),Success);
            const int32 ObjectiveBefore=Success&&Rule.QuestItem!=0?1:0;
            Row->SetBoolField(TEXT("objective_owned_before_return"),Rule.QuestItem==0||ObjectiveBefore>0);
            Row->SetNumberField(TEXT("objective_count_before"),ObjectiveBefore);
            Row->SetNumberField(TEXT("objective_count_after"),ObjectiveBefore-((Success&&!Rule.bKeepItem&&Rule.QuestItem!=0)?1:0));
            Row->SetArrayField(TEXT("maps"),Visits);Row->SetNumberField(TEXT("last_map"),Rule.Maps[Count-1]);
            Row->SetNumberField(TEXT("xp_before"),XP);Row->SetNumberField(TEXT("wallet_before"),Wallet);
            Row->SetNumberField(TEXT("xp_reward"),Success?Rule.Experience:0);Row->SetNumberField(TEXT("gold_reward"),Success?Rule.Gold:0);
            XP+=Success?Rule.Experience:0;Wallet+=Success?int64(Rule.Gold)*100:0;
            Row->SetNumberField(TEXT("xp_after"),XP);Row->SetNumberField(TEXT("wallet_after"),Wallet);
            Returns.Add(MakeShared<FJsonValueObject>(Row));
        };
        // Explicit synthetic observer proof, not claimed earned play. An early
        // empty-handed return and repeated earlier quest precede final coverage.
        AddRun(0,false,true);
        for(int32 Quest=0;Quest<Data.Quests.Num();++Quest)
        {if(Quest==4){AddRun(1,true,false);}AddRun(Quest,true,false);}
        Result->SetArrayField(TEXT("returns"),Returns);Result->SetArrayField(TEXT("maps"),Maps);Result->SetArrayField(TEXT("entries"),Entries);return Result;
    }
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWadCampaignRunProvenance,"AAOriginal.WAD.Campaign.RepeatedRunProvenance",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FWadCampaignRunProvenance::RunTest(const FString& Parameters)
{
    const auto* Data=static_cast<UNativeWadTownData*>(LoadObject<UObject>(nullptr,TEXT("/Game/Maps/WadTown_Assets/Town/TownData.TownData")));
    if(!TestNotNull(TEXT("actual source Town quest catalog"),Data)||!TestEqual(TEXT("original seven adventures"),Data->Quests.Num(),7)){return false;}
    FString Error;auto Valid=Proof(*Data);
    TestTrue(TEXT("early failed run and repeated earlier quest preserve complete source coverage"),ValidateNativeWadCampaignRuns(*Valid,*Data,Error));
    auto BadReward=Proof(*Data);auto Rows=BadReward->GetArrayField(TEXT("returns"));auto Row=Rows[0]->AsObject();
    Row->SetNumberField(TEXT("gold_reward"),1);Row->SetNumberField(TEXT("wallet_after"),100);
    TestFalse(TEXT("even internally consistent failed-run reward injection is rejected"),ValidateNativeWadCampaignRuns(*BadReward,*Data,Error));
    auto NoObjective=Proof(*Data);Row=NoObjective->GetArrayField(TEXT("returns"))[1]->AsObject();
    Row->SetBoolField(TEXT("objective_owned_before_return"),false);Row->SetNumberField(TEXT("objective_count_before"),0);Row->SetNumberField(TEXT("objective_count_after"),0);
    TestFalse(TEXT("successful reward without an observed owned objective is rejected"),ValidateNativeWadCampaignRuns(*NoObjective,*Data,Error));
    auto ExtraXP=Proof(*Data);Row=ExtraXP->GetArrayField(TEXT("returns"))[1]->AsObject();
    Row->SetNumberField(TEXT("xp_after"),Row->GetNumberField(TEXT("xp_after"))+1);
    TestFalse(TEXT("one unearned XP in an actual source reward is rejected"),ValidateNativeWadCampaignRuns(*ExtraXP,*Data,Error));
    auto BadOrder=Proof(*Data);Rows=BadOrder->GetArrayField(TEXT("returns"));auto Visits=Rows[1]->AsObject()->GetArrayField(TEXT("maps"));
    Swap(Visits[1],Visits[2]);Rows[1]->AsObject()->SetArrayField(TEXT("maps"),Visits);
    // Change both flat lists too: coverage alone still has every map, but the
    // authored per-run ordering must reject this internally consistent forgery.
    auto Flat=BadOrder->GetArrayField(TEXT("maps"));auto EntryRows=BadOrder->GetArrayField(TEXT("entries"));
    Swap(Flat[2],Flat[3]);Swap(EntryRows[2],EntryRows[3]);BadOrder->SetArrayField(TEXT("maps"),Flat);BadOrder->SetArrayField(TEXT("entries"),EntryRows);
    TestFalse(TEXT("coverage with a reordered source chain is rejected"),ValidateNativeWadCampaignRuns(*BadOrder,*Data,Error));
    auto Missing=Proof(*Data);Rows=Missing->GetArrayField(TEXT("returns"));
    Row=Rows.Last()->AsObject();Row->SetBoolField(TEXT("succeeded"),false);
    Row->SetBoolField(TEXT("objective_owned_before_return"),false);Row->SetNumberField(TEXT("objective_count_before"),0);Row->SetNumberField(TEXT("objective_count_after"),0);
    Row->SetNumberField(TEXT("gold_reward"),0);Row->SetNumberField(TEXT("xp_reward"),0);
    Row->SetNumberField(TEXT("xp_after"),Row->GetNumberField(TEXT("xp_before")));Row->SetNumberField(TEXT("wallet_after"),Row->GetNumberField(TEXT("wallet_before")));
    TestFalse(TEXT("all maps without final successful objective is incomplete"),ValidateNativeWadCampaignRuns(*Missing,*Data,Error));
    TArray<int32> Chain;const TArray<int32> Source={30,301,531,31,22};
    TestTrue(TEXT("source resume starts at its actual later map"),WadCampaignVerification::AppendRunMap(Source,Chain,531));
    TestTrue(TEXT("source resume follows authored successor"),WadCampaignVerification::AppendRunMap(Source,Chain,31));
    TestFalse(TEXT("source resume cannot skip directly to unrelated map"),WadCampaignVerification::AppendRunMap(Source,Chain,60));
    return true;
}
#endif
