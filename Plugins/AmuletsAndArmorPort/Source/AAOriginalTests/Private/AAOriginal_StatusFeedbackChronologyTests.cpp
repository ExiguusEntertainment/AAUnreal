#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Components/InputComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "NativeWadPlayer.h"
#include "NativeWadLevel.h"
#include "UObject/UnrealType.h"
#include "../../AAOriginal/Private/NativeWadEquipmentFeedback.h"
#include "../../AAOriginal/Private/NativeWadDamageFeedback.h"
#include "../../AAOriginal/Private/NativeWadItemFeedback.h"
#include "../../AAOriginal/Private/NativeWadWeaponAudio.h"

namespace
{
struct FFeedbackFixture
{
    UGameInstance* Instance=NewObject<UGameInstance>(GEngine);UWorld* World=nullptr;
    ANativeWadPlayer* Player=nullptr;ANativeWadLevel* Level=nullptr;UInputComponent* Input=nullptr;
    explicit FFeedbackFixture(const FString& Extra=FString())
    {
        Instance->InitializeStandalone();World=Instance->GetWorld();if(!World){return;}
        World->URL=FURL(nullptr,*(FString(TEXT("/Game/Maps/L30?WadRngSeed=871?WadCreated=1?WadRuneRules=1?WadClass=2?WadLevel=100?WadItems=200,954,300?WadReady=0?WadHealth=8000?WadMaxHealth=10000?WadMana=10000?WadMaxMana=10000?WadFood=0?WadWater=0?WadAttributes=50,50,50,50,50,50"))+Extra),TRAVEL_Absolute);
        Level=World->SpawnActor<ANativeWadLevel>();const auto* Property=FindFProperty<FArrayProperty>(ANativeWadLevel::StaticClass(),TEXT("Sectors"));if(!Level||!Property){return;}
        auto& Sector=Property->ContainerPtrToValuePtr<TArray<FAAWadNativeSector>>(Level)->AddDefaulted_GetRef();
        Sector.RepairedBoundaryPoints={{-500,-500},{500,-500},{500,-500},{500,500},{500,500},{-500,500},{-500,500},{-500,-500}};
        for(int32 I=0;I<2;++I){auto* C=NewObject<UStaticMeshComponent>(Level);C->SetupAttachment(Level->GetRootComponent());C->SetRelativeLocation(FVector(0,0,I?256:0));C->RegisterComponent();if(I){Sector.Ceiling=C;}else{Sector.Floor=C;}}
        Level->SetSectorFloorZ(0,0);
        Player=World->SpawnActor<ANativeWadPlayer>(FVector(0,0,ANativeWadPlayer::CapsuleHalfHeight+2),FRotator::ZeroRotator);
        auto* Controller=World->SpawnActor<APlayerController>();if(!Player||!Controller){return;}
        World->AddController(Controller);Controller->Possess(Player);Player->DispatchBeginPlay();Input=NewObject<UInputComponent>(Player);Player->SetupPlayerInputComponent(Input);
        Player->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    }
    ~FFeedbackFixture(){Instance->Shutdown();if(World){GEngine->DestroyWorldContext(World);World->DestroyWorld(false);}}
    bool Valid() const{return Player&&Level&&Input;}
    bool Key(FKey Key,EInputEvent Event)
    {for(const auto& B:Input->KeyBindings){if(B.KeyEvent==Event&&B.Chord==FInputChord(Key)){B.KeyDelegate.Execute(Key);return true;}}return false;}
    int32 MessageCount(const TCHAR* Fragment)const
    {int32 N=0;for(const auto& M:Player->GetMessageHistory()){N+=M.Contains(Fragment)?1:0;}return N;}
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalEquipmentFeedbackChronology,"AAOriginal.WAD.Presentation.EquipmentFeedbackChronology",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalEquipmentFeedbackChronology::RunTest(const FString&)
{
    using namespace NativeWadItemFeedback;
    const FString Root=FPaths::ProjectDir()/TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Resources/ArtFinal/INVDESC");
    for(const int32 Type:{200,204,203,205})
    {
        TArray<uint8> B;if(!FFileHelper::LoadFileToArray(B,*(Root/FString::Printf(TEXT("DES%05d"),Type)))||B.Num()!=71){return false;}
        FWadItemFeedbackDescriptor D;if(!DecodeDescriptor(B,D)){return false;}
        const int32 Expected=B[1]==2?4011:B[1]==3?4010:B[1]==4?4009:0;
        auto Cues=Resolve(D,{},ETrigger::Ready,{0,0,0,int32(B[1]),false});
        TestEqual(TEXT("Independent source subtype selects exactly the authored sheath cue"),Cues.FilterByPredicate([&](const auto& C){return C.Sound==Expected&&Expected!=0;}).Num(),Expected?1:0);
        if(Expected){const auto* Cue=Cues.FindByPredicate([&](const auto& C){return C.Sound==Expected;});if(!Cue){return false;}TestTrue(TEXT("Source sheath is an area cue at radius500"),Cue->bAreaSound&&Cue->AreaRadius==500);}
        TestTrue(TEXT("Dispel rebuild suppresses all ready weapon sheath cues"),Resolve(D,{},ETrigger::Ready,{0,0,0,int32(B[1]),true}).IsEmpty());
    }
    TestEqual(TEXT("Zero source base damage never emits sheath"),NativeWadEquipmentFeedback::SheathSound(2,0),0);
    FWadItemFeedbackDescriptor Mixed;
    Mixed.Records={{3,5,{1,0,1}},{3,25,{2001,100,0}},{3,23,{91,0,0}},{3,24,{2001,700,0}},{3,52,{1,2,3}},{3,9,{0,0,32}}};
    const auto Quiet=Resolve(Mixed,{{91,TEXT("explicit source message")}},ETrigger::Ready,{0,0,0,2,true});
    TestEqual(TEXT("Quiet rebuild preserves four unconditional descriptor/stat handlers"),Quiet.Num(),4);
    if(Quiet.Num()!=4){return false;}
    TestEqual(TEXT("Explicit descriptor message remains first"),Quiet[0].Message,FString(TEXT("explicit source message")));
    TestTrue(TEXT("Explicit area sound remains distinct from gated local sound"),Quiet[1].bAreaSound&&Quiet[1].AreaRadius==700);
    TestEqual(TEXT("Explicit color remains in descriptor order"),Quiet[2].Flash,FIntVector(1,2,3));
    TestEqual(TEXT("Raw positive health feedback remains after explicit flash"),Quiet[3].Message,FString(TEXT("^009You feel healthier!")));
    FFeedbackFixture F,Other;if(!F.Valid()||!Other.Valid()){return false;}
    {NativeWadEquipmentFeedback::FRebuildScope One(*F.Player);TestTrue(TEXT("Rebuild scope is local to the owning player"),NativeWadEquipmentFeedback::IsRebuilding(*F.Player)&&!NativeWadEquipmentFeedback::IsRebuilding(*Other.Player));
     {NativeWadEquipmentFeedback::FRebuildScope Two(*F.Player);}TestTrue(TEXT("Nested scope retains the outer rebuild"),NativeWadEquipmentFeedback::IsRebuilding(*F.Player));}
    TestFalse(TEXT("Rebuild suppression cannot leak after synchronous refresh"),NativeWadEquipmentFeedback::IsRebuilding(*F.Player));
    if(!F.Player->TakeInventoryItem(1)||!F.Player->SwapMouseAndReady()){return false;}
    TestEqual(TEXT("Normal orb READY pays source raw300 health cost"),F.Player->GetHealth(),7700);
    const int32 Started=F.MessageCount(TEXT("You feel invulnerable")),Stopped=F.MessageCount(TEXT("feeling of invulnerability passes"));
    TestEqual(TEXT("Normal actual orb READY presents its startup exactly once"),Started,1);
    F.Player->ReceiveTypedHit(1,NativeWadRules::SpecialDamageFlag(NativeWadRules::ESpecialDamage::Dispel));
    TestEqual(TEXT("Actual Dispel reREADY repeats the real source health cost"),F.Player->GetHealth(),7400);
    TestEqual(TEXT("Actual Dispel does not replay suppressed equipment startup"),F.MessageCount(TEXT("You feel invulnerable")),Started);
    TestEqual(TEXT("Source equipped UNREADY stop message still precedes silent reREADY"),F.MessageCount(TEXT("feeling of invulnerability passes")),Stopped+1);
    TestTrue(TEXT("Dispel preserves real equipped protection and full object ownership"),F.Player->GetStatusPower(NativeWadRules::InvulnerableStatus)>0&&F.Player->GetReadyItem()==954&&F.Player->GetItemCount(200)==1);
    TArray<uint8> OrbSource;
    if(!FFileHelper::LoadFileToArray(OrbSource,*(Root/TEXT("DES00954")))||OrbSource.Num()!=71){return false;}
    bool ZeroOwner=false;for(int32 I=0;I<8;++I)
    {ZeroOwner|=OrbSource[3+I]==3&&OrbSource[11+I]==5&&OrbSource[23+6*I]==0&&OrbSource[24+6*I]==0;}
    TestTrue(TEXT("Independent raw orb descriptor really relies on source zero-to-one effect power normalization"),ZeroOwner);
    FFeedbackFixture MixedOwners(TEXT("?WadOwnedEffects=1~spell:21,2,-1,1,30"));
    if(!MixedOwners.Valid()||!MixedOwners.Player->TakeInventoryItem(1)||!MixedOwners.Player->SwapMouseAndReady()){return false;}
    if(!TestEqual(TEXT("Mixed actual fixture owns exactly one temporary water-walk spell"),MixedOwners.Player->GetOwnedEffectCount(),1)){return false;}
    MixedOwners.Player->ReceiveTypedHit(1,NativeWadRules::SpecialDamageFlag(NativeWadRules::ESpecialDamage::Dispel));
    int32 EquipmentStop=INDEX_NONE,TemporaryStop=INDEX_NONE;
    const auto History=MixedOwners.Player->GetMessageHistory();
    for(int32 I=0;I<History.Num();++I)
    {
        if(History[I]==TEXT("^014The feeling of invulnerability passes.")){EquipmentStop=I;}
        if(History[I]==TEXT("^014Your feet no longer feel warm.")){TemporaryStop=I;}
    }
    TestTrue(TEXT("Actual source equipment UNREADY stop precedes selected temporary-owner stop"),EquipmentStop!=INDEX_NONE&&TemporaryStop>EquipmentStop);
    TestEqual(TEXT("Mixed Dispel removes only its temporary owner"),MixedOwners.Player->GetOwnedEffectCount(),0);
    TestEqual(TEXT("Mixed silent reREADY still charges real raw health"),MixedOwners.Player->GetHealth(),7400);
    TestTrue(TEXT("Mixed source ordering retains orb ownership and protection"),MixedOwners.Player->GetReadyItem()==954&&MixedOwners.Player->GetStatusPower(NativeWadRules::InvulnerableStatus)>0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalTypedDamageFeedback,"AAOriginal.WAD.Presentation.TypedDamageFeedback",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalTypedDamageFeedback::RunTest(const FString&)
{
    using namespace NativeWadRules;
    TestEqual(TEXT("Source negative shift rounds before sign inversion"),NativeWadDamageFeedback::TypedFlashes(9,NormalDamage)[0],FIntVector(1,-2,-2));
    FWadColorFlash Ordered;for(const auto RGB:NativeWadDamageFeedback::TypedFlashes(3000,127)){Ordered.AddGlobalRGB(RGB);}
    TestEqual(TEXT("All seven source elements saturate sequentially, not after summing"),Ordered.GetOffsets(),FIntVector(63,9,43));
    TestTrue(TEXT("Special control damage never uses ordinary element flashes"),NativeWadDamageFeedback::TypedFlashes(500,SpecialDamageFlag(ESpecialDamage::Paralyze)).IsEmpty());
    FFeedbackFixture F;if(!F.Valid()){return false;}
    F.Player->ReceiveTypedHit(2400,127);
    TestEqual(TEXT("Real combined typed hit retains sequential source fire damage"),F.Player->GetHealth(),5000);
    TestEqual(TEXT("Real damage hook emits source colors after health resolution"),F.Player->GetWadColorFlash().GetOffsets(),FIntVector(63,9,43));
    const FString Protection=FString::Printf(TEXT("?WadEffect%d=30?WadEffectPower%d=1"),InvulnerableStatus,InvulnerableStatus);
    FFeedbackFixture Invulnerable(Protection);if(!Invulnerable.Valid()){return false;}
    Invulnerable.Player->ReceiveTypedHit(500,NormalDamage);
    TestEqual(TEXT("Original invulnerability gate suppresses ordinary damage flash"),Invulnerable.Player->GetWadColorFlash().GetOffsets(),FIntVector::ZeroValue);
    FFeedbackFixture Raw;if(!Raw.Valid()){return false;}
    Raw.Player->ReceiveEncounterHit(100);
    TestEqual(TEXT("Raw source health loss has no typed-damage palette flash"),Raw.Player->GetWadColorFlash().GetOffsets(),FIntVector::ZeroValue);
    // Independently specified STATS.C arithmetic: ManaDrain changes mana first,
    // then retains amt through health resolution and the magenta flash.
    FFeedbackFixture Drain;if(!Drain.Valid()){return false;}
    Drain.Player->ReceiveTypedHit(80,DamageFlag(EProjectileDamage::ManaDrain));
    TestEqual(TEXT("ManaDrain-only also resolves actual health damage"),Drain.Player->GetHealth(),7920);
    TestEqual(TEXT("ManaDrain removes pre-resistance mana amount"),Drain.Player->GetMana(),9920);
    TestEqual(TEXT("ManaDrain-only source flash is magenta"),Drain.Player->GetWadColorFlash().GetOffsets(),FIntVector(10,-10,10));
    const FString ManaProtection=FString::Printf(TEXT("?WadEffect%d=30?WadEffectPower%d=1"),ManaDrainResistStatus,ManaDrainResistStatus);
    FFeedbackFixture ResistedDrain(ManaProtection);if(!ResistedDrain.Valid()){return false;}
    ResistedDrain.Player->ReceiveTypedHit(80,DamageFlag(EProjectileDamage::ManaDrain));
    TestEqual(TEXT("Resisted ManaDrain retains20percent health damage"),ResistedDrain.Player->GetHealth(),7984);
    TestEqual(TEXT("Resisted ManaDrain charges quarter pre-resistance mana"),ResistedDrain.Player->GetMana(),9980);
    TestEqual(TEXT("Source flash uses final16health, not original80 or drained20mana"),ResistedDrain.Player->GetWadColorFlash().GetOffsets(),FIntVector(2,-2,2));
    FFeedbackFixture Poison;if(!Poison.Valid()){return false;}
    Poison.Player->ReceiveTypedHit(100,DamageFlag(EProjectileDamage::Poison));
    TestEqual(TEXT("First poison transition uses exact original warning"),Poison.MessageCount(TEXT("^034You've been poisoned!!!")),1);
    Poison.Player->ReceiveTypedHit(100,DamageFlag(EProjectileDamage::Poison));
    TestEqual(TEXT("Further poison damage does not repeat original warning"),Poison.MessageCount(TEXT("^034You've been poisoned!!!")),1);
    TestEqual(TEXT("Warning change does not alter actual poison accumulation"),Poison.Player->GetPoisonLevel(),20);
    FFeedbackFixture AlreadyPoisoned(TEXT("?WadPoison=5"));if(!AlreadyPoisoned.Valid()){return false;}
    AlreadyPoisoned.Player->ReceiveTypedHit(100,DamageFlag(EProjectileDamage::Poison));
    TestEqual(TEXT("Restored existing poison does not replay the first-poison warning"),AlreadyPoisoned.MessageCount(TEXT("^034You've been poisoned!!!")),0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalStatusRevivalContract,"AAOriginal.WAD.Gameplay.StatusRevivalSourceContract",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalStatusRevivalContract::RunTest(const FString&)
{
    using namespace NativeWadRules;FFeedbackFixture F;if(!F.Valid()){return false;}
    F.Player->ReceiveTrapParalysis();
    TestEqual(TEXT("Original paralysis is speed minus120, not forbidden input"),F.Player->GetStatusPower(SpeedStatus),-120);
    TestEqual(TEXT("Source effective speed floor remains10"),F.Player->GetEffectiveAttribute(SpeedAttribute),10);
    F.Player->ReceiveTypedHit(100000,DamageFlag(EProjectileDamage::Piercing));
    if(!TestTrue(TEXT("Actual lethal damage enters defeated state"),F.Player->IsDefeated())){return false;}
    TestEqual(TEXT("Death already primes full health"),F.Player->GetHealth(),10000);
    TestEqual(TEXT("Death already primes half mana"),F.Player->GetMana(),5000);
    TestTrue(TEXT("Original temporary paralysis owner remains through defeat"),F.Player->IsParalyzed());
    F.Level->SetSectorFloorZ(0,16);F.Level->SetSectorCeilingZ(0,40);
    F.Key(EKeys::SpaceBar,IE_Pressed);TestTrue(TEXT("Source Space press never revives"),F.Player->IsDefeated());
    F.Key(EKeys::SpaceBar,IE_Released);TestTrue(TEXT("Native safety retains defeat when moved entrance lacks headroom"),F.Player->IsDefeated());
    F.Level->SetSectorCeilingZ(0,256);F.Key(EKeys::SpaceBar,IE_Pressed);F.Key(EKeys::SpaceBar,IE_Released);
    TestFalse(TEXT("Source Space release retries the now-valid entrance"),F.Player->IsDefeated());
    TestEqual(TEXT("Revival uses current authored floor, not stale spawnZ"),F.Player->GetActorLocation().Z,16.0+ANativeWadPlayer::CapsuleHalfHeight+2.0);
    TestEqual(TEXT("Revival itself does not refill already primed vitals"),F.Player->GetMana(),5000);
    TestTrue(TEXT("Revival does not clear surviving paralysis owner"),F.Player->IsParalyzed());
    F.Player->Tick(10.1f);TestFalse(TEXT("Paralysis expires on ordinary effect clock after revival"),F.Player->IsParalyzed());
    return true;
}
