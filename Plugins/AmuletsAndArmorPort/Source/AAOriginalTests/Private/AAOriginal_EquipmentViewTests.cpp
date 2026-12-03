#include "Misc/AutomationTest.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "NativeWadPlayer.h"
#include "../../AAOriginal/Private/NativeWadEquipmentView.h"
#include "../../AAOriginal/Private/NativeWadCharacterMiniature.h"

namespace
{
    struct FEquipmentFixture
    {
        UWorld* World=nullptr;ANativeWadPlayer* Player=nullptr;
        explicit FEquipmentFixture(int32 ShieldPower=0,bool bPotion=false)
        {
            World=UWorld::CreateWorld(EWorldType::Game,false);if(!World){return;}
            World->SetGameInstance(NewObject<UGameInstance>());
            FWadPlayerEffects Effects;
            if(ShieldPower){Effects.Apply({TEXT("spell:48"),EWadTimedEffectKind::Status,NativeWadRules::SpellShieldStatus,ShieldPower,60});}
            if(bPotion){Effects.Apply({FWadPlayerEffects::ConsumableOwner(808),EWadTimedEffectKind::ShieldPotion,0,10,60});}
            const FString Options=TEXT("/Game/Maps/L30?WadCreated=1?WadClass=1?WadItems=200,700,702,702,703,701,712")
                TEXT("?WadReady=0?WadWorn=1,2,3,4,5,6?WadOwnedEffects=")+Effects.Encode();
            World->URL=FURL(nullptr,*Options,TRAVEL_Absolute);
            Player=World->SpawnActor<ANativeWadPlayer>();auto* Controller=World->SpawnActor<APlayerController>();
            if(!Player||!Controller){return;}
            World->AddController(Controller);Controller->Possess(Player);Player->DispatchBeginPlay();
        }
        ~FEquipmentFixture(){if(World){World->DestroyWorld(false);}}
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalEquipmentLivePresentation,"AAOriginal.WAD.Interface.EquipmentLivePresentation",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalEquipmentLivePresentation::RunTest(const FString& Parameters)
{
    using namespace NativeWadRules;using namespace NativeWadEquipmentView;
    FEquipmentFixture Physical;
    if(!TestNotNull(TEXT("Live equipped Knight fixture"),Physical.Player)){return false;}
    const auto BeforeItems=Physical.Player->GetCarriedItems();const FString BeforeEffects=Physical.Player->GetOwnedEffects().Encode();
    const auto BeforeXP=Physical.Player->GetExperience();const auto View=Build(*Physical.Player);
    TestEqual(TEXT("All eight original form fields are supplied"),View.Percentages.Num(),8);
    if(View.Percentages.Num()!=8){return false;}
    TestEqual(TEXT("A real worn physical shield does not masquerade as active magical shielding in506"),View.Percentages[6],0);
    // DES00700 helmet=0; cloth chest/bracers/leggings701/702/703=6.
    // STATS.C weights head/arms2 and chest/legs4, omitting shield-hand.
    TestEqual(TEXT("Source cloth pieces contribute their original weighted total"),View.Percentages[7],(2*(0+6+6)+4*(6+6))/14);
    TestEqual(TEXT("Actual source physical shield remains equipped"),Physical.Player->GetWornSlot(ShieldSlot),6);
    TestEqual(TEXT("Live miniature includes both distinct bracer objects"),View.Miniature.WornSlots[RightArmSlot],2);
    TestEqual(TEXT("Live miniature preserves the other original bracer location"),View.Miniature.WornSlots[LeftArmSlot],3);
    const auto* Art=LoadArt();if(!TestNotNull(TEXT("Saved original miniature art dependency"),Art)){return false;}
    const auto Parts=NativeWadCharacterMiniature::ResolveParts(*Art,View.Miniature);
    TestEqual(TEXT("Actual readied dagger supplies source weapon body542"),Parts[NativeWadCharacterMiniature::Weapon],542);
    // INVENTOR.C G_armorToBodyPartTable maps SHIELD to526;516 belongs
    // to G_weaponToBodyPartTable's WEAPON_NONE entry, not this armor.
    TestEqual(TEXT("Worn shield712 uses the exact original armor SHIELD body526"),Parts[NativeWadCharacterMiniature::Shield],526);
    TestTrue(TEXT("Building rendering input neither creates kits nor changes inventory"),BeforeItems==Physical.Player->GetCarriedItems());
    TestEqual(TEXT("Rendering input never reapplies item or spell effects"),Physical.Player->GetOwnedEffects().Encode(),BeforeEffects);
    TestEqual(TEXT("Rendering input grants no advancement"),Physical.Player->GetExperience(),BeforeXP);
    Physical.Player->ClickArmorSlot(ShieldSlot);
    TestEqual(TEXT("Normal armor click removes the physical shield"),Physical.Player->GetWornSlot(ShieldSlot),INDEX_NONE);
    const auto WithoutShield=Build(*Physical.Player);
    TestEqual(TEXT("Removing physical shield leaves the original total armor policy unchanged"),WithoutShield.Percentages[7],View.Percentages[7]);
    TestEqual(TEXT("Removing physical shield never changes active magical shield field506"),WithoutShield.Percentages[6],View.Percentages[6]);
    {
        FEquipmentFixture Mixed(40,true);if(!Mixed.Player){return false;}
        const auto MixedView=Build(*Mixed.Player);
        TestEqual(TEXT("Field506 combines real spell and timed potion shield owners"),MixedView.Percentages[6],50);
        TestEqual(TEXT("Field507 retains the source weighted magic mitigation result"),MixedView.Percentages[7],50);
    }
    {
        FEquipmentFixture Strong(110,true);if(!Strong.Player){return false;}
        const auto StrongView=Build(*Strong.Player);
        TestEqual(TEXT("Raw source506 shielding is not capped at90 or100 for display"),StrongView.Percentages[6],120);
        TestEqual(TEXT("Only total mitigation applies the source90 magical shield cap"),StrongView.Percentages[7],90);
    }
    TestTrue(TEXT("Neck bitmap uses source integer inclusive-rectangle centering without shrinking"),JewelryOrigin(0,{20,18})==FVector2D(288,17));
    TestTrue(TEXT("Ring bitmap preserves its original natural size and integer center"),JewelryOrigin(1,{11,9})==FVector2D(294,36));
    return true;
}
