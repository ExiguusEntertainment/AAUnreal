#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/OutputDeviceNull.h"
#include "Misc/Paths.h"
#include "../../AAOriginal/Private/NativeWadHudData.h"
#include "../../AAOriginal/Private/NativeWadItemSource.h"
#include "../../AAOriginal/Private/NativeWadShopPrice.h"

namespace AAOriginalShopPriceTests
{
    struct FExpectedAmuletPrice { int32 Type; int32 Copper; };
    constexpr FExpectedAmuletPrice SignedAmulets[] = {
        {600,44000},{601,50000},{602,40000},{603,42000},{604,42000},{605,40000},{606,35000},{607,38000},
        {609,40000},{611,35000},{613,60000},{615,50000},{616,35000},{617,35000},{618,35000},{619,50000}
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalShopPriceWords,"AAOriginal.WAD.Gameplay.ShopPriceWords",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAAOriginalShopPriceWords::RunTest(const FString& Parameters)
{
    using NativeWadShopPrice::TrySourceValue;
    int32 Copper = 123456;
    TestTrue(TEXT("Signed source halfword decodes"),TrySourceValue(-30536,611,Copper));
    TestEqual(TEXT("Amulet11 retains the original35000 copper price"),Copper,35000);
    TestTrue(TEXT("Unsigned spelling of the same halfword decodes"),TrySourceValue(35000,611,Copper));
    TestEqual(TEXT("Unsigned and signed source representations agree"),Copper,35000);
    TestTrue(TEXT("The unsigned maximum is a valid base price"),TrySourceValue(-1,0,Copper));
    TestEqual(TEXT("Signed minusone means65535, never a negative price"),Copper,65535);

    constexpr int32 ExpectedFor100[16] = {100,5,25,50,100,150,200,300,400,600,800,1200,100,100,100,100};
    for (int32 Color=0;Color<16;++Color)
    {
        TestTrue(TEXT("Every original color table is accepted"),TrySourceValue(100,Color<<12,Copper));
        TestEqual(FString::Printf(TEXT("Source color%d has its original percentage"),Color),Copper,ExpectedFor100[Color]);
    }
    TestTrue(TEXT("Fractional copper truncates after multiplication"),TrySourceValue(99,1<<12,Copper));
    TestEqual(TEXT("Wood price99 times5percent floors to4"),Copper,4);
    TestTrue(TEXT("Large multiplied prices narrow only after division"),TrySourceValue(65535,11<<12,Copper));
    TestEqual(TEXT("65535 times1200percent returns source T_word16 65524"),Copper,65524);
    TestTrue(TEXT("Exact65536 result wraps like source return type"),TrySourceValue(32768,6<<12,Copper));
    TestEqual(TEXT("Final uint16 wrap is preserved instead of clamped"),Copper,0);

    for (const int32 Bad : {MIN_int32,-32769,65536,MAX_int32})
    {
        Copper=123456;
        TestFalse(TEXT("Out-of-word source price refuses"),TrySourceValue(Bad,611,Copper));
        TestEqual(TEXT("Refusal leaves output untouched"),Copper,123456);
    }
    for (const int32 Bad : {-1,65536,MAX_int32})
    {
        Copper=123456;
        TestFalse(TEXT("Out-of-word object identity refuses"),TrySourceValue(100,Bad,Copper));
        TestEqual(TEXT("Identity refusal leaves output untouched"),Copper,123456);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalShopPriceSource,"AAOriginal.WAD.Gameplay.ShopPriceSource",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAAOriginalShopPriceSource::RunTest(const FString& Parameters)
{
    using namespace AAOriginalShopPriceTests;
    TSet<int32> Types{12492,32968,37569,41669,45765};
    for (const auto& Entry:SignedAmulets) { Types.Add(Entry.Type); }
    TMap<int32,FWadAuthoredItem> Items;
    FOutputDeviceNull Output;
    if (!TestTrue(TEXT("Actual INF art and inventory rules import"),ReadWadAuthoredItems(Types,Items,Output))) { return false; }
    const FString Root=FPaths::ProjectDir()/TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Resources/ArtFinal/OBJS");
    for (const auto& Entry:SignedAmulets)
    {
        const auto* Item=Items.Find(Entry.Type);
        if (!TestNotNull(TEXT("Original expensive amulet imports"),Item)) { return false; }
        const FString Name=FString::Printf(TEXT("amulet%02d"),Entry.Type-600);
        TArray<uint8> Compiled;
        if (!TestTrue(TEXT("Original compiled OAF is readable"),FFileHelper::LoadFileToArray(Compiled,*(Root/Name/(Name+TEXT(".OAF")))))
            ||!TestTrue(TEXT("Compiled object header contains its packed value word"),Compiled.Num()>=22)) { return false; }
        // OBJTYPE.C packed T_objectType: numStances2,lockCount4,radius2,
        // attributes2,weight2,value2,script4,health2,objMoveAttr2.
        const int32 ShippedWord=int32(Compiled[12])|(int32(Compiled[13])<<8);
        TestEqual(FString::Printf(TEXT("Compiled OAF%d independently confirms unsigned source value"),Entry.Type),ShippedWord,Entry.Copper);
        TestEqual(FString::Printf(TEXT("Imported amulet%d keeps compiled copper value"),Entry.Type),Item->Details.ValueCopper,ShippedWord);
    }
    const FExpectedAmuletPrice Packed[]={{12492,300},{32968,400},{37569,14400},{41669,38400},{45765,57600}};
    for (const auto& Entry:Packed)
    {
        const auto* Item=Items.Find(Entry.Type);
        if (!TestNotNull(TEXT("Full packed equipment identity imports"),Item)) { return false; }
        TestEqual(FString::Printf(TEXT("Packed equipment%d preserves source scaling"),Entry.Type),Item->Details.ValueCopper,Entry.Copper);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalShopPriceCatalog,"AAOriginal.WAD.Gameplay.ShopPriceCatalog",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAAOriginalShopPriceCatalog::RunTest(const FString& Parameters)
{
    FOutputDeviceNull Output;
    TSet<int32> Types;
    for (const bool bBank : {false,true})
    {
        TMap<int32,int32> Tiers;
        if (!TestTrue(TEXT("Original merchant stock parses"),ReadWadShopStock(bBank,Tiers,Output))) { return false; }
        for (const auto& Entry:Tiers) { Types.Add(Entry.Key); }
    }
    TMap<int32,FWadAuthoredItem> Original;
    if (!TestTrue(TEXT("Every stocked item resolves its original price"),ReadWadAuthoredItems(Types,Original,Output))) { return false; }
    const auto* Catalog=static_cast<UNativeWadHudData*>(LoadObject<UObject>(nullptr,UNativeWadHudData::ObjectPath));
    if (!TestNotNull(TEXT("Refreshed saved merchant catalog exists"),Catalog)) { return false; }
    for (const int32 Type:Types)
    {
        const auto* Parsed=Original.Find(Type);
        const auto* Saved=Catalog->ItemDetails.Find(Type);
        if (!TestNotNull(FString::Printf(TEXT("Source merchant item%d imported"),Type),Parsed)
            ||!TestNotNull(FString::Printf(TEXT("Saved merchant item%d exists"),Type),Saved)) { return false; }
        TestEqual(FString::Printf(TEXT("Saved merchant price%d matches source including unsigned and packed values"),Type),
            Saved->ValueCopper,Parsed->Details.ValueCopper);
        TestTrue(TEXT("Merchant prices are never negative"),Saved->ValueCopper>=0);
    }
    return true;
}
