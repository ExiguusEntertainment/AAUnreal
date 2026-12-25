#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/App.h"
#include "Misc/ScopeExit.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "NativeWadPlayer.h"
#include "GameFramework/PlayerController.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundWaveProcedural.h"
#include "NativeWadLevel.h"
#include "UObject/UnrealType.h"
#include "UObject/UObjectIterator.h"
#include "../../AAOriginal/Private/NativeWadHudData.h"
#include "../../AAOriginal/Private/NativeWadOptions.h"
#include "../../AAOriginal/Private/NativeWadSpellFeedback.h"
#include "../../AAOriginal/Private/NativeWadSourceAudio.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalSourceAudioPan,"AAOriginal.WAD.Audio.SourceAudioPan",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalSourceAudioPan::RunTest(const FString&)
{
 TArray<uint8> Table;if(!FFileHelper::LoadFileToArray(Table,*(FPaths::ProjectDir()/TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Exe/MDAT.RES")))||Table.Num()<131072){AddError(TEXT("Original source arctangent bytes unavailable"));return false;}
 bool All=true;
 for(int32 DX=-128;DX<128;++DX){for(int32 DY=-128;DY<128;++DY)
 {
  int32 X=DX,Y=DY;while(X>127||X< -127||Y>127||Y< -127){X>>=1;Y>>=1;}
  const int32 Offset=2*((X+128)*256+Y+128);const uint16 Angle=uint16(uint16(Table[Offset]|Table[Offset+1]<<8)-0x4000-12345);
  const uint16 Expected=uint16(((Angle&0x8000)?1+(0xffff-Angle):Angle)<<1);
  if(NativeWadSourceAudio::Pan({DX,DY},{0,0},12345)!=Expected){All=false;break;}
 }}
 TestTrue(TEXT("All 65,536 signed source table input pairs retain original yaw fold and uint16 edge behavior"),All);
 TestEqual(TEXT("Front has source center pan"),NativeWadSourceAudio::Pan({100,0},{0,0},0),uint16(32768));
 TestEqual(TEXT("Rear has same source center pan, without added muffling"),NativeWadSourceAudio::Pan({-100,0},{0,0},0),uint16(32768));
 for(uint16 Pan:{uint16(0),uint16(32768),uint16(65534)})
 {const auto Actual=NativeWadSourceAudio::StereoSample(-16384,Pan);TestEqual(TEXT("Exact original signed left division"),Actual.X,-16384*(65535-int32(Pan))/65536);TestEqual(TEXT("Exact original signed right division"),Actual.Y,-16384*int32(Pan)/65536);}
 for(uint32 Noise=0;Noise<1024;++Noise){TestEqual(TEXT("Loops disable source frequency variation"),NativeWadSourceAudio::Pitch(Noise,true),1.f);TestEqual(TEXT("One-shot source 11000 frequency distribution"),NativeWadSourceAudio::Pitch(Noise,false),float(10500+Noise)/11000.f);}
 return !HasAnyErrors();
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalSourceAudioPrivateViews,"AAOriginal.WAD.Audio.SourceAudioPrivateViews",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalSourceAudioPrivateViews::RunTest(const FString&)
{
 UGameInstance* Instance=NewObject<UGameInstance>(GEngine);Instance->InitializeStandalone();UWorld* World=Instance->GetWorld();if(!World){return false;}
 auto* Pawn=World->SpawnActor<ANativeWadPlayer>();auto* PC=World->SpawnActor<APlayerController>();World->AddController(PC);PC->Possess(Pawn);
 Pawn->SetActorRotation(FRotator(0,90,0));PC->SetControlRotation(FRotator(80,-20,35));
 const uint16 Expected=NativeWadSourceAudio::Pan({100,0},{0,0},16384);
 TestEqual(TEXT("Source pan uses pawn source yaw, independent of pitched or rolled camera"),NativeWadSourceAudio::ForListener({100,0},FTransform::Identity,*Pawn),Expected);
 FWadSoundSample Sample;Sample.UnsignedSamples={192,64,128,255};const auto Original=Sample.UnsignedSamples;
 auto* Left=NativeWadSourceAudio::Make(Sample,true,0);auto* Right=NativeWadSourceAudio::Make(Sample,true,65534);
 TestNotNull(TEXT("Two private local voice buffers"),Left);TestNotNull(TEXT("Second private local voice"),Right);
 if(Left&&Right)
 {
  TArray<uint8> L,R;L.SetNumZeroed(4096);R.SetNumZeroed(4096);Left->GeneratePCMData(L.GetData(),2048);Right->GeneratePCMData(R.GetData(),2048);
  int16 LV[2],RV[2];FMemory::Memcpy(LV,L.GetData(),4);FMemory::Memcpy(RV,R.GetData(),4);
  TestTrue(TEXT("Independent private left voice pans actual generated PCM left"),LV[0]>0&&LV[1]==0);
  TestTrue(TEXT("Independent private right voice pans actual generated PCM right"),RV[0]==0&&RV[1]>0);
  TestEqual(TEXT("Both source stereo voices bypass3D re-spatialization"),Left->NumChannels,2);
  TestTrue(TEXT("Private mixer buffers never modify original PCM"),Sample.UnsignedSamples==Original);
 }
 Instance->Shutdown();GEngine->DestroyWorldContext(World);World->DestroyWorld(false);return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalSourceAudioChannels,"AAOriginal.WAD.Audio.SourceAudioChannels",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalSourceAudioChannels::RunTest(const FString&)
{
 const float Prior=FApp::GetVolumeMultiplier();FApp::SetVolumeMultiplier(0);ON_SCOPE_EXIT{FApp::SetVolumeMultiplier(Prior);};
 UGameInstance* Instance=NewObject<UGameInstance>(GEngine);Instance->InitializeStandalone();UWorld* World=Instance->GetWorld();if(!World){return false;}
 ON_SCOPE_EXIT{Instance->Shutdown();GEngine->DestroyWorldContext(World);World->DestroyWorld(false);};
 if(!World->GetAudioDevice()){AddInfo(TEXT("Channel runtime proof pending an actual deterministic audio device; no device was present."));return true;}
 FWadSoundSample Sample;Sample.UnsignedSamples.Init(192,11000);TArray<UAudioComponent*> Active;
 for(int32 I=0;I<33;++I)
 {
  auto* Audio=UGameplayStatics::SpawnSound2D(World,NativeWadSourceAudio::Make(Sample,true,32768));
  if(!Audio){AddError(TEXT("Real muted channel fixture did not create an audio component"));return false;}
  const bool Admitted=NativeWadSourceAudio::AdmitTrackedVoice(Audio);
  TestEqual(TEXT("Source admits exactly first 32 and refuses 33rd without replacement"),Admitted,I<32);
  if(I<32){Active.Add(Audio);}else{TestFalse(TEXT("Refused new voice is stopped"),Audio->IsPlaying());}
 }
 for(auto* Audio:Active){TestTrue(TEXT("No existing source channel stolen"),Audio->IsPlaying());TestTrue(TEXT("Updating a voice consumes no second channel"),NativeWadSourceAudio::AdmitTrackedVoice(Audio));}
 // Source failure order through production ambient admission, with all 32 channels really occupied.
 auto* Listener=World->SpawnActor<ANativeWadPlayer>();auto* PC=World->SpawnActor<APlayerController>();World->AddController(PC);PC->Possess(Listener);
 auto* Level=World->SpawnActor<ANativeWadLevel>();
 const auto* EP=FindFProperty<FArrayProperty>(ANativeWadLevel::StaticClass(),TEXT("AmbientEmitters"));
 const auto* SP=FindFProperty<FMapProperty>(ANativeWadLevel::StaticClass(),TEXT("AmbientSamples"));
 const auto* CP=FindFProperty<FSetProperty>(ANativeWadLevel::StaticClass(),TEXT("CompletedAmbientOneShots"));
 if(!EP||!SP||!CP){AddError(TEXT("Source admission fixture metadata unavailable"));return false;}
 auto& Emitters=*EP->ContainerPtrToValuePtr<TArray<FWadAmbientEmitter>>(Level);auto& Samples=*SP->ContainerPtrToValuePtr<TMap<int32,FWadSoundSample>>(Level);auto& Completed=*CP->ContainerPtrToValuePtr<TSet<int32>>(Level);
 FWadAmbientEmitter E;E.SourceThingId=10;E.Sound=3008;E.Radius=500;E.MaxVolume=128;E.bLoop=false;Emitters.Add(E);E.SourceThingId=11;E.MaxVolume=255;Emitters.Add(E);Samples.Add(3008,Sample);
 Level->DispatchBeginPlay();Level->Tick(.11f);
 TestEqual(TEXT("Refused sound never inserted as a playing ambient voice"),Level->CountPlayingAmbientEmitters(3008),0);
 TestTrue(TEXT("Source exhaustion destroys only highest-priority failed one-shot and stops admission"),Completed.Contains(1)&&!Completed.Contains(0));
 Active[0]->Stop();Level->Tick(.11f);
 TestTrue(TEXT("Untested lower-priority once can use a later freed channel"),Completed.Contains(0)&&Level->CountPlayingAmbientEmitters(3008)==1);
 E.SourceThingId=12;E.MaxVolume=200;E.bLoop=true;Emitters.Add(E);Level->Tick(.11f);
 TestFalse(TEXT("Refused loop remains unassigned rather than completed"),Completed.Contains(2));
 Active[1]->Stop();Level->Tick(.11f);TestEqual(TEXT("Source loop retries normally after another channel frees"),Level->CountPlayingAmbientEmitters(3008),2);
 Level->EndPlay(EEndPlayReason::Destroyed);Level->Destroy();
 Active[0]->Stop();auto* Reused=UGameplayStatics::SpawnSound2D(World,NativeWadSourceAudio::Make(Sample,true,32768));TestTrue(TEXT("Completion releases a source channel for next voice"),NativeWadSourceAudio::AdmitTrackedVoice(Reused));
 for(auto* Audio:Active){Audio->Stop();}if(Reused){Reused->Stop();}return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalOneShotPitchCallbacks,"AAOriginal.WAD.Audio.OneShotPitchCallbacks",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalOneShotPitchCallbacks::RunTest(const FString&)
{
 const float PriorMaster=FApp::GetVolumeMultiplier();FApp::SetVolumeMultiplier(0);const auto PriorOptions=NativeWadOptions::GetAudioPreferences();
 ON_SCOPE_EXIT{FApp::SetVolumeMultiplier(PriorMaster);NativeWadOptions::SetAudioPreferences(PriorOptions);};
 auto Options=PriorOptions;Options.bEffects=true;Options.EffectsVolume=1;NativeWadOptions::SetAudioPreferences(Options);
 auto* Instance=NewObject<UGameInstance>(GEngine);Instance->InitializeStandalone();auto* World=Instance->GetWorld();if(!World){return false;}
 ON_SCOPE_EXIT{Instance->Shutdown();GEngine->DestroyWorldContext(World);World->DestroyWorld(false);};
 if(!World->GetAudioDevice()){AddInfo(TEXT("Actual callback pitch proof requires an audio device; run the focused test with silent -DeterministicAudio."));return true;}
 auto* Player=World->SpawnActor<ANativeWadPlayer>();auto* PC=World->SpawnActor<APlayerController>();World->AddController(PC);PC->Possess(Player);auto* Level=World->SpawnActor<ANativeWadLevel>();
 const auto* Catalog=LoadObject<UNativeWadHudData>(nullptr,UNativeWadHudData::ObjectPath);const auto* Sample=Catalog?Catalog->SpellFeedbackSounds.Find(4000):nullptr;
 if(!Sample||Sample->UnsignedSamples.IsEmpty()){AddError(TEXT("Original 4000 callback sample unavailable"));return false;}
 const auto* AP=FindFProperty<FArrayProperty>(ANativeWadLevel::StaticClass(),TEXT("ImportedActivities"));const auto* SP=FindFProperty<FMapProperty>(ANativeWadLevel::StaticClass(),TEXT("ActivitySounds"));if(!AP||!SP){AddError(TEXT("Declared script audio fixture metadata unavailable"));return false;}
 FWadScriptActivity Activity;Activity.Id=700;FWadScriptCommand Command;Command.Operation=EWadScriptOperation::PlaySound;Command.Target=4000;Activity.Commands.Add(Command);
 AP->ContainerPtrToValuePtr<TArray<FWadScriptActivity>>(Level)->Add(Activity);SP->ContainerPtrToValuePtr<TMap<int32,FWadSoundSample>>(Level)->Add(4000,*Sample);
 for(int32 Route=0;Route<4;++Route)
 {
  bool NonNeutral=false;int32 Created=0;
  for(int32 Draw=0;Draw<12;++Draw)
  {
   TSet<UAudioComponent*> Before;for(TObjectIterator<UAudioComponent> It;It;++It){if(It->GetWorld()==World){Before.Add(*It);}}
   if(Route==0){TestTrue(TEXT("Real local script activity executes"),Level->RunWadActivity(700,Player));}
   else if(Route==3){TestTrue(TEXT("Actual hurt/jump voice callback admits source sample"),Player->MakeWadVoiceSound(2000));}
   else{NativeWadSpellFeedback::FCue Cue;Cue.Sound=4000;Cue.bAreaSound=Route==2;NativeWadSpellFeedback::Present(*Player,MakeArrayView(&Cue,1));}
   for(TObjectIterator<UAudioComponent> It;It;++It)
   {
    auto* Audio=*It;if(Audio->GetWorld()!=World||Before.Contains(Audio)){continue;}++Created;
    const float Pitch=Audio->PitchMultiplier;TestTrue(TEXT("Real callback uses original unsigned8 one-shot rate bounds"),Pitch>=10500.f/11000.f&&Pitch<=11523.f/11000.f);
    TestTrue(TEXT("Real callback pitch is on source integer-rate grid"),FMath::Abs(Pitch*11000.f-FMath::RoundToFloat(Pitch*11000.f))<.002f);
    NonNeutral|=!FMath::IsNearlyEqual(Pitch,1.f,1.e-6f);Audio->Stop();
   }
  }
  TestEqual(FString::Printf(TEXT("Route %d creates exactly twelve actual callbacks"),Route),Created,12);
  // The exhaustive pure-rule test proves every input and loops=1. This actual
  // independent cosmetic sample rejects a route still hardcoded to neutral 1.
  // Chance all twelve independent source draws equal 500 is 2^-120.
  TestTrue(FString::Printf(TEXT("Route %d is not hardcoded to neutral one-shot pitch"),Route),NonNeutral);
 }
 return !HasAnyErrors();
}
