#include "Misc/AutomationTest.h"
#include "NativeWadGameplayRngFixture.h"
#include "Misc/ScopeExit.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "NativeWadPlayer.h"

#if WITH_DEV_AUTOMATION_TESTS
namespace
{
    struct FAcidInventoryFixture
    {
        UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);
        ANativeWadPlayer* Player=nullptr;
        explicit FAcidInventoryFixture(const TCHAR* Items=TEXT("300,257,800,800,373"),int32 Ready=-1,const TCHAR* Extra=TEXT(""))
        {
            World->SetGameInstance(NewObject<UGameInstance>());
            World->URL=FURL(nullptr,*(FString::Printf(TEXT("/Game/Maps/L30?WadCreated=1?WadRuneRules=1?WadClass=%d?WadMaxHealth=30000?WadHealth=30000?WadFood=0?WadWater=0?WadItems=%s?WadReady=%d?WadWorn=-1,-1,-1,-1,-1,-1"),NativeWadRules::PaladinClass,Items,Ready)+Extra),TRAVEL_Absolute);
            Player=World->SpawnActor<ANativeWadPlayer>();if(Player) { Player->DispatchBeginPlay(); }
        }
        ~FAcidInventoryFixture(){World->DestroyWorld(false);}
    };
    int32 BranchSeed(bool Equipped)
    {
        // V1 seed 1: chance25, stored; seed3: chance34, equipped.
        // Both damage fixtures guarantee chance100. No gameplay retry/search.
        return Equipped?3:1;
    }
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalAcidStoredDestruction,"AAOriginal.WAD.Gameplay.AcidStoredDestruction",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalAcidStoredDestruction::RunTest(const FString&)
{
    FAcidInventoryFixture F;if(!F.Player) { return false; }
    TestTrue(TEXT("A physical page may be held independently of its stack"),F.Player->TakeInventoryItem(4));
    if(!TestTrue(TEXT("Select actual Combat stream for deterministic branch fixture"),NativeWadGameplayRngFixture::Seed(*F.Player,EWadGameplayRng::Combat,BranchSeed(false)))){return false;}
    F.Player->ReceiveTypedHit(5000,NativeWadRules::DamageFlag(NativeWadRules::EProjectileDamage::Acid));
    const auto& Items=F.Player->GetCarriedItems();
    TestEqual(TEXT("Guaranteed source acid chance destroys exactly one physical stack unit"),Items.Num(),4);
    TestTrue(TEXT("Source protects stored rune and key identities"),Items.Contains(300)&&Items.Contains(257));
    TestEqual(TEXT("Mouse-hand page is excluded from stored destruction"),F.Player->GetMouseHandItem(),373);
    TestEqual(TEXT("A stored stack loses one unit, not every identical item"),Items.FilterByPredicate([](int32 T){return T==800;}).Num(),1);
    TestTrue(TEXT("Removal keeps per-object ownership metadata aligned"),F.Player->HasValidCarriedObjectData());
    TestEqual(TEXT("A positive destruction chance consumes the full source counter"),F.Player->GetAcidDamageCount(),0);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalAcidEquipmentDestruction,"AAOriginal.WAD.Gameplay.AcidEquipmentDestruction",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalAcidEquipmentDestruction::RunTest(const FString&)
{
    FAcidInventoryFixture F(TEXT("200,800"),0);if(!F.Player) { return false; }
    if(!TestTrue(TEXT("Select actual Combat stream for deterministic branch fixture"),NativeWadGameplayRngFixture::Seed(*F.Player,EWadGameplayRng::Combat,BranchSeed(true)))){return false;}
    F.Player->ReceiveTypedHit(5000,NativeWadRules::DamageFlag(NativeWadRules::EProjectileDamage::Acid));
    TestEqual(TEXT("Equipped branch destroys the ready item"),F.Player->GetReadyItem(),0);
    TestEqual(TEXT("An unrelated stored unit survives equipped destruction"),F.Player->GetCarriedItems().Num(),1);
    TestEqual(TEXT("Survivor is the original potion"),F.Player->GetCarriedItems()[0],800);
    FAcidInventoryFixture Empty(TEXT("800"));if(!TestTrue(TEXT("Select actual Combat stream for deterministic branch fixture"),NativeWadGameplayRngFixture::Seed(*Empty.Player,EWadGameplayRng::Combat,BranchSeed(true)))){return false;}
    Empty.Player->ReceiveTypedHit(5000,NativeWadRules::DamageFlag(NativeWadRules::EProjectileDamage::Acid));
    TestEqual(TEXT("Empty chosen equipment branch never falls back to stored inventory"),Empty.Player->GetCarriedItems().Num(),1);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalAcidCounterProtection,"AAOriginal.WAD.Gameplay.AcidCounterProtection",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalAcidCounterProtection::RunTest(const FString&)
{
    FAcidInventoryFixture F(TEXT("800"));if(!F.Player) { return false; }
    F.Player->ReceiveTypedHit(20,NativeWadRules::DamageFlag(NativeWadRules::EProjectileDamage::Acid));
    TestEqual(TEXT("Small acid hits accumulate until the first source chance"),F.Player->GetAcidDamageCount(),20);
    F.Player->ReceiveTypedHit(20,NativeWadRules::NormalDamage);
    TestEqual(TEXT("Ordinary damage cannot advance acid corrosion"),F.Player->GetAcidDamageCount(),20);
    F.Player->ReceiveTypedHit(30,NativeWadRules::DamageFlag(NativeWadRules::EProjectileDamage::Acid));
    TestEqual(TEXT("The first whole chance clears residual acid even if its random roll fails"),F.Player->GetAcidDamageCount(),0);
    const FString ResistOptions=FString::Printf(TEXT("?WadEffect%d=30?WadEffectPower%d=1"),NativeWadRules::AcidResistStatus,NativeWadRules::AcidResistStatus);
    FAcidInventoryFixture Resist(TEXT("800"),-1,*ResistOptions);
    TestTrue(TEXT("Production saved acid resistance is active"),(Resist.Player->GetResistanceMask()&NativeWadRules::DamageFlag(NativeWadRules::EProjectileDamage::Acid))!=0);
    Resist.Player->ReceiveTypedHit(5000,NativeWadRules::DamageFlag(NativeWadRules::EProjectileDamage::Acid));
    TestEqual(TEXT("Acid resistance protects items and corrosion counter"),Resist.Player->GetAcidDamageCount(),0);
    TestEqual(TEXT("Resisted inventory unit survives"),Resist.Player->GetCarriedItems().Num(),1);
    FAcidInventoryFixture Saved(TEXT("800"),-1,TEXT("?WadAcidCount=23"));
    TestEqual(TEXT("Partial source corrosion counter loads from saved options"),Saved.Player->GetAcidDamageCount(),23);
    return true;
}
#endif
