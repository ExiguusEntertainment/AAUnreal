#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Camera/CameraTypes.h"
#include "Components/InputComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "NativeWadDamageView.h"
#include "NativeWadGameplayRng.h"
#include "NativeWadPlayer.h"
#include "NativeWadLevel.h"
#include "UObject/UnrealType.h"

namespace
{
struct FDamageViewFixture
{
    UGameInstance* Instance=NewObject<UGameInstance>(GEngine);UWorld* World=nullptr;
    ANativeWadPlayer* Player=nullptr;ANativeWadLevel* Level=nullptr;APlayerController* Controller=nullptr;UInputComponent* Input=nullptr;
    explicit FDamageViewFixture(const FString& Extra=FString())
    {
        Instance->InitializeStandalone();World=Instance->GetWorld();if(!World){return;}
        World->URL=FURL(nullptr,*(FString(TEXT("/Game/Maps/L30?WadRngSeed=8123?WadCreated=1?WadRuneRules=1?WadClass=2?WadItems=300?WadReady=-1?WadHealth=8000?WadMaxHealth=10000?WadMana=10000?WadMaxMana=10000?WadFood=0?WadWater=0?WadAttributes=50,50,50,50,50,50"))+Extra),TRAVEL_Absolute);
        Level=World->SpawnActor<ANativeWadLevel>();const auto* P=FindFProperty<FArrayProperty>(ANativeWadLevel::StaticClass(),TEXT("Sectors"));if(!Level||!P){return;}
        auto& S=P->ContainerPtrToValuePtr<TArray<FAAWadNativeSector>>(Level)->AddDefaulted_GetRef();
        S.RepairedBoundaryPoints={{-500,-500},{500,-500},{500,-500},{500,500},{500,500},{-500,500},{-500,500},{-500,-500}};
        for(int32 I=0;I<2;++I){auto* C=NewObject<UStaticMeshComponent>(Level);C->SetupAttachment(Level->GetRootComponent());C->SetRelativeLocation(FVector(0,0,I?256:0));C->RegisterComponent();if(I){S.Ceiling=C;}else{S.Floor=C;}}
        Level->SetSectorFloorZ(0,0);
        Player=World->SpawnActor<ANativeWadPlayer>(FVector(0,0,ANativeWadPlayer::CapsuleHalfHeight+2),FRotator::ZeroRotator);
        Controller=World->SpawnActor<APlayerController>();if(!Player||!Controller){return;}
        World->AddController(Controller);Controller->Possess(Player);Controller->SetControlRotation(FRotator(0,25,0));Player->DispatchBeginPlay();
        Input=NewObject<UInputComponent>(Player);Player->SetupPlayerInputComponent(Input);Player->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    }
    ~FDamageViewFixture(){Instance->Shutdown();if(World){GEngine->DestroyWorldContext(World);World->DestroyWorld(false);}}
    bool Valid()const{return Player&&Controller&&Input&&Level;}
    bool Key(EInputEvent Event){for(const auto& B:Input->KeyBindings){if(B.KeyEvent==Event&&B.Chord==FInputChord(EKeys::SpaceBar)){B.KeyDelegate.Execute(EKeys::SpaceBar);return true;}}return false;}
    FWadColorFlash Composite()const{return FWadDamageView::ComposeFlash(Player->GetWadColorFlash(),Player->IsDefeated());}
};
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalDamageViewRules,"AAOriginal.WAD.Presentation.DamageViewRules",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalDamageViewRules::RunTest(const FString&)
{
    TestFalse(TEXT("Below source damage400 cannot smack even at zero health"),FWadDamageView::ShouldSmack(399,0,0));
    TestFalse(TEXT("Both exact damage and quarter-health boundaries are strict"),FWadDamageView::ShouldSmack(400,1600,400));
    TestTrue(TEXT("Gate399 succeeds at damage400"),FWadDamageView::ShouldSmack(400,1600,399));
    TestTrue(TEXT("One less post-health crosses strict quarter-health boundary"),FWadDamageView::ShouldSmack(400,1599,1499));
    TestTrue(TEXT("Damage1500 always exceeds source percentile gate"),FWadDamageView::ShouldSmack(1500,30000,1499));
    TestEqual(TEXT("Negative difference shifts before absolute value"),int32(FWadDamageView::SmackUnits(0,1)),1);
    TestEqual(TEXT("Positive sub32 difference shifts to zero"),int32(FWadDamageView::SmackUnits(1,0)),0);
    TestEqual(TEXT("Negative source extreme retains asymmetric1024"),int32(FWadDamageView::SmackUnits(0,32767)),1024);
    TestEqual(TEXT("Positive source extreme is1023"),int32(FWadDamageView::SmackUnits(32767,0)),1023);
    FWadDamageView V;V.Queue(3);V.Queue(8);
    TestEqual(TEXT("Source last successful hit replaces pending offset"),int32(V.ConsumeForView(10,false)),8);
    TestEqual(TEXT("All same-frame camera queries see identical private offset"),int32(V.ConsumeForView(10,false)),8);
    TestEqual(TEXT("Next frame no longer applies consumed offset"),int32(V.ConsumeForView(11,false)),0);
    V.Queue(9);V.Queue(0);TestTrue(TEXT("A zero-angle successful hit is still pending"),V.HasPending());
    TestEqual(TEXT("Queued zero cancels earlier offset rather than accumulating"),int32(V.ConsumeForView(12,false)),0);
    V.Queue(4);TestEqual(TEXT("Pause prevents application"),int32(V.ConsumeForView(13,true)),0);
    TestTrue(TEXT("Pause preserves pending source offset"),V.HasPending());
    TestEqual(TEXT("First unpaused view consumes retained offset"),int32(V.ConsumeForView(14,false)),4);
    V.Queue(6);TestEqual(TEXT("Late hit cannot change an already evaluated frame"),int32(V.ConsumeForView(14,false)),4);
    TestEqual(TEXT("Late hit applies on next view frame"),int32(V.ConsumeForView(15,false)),6);
    V.Reset();TestFalse(TEXT("Restoration reset clears transient pending view state"),V.HasPending());
    // Count cosmetic calls independently; do not assume any original RNG table.
    FMath::RandInit(8347);const int32 ExpectedUntouched=FMath::Rand();
    FMath::RandInit(8347);V.NotifyHit(399,0);
    TestEqual(TEXT("Subthreshold hit consumes no cosmetic decision draw"),FMath::Rand(),ExpectedUntouched);
    FMath::RandInit(8347);for(int32 I=0;I<3;++I){(void)FMath::RandRange(0,32767);}const int32 ExpectedAfterThree=FMath::Rand();
    FMath::RandInit(8347);V.NotifyHit(1500,0);
    TestEqual(TEXT("Guaranteed quarter-health branch still consumes gate then two angle draws"),FMath::Rand(),ExpectedAfterThree);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalDamageViewActualPlayer,"AAOriginal.WAD.Presentation.DamageViewActualPlayer",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalDamageViewActualPlayer::RunTest(const FString&)
{
    FDamageViewFixture F,Other;if(!F.Valid()||!Other.Valid()){return false;}
    FMinimalViewInfo Base;F.Player->CalcCamera(0,Base);
    const auto Aim=F.Controller->GetControlRotation(),ActorAim=F.Player->GetActorRotation();
    const auto BeforeRng=NativeWadGameplayRng::Capture(F.Player);
    F.Player->ReceiveTypedHit(1500,NativeWadRules::NormalDamage);
    TestEqual(TEXT("Actual hit retains real health loss"),F.Player->GetHealth(),6500);
    if(!TestTrue(TEXT("Actual typed damage queues a source-guaranteed camera event"),F.Player->GetWadDamageView().HasPending())){return false;}
    const uint16 Units=F.Player->GetWadDamageView().GetPendingUnits();FMinimalViewInfo Smacked,Same,Next;
    {TGuardValue<uint64> Frame(GFrameCounter,GFrameCounter+1);F.Player->CalcCamera(0,Smacked);F.Player->CalcCamera(0,Same);}
    {TGuardValue<uint64> Frame(GFrameCounter,GFrameCounter+2);F.Player->CalcCamera(0,Next);}
    TestTrue(TEXT("Actual camera composes exact queued offset on rendered result"),FMath::IsNearlyEqual(FRotator::NormalizeAxis(Smacked.Rotation.Yaw-Base.Rotation.Yaw),double(FWadDamageView::Degrees(Units)),0.0001));
    TestTrue(TEXT("Actual same-frame query preserves view composition"),Smacked.Rotation.Equals(Same.Rotation,0.0001));
    TestTrue(TEXT("Actual following frame restores base view"),Next.Rotation.Equals(Base.Rotation,0.0001));
    TestTrue(TEXT("Camera feedback never changes authoritative player/controller aim"),F.Controller->GetControlRotation().Equals(Aim)&&F.Player->GetActorRotation().Equals(ActorAim));
    const auto AfterRng=NativeWadGameplayRng::Capture(F.Player);
    TestTrue(TEXT("Actual hurt voice and camera randomness leave gameplay streams exact"),FWadGameplayRngState::StaticStruct()->CompareScriptStruct(&BeforeRng,&AfterRng,0));
    TestFalse(TEXT("Independent viewer inherits no pending damage view"),Other.Player->GetWadDamageView().HasPending());
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalDefeatedFilterActualPlayer,"AAOriginal.WAD.Presentation.DefeatedFilterActualPlayer",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalDefeatedFilterActualPlayer::RunTest(const FString&)
{
    using namespace NativeWadRules;FDamageViewFixture F,Other;if(!F.Valid()||!Other.Valid()){return false;}
    F.Player->AddWadColorFlash({10,20,30});F.Player->ReceiveEncounterHit(100000);
    if(!TestTrue(TEXT("Actual lethal source health loss marks defeat"),F.Player->IsDefeated())){return false;}
    TestEqual(TEXT("Persistent filter composes after real preexisting globals"),F.Composite().GetOffsets(),FIntVector(10,-43,-33));
    TestEqual(TEXT("Composing death filter cannot mutate stored transient globals"),F.Player->GetWadColorFlash().GetOffsets(),FIntVector(10,20,30));
    TestEqual(TEXT("Other local view has no persistent filter"),Other.Composite().GetOffsets(),FIntVector::ZeroValue);
    F.World->TimeSeconds+=12;F.Player->Tick(12);
    TestEqual(TEXT("Defeat filter persists after transient globals expire"),F.Composite().GetOffsets(),FIntVector(0,-63,-63));
    F.Player->AddWadColorFlash({0,63,63});
    TestEqual(TEXT("Positive transient cancels persistent filter before single native composition"),F.Composite().GetOffsets(),FIntVector::ZeroValue);
    TestEqual(TEXT("Cancellation does not consume positive transient"),F.Player->GetWadColorFlash().GetOffsets(),FIntVector(0,63,63));
    F.Level->SetSectorFloorZ(0,16);F.Level->SetSectorCeilingZ(0,40);F.Key(IE_Pressed);F.Key(IE_Released);
    TestTrue(TEXT("Blocked entrance retry retains derived defeated filter state"),F.Player->IsDefeated());
    TestEqual(TEXT("Blocked retry preserves raw transients"),F.Player->GetWadColorFlash().GetOffsets(),FIntVector(0,63,63));
    F.Level->SetSectorCeilingZ(0,256);F.Key(IE_Pressed);F.Key(IE_Released);
    TestFalse(TEXT("Successful normal Space release clears defeated filter state"),F.Player->IsDefeated());
    TestEqual(TEXT("Successful revival clears only persistent filter and preserves raw globals"),F.Composite().GetOffsets(),FIntVector(0,63,63));
    const FString Ward=FString::Printf(TEXT("?WadHealth=100?WadEffect%d=30?WadEffectPower%d=1"),DeathWardStatus,DeathWardStatus);
    FDamageViewFixture AliveZero(Ward);if(!AliveZero.Valid()){return false;}AliveZero.Player->ReceiveEncounterHit(100);
    TestTrue(TEXT("Source exact-lethal Ward remains alive at zero"),!AliveZero.Player->IsDefeated()&&AliveZero.Player->GetHealth()==0);
    TestEqual(TEXT("Alive-zero Ward receives no defeated-view filter"),AliveZero.Composite().GetOffsets(),FIntVector::ZeroValue);
    return true;
}
