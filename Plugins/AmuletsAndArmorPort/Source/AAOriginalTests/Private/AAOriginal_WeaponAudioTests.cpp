#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "../../AAOriginal/Private/NativeWadWeaponAudio.h"
#include "../../AAOriginal/Private/NativeWadHudData.h"
#include "NativeWadArt.h"
#include "NativeWadScript.h"
#include "NativeWadPlayer.h"
#include "Components/InputComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Sound/SoundWaveProcedural.h"
#include "UObject/UObjectIterator.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalWeaponAudioSource,"AAOriginal.WAD.Audio.WeaponAudioSource",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalWeaponAudioSource::RunTest(const FString&)
{
    using namespace NativeWadWeaponAudio;
    const FString Root=FPaths::ProjectDir()/TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor");
    TArray<FString> Files;IFileManager::Get().FindFiles(Files,*(Root/TEXT("Resources/ArtFinal/INVDESC/DES*.TXT")),true,false);
    int32 Count=0,Weapons=0;
    for(const auto& File:Files)
    {
        TArray<uint8> B;const int32 Type=FCString::Atoi(*FPaths::GetBaseFilename(File).Mid(3));
        if(!FFileHelper::LoadFileToArray(B,*(Root/TEXT("Resources/ArtFinal/INVDESC")/FPaths::GetBaseFilename(File)))||B.Num()!=71){return false;}
        ++Count;
        if(B[0]==0){++Weapons;TestEqual(TEXT("Every original full-type weapon retains its compiled subtype"),Subtype(Type),int32(B[1]));}
        else{TestEqual(TEXT("A nonweapon record cannot gain a weapon cue through its basic identity"),Subtype(Type),0);}
    }
    TestEqual(TEXT("Independent original compiled record census"),Count,474);
    TestEqual(TEXT("Independent original weapon census"),Weapons,91);
    TestEqual(TEXT("Empty hand remains distinct from invalid source subtype"),Subtype(0),INDEX_NONE);
    TestEqual(TEXT("Invalid signed and overflowing source types are rejected"),Subtype(-1),0);
    TestEqual(TEXT("Overflowing source type is not truncated"),Subtype(65536),0);
    FString Header;FFileHelper::LoadFileToString(Header,*(Root/TEXT("Include/SOUNDS.H")));
    for(const TCHAR* Definition:{TEXT("SOUND_SWING_SET1                4000"),TEXT("SOUND_DAGGERHIT                 4015"),TEXT("SOUND_MACEHIT                   4018"),TEXT("SOUND_SWORDHIT                  4012"),TEXT("SOUND_FISTHIT                   4042"),TEXT("SOUND_PLAYER_WAR_CRY_SET        9000")})
    {TestTrue(TEXT("Audio family identity is independently anchored in original SOUNDS.H"),Header.Contains(Definition));}
    const int32 Swing[]={4045,4003,4006,4003,4000,4000,4000,4021,4022};
    const int32 Impact[]={4042,4012,4015,4012,4012,4018,4018,4042,4042};
    for(int32 Kind=INDEX_NONE;Kind<=8;++Kind)
    {
        if(Kind==0){continue;}
        for(int32 V=0;V<3;++V)
        {
            const int32 Index=Kind==INDEX_NONE?0:Kind;
            auto A=Attack(Kind,V,0,2),H=Hit(Kind,V);
            if(!TestEqual(TEXT("Normal attack produces one source swing cue"),A.Num(),1)||!TestEqual(TEXT("Actual contact produces one hit cue"),H.Num(),1)){return false;}
            TestEqual(TEXT("Correct subtype-specific swing family and variation"),A[0].Sound,Swing[Index]+(Kind==7||Kind==8?0:V));
            TestEqual(TEXT("Correct subtype-specific hit family and variation"),H[0].Sound,Impact[Index]+V);
            TestEqual(TEXT("Source swing gain"),int32(A[0].Volume),Kind==7||Kind==8?255:200);
            TestEqual(TEXT("Source hit gain"),int32(H[0].Volume),255);
            TestFalse(TEXT("Source ordinary weapon cue is local, not a new area sound"),A[0].bAreaSound||H[0].bAreaSound);
            auto Cry=Attack(Kind,V,1,2);const bool Eligible=Kind!=INDEX_NONE&&Kind!=7;
            TestEqual(TEXT("War cry only for a non-crossbow weapon on source roll one"),Cry.Num(),Eligible?2:1);
            if(Eligible){TestEqual(TEXT("War cry precedes source swing"),Cry[0].Sound,9002);TestEqual(TEXT("War cry source volume"),int32(Cry[0].Volume),255);}
        }
    }
    TestTrue(TEXT("Invalid source attack subtype emits nothing"),Attack(0,0,0,0).IsEmpty());
    TestTrue(TEXT("Invalid variation is refused"),Attack(2,3,0,0).IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalWeaponAudioCatalog,"AAOriginal.WAD.Audio.WeaponAudioCatalog",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalWeaponAudioCatalog::RunTest(const FString&)
{
    auto* Catalog=LoadObject<UNativeWadHudData>(nullptr,TEXT("/Game/WadInterface/Graphics/ClassicHud.ClassicHud"));
    if(!TestNotNull(TEXT("Actual cooked HUD audio catalog"),Catalog)){return false;}
    TMap<int32,FWadSoundSample> Original;const auto Required=NativeWadWeaponAudio::Samples();
    TestEqual(TEXT("Ordinary attack/hit/cry and source READY sheath cues require 32 unique samples"),Required.Num(),32);
    if(!ImportWadSoundSamples(FPaths::ProjectDir()/TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Exe/SOUNDS.RES"),Required,Original,*GLog)){return false;}
    for(int32 Id:Required)
    {
        const auto* Saved=Catalog->SpellFeedbackSounds.Find(Id);if(!TestNotNull(*FString::Printf(TEXT("Source weapon sample %d exists in saved catalog"),Id),Saved)){return false;}
        TestTrue(TEXT("Actual catalog PCM equals the independently decoded original sample"),Saved->UnsignedSamples==Original[Id].UnsignedSamples);
        TestFalse(TEXT("Original sample contains playable bytes"),Saved->UnsignedSamples.IsEmpty());
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalWeaponAudioInput,"AAOriginal.WAD.Audio.WeaponAudioInput",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalWeaponAudioInput::RunTest(const FString&)
{
    auto* Instance=NewObject<UGameInstance>(GEngine);Instance->InitializeStandalone();auto* World=Instance->GetWorld();
    if(!World){Instance->Shutdown();return false;}
    World->URL=FURL(nullptr,TEXT("/Game/Maps/L30?WadClass=8?WadCreated=1?WadRuneRules=1?WadItems=200?WadReady=0"),TRAVEL_Absolute);
    auto* P=World->SpawnActor<ANativeWadPlayer>();auto* C=World->SpawnActor<APlayerController>();
    if(!P||!C){Instance->Shutdown();GEngine->DestroyWorldContext(World);World->DestroyWorld(false);return false;}
    World->AddController(C);C->Possess(P);P->DispatchBeginPlay();auto* Input=NewObject<UInputComponent>(P);P->SetupPlayerInputComponent(Input);
    const auto Count=[](){int32 N=0;for(TObjectIterator<USoundWaveProcedural> I;I;++I){if(!I->HasAnyFlags(RF_ClassDefaultObject)){++N;}}return N;};
    const auto Press=[&](){for(const auto& B:Input->KeyBindings){if(B.KeyEvent==IE_Pressed&&B.Chord==FInputChord(EKeys::LeftControl)){B.KeyDelegate.Execute(EKeys::LeftControl);return true;}}return false;};
    const int32 Before=Count();TestTrue(TEXT("Actual configured attack input executes"),Press());const int32 After=Count();
    TestTrue(TEXT("A successful real dagger swing queues its source PCM, with optional war cry, even in muted tests"),After-Before>=1&&After-Before<=2);
    Press();TestEqual(TEXT("Immediate cooldown refusal queues no extra attack PCM"),Count(),After);
    Instance->Shutdown();GEngine->DestroyWorldContext(World);World->DestroyWorld(false);return true;
}
