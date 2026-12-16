#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "Components/InputComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "NativeWadPlayer.h"
#include "NativeWadLevel.h"
#include "UObject/UnrealType.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "../../AAOriginal/Private/NativeWadItemSource.h"

namespace
{
struct FCompiledConsumableFixture
{
    UGameInstance* Instance=NewObject<UGameInstance>(GEngine);UWorld* World=nullptr;ANativeWadPlayer* Player=nullptr;UInputComponent* Input=nullptr;ANativeWadLevel* Level=nullptr;
    explicit FCompiledConsumableFixture(const FString& Effects=FString(),int32 Terrain=0)
    {
        Instance->InitializeStandalone();World=Instance->GetWorld();if(!World){return;}
        FString URL=TEXT("/Game/Maps/L30?WadClass=2?WadCreated=1?WadRuneRules=1?WadItems=?WadReady=-1?WadMaxHealth=30000?WadHealth=30000?WadMaxMana=30000?WadMana=30000?WadFood=2000?WadWater=2000");
        if(!Effects.IsEmpty()){URL+=TEXT("?WadOwnedEffects=")+Effects;}
        World->URL=FURL(nullptr,*URL,TRAVEL_Absolute);
        if(Terrain)
        {
            Level=World->SpawnActor<ANativeWadLevel>();const auto* Prop=FindFProperty<FArrayProperty>(ANativeWadLevel::StaticClass(),TEXT("Sectors"));
            const auto* Flows=FindFProperty<FArrayProperty>(ANativeWadLevel::StaticClass(),TEXT("FlowSectors"));if(!Level||!Prop||!Flows){return;}
            auto& S=Prop->ContainerPtrToValuePtr<TArray<FAAWadNativeSector>>(Level)->AddDefaulted_GetRef();S.bWater=Terrain==1;S.bLava=Terrain==2;S.FloorDepth=20;S.FlowImpulse=FVector2D(2,0);
            S.RepairedBoundaryPoints={{-500,-500},{500,-500},{500,-500},{500,500},{500,500},{-500,500},{-500,500},{-500,-500}};
            const auto Surface=[&](double Z){auto* C=NewObject<UStaticMeshComponent>(Level);C->SetupAttachment(Level->GetRootComponent());C->SetMobility(EComponentMobility::Movable);C->SetRelativeLocation(FVector(0,0,Z));C->RegisterComponent();return C;};
            S.Floor=Surface(0);S.WalkingFloor=Surface(-20);S.Ceiling=Surface(2000);Flows->ContainerPtrToValuePtr<TArray<int32>>(Level)->Add(0);Level->SetSectorFloorZ(0,0);
        }
        Player=World->SpawnActor<ANativeWadPlayer>();auto* C=World->SpawnActor<APlayerController>();
        if(!Player||!C){return;}World->AddController(C);C->Possess(Player);Player->DispatchBeginPlay();Input=NewObject<UInputComponent>(Player);Player->SetupPlayerInputComponent(Input);
    }
    ~FCompiledConsumableFixture(){Instance->Shutdown();if(World){GEngine->DestroyWorldContext(World);World->DestroyWorld(false);}}
    bool Use(int32 Type)
    {
        if(!Player||!Input||!Player->CollectItem(Type)){return false;}
        Player->StoreMouseHandInInventory();const int32 Slot=Player->GetCarriedItems().IndexOfByKey(Type);
        if(!Player->TakeInventoryItem(Slot)||!Player->SwapMouseAndReady()){return false;}Player->StoreMouseHandInInventory();
        for(const auto& B:Input->KeyBindings){if(B.KeyEvent==IE_Pressed&&B.Chord==FInputChord(EKeys::LeftControl)){B.KeyDelegate.Execute(EKeys::LeftControl);return true;}}
        return false;
    }
};
int32 NativeStatusForSource(int32 Source)
{
    using namespace NativeWadRules;
    switch(Source)
    {
    case 3:return LavaWalkStatus;case 7:return StickyFeetStatus;case 9:return SpellShieldStatus;
    case 10:return PoisonResistStatus;case 11:return FireResistStatus;case 13:return StrengthStatus;
    case 14:return AccuracyStatus;case 15:return SpeedStatus;case 17:return MagicStatus;case 18:return StealthStatus;
    case 19:return HealthRegenStatus;case 22:return TranslucentStatus;case 23:return InvisibleStatus;case 24:return NightVisionStatus;
    case 32:return ElectricityAttackStatus;case 34:return ManaDrainAttackStatus;case 35:return FireAttackStatus;
    default:return INDEX_NONE;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalLiquidWalkCrossEffects,"AAOriginal.WAD.Gameplay.LiquidWalkCrossEffects",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalLiquidWalkCrossEffects::RunTest(const FString& Parameters)
{
    FString Source;if(!FFileHelper::LoadFileToString(Source,*(FPaths::ProjectDir()/TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Source/PLAYER.C")))){return false;}
    TestTrue(TEXT("Original water-walk branch is liquid-specific"),Source.Contains(TEXT("MapGetSectorType(PlayerGetAreaSector()) == SECTOR_TYPE_WATER")));
    TestTrue(TEXT("Original lava-walk branch is liquid-specific"),Source.Contains(TEXT("MapGetSectorType(PlayerGetAreaSector()) == SECTOR_TYPE_LAVA")));
    for(int32 Terrain:{1,2})
    {
        FCompiledConsumableFixture F(FString(),Terrain);if(!F.Player||!F.Level){return false;}
        const auto Pulse=[&](){F.Player->ConsumeMovementInputVector();F.Player->Tick(0.01f);return F.Player->GetPendingMovementInputVector().X;};
        F.Player->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
        const double Baseline=Pulse();TestTrue(TEXT("Unprotected original liquid has real authored current input"),Baseline>0);
        TestTrue(TEXT("Legacy two-argument current query retains behavior"),F.Level->GetCurrentInput(FVector::ZeroVector,false).X>0);
        const int32 Wrong=Terrain==1?813:812,Matching=Terrain==1?812:813;
        if(!F.Use(Wrong)){return false;}
        TestTrue(TEXT("Other-liquid walking effect leaves current active"),Pulse()>0);
        if(!F.Use(Matching)){return false;}
        TestEqual(TEXT("Matching consumed walking effect suppresses actual pawn current input"),Pulse(),0.0);
        TestEqual(TEXT("Both independent consumable owners coexist"),F.Player->GetOwnedEffectCount(),2);
        const FString Saved=F.Player->GetOwnedEffects().Encode();
        {FCompiledConsumableFixture Reload(Saved,Terrain);if(!Reload.Player||!Reload.Level){return false;}Reload.Player->ConsumeMovementInputVector();Reload.Player->Tick(0.01f);
            TestEqual(TEXT("Fresh production restore retains matching liquid flow exclusion"),Reload.Player->GetPendingMovementInputVector().X,0.0);}
        F.Player->Tick(72.0f);F.Player->SetActorLocation(FVector(0,0,ANativeWadPlayer::CapsuleHalfHeight),false,nullptr,ETeleportType::TeleportPhysics);
        TestTrue(TEXT("Natural owner expiry restores current without resetting authored flow"),Pulse()>0);
        F.Player->SetActorLocation(FVector(0,0,600),false,nullptr,ETeleportType::TeleportPhysics);F.Player->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
        if(Terrain==1){TestEqual(TEXT("Existing airborne water height rejection remains unchanged"),Pulse(),0.0);}
        else{TestTrue(TEXT("Existing airborne lava current scaling is not rewritten by this correction"),Pulse()>0);}
        if(!F.Use(Matching)){return false;}
        TestEqual(TEXT("Matching walk permission remains source flow-excluding while airborne"),Pulse(),0.0);
        F.Player->SetActorLocation(FVector(0,0,ANativeWadPlayer::CapsuleHalfHeight),false,nullptr,ETeleportType::TeleportPhysics);
        F.Player->Tick(72.0f);
        if(!F.Use(Terrain==1?813:812)){return false;}
        TestTrue(TEXT("Mismatched-only owner again permits authored liquid current"),Pulse()>0);
    }
    return true;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalCompiledConsumableLifecycle,"AAOriginal.WAD.Gameplay.CompiledConsumableLifecycle",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalCompiledConsumableLifecycle::RunTest(const FString& Parameters)
{
    const FString Root=FPaths::ProjectDir()/TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Resources/ArtFinal/INVDESC");
    TArray<FString> Files;IFileManager::Get().FindFiles(Files,*(Root/TEXT("DES*")),true,false);int32 Count=0;
    for(const auto& File:Files)
    {
        if(!FPaths::GetExtension(File).IsEmpty()){continue;}TArray<uint8> Bytes;
        if(!FFileHelper::LoadFileToArray(Bytes,*(Root/File))||Bytes.Num()!=71||!(Bytes[0]==4||Bytes[0]==6||Bytes[0]==7)){continue;}
        int32 Effect=INDEX_NONE;for(int32 I=0;I<8;++I){if(Bytes[3+I]==2&&Bytes[11+I]==5){if(Effect!=INDEX_NONE){AddError(TEXT("Unreviewed multiple timed USE effects: ")+File);return false;}Effect=I;}}
        if(Effect==INDEX_NONE){continue;}++Count;const int32 Type=FCString::Atoi(*File.Mid(3));
        const auto Word=[&](int32 At){return int32(Bytes[At])|(int32(Bytes[At+1])<<8);};
        const int32 Source=Word(19+6*Effect),Ticks=Word(21+6*Effect),RawPower=Word(23+6*Effect);
        const int32 Status=NativeStatusForSource(Source);const bool Special=Source==2||Source==4||Source==5;
        if(!TestTrue(*FString::Printf(TEXT("Compiled item %d has an explicitly reviewed source subtype %d"),Type,Source),Special||Status!=INDEX_NONE)){return false;}
        FCompiledConsumableFixture F;if(!F.Player||!F.Use(Type)){AddError(FString::Printf(TEXT("Could not use actual compiled item %d"),Type));return false;}
        const FString Owner=FWadPlayerEffects::ConsumableOwner(Type);const double Duration=Ticks/70.0;
        TestEqual(*FString::Printf(TEXT("Item %d is consumed once by real ready-hand input"),Type),F.Player->GetItemCount(Type),0);
        TestEqual(TEXT("One actual consumed object produces one owner"),F.Player->GetOwnedEffectCount(),1);
        TestTrue(TEXT("Original compiled ticks determine exact owner duration"),FMath::IsNearlyEqual(F.Player->GetOwnedEffectRemaining(Owner),Duration,1e-6));
        if(Status!=INDEX_NONE)
        {
            const int32 Expected=(Source==9||Source==13||Source==14||Source==15||Source==17||Source==18||Source==19||Source==24)?RawPower:1;
            const int32 Actual=Source==9?F.Player->GetArmorRating():F.Player->GetStatusPower(NativeWadRules::EItemStatus(Status));
            TestEqual(TEXT("Original compiled subtype/power reaches actual player status or shield armor"),Actual,Expected);
        }
        if(Source==2){TestTrue(TEXT("Compiled flight enables actual movement permission"),F.Player->CanFly());}
        F.Player->Tick(1.25f);TestTrue(TEXT("Actual player advances owner time"),FMath::IsNearlyEqual(F.Player->GetOwnedEffectRemaining(Owner),Duration-1.25,1e-6));
        const FString Saved=F.Player->GetOwnedEffects().Encode();
        {FCompiledConsumableFixture Reload(Saved);if(!Reload.Player){return false;}
            TestTrue(TEXT("Fresh production URL restores remaining owner duration"),FMath::IsNearlyEqual(Reload.Player->GetOwnedEffectRemaining(Owner),Duration-1.25,1e-6));
            TestEqual(TEXT("Fresh restore never duplicates an effect owner"),Reload.Player->GetOwnedEffectCount(),1);}
        if(!F.Use(Type)){return false;}TestEqual(TEXT("Repeated source potion/scroll refreshes its owner"),F.Player->GetOwnedEffectCount(),1);
        TestTrue(TEXT("Refresh returns to compiled duration"),FMath::IsNearlyEqual(F.Player->GetOwnedEffectRemaining(Owner),Duration,1e-6));
        F.Player->Tick(float(Duration+0.25));TestEqual(TEXT("Owner naturally expires through actual player Tick"),F.Player->GetOwnedEffectCount(),0);
    }
    TestEqual(TEXT("All compiled timed consumable descriptors covered, not a representative subset"),Count,33);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalCompiledConsumablePermissions,"AAOriginal.WAD.Gameplay.CompiledConsumablePermissions",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalCompiledConsumablePermissions::RunTest(const FString& Parameters)
{
    const FString Root=FPaths::ProjectDir()/TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Resources/ArtFinal");
    TArray<FString> Files;IFileManager::Get().FindFiles(Files,*(Root/TEXT("INVDESC/DES*")),true,false);
    TMap<int32,TArray<uint8>> Records;TSet<int32> Complete;int32 Placeholders=0,Total=0,Use=0;
    for(const auto& File:Files)
    {
        if(!FPaths::GetExtension(File).IsEmpty()){continue;}TArray<uint8> B;
        if(!FFileHelper::LoadFileToArray(B,*(Root/TEXT("INVDESC")/File))||B.Num()!=71||!(B[0]==4||B[0]==6||B[0]==7)){continue;}
        ++Total;const int32 Type=FCString::Atoi(*File.Mid(3));const int32 Mask=int32(B[68])|(int32(B[69])<<8);
        TestEqual(TEXT("Every original consumable permits all eleven original classes"),Mask,0x7ff);
        bool HasUse=false;for(int32 I=0;I<8;++I){HasUse|=B[3+I]==2&&B[11+I]!=0;}
        if(HasUse){++Use;TestEqual(TEXT("Every actual consumable USE has original destroy-on-USE"),int32(B[67]),2);}
        if(FPaths::FileExists(Root/TEXT("OBJDESC2")/(File+TEXT(".TXT")))){Complete.Add(Type);Records.Add(Type,MoveTemp(B));}
        else{++Placeholders;TestFalse(TEXT("Missing-description placeholders have no source USE action to invent"),HasUse);}
    }
    TestEqual(TEXT("Complete shipped potion/scroll/food census"),Total,75);TestEqual(TEXT("Actual USE action census"),Use,64);
    TestEqual(TEXT("Unused scroll placeholders explicitly excluded from native recipe census"),Placeholders,9);
    TMap<int32,FWadAuthoredItem> Items;if(!ReadWadAuthoredItems(Complete,Items,*GLog)){return false;}
    TestEqual(TEXT("All complete consumable recipes preserved"),Items.Num(),66);
    for(const auto& P:Items)
    {
        const auto& B=Records.FindChecked(P.Key);const auto& D=P.Value.Details;
        TestEqual(TEXT("Imported real consumable retains exact compiled class permission mask"),int32(D.UsableClasses),int32(B[68])|(int32(B[69])<<8));
        TestEqual(TEXT("Imported source category remains unchanged"),D.SourceCategory,int32(B[0]));
        TestEqual(TEXT("Source USE destruction remains separate from journal GET"),D.bConsumed,B[67]==2);
    }
    return true;
}
