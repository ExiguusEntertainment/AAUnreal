#include "Misc/AutomationTest.h"
#include "Algo/Find.h"
#include "Components/InputComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "NativeWadPlayer.h"
#include "../../AAOriginal/Private/NativeWadSpellFeedback.h"
#include "../../AAOriginal/Private/NativeWadHudData.h"
#include "Misc/OutputDeviceNull.h"
#include "NativeWadScript.h"

namespace WadSpellFeedbackTests
{
    // Independently inspect each exact archive payload, rather than only counting
    // the samples returned by the production importer.
    bool SourceSound(TConstArrayView<uint8> Archive,int32 Sound,TArray<uint8>& Out)
    {
        if(Archive.Num()<14||FMemory::Memcmp(Archive.GetData(),"Res!",4)!=0){return false;}
        const auto Read=[&](int32 At,int32 Width)
        {uint32 Result=0;for(int32 I=0;I<Width;++I){Result|=uint32(Archive[At+I])<<(I*8);}return Result;};
        const uint32 Start=Read(4,4),Size=Read(8,4),Count=Read(12,2);
        if(Size!=Count*39||uint64(Start)+Size>uint64(Archive.Num())){return false;}
        const FString Expected=FString::Printf(TEXT("snd#%d"),Sound);
        for(uint32 I=0;I<Count;++I)
        {
            const int32 At=int32(Start+39*I);ANSICHAR Name[15]={};FMemory::Memcpy(Name,Archive.GetData()+At+4,14);
            if(FString(ANSI_TO_TCHAR(Name))!=Expected){continue;}
            const uint32 Offset=Read(At+18,4),Length=Read(At+22,4);
            if(!Length||uint64(Offset)+Length>Start){return false;}
            Out.Reset();Out.Append(Archive.GetData()+Offset,int32(Length));return true;
        }
        return false;
    }
    struct FInputFixture
    {
        UWorld* World = nullptr;
        ANativeWadPlayer* Player = nullptr;
        UInputComponent* Input = nullptr;
        explicit FInputFixture(int32 Mana = 30000)
        {
            World = UWorld::CreateWorld(EWorldType::Game, false);
            if (!World) { return; }
            World->SetGameInstance(NewObject<UGameInstance>());
            World->URL.AddOption(TEXT("WadClass=4"));
            World->URL.AddOption(TEXT("WadCreated=1"));
            World->URL.AddOption(TEXT("WadRuneRules=1"));
            World->URL.AddOption(TEXT("WadLevel=100"));
            World->URL.AddOption(TEXT("WadAttributes=100,100,100,100,100,100"));
            World->URL.AddOption(TEXT("WadItems=309,310,311,312,313,314,315,316,317"));
            World->URL.AddOption(TEXT("WadMaxMana=30000"));
            World->URL.AddOption(*FString::Printf(TEXT("WadMana=%d"), Mana));
            Player = World->SpawnActor<ANativeWadPlayer>();
            if (!Player) { return; }
            Player->DispatchBeginPlay();
            Input = NewObject<UInputComponent>(Player);
            Player->SetupPlayerInputComponent(Input);
        }
        ~FInputFixture() { if (World) { World->DestroyWorld(false); } }
        bool EnablePlayerTick() const
        {
            APlayerController* Controller = World && Player ? World->SpawnActor<APlayerController>() : nullptr;
            if (!Controller) { return false; }
            World->AddController(Controller);
            Controller->Possess(Player);
            return Controller->IsLocalController();
        }
        bool Press(FKey Key) const
        {
            if (!Input) { return false; }
            for (const auto& Binding : Input->KeyBindings)
            {
                if (Binding.KeyEvent == IE_Pressed && Binding.Chord == FInputChord(Key))
                { Binding.KeyDelegate.Execute(Key); return true; }
            }
            return false;
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalSpellFeedbackSource, "AAOriginal.WAD.Gameplay.SpellFeedbackSource",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAAOriginalSpellFeedbackSource::RunTest(const FString&)
{
    using namespace NativeWadRules;
    using namespace NativeWadSpellFeedback;
    const FString Base = FPaths::ProjectDir() / TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor");
    int32 Count = 0;
    for (int32 Id = 0; Id < 108; ++Id)
    {
        TArray<uint8> Bytes;
        if (!FFileHelper::LoadFileToArray(Bytes, *(Base / TEXT("Resources/ArtFinal/SPELDESC") / FString::Printf(TEXT("SPL%05d"), Id)))) { return false; }
        if (!TestEqual(TEXT("Actual shipped Borland spell record is29bytes"), Bytes.Num(), 29)) { return false; }
        TestTrue(TEXT("Shipped per-spell success filter and direct sound are zero"),
            Bytes[24] == 0 && Bytes[25] == 0 && Bytes[26] == 0 && Bytes[27] == 0 && Bytes[28] == 0);
        FString Runes;
        for (int32 I = 0; I < 4 && Bytes[I]; ++I) { Runes.AppendChar(TCHAR('0' + Bytes[I])); }
        const auto School = Bytes[23] == 1 ? ESpellSchool::Mage : Bytes[23] == 2 ? ESpellSchool::Cleric : ESpellSchool::Arcane;
        if (Id == 70) { ++Count; continue; } // Rejuvenate retains its original specialized effect path.
        const FWadSpell* Spell = Algo::FindByPredicate(SupportedSpells,
            [&](const FWadSpell& S) { return S.School == School && Runes == S.Runes; });
        if (!TestNotNull(*FString::Printf(TEXT("Compiled source%d maps to a supported school/code"), Id), Spell)) { return false; }
        TestTrue(TEXT("Every live source spell has an original effect cue"), !EffectStarted(*Spell).IsEmpty());
        if (Bytes[4] == 5)
        {
            FWadTimedPlayerEffect E;
            E.Kind = Spell->Effect == ESpellEffect::Flight ? EWadTimedEffectKind::Flight
                : Spell->Effect == ESpellEffect::WaterWalk ? EWadTimedEffectKind::WaterWalk
                : Spell->Effect == ESpellEffect::FeatherFall ? EWadTimedEffectKind::FeatherFall : EWadTimedEffectKind::Status;
            E.Status = Spell->Effect == ESpellEffect::Shield ? SpellShieldStatus
                : Spell->Effect == ESpellEffect::EternalNourishment ? EternalNourishmentStatus : Spell->Status;
            TestEqual(TEXT("Native temporary status maps to exact source EFFECT.H ordinal"), SourcePlayerEffectType(E), int32(Bytes[6]));
        }
        ++Count;
    }
    TestEqual(TEXT("All108 source definitions independently checked"), Count, 108);
    // HudData is intentionally not an exported UCLASS; instantiate the registered
    // class without referencing its private generated StaticClass DLL symbol.
    UClass* CatalogClass = FindObject<UClass>(nullptr, TEXT("/Script/AAOriginal.NativeWadHudData"));
    if (!TestNotNull(TEXT("Native catalog class is registered"), CatalogClass)) { return false; }
    auto* Catalog = static_cast<UNativeWadHudData*>(NewObject<UObject>(GetTransientPackage(), CatalogClass));
    FOutputDeviceNull Log;
    TestTrue(TEXT("All 60 shipped cast/effect/advancement/voice/impact/item/UI samples exist"), ImportCatalogSamples(*Catalog, Log));
    TestEqual(TEXT("Exact expanded sample whitelist, with no substitutes"), Catalog->SpellFeedbackSounds.Num(), 60);
    TSet<int32> Expected;
    for(int32 Id=1000;Id<=1010;++Id){Expected.Add(Id);}
    for(int32 Id=2000;Id<=2016;++Id){if(Id!=2003){Expected.Add(Id);}}
    Expected.Add(6014);
    Expected.Add(6005);Expected.Add(6006);Expected.Add(6016);
    for(int32 Id=9100;Id<=9113;++Id){Expected.Add(Id);}
    for(int32 Id=9010;Id<=9017;++Id){Expected.Add(Id);}
    for(int32 Id=9020;Id<=9022;++Id){Expected.Add(Id);}
    for(int32 Id:{9030,9031,9033,9034}){Expected.Add(Id);}
    TArray<uint8> Archive;
    if(!TestTrue(TEXT("Read original sound archive independently"),FFileHelper::LoadFileToArray(Archive,*(Base/TEXT("Exe/SOUNDS.RES"))))){return false;}
    for(int32 Id:Expected)
    {
        TArray<uint8> Original;const auto* Saved=Catalog->SpellFeedbackSounds.Find(Id);
        if(!TestTrue(*FString::Printf(TEXT("Expected source sample%d is present"),Id),Saved&&WadSpellFeedbackTests::SourceSound(Archive,Id,Original))){return false;}
        TestTrue(*FString::Printf(TEXT("Every saved sample%d byte matches its original payload"),Id),Saved->UnsignedSamples==Original);
    }
    TArray<uint8> Missing;
    TestFalse(TEXT("Source death9032 is genuinely absent"),WadSpellFeedbackTests::SourceSound(Archive,9032,Missing));
    TestFalse(TEXT("Absent death9032 is not substituted"),Catalog->SpellFeedbackSounds.Contains(9032));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalSpellFeedbackCues, "AAOriginal.WAD.Gameplay.SpellFeedbackCues",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAAOriginalSpellFeedbackCues::RunTest(const FString&)
{
    using namespace NativeWadRules;
    using namespace NativeWadSpellFeedback;
    const auto Fizzle = CastResult(ECastResult::Fizzle)[0];
    TestEqual(TEXT("Original exact fizzle text"), Fizzle.Message, FString(TEXT("Your spell fizzled")));
    TestTrue(TEXT("Fizzle is yellow signed DAC flash, local full-volume2013"),
        Fizzle.Flash == FIntVector(10,10,-10) && Fizzle.Sound == 2013 && !Fizzle.bAreaSound && Fizzle.Volume == 255);
    for (auto Result : {ECastResult::Exhausted, ECastResult::Invalid, ECastResult::Paused, ECastResult::Defeated})
    {
        const auto Cue = CastResult(Result)[0];
        TestTrue(TEXT("Refusal does not invent a sound or flash"), Cue.Sound == 0 && Cue.Flash == FIntVector::ZeroValue);
    }
    const FWadSpell Heal{TEXT("415"), TEXT("Heal"), ESpellSchool::Cleric, ESpellEffect::Heal, 8000, -30, 0, 5000};
    const auto Healing = EffectStarted(Heal)[0];
    TestTrue(TEXT("Health cue keeps signed16 flash156 instead of wrapping to a negative byte"),
        Healing.Flash == FIntVector(156,156,156) && Healing.Sound == 2012 && Healing.Volume == 128 && !Healing.bAreaSound);
    TestEqual(TEXT("Health uses original text"), Healing.Message, FString(TEXT("^009You feel healthier!")));
    const auto LowGravity = PlayerEffectStarted(6, 80);
    TestEqual(TEXT("Source LOW_GRAVITY preserves actual fallthrough cue count"), LowGravity.Num(), 2);
    TestTrue(TEXT("Fallthrough order remains lowgravity then lava feedback"), LowGravity[0].Sound == 2008 && LowGravity[1].Sound == 2009);
    WadSpellFeedbackTests::FInputFixture Compound;
    if (!Compound.Player) { return false; }
    Present(*Compound.Player, LowGravity);
    TestEqual(TEXT("Actual presentation retains both original LowGravity messages in order"), Compound.Player->GetInteractionMessage(),
        FString(TEXT("^009You feel less weighty.\n^009Your feet feel cold for some reason.")));
    const auto* Creation = Algo::FindByPredicate(SupportedSpells, [](const auto& S) { return S.Effect == ESpellEffect::CreateObject; });
    if (!Creation) { return false; }
    const auto Refused = EffectStarted(*Creation, 0, false)[0];
    TestEqual(TEXT("Occupied-hand refusal retains original text"), Refused.Message, FString(TEXT("Can't create while item is in hand.")));
    TestTrue(TEXT("Occupied-hand paid cast does not produce successful creation feedback"), Refused.Sound == 0 && Refused.Flash == FIntVector::ZeroValue);
    TestTrue(TEXT("No invented shield-expiry message"), PlayerEffectStopped(9, 40, 40).IsEmpty());
    TestTrue(TEXT("No invented NightVision-expiry message"), PlayerEffectStopped(24, 40, 40).IsEmpty());
    TestTrue(TEXT("Boolean expiry source totalpower test is exact1"), !PlayerEffectStopped(2, 1, 1).IsEmpty() && PlayerEffectStopped(2, 1, 2).IsEmpty());
    TestTrue(TEXT("Attribute owner removal is announced even if another remains"), !PlayerEffectStopped(13, 10, 20).IsEmpty());
    TestTrue(TEXT("Original icon stays bright from700ticks upward"), IsIconBright(700) && IsIconBright(8400));
    TestFalse(TEXT("Final low-tick icon is dark under exact source modulus rule"), IsIconBright(1));
    TestTrue(TEXT("Source modulus bright phase preserved"), IsIconBright(699));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalRuneEntryEconomy, "AAOriginal.WAD.Gameplay.RuneEntryEconomy",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAAOriginalRuneEntryEconomy::RunTest(const FString&)
{
    using namespace WadSpellFeedbackTests;
    FInputFixture F;
    if (!F.Player || !F.Input) { return false; }
    const int32 Initial = F.Player->GetMana();
    F.Press(EKeys::NumPadTwo); F.Press(EKeys::NumPadOne);
    TestEqual(TEXT("Two original rune entries cost50 before cast"), F.Player->GetMana(), Initial - 50);
    F.Press(EKeys::RightMouseButton);
    TestEqual(TEXT("WaterWalk costs its500 in addition to paid entry"), F.Player->GetMana(), Initial - 550);
    TestEqual(TEXT("Successful original cast retains its entered sequence"), F.Player->GetRunes(), FString(TEXT("21")));
    F.Press(EKeys::RightMouseButton);
    TestEqual(TEXT("Repeating without entering runes pays only the spell cost"), F.Player->GetMana(), Initial - 1050);
    TestEqual(TEXT("Repeat cast is successful"), F.Player->GetSuccessfulCasts(), 2);
    F.Press(EKeys::NumPadFour);
    TestEqual(TEXT("Next valid rune starts fresh and costs25"), F.Player->GetRunes(), FString(TEXT("4")));
    TestEqual(TEXT("Next-entry cost is paid once"), F.Player->GetMana(), Initial - 1075);
    F.Press(EKeys::NumPadFive); F.Press(EKeys::BackSpace);
    TestTrue(TEXT("Original Backspace clears the entire sequence"), F.Player->GetRunes().IsEmpty());
    TestEqual(TEXT("Clear refunds no entry cost"), F.Player->GetMana(), Initial - 1100);
    for (int32 I = 0; I < 4; ++I) { F.Press(EKeys::NumPadNine); }
    const int32 FourMana = F.Player->GetMana();
    F.Press(EKeys::NumPadOne);
    TestEqual(TEXT("Full original rune strip refuses a fifth entry without charge"), F.Player->GetMana(), FourMana);
    F.Press(EKeys::RightMouseButton);
    TestTrue(TEXT("An invalid nonempty code clears immediately"), F.Player->GetRunes().IsEmpty());
    TestEqual(TEXT("Invalid code retains original refusal"), F.Player->GetInteractionMessage(), FString(TEXT("^003You feel something is just not right.")));
    FInputFixture Low(25);
    if (!Low.Player) { return false; }
    Low.Press(EKeys::NumPadTwo);
    TestEqual(TEXT("Source pays25 before refusing a key which leaves zero"), Low.Player->GetMana(), 0);
    TestTrue(TEXT("Zero remaining mana cannot enter a rune"), Low.Player->GetRunes().IsEmpty());
    FInputFixture Exact(550);
    if (!Exact.Player) { return false; }
    Exact.Press(EKeys::NumPadTwo); Exact.Press(EKeys::NumPadOne); Exact.Press(EKeys::RightMouseButton);
    TestEqual(TEXT("Exact spell cost after entry refuses without further charge"), Exact.Player->GetMana(), 500);
    TestEqual(TEXT("Exhausted cast retains runes for retry"), Exact.Player->GetRunes(), FString(TEXT("21")));
    TestEqual(TEXT("Exhaustion uses original text"), Exact.Player->GetInteractionMessage(), FString(TEXT("^003You are too exhausted to cast this spell.")));
    Exact.Press(EKeys::NumPadFour);
    TestEqual(TEXT("Next entry replaces retained exhausted sequence"), Exact.Player->GetRunes(), FString(TEXT("4")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalSpellStopFeedback, "AAOriginal.WAD.Gameplay.SpellStopFeedback",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAAOriginalSpellStopFeedback::RunTest(const FString&)
{
    using namespace WadSpellFeedbackTests;
    using namespace NativeWadRules;
    FInputFixture F;
    if (!F.Player || !F.EnablePlayerTick()) { return false; }
    F.Press(EKeys::NumPadTwo); F.Press(EKeys::NumPadOne); F.Press(EKeys::RightMouseButton);
    F.Player->ShowInteractionMessage(TEXT("Before expiry"));
    F.Player->Tick(121.0f);
    TestEqual(TEXT("Actual final spell expiry announces the original stop message"), F.Player->GetInteractionMessage(),
        FString(TEXT("^014Your feet no longer feel warm.")));
    TestEqual(TEXT("Expired spell owner is actually removed"), F.Player->GetOwnedEffectCount(), 0);
    FInputFixture Equipped;
    if (!Equipped.Player || !Equipped.EnablePlayerTick() || !Equipped.Player->CollectItem(WaterWalkRing)) { return false; }
    Equipped.Press(EKeys::I);
    Equipped.Player->ClickInventorySlot(Equipped.Player->GetCarriedItems().Find(WaterWalkRing));
    Equipped.Player->ClickJewelrySlot(Ring1Slot);
    Equipped.Press(EKeys::I);
    if (!TestTrue(TEXT("Original worn water ring is a real independent owner"), Equipped.Player->HasEquippedItem(WaterWalkRing))) { return false; }
    Equipped.Press(EKeys::NumPadTwo); Equipped.Press(EKeys::NumPadOne); Equipped.Press(EKeys::RightMouseButton);
    Equipped.Player->ShowInteractionMessage(TEXT("Still protected by ring"));
    Equipped.Player->Tick(121.0f);
    TestEqual(TEXT("Expiry does not falsely announce protection gone while ring owns it"), Equipped.Player->GetInteractionMessage(),
        FString(TEXT("Still protected by ring")));
    Equipped.Press(EKeys::NumPadTwo); Equipped.Press(EKeys::NumPadOne); Equipped.Press(EKeys::RightMouseButton);
    Equipped.Player->ShowInteractionMessage(TEXT("Dispel preserves worn owner"));
    Equipped.Player->ReceiveTypedHit(1, SpecialDamageFlag(ESpecialDamage::Dispel));
    TestEqual(TEXT("Dispel removes the one spell owner"), Equipped.Player->GetOwnedEffectCount(), 0);
    TestTrue(TEXT("Dispel retains actual equipment"), Equipped.Player->HasEquippedItem(WaterWalkRing));
    // Source temporarily UNREADYs the ring before removing the spell, so
    // that spell is the last active WaterWalk owner at its stop callback.
    // Silent reREADY then restores the still-owned ring without startup text.
    TestEqual(TEXT("Dispel announces the source middle-phase last-owner stop before silent ring reREADY"), Equipped.Player->GetInteractionMessage(),
        FString(TEXT("^014Your feet no longer feel warm.")));
    int32 Stops=0;for(const auto& Message:Equipped.Player->GetMessageHistory())
    {if(Message==TEXT("^014Your feet no longer feel warm.")){++Stops;}}
    TestEqual(TEXT("Dispel produces exactly one middle-phase stop, not ring plus spell duplicates"),Stops,1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalConsumableStopFeedback,"AAOriginal.WAD.Gameplay.ConsumableStopFeedback",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalConsumableStopFeedback::RunTest(const FString&)
{
    using namespace WadSpellFeedbackTests;
    using namespace NativeWadRules;
    const auto Drink=[](FInputFixture& F)
    {
        if(!F.Player->CollectItem(WaterWalkPotion)||!F.Press(EKeys::I)){return false;}
        F.Player->StoreMouseHandInInventory();
        F.Player->ClickInventorySlot(F.Player->GetCarriedItems().Find(WaterWalkPotion));
        F.Player->ClickInventorySlot(INDEX_NONE);
        return F.Press(EKeys::I)&&F.Player->GetReadyItem()==WaterWalkPotion&&F.Press(EKeys::LeftControl);
    };
    FInputFixture Alone;
    if(!Alone.Player||!Alone.EnablePlayerTick()||!TestTrue(TEXT("Normal owned potion use"),Drink(Alone))){return false;}
    TestEqual(TEXT("Consumed potion becomes a single timed owner"),Alone.Player->GetOwnedEffectCount(),1);
    TestEqual(TEXT("Potion object was actually consumed"),Alone.Player->GetItemCount(WaterWalkPotion),0);
    Alone.Player->ShowInteractionMessage(TEXT("Before consumable expires"));
    Alone.Player->Tick(float(WaterWalkPotionSeconds+1));
    TestEqual(TEXT("Actual last item owner expiry announces original effect stop"),Alone.Player->GetInteractionMessage(),FString(TEXT("^014Your feet no longer feel warm.")));
    TestEqual(TEXT("Actual potion owner was removed"),Alone.Player->GetOwnedEffectCount(),0);

    FInputFixture Mixed;
    if(!Mixed.Player||!Mixed.EnablePlayerTick()){return false;}
    Mixed.Press(EKeys::NumPadTwo);Mixed.Press(EKeys::NumPadOne);Mixed.Press(EKeys::RightMouseButton);
    if(!TestEqual(TEXT("Actual original120second spell owner"),Mixed.Player->GetOwnedEffectCount(),1)){return false;}
    Mixed.Player->Tick(60.0f);
    if(!TestTrue(TEXT("Normal potion adds an independent later owner"),Drink(Mixed))){return false;}
    TestEqual(TEXT("Spell plus item remain independent"),Mixed.Player->GetOwnedEffectCount(),2);
    Mixed.Player->ShowInteractionMessage(TEXT("Potion still protects me"));
    Mixed.Player->Tick(61.0f);
    TestEqual(TEXT("Earlier spell expiry leaves potion owner"),Mixed.Player->GetOwnedEffectCount(),1);
    TestEqual(TEXT("Mixed-owner expiry does not falsely announce lost protection"),Mixed.Player->GetInteractionMessage(),FString(TEXT("Potion still protects me")));
    Mixed.Player->Tick(11.0f);
    TestEqual(TEXT("Final item expiry removes remaining owner"),Mixed.Player->GetOwnedEffectCount(),0);
    TestEqual(TEXT("Final item after spell announces exact original stop message"),Mixed.Player->GetInteractionMessage(),FString(TEXT("^014Your feet no longer feel warm.")));

    FWadTimedPlayerEffect Legacy;Legacy.Owner=FWadPlayerEffects::LegacyOwner(EWadTimedEffectKind::WaterWalk,INDEX_NONE);
    Legacy.Kind=EWadTimedEffectKind::WaterWalk;Legacy.Power=1;Legacy.Seconds=1;
    const TArray<FWadTimedPlayerEffect> Before{Legacy},After;
    Mixed.Player->ShowInteractionMessage(TEXT("Ambiguous legacy provenance"));
    NativeWadSpellFeedback::PresentRemovedSpellEffects(*Mixed.Player,Before,After);
    TestEqual(TEXT("Ambiguous legacy owner remains deliberately silent"),Mixed.Player->GetInteractionMessage(),FString(TEXT("Ambiguous legacy provenance")));
    return true;
}
