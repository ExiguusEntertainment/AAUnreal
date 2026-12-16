#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/OutputDeviceNull.h"
#include "HAL/FileManager.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Components/InputComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "NativeWadPlayer.h"
#include "NativeWadColorFlash.h"
#include "../../AAOriginal/Private/NativeWadItemFeedback.h"
#include "../../AAOriginal/Private/NativeWadItemSource.h"
#include "../../AAOriginal/Private/NativeWadCheckpoint.h"

namespace AAItemFeedbackTests
{
    FString ArtRoot(){return FPaths::ProjectDir()/TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Resources/ArtFinal");}
    FWadItemFeedbackDescriptor Read(int32 Type)
    {
        FWadItemFeedbackDescriptor Result;TArray<uint8> Bytes;
        if(FFileHelper::LoadFileToArray(Bytes,*(ArtRoot()/TEXT("INVDESC")/FString::Printf(TEXT("DES%05d"),Type))))
        {NativeWadItemFeedback::DecodeDescriptor(Bytes,Result);}
        return Result;
    }
    struct FFixture
    {
        UGameInstance* Instance=nullptr;UWorld* World=nullptr;ANativeWadPlayer* Player=nullptr;UInputComponent* Input=nullptr;
        explicit FFixture(int32 Class=2,int32 Ready=INDEX_NONE,const TCHAR* Items=TEXT("243,800,201"),int32 Health=5000,int32 XP=0)
        {
            Instance=NewObject<UGameInstance>(GEngine);Instance->InitializeStandalone();World=Instance->GetWorld();if(!World){return;}
            World->URL=FURL(nullptr,*FString::Printf(TEXT("/Game/Maps/L30?WadCreated=1?WadRuneRules=1?WadClass=%d?WadLevel=1?WadXP=%d")
                TEXT("?WadAttributes=50,50,50,50,50,50?WadMaxHealth=10000?WadHealth=%d?WadMaxMana=10000?WadMana=5000")
                TEXT("?WadItems=%s?WadReady=%d"),Class,XP,Health,Items,Ready),TRAVEL_Absolute);
            Player=World->SpawnActor<ANativeWadPlayer>();auto* Controller=World->SpawnActor<APlayerController>();if(!Player||!Controller){return;}
            World->AddController(Controller);Controller->Possess(Player);Player->DispatchBeginPlay();
            Input=NewObject<UInputComponent>(Player);Player->SetupPlayerInputComponent(Input);
        }
        ~FFixture(){if(Instance){Instance->Shutdown();}if(World){GEngine->DestroyWorldContext(World);World->DestroyWorld(false);}}
        bool Press(FKey Key)
        {if(!Input){return false;}for(const auto& Binding:Input->KeyBindings){if(Binding.KeyEvent==IE_Pressed&&Binding.Chord==FInputChord(Key)){Binding.KeyDelegate.Execute(Key);return true;}}return false;}
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalItemFeedbackSource,"AAOriginal.WAD.Items.FeedbackSource",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalItemFeedbackSource::RunTest(const FString&)
{
    using namespace NativeWadItemFeedback;
    TArray<FString> Files;IFileManager::Get().FindFiles(Files,*(AAItemFeedbackTests::ArtRoot()/TEXT("INVDESC/DES*.TXT")),true,false);
    TestEqual(TEXT("All474 authored descriptors have a compiled source record"),Files.Num(),474);
    int32 UseMessages=0,ReadyMessages=0,GetMessages=0,LocalSounds=0,AreaSounds=0,Flashes=0;
    for(const auto& File:Files)
    {
        TArray<uint8> Bytes;FWadItemFeedbackDescriptor D;
        if(!TestTrue(*File,FFileHelper::LoadFileToArray(Bytes,*(AAItemFeedbackTests::ArtRoot()/TEXT("INVDESC")/FPaths::GetBaseFilename(File)))&&DecodeDescriptor(Bytes,D))){return false;}
        TestEqual(TEXT("Eight ordered slots preserved"),D.Records.Num(),8);
        for(int32 I=0;I<8;++I)
        {
            const auto& R=D.Records[I];
            TestEqual(TEXT("Source slot trigger"),R.Trigger,int32(Bytes[3+I]));TestEqual(TEXT("Source slot opcode"),R.Opcode,int32(Bytes[11+I]));
            if(R.Opcode==23){UseMessages+=R.Trigger==2;ReadyMessages+=R.Trigger==3;GetMessages+=R.Trigger==1;}
            LocalSounds+=R.Opcode==25;AreaSounds+=R.Opcode==24;Flashes+=R.Opcode==52;
        }
    }
    TestEqual(TEXT("Use message census"),UseMessages,43);TestEqual(TEXT("Ready message census"),ReadyMessages,46);
    TestEqual(TEXT("Get message census"),GetMessages,2);TestEqual(TEXT("Local sound census"),LocalSounds,12);
    TestEqual(TEXT("No authored area descriptor hidden by parser"),AreaSounds,0);TestEqual(TEXT("Explicit flash census"),Flashes,4);
    auto D=AAItemFeedbackTests::Read(956);TMap<int32,FString> Messages;
    const auto Use=Resolve(D,Messages,ETrigger::Use);
    TestTrue(TEXT("Destruction signed low-byte flash is60,-60,-60"),Use.Num()==1&&Use[0].Flash==FIntVector(60,-60,-60));
    const auto Saved=D.Records;TArray<uint8> Malformed;Malformed.SetNumZeroed(70);
    TestFalse(TEXT("Truncated modern record rejected"),DecodeDescriptor(Malformed,D));TestEqual(TEXT("Failure leaves decoded output intact"),D.Records.Num(),Saved.Num());
    Malformed.SetNumZeroed(71);Malformed[3]=7;
    TestFalse(TEXT("Unknown trigger rejected atomically"),DecodeDescriptor(Malformed,D));
    FWadItemFeedbackDescriptor Synthetic;FWadItemFeedbackRecord R;R.Trigger=2;R.Opcode=24;R.Data={123,731,0};Synthetic.Records.Add(R);
    const auto Area=Resolve(Synthetic,Messages,ETrigger::Use);
    TestTrue(TEXT("Generic area record retains original sound and radius"),Area.Num()==1&&Area[0].Sound==123&&Area[0].AreaRadius==731&&Area[0].bAreaSound);
    TestTrue(TEXT("Other trigger never fires area record"),Resolve(Synthetic,Messages,ETrigger::Ready).IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalItemFeedbackCatalog,"AAOriginal.WAD.Items.FeedbackCatalog",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalItemFeedbackCatalog::RunTest(const FString&)
{
    using namespace NativeWadItemFeedback;
    auto* Catalog=NewObject<UNativeWadHudData>();FOutputDeviceNull Output;
    if(!TestTrue(TEXT("Import exact descriptors/messages/samples without world mutation"),ImportCatalog(*Catalog,Output))){return false;}
    TestEqual(TEXT("All full-type descriptors retained"),Catalog->ItemFeedback.Num(),474);
    TestTrue(TEXT("Genuine absent MSG12 stays absent"),!Catalog->CannedMessages.Contains(12));
    TestEqual(TEXT("Exact berry text"),Catalog->CannedMessages.FindRef(243),FString(TEXT("You get berry juice all over your face.")));
    for(int32 Sound:{2014,6000,6011,6012,6013,6014,6015,2012,2001})
    {const auto* Sample=Catalog->SpellFeedbackSounds.Find(Sound);TestTrue(*FString::Printf(TEXT("Exact original PCM%d is saved"),Sound),Sample&&!Sample->UnsignedSamples.IsEmpty());}
    TestFalse(TEXT("Original absent latch1036 is not replaced with invented PCM"),Catalog->SpellFeedbackSounds.Contains(1036));
    const auto Cues=Resolve(Catalog->ItemFeedback.FindChecked(800),Catalog->CannedMessages,ETrigger::Use);
    TestTrue(TEXT("Healing keeps canned then intrinsic text ordering"),Cues.Num()==2&&Cues[0].Message==TEXT("The potion tastes sweet.")
        &&Cues[1].Message==TEXT("^009You feel healthier!")&&Cues[1].Sound==2012&&Cues[1].Volume==128&&!Cues[1].bAreaSound&&Cues[1].Flash==FIntVector(31));
    const auto Full=Resolve(Catalog->ItemFeedback.FindChecked(362),Catalog->CannedMessages,ETrigger::Use,{10000,10000,0});
    TestTrue(TEXT("Full mana refuses intrinsic surge feedback"),!Full.ContainsByPredicate([](const auto& C){return C.Message==TEXT("^009You feel a surge of power!");}));
    const auto Mana=Resolve(Catalog->ItemFeedback.FindChecked(362),Catalog->CannedMessages,ETrigger::Use,{5000,10000,0});
    TestTrue(TEXT("Actual mana scroll has intrinsic local2012/yellow31"),Mana.Num()==1&&Mana[0].Message==TEXT("^009You feel a surge of power!")
        &&Mana[0].Sound==2012&&Mana[0].Volume==128&&!Mana[0].bAreaSound&&Mana[0].Flash==FIntVector(31,31,0));
    const auto XP=SplitUse(Catalog->ItemFeedback.FindChecked(369),Catalog->CannedMessages,EUseBarrier::Experience);
    TestTrue(TEXT("Experience scroll emits canned before actual XP barrier"),XP.BeforeAction.Num()==1&&XP.BeforeAction[0].Message==TEXT("You feel more experienced!"));
    TestTrue(TEXT("Experience scroll sound2014 and flash remain after real level advancement"),XP.AfterAction.Num()==2&&XP.AfterAction[0].Sound==2014
        &&XP.AfterAction[0].Flash==FIntVector::ZeroValue&&XP.AfterAction[1].Flash==FIntVector(40));
    for(int32 Type:{825,826,827})
    {
        const auto Damage=SplitUse(Catalog->ItemFeedback.FindChecked(Type),Catalog->CannedMessages,EUseBarrier::TypedDamage);
        TestTrue(TEXT("Harmful potion canned line precedes damage; no later canned line"),Damage.BeforeAction.Num()==1&&Damage.AfterAction.IsEmpty());
    }
    const auto Orb=SplitUse(Catalog->ItemFeedback.FindChecked(956),Catalog->CannedMessages,EUseBarrier::RawHealthDamage);
    TestTrue(TEXT("Destruction orb preserves postdamage signed flash"),Orb.BeforeAction.IsEmpty()&&Orb.AfterAction.Num()==1&&Orb.AfterAction[0].Flash==FIntVector(60,-60,-60));
    const auto Level=Advancement();TestTrue(TEXT("Original level feedback local6014 and white40"),Level.Sound==6014&&Level.Volume==255&&!Level.bAreaSound
        &&Level.Flash==FIntVector(40)&&Level.Message==TEXT("^036You feel more experienced!!!"));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalItemFeedbackUseOrdering,"AAOriginal.WAD.Items.FeedbackUseOrdering",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalItemFeedbackUseOrdering::RunTest(const FString&)
{
    auto* Catalog=LoadObject<UNativeWadHudData>(nullptr,UNativeWadHudData::ObjectPath);FOutputDeviceNull Output;
    if(!TestNotNull(TEXT("Native catalog"),Catalog)){return false;}
    TGuardValue<TMap<int32,FWadItemFeedbackDescriptor>> GuardDescriptors(Catalog->ItemFeedback,Catalog->ItemFeedback);
    TGuardValue<TMap<int32,FString>> GuardMessages(Catalog->CannedMessages,Catalog->CannedMessages);
    TGuardValue<TMap<int32,FWadSoundSample>> GuardSounds(Catalog->SpellFeedbackSounds,Catalog->SpellFeedbackSounds);
    if(!TestTrue(TEXT("Install exact source feedback fixture"),NativeWadItemFeedback::ImportCatalog(*Catalog,Output))){return false;}
    {
        AAItemFeedbackTests::FFixture F(2,0,TEXT("369"),5000,500);
        if(!TestNotNull(TEXT("Threshold scroll fixture player"),F.Player)){return false;}
        TestTrue(TEXT("Actual Ctrl uses readied experience scroll"),F.Press(EKeys::LeftControl));
        TestEqual(TEXT("1500XP reaches exact original2000 threshold"),F.Player->GetExperience(),2000);
        TestEqual(TEXT("Real one-level advancement remains"),F.Player->GetCharacterLevel(),2);
        TestEqual(TEXT("One source scroll consumed"),F.Player->GetItemCount(369),0);
        const auto History=F.Player->GetMessageHistory();
        int32 Canned=INDEX_NONE,Advanced=INDEX_NONE;
        for(int32 I=0;I<History.Num();++I)
        {if(History[I]==TEXT("You feel more experienced!")){Canned=I;}if(History[I]==TEXT("^036You feel more experienced!!!")){Advanced=I;}}
        TestTrue(TEXT("Canned line precedes actual advancement in owner history"),Canned!=INDEX_NONE&&Advanced>Canned);
        TestEqual(TEXT("PostXP sound/flash do not replace final level message"),F.Player->GetInteractionMessage(),FString(TEXT("^036You feel more experienced!!!")));
        TestEqual(TEXT("Two white40 flashes saturate at63"),F.Player->GetWadColorFlash().GetOffsets(),FIntVector(63));
    }
    for(int32 Type:{825,826,827})
    {
        const FString Item=FString::FromInt(Type);AAItemFeedbackTests::FFixture F(2,0,*Item,100);
        if(!TestNotNull(TEXT("Lethal consumed potion fixture"),F.Player)){return false;}
        TestTrue(TEXT("Actual Ctrl uses harmful potion"),F.Press(EKeys::LeftControl));
        TestTrue(TEXT("Typed harmful use really defeats player"),F.Player->IsDefeated());
        TestEqual(TEXT("Consumed item is absent before death inventory handling"),F.Player->GetItemCount(Type),0);
        const auto History=F.Player->GetMessageHistory();int32 Canned=INDEX_NONE,Defeated=INDEX_NONE;
        for(int32 I=0;I<History.Num();++I)
        {if(History[I]==Catalog->CannedMessages.FindRef(Type)){Canned=I;}if(History[I].StartsWith(TEXT("Defeated."))){Defeated=I;}}
        TestTrue(TEXT("Source canned text precedes defeat history"),Canned!=INDEX_NONE&&Defeated>Canned);
        TestEqual(TEXT("Potion feedback does not conceal native defeat controls"),F.Player->GetInteractionMessage(),FString(TEXT("Defeated. Press Space to revive.")));
    }
    {
        AAItemFeedbackTests::FFixture F(2,0,TEXT("956"),1000);
        if(!TestNotNull(TEXT("Restored readied orb fixture"),F.Player)){return false;}
        TestEqual(TEXT("Native restore does not replay READY flash"),F.Player->GetWadColorFlash().GetOffsets(),FIntVector::ZeroValue);
        F.Press(EKeys::LeftControl);TestTrue(TEXT("Orb USE raw5000 really defeats player"),F.Player->IsDefeated());
        TestEqual(TEXT("Explicit source suffix still flashes after lethal raw health"),F.Player->GetWadColorFlash().GetOffsets(),FIntVector(60,-60,-60));
        TestEqual(TEXT("Postdeath flash does not replace defeat message"),F.Player->GetInteractionMessage(),FString(TEXT("Defeated. Press Space to revive.")));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalItemFeedbackInput,"AAOriginal.WAD.Items.FeedbackNormalUse",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalItemFeedbackInput::RunTest(const FString&)
{
    auto* Catalog=LoadObject<UNativeWadHudData>(nullptr,UNativeWadHudData::ObjectPath);FOutputDeviceNull Output;
    if(!TestNotNull(TEXT("Runtime cooked catalog"),Catalog)){return false;}
    // Test only presentation maps; restore the shared catalog at scope exit. No assets are saved.
    TGuardValue<TMap<int32,FWadItemFeedbackDescriptor>> GuardDescriptors(Catalog->ItemFeedback,Catalog->ItemFeedback);
    TGuardValue<TMap<int32,FString>> GuardMessages(Catalog->CannedMessages,Catalog->CannedMessages);
    TGuardValue<TMap<int32,FWadSoundSample>> GuardSounds(Catalog->SpellFeedbackSounds,Catalog->SpellFeedbackSounds);
    if(!TestTrue(TEXT("Install original feedback fixture"),NativeWadItemFeedback::ImportCatalog(*Catalog,Output))){return false;}
    {
        AAItemFeedbackTests::FFixture F(2,0);if(!TestNotNull(TEXT("Owned-use player"),F.Player)){return false;}
        const int32 Before=F.Player->GetItemCount(243);TestTrue(TEXT("Normal Ctrl uses berry"),F.Press(EKeys::LeftControl));
        TestEqual(TEXT("One original object consumed"),F.Player->GetItemCount(243),Before-1);
        TestEqual(TEXT("Source canned berry message replaces generic fallback"),F.Player->GetInteractionMessage(),FString(TEXT("You get berry juice all over your face.")));
    }
    {
        AAItemFeedbackTests::FFixture F(2,1);const int32 Before=F.Player->GetHealth();
        F.Press(EKeys::LeftControl);TestEqual(TEXT("Heal remains exactly1000"),F.Player->GetHealth(),Before+1000);
        TestTrue(TEXT("Use retains both original messages"),F.Player->GetInteractionMessage().Contains(TEXT("The potion tastes sweet."))&&F.Player->GetInteractionMessage().Contains(TEXT("^009You feel healthier!")));
        TestEqual(TEXT("Exact owner flash from1000health"),F.Player->GetWadColorFlash().GetOffsets(),FIntVector(31));
    }
    {
        AAItemFeedbackTests::FFixture F(2,1);const int32 H=F.Player->GetHealth(),Count=F.Player->GetItemCount(800);
        TGuardValue<uint16> Restrict(Catalog->ItemDetails.FindChecked(800).UsableClasses,NativeWadRules::ClassFlag(NativeWadRules::KnightClass));
        F.Press(EKeys::LeftControl);
        TestEqual(TEXT("Class refusal preserves health"),F.Player->GetHealth(),H);
        TestEqual(TEXT("Class refusal preserves consumed owner"),F.Player->GetItemCount(800),Count);
        TestEqual(TEXT("Refusal emits no success flash"),F.Player->GetWadColorFlash().GetOffsets(),FIntVector::ZeroValue);
    }
    {
        AAItemFeedbackTests::FFixture F;
        TestTrue(TEXT("Actual successful chest GET"),F.Player->CollectItem(117));
        TestEqual(TEXT("Original chest message reaches actual native GET consumer"),F.Player->GetInteractionMessage(),Catalog->CannedMessages.FindRef(117));
        const auto* State=F.Instance->GetSubsystem<UNativeWadTravelState>();
        TestTrue(TEXT("GET wealth still applies once without a carried chest"),State&&State->Quest.GetWalletCopper()==10000&&F.Player->GetItemCount(117)==0);
    }
    {
        AAItemFeedbackTests::FFixture F;const int32 Before=F.Player->GetCharacterLevel();
        F.Player->AwardExperience(200000);TestTrue(TEXT("Real multi-level advancement"),F.Player->GetCharacterLevel()>Before+1);
        TestEqual(TEXT("Exact source advancement text"),F.Player->GetInteractionMessage(),FString(TEXT("^036You feel more experienced!!!")));
        TestEqual(TEXT("One flash per level saturates instead of wrapping"),F.Player->GetWadColorFlash().GetOffsets(),FIntVector(63));
        AAItemFeedbackTests::FFixture Other;TestEqual(TEXT("Another player does not inherit advancement flash"),Other.Player->GetWadColorFlash().GetOffsets(),FIntVector::ZeroValue);
        const int32 Earned=F.Player->GetCharacterLevel();
        F.Player->AwardExperience(-1000);TestEqual(TEXT("XP loss does not change earned level"),F.Player->GetCharacterLevel(),Earned);
    }
    return true;
}
