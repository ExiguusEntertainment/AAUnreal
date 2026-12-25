#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Internationalization/Regex.h"
#include "NativeWadEncounter.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalCreatureTreasureCoverage,"AAOriginal.WAD.Gameplay.CreatureTreasureSourceCoverage",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalCreatureTreasureCoverage::RunTest(const FString& Parameters)
{
    const FString Root=FPaths::ProjectDir()/TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor");FString Data,Logic;
    if(!FFileHelper::LoadFileToString(Data,*(Root/TEXT("Include/CREDATA.H")))||!FFileHelper::LoadFileToString(Logic,*(Root/TEXT("Source/CRELOGIC.C")))){return false;}
    const TMap<FString,TPair<int32,int32>> Fixed={
        {TEXT("CRELOGIC_DFT_TREASURE"),{0,0}},{TEXT("TREASURE_TYPE_NONE"),{0,0}},
        {TEXT("TREASURE_TYPE_SHADOW"),{0,0}},{TEXT("TREASURE_TYPE_LICH"),{0,0}},{TEXT("TREASURE_TYPE_MAMMA_DRAGON"),{0,0}},
        {TEXT("TREASURE_TYPE_1_PLAT"),{106,106}},{TEXT("TREASURE_TYPE_1_GOLD"),{104,104}},
        {TEXT("TREASURE_TYPE_1_SILVER"),{102,102}},{TEXT("TREASURE_TYPE_5_COPPER"),{101,101}},
        {TEXT("TREASURE_TYPE_ELK"),{247,0}},{TEXT("TREASURE_TYPE_EXIGUUS"),{416,416}},
        {TEXT("TREASURE_TYPE_ELYMAS"),{417,417}},{TEXT("TREASURE_TYPE_JUGURTHA"),{415,415}},
        {TEXT("TREASURE_TYPE_VITORIX"),{234,234}},{TEXT("TREASURE_TYPE_MATTAN"),{908,908}},
        {TEXT("TREASURE_TYPE_KOA_FOOTMAN"),{144,0}},{TEXT("TREASURE_TYPE_KOA_HORSEMAN"),{147,0}},
        {TEXT("TREASURE_TYPE_EVIL_ARCHER"),{145,0}},{TEXT("TREASURE_TYPE_MIGHTY_HUNTER"),{0,0}}};
    const TMap<FString,TPair<FString,int32>> Tables={
        {TEXT("TREASURE_TYPE_BAD_KNIGHT"),{TEXT("badKnightList"),818}},
        {TEXT("TREASURE_TYPE_MITHRIL_BAD_KNIGHT"),{TEXT("mithrilBadKnightList"),32968}},
        {TEXT("TREASURE_TYPE_EVIL_KNIGHT"),{TEXT("evilKnightList"),102}},
        {TEXT("TREASURE_TYPE_SILVER_EVIL_KNIGHT"),{TEXT("silverEvilKnightList"),103}},
        {TEXT("TREASURE_TYPE_BRONZE_EVIL_KNIGHT"),{TEXT("bronzeEvilKnightList"),202}},
        {TEXT("TREASURE_TYPE_TROJAN"),{TEXT("trojanList"),202}}};
    TMap<FString,TArray<int32>> Values;
    for(const auto& P:Tables)
    {
        FRegexMatcher M(FRegexPattern(P.Value.Key+TEXT("\\[12\\]\\s*=\\s*\\{([^}]+)\\}")),Logic);
        if(!TestTrue(TEXT("Read original source table"),M.FindNext())){return false;}
        TArray<FString> Fields;M.GetCaptureGroup(1).ParseIntoArray(Fields,TEXT(","),true);
        auto& V=Values.Add(P.Key);for(const auto& F:Fields){V.Add(FCString::Atoi(*F.TrimStartAndEnd()));}
        if(!TestEqual(TEXT("Original table has twelve entries"),V.Num(),12)){return false;}
    }
    for(int32 Start=Data.Find(TEXT("/*"));Start!=INDEX_NONE;Start=Data.Find(TEXT("/*")))
    {const int32 End=Data.Find(TEXT("*/"),ESearchCase::CaseSensitive,ESearchDir::FromStart,Start+2);if(End==INDEX_NONE){return false;}Data.RemoveAt(Start,End+2-Start);}
    FRegexMatcher Record(FRegexPattern(TEXT("\\{([^{}]+)\\}")),Data);int32 Count=0;
    while(Record.FindNext())
    {
        const FString Body=Record.GetCaptureGroup(1);
        TArray<FString> F;Body.ParseIntoArray(F,TEXT(","),true);for(auto& V:F){V.TrimStartAndEndInline();}if(!F.IsEmpty()&&F.Last().IsEmpty()){F.Pop();}
        int32 Type=0;if(F.Num()!=43||!LexTryParseString(Type,*F[0])){continue;}++Count;
        const FString& T=F[23];
        for(uint16 Roll=0;Roll<24;++Roll)
        {
            int32 Death=0,Steal=0;bool Known=true;
            if(const auto* P=Fixed.Find(T)){Death=P->Key;Steal=P->Value;}
            else if(const auto* Table=Tables.Find(T)){Death=Values[T][Roll%12];Steal=Table->Value;}
            else if(T==TEXT("TREASURE_TYPE_BLUE_WIZARD")){Death=Steal=(Roll&1)?102:362;}
            else if(T==TEXT("TREASURE_TYPE_EVIL_ORANGE_WIZARD")){Death=(Roll&1)?373:104;Steal=104;}
            else if(T==TEXT("TREASURE_TYPE_DRUID")){Death=Steal=(Roll&1)?202:822;}
            else if(T==TEXT("TREASURE_TYPE_POISON_DRUID")){Death=Steal=(Roll&1)?202:825;}
            else if(T==TEXT("TREASURE_TYPE_ELF_ARCHER")){Death=(Roll&1)?144:100;Steal=100;}
            else{Known=false;}
            if(!Known){AddError(TEXT("Unreviewed original treasure category: ")+T);return false;}
            TestEqual(*FString::Printf(TEXT("Full type%d source-selected ordinary treasure roll%d"),Type,Roll),ResolveWadCreatureTreasure(Type,Roll).ItemType,Death);
            TestEqual(*FString::Printf(TEXT("Full type%d source-selected stolen treasure roll%d"),Type,Roll),ResolveWadStolenTreasure(Type,Roll),Steal);
        }
    }
    TestTrue(TEXT("Coverage includes all original creature and missile records"),Count>=70);
    return true;
}
