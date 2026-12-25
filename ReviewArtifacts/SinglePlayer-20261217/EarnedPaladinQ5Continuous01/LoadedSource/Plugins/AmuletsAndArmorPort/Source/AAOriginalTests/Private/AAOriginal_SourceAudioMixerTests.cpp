#include "Misc/AutomationTest.h"
#include "Misc/App.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "HAL/IConsoleManager.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "NativeWadPlayer.h"
#include "GameFramework/PlayerController.h"
#include "AudioDevice.h"
#include "AudioDeviceManager.h"
#include "AudioThread.h"
#include "HAL/PlatformTime.h"
#include "HAL/PlatformProcess.h"
#include <atomic>
#include "HAL/FileManager.h"
#include "AudioMixerDevice.h"
#include "AudioMixerPlatformNonRealtime.h"
#include "Audio.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"
#include "UObject/UnrealType.h"
#include "NativeWadAmbient.h"
#include "../../AAOriginal/Private/NativeWadHudData.h"
#include "Sound/SoundWave.h"
#include "NativeWadAreaSound.h"
#include "TimerManager.h"
#include "UObject/UObjectIterator.h"
#include "../../AAOriginal/Private/NativeWadSpellFeedback.h"
#include "../../AAOriginal/Private/NativeWadOptions.h"
namespace WadSourceMixer
{
 bool ReadOriginal(FWadSoundSample& Sample)
 {
  TArray<uint8> B;if(!FFileHelper::LoadFileToArray(B,*(FPaths::ProjectDir()/TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Exe/SOUNDS.RES")))||B.Num()<14){return false;}
  auto U=[&](int32 P,int32 N){uint32 V=0;for(int32 I=0;I<N;++I){V|=uint32(B[P+I])<<(8*I);}return V;};
  const uint32 Start=U(4,4),Count=U(12,2);if(uint64(Start)+uint64(Count)*39>uint64(B.Num())){return false;}
  for(uint32 I=0;I<Count;++I){const int32 P=Start+39*I;ANSICHAR Name[15]={};FMemory::Memcpy(Name,B.GetData()+P+4,14);if(FCStringAnsi::Strcmp(Name,"snd#3008")){continue;}const uint32 Offset=U(P+18,4),Length=U(P+22,4);if(!Length||uint64(Offset)+Length>Start){return false;}Sample.UnsignedSamples.Append(B.GetData()+Offset,Length);return true;}return false;
 }
 struct FResult{double Left=0,Right=0,Peak=0,MinWindowRms=0;int32 Samples=0,Rails=0;FString Description;bool bSaved=false;};
}
// Separate namespace deliberately excludes this device-specific proof from normal AAOriginal fullsuite.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalObjectiveSourceMixer,"AAOriginalObjective.SourceAudioMixer",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalObjectiveSourceMixer::RunTest(const FString&)
{
 using namespace WadSourceMixer;
 UGameInstance* Instance=NewObject<UGameInstance>(GEngine);Instance->InitializeStandalone();UWorld* World=Instance->GetWorld();if(!World){AddError(TEXT("Isolated audio world unavailable"));return false;}
 ON_SCOPE_EXIT{Instance->Shutdown();GEngine->DestroyWorldContext(World);World->DestroyWorld(false);};
 auto* Mixer=FAudioDeviceManager::GetAudioMixerDeviceFromWorldContext(World);
 if(!Mixer){AddError(TEXT("Requires -DeterministicAudio and a real mixer; no voices were created"));return false;}
 auto* Platform=Mixer->GetAudioMixerPlatform();
 if(!Platform||Platform->GetPlatformApi()!=TEXT("NonRealtime")){AddError(TEXT("Refusing audible device: platform must be NonRealtime before any voice"));return false;}
 auto* Renderer=static_cast<Audio::FMixerPlatformNonRealtime*>(Platform);
 const double ReviewDeadline=FPlatformTime::Seconds()+45.;bool bPumpAborted=false;
 const auto Pump=[&](double Seconds)->bool
 {
  if(bPumpAborted){return false;}
  if(FPlatformTime::Seconds()>ReviewDeadline){AddError(TEXT("Silent mixer review exceeded 45 second wall watchdog"));bPumpAborted=true;return false;}
  Mixer->Update(true);
  // Audio-device updates publish commands; only actual RenderAudio consumes the
  // source-manager double buffer. Never FlushAudioRenderingCommands before it.
  // Avoid FAudioCommandFence: its destructor waits unbounded even after polling.
  auto Published=MakeShared<std::atomic<bool>,ESPMode::ThreadSafe>(false);
  FAudioThread::RunCommandOnAudioThread([Published]{Published->store(true,std::memory_order_release);});
  FAudioThread::ProcessAllCommands();
  const double PublishDeadline=FMath::Min(ReviewDeadline,FPlatformTime::Seconds()+2.);
  while(!Published->load(std::memory_order_acquire))
  {
   if(FPlatformTime::Seconds()>PublishDeadline){AddError(TEXT("Silent mixer audio-command publication exceeded bounded 2 second watchdog"));bPumpAborted=true;return false;}
   FPlatformProcess::SleepNoStats(.001f);
  }
  Renderer->RenderAudio(Seconds);
  return true;
 };

 auto* AutoRender=IConsoleManager::Get().FindConsoleVariable(TEXT("au.nrt.RenderEveryTick"));if(!AutoRender){AddError(TEXT("NonRealtime render control unavailable"));return false;}
 const int32 PriorAuto=AutoRender->GetInt();const float PriorMaster=FApp::GetVolumeMultiplier();const auto PriorOptions=NativeWadOptions::GetAudioPreferences();
 ON_SCOPE_EXIT{AutoRender->Set(PriorAuto,ECVF_SetByCode);FApp::SetVolumeMultiplier(PriorMaster);NativeWadOptions::SetAudioPreferences(PriorOptions);};
 // Explicit synchronous RenderAudio calls produce exact simulation-duration captures; avoid double render on mixer Update.
 AutoRender->Set(0,ECVF_SetByCode);FApp::SetVolumeMultiplier(1);
 auto Options=PriorOptions;Options.bMusic=false;Options.bEffects=true;Options.EffectsVolume=1;NativeWadOptions::SetAudioPreferences(Options);
 FWadSoundSample Sample;if(!ReadOriginal(Sample)){AddError(TEXT("Original3008 PCM unavailable"));return false;}
 auto* PC=World->SpawnActor<APlayerController>();auto* Listener=World->SpawnActor<ANativeWadPlayer>();if(!PC||!Listener){return false;}World->AddController(PC);PC->Possess(Listener);
 const FString Folder=FPaths::ProjectDir()/TEXT("Saved/ReviewArtifacts/SourceAudioMixer");IFileManager::Get().MakeDirectory(*Folder,true);
 auto Root=MakeShared<FJsonObject>();TArray<TSharedPtr<FJsonValue>> Cases;
 const auto Capture=[&](const TCHAR* Name,FVector Position,FVector Ear,int32 Group=0,float Gain=1.f,double Seconds=0.7)->FResult
 {
  FResult R;if(bPumpAborted){return R;}Listener->SetActorLocation(Ear);Listener->SetActorRotation(FRotator::ZeroRotator);PC->SetControlRotation(FRotator(70,120,20));
  Options.EffectsVolume=Gain;NativeWadOptions::SetAudioPreferences(Options);
  auto* Level=World->SpawnActor<ANativeWadLevel>();if(!Level){return R;}
  const auto* EP=FindFProperty<FArrayProperty>(ANativeWadLevel::StaticClass(),TEXT("AmbientEmitters"));const auto* SP=FindFProperty<FMapProperty>(ANativeWadLevel::StaticClass(),TEXT("AmbientSamples"));
  if(!EP||!SP){Level->Destroy();return R;}
  auto& Emitters=*EP->ContainerPtrToValuePtr<TArray<FWadAmbientEmitter>>(Level);auto& Samples=*SP->ContainerPtrToValuePtr<TMap<int32,FWadSoundSample>>(Level);
  FWadAmbientEmitter E;E.SourceThingId=0;E.MarkerType=1509;E.Sound=3008;E.Position=Position;E.Radius=500;E.MaxVolume=255;E.Group=Group;E.bLoop=true;Emitters.Add(E);Samples.Add(3008,Sample);
  if(Group){E.SourceThingId=1;E.Position=FVector(250,0,0);Emitters.Add(E);}
  Level->DispatchBeginPlay();
  const auto Advance=[&](double Time){const int32 Steps=FMath::CeilToInt(Time*60);for(int32 I=0;I<Steps&&!bPumpAborted;++I){Level->Tick(float(Time/Steps));if(!Pump(Time/Steps)){break;}}};
  Advance(0.25);
  const auto* PlayingProperty=FindFProperty<FMapProperty>(ANativeWadLevel::StaticClass(),TEXT("PlayingEmitters"));
  const auto* BeforeVoices=PlayingProperty?PlayingProperty->ContainerPtrToValuePtr<TMap<int32,TObjectPtr<UAudioComponent>>>(Level):nullptr;
  UAudioComponent* LeaderBefore=BeforeVoices?BeforeVoices->FindRef(0).Get():nullptr;
  Mixer->StartRecording(nullptr,float(Seconds));
  if(Group){Advance(Seconds/2);Listener->SetActorLocation(Ear+FVector(250,0,0));Advance(Seconds/2);}else{Advance(Seconds);}
  const bool GroupStable=!Group||(LeaderBefore&&BeforeVoices&&BeforeVoices->FindRef(0)==LeaderBefore&&Level->CountPlayingAmbientEmitters(3008)==1);
  if(Group){TestTrue(TEXT("Actual group keeps the same single leader voice when maximum member changes"),GroupStable);}
  float Channels=0,Rate=0;auto& FloatPCM=Mixer->StopRecording(nullptr,Channels,Rate);
  R.Samples=FloatPCM.Num();R.Description=Level->DescribeWadAmbientAudio();
  if(Channels==2&&Rate>0&&R.Samples>int32(Rate*0.1)*2)
  {
   double SumL=0,SumR=0;TArray<int16> PCM;PCM.Reserve(R.Samples);R.MinWindowRms=1;
   const int32 Window=FMath::Max(2,int32(Rate*0.04)*2);double WindowEnergy=0;int32 WindowCount=0;
   for(int32 I=0;I<R.Samples;++I){const double V=FloatPCM[I];if(I&1){SumR+=V*V;}else{SumL+=V*V;}R.Peak=FMath::Max(R.Peak,FMath::Abs(V));if(FMath::Abs(V)>=1){++R.Rails;}PCM.Add(int16(FMath::Clamp(FMath::RoundToInt(V*32767),-32768,32767)));WindowEnergy+=V*V;if(++WindowCount==Window){R.MinWindowRms=FMath::Min(R.MinWindowRms,FMath::Sqrt(WindowEnergy/WindowCount));WindowEnergy=0;WindowCount=0;}}
   R.Left=FMath::Sqrt(SumL/(R.Samples/2));R.Right=FMath::Sqrt(SumR/(R.Samples/2));TArray<uint8> WAV;SerializeWaveFile(WAV,reinterpret_cast<const uint8*>(PCM.GetData()),PCM.Num()*2,2,int32(Rate));R.bSaved=FFileHelper::SaveArrayToFile(WAV,*(Folder/(FString(Name)+TEXT(".wav"))));
  }
  auto Entry=MakeShared<FJsonObject>();Entry->SetStringField(TEXT("case"),Name);Entry->SetBoolField(TEXT("group_same_voice_after_member_transition"),GroupStable);Entry->SetNumberField(TEXT("left_rms"),R.Left);Entry->SetNumberField(TEXT("right_rms"),R.Right);Entry->SetNumberField(TEXT("peak"),R.Peak);Entry->SetNumberField(TEXT("rail_samples"),R.Rails);Entry->SetNumberField(TEXT("min_40ms_rms"),R.MinWindowRms);Entry->SetNumberField(TEXT("recorded_samples"),R.Samples);Entry->SetNumberField(TEXT("recorded_rate"),Rate);Entry->SetBoolField(TEXT("wav_saved"),R.bSaved);Entry->SetStringField(TEXT("native_voice_description"),R.Description);Cases.Add(MakeShared<FJsonValueObject>(Entry));
  Level->EndPlay(EEndPlayReason::Destroyed);Level->Destroy();Pump(.15);return R;
 };
 const auto Left=Capture(TEXT("left"),{100,100,0},FVector::ZeroVector);const auto Right=Capture(TEXT("right"),{100,-100,0},FVector::ZeroVector);
 const auto Front=Capture(TEXT("front"),{100,0,0},FVector::ZeroVector);const auto Rear=Capture(TEXT("rear"),{-100,0,0},FVector::ZeroVector);
 const auto Near=Capture(TEXT("near"),FVector::ZeroVector,{-100,0,0});const auto Far=Capture(TEXT("far"),FVector::ZeroVector,{-250,0,0});
 const auto Above=Capture(TEXT("height"),FVector::ZeroVector,{-100,0,50000});
 const auto Half=Capture(TEXT("effects_half"),FVector::ZeroVector,{-100,0,0},0,.5f);const auto Muted=Capture(TEXT("effects_zero"),FVector::ZeroVector,{-100,0,0},0,0.f);const auto Resume=Capture(TEXT("effects_resume"),FVector::ZeroVector,{-100,0,0});
 const auto GroupNear=Capture(TEXT("group_leader"),FVector::ZeroVector,{0,0,0},7);const auto GroupOther=Capture(TEXT("group_other_max"),FVector::ZeroVector,{250,0,0},7);
 const double LoopSeconds=FMath::Min(9.,2.*Sample.UnsignedSamples.Num()/11000.+.2);const auto Loop=Capture(TEXT("two_loop_seams"),{100,0,0},FVector::ZeroVector,0,1,LoopSeconds);
 auto Ratio=[](double A,double B){return B>1.e-8?A/B:0.;};
 TestTrue(TEXT("Actual stereo left and right dominance mirror original triangle pan"),Left.Left>2*Left.Right&&Right.Right>2*Right.Left);
 TestTrue(TEXT("Front/rear source-center RMS equivalent"),FMath::Abs(Ratio(Front.Left,Rear.Left)-1)<.03&&FMath::Abs(Ratio(Front.Right,Rear.Right)-1)<.03);
 TestTrue(TEXT("Source integer horizontal near/far gain is reflected in mixer output"),FMath::Abs(Ratio(Far.Left,Near.Left)-127./204.)<.03);
 TestTrue(TEXT("Large height and pitched/rolled camera do not change source audibility"),FMath::Abs(Ratio(Above.Left,Near.Left)-1)<.03);
 TestTrue(TEXT("Actual option half gain"),FMath::Abs(Ratio(Half.Left,Near.Left)-.5)<.02);
 TestTrue(TEXT("Actual option mute and resume"),Muted.Left<1.e-6&&Muted.Right<1.e-6&&FMath::Abs(Ratio(Resume.Left,Near.Left)-1)<.03);
 TestTrue(TEXT("Group max transition retains one source voice and source leader pan"),GroupNear.Description.Replace(TEXT(" "),TEXT("")).Contains(TEXT("\"playing\":true"))&&GroupOther.Left>0&&GroupOther.Right>0);
 TestTrue(TEXT("Actual original looping PCM remains nonzero across at least two source seam windows"),Loop.MinWindowRms>1.e-5&&LoopSeconds>2*Sample.UnsignedSamples.Num()/11000.);
 for(const auto& Value:Cases){const auto& E=*Value->AsObject();TestTrue(TEXT("Every real mixer capture saved a bounded nonempty WAV"),E.GetBoolField(TEXT("wav_saved"))&&E.GetNumberField(TEXT("recorded_samples"))>0);TestTrue(TEXT("Isolated source mix does not introduce float rails"),E.GetNumberField(TEXT("rail_samples"))==0);}
 Root->SetBoolField(TEXT("watchdog_aborted"),bPumpAborted);Root->SetBoolField(TEXT("passed"),!HasAnyErrors());Root->SetStringField(TEXT("platform"),Platform->GetPlatformApi());Root->SetNumberField(TEXT("au_nrt_RenderEveryTick"),AutoRender->GetInt());Root->SetArrayField(TEXT("cases"),Cases);Root->SetStringField(TEXT("scope"),TEXT("Declared isolated original 3008 real mixer fixture. No hardware output, no campaign or subjective listening claims. Manual synchronous NonRealtime renders, actual original source and production ambient/options path."));FString JSON;FJsonSerializer::Serialize(Root,TJsonWriterFactory<>::Create(&JSON));FFileHelper::SaveStringToFile(JSON,*(Folder/TEXT("Report.json")));return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalObjectiveCommonAreaMixer,"AAOriginalObjective.CommonAreaAudio",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalObjectiveCommonAreaMixer::RunTest(const FString&)
{
 using namespace WadSourceMixer;
 UGameInstance* Instance=NewObject<UGameInstance>(GEngine);Instance->InitializeStandalone();UWorld* World=Instance->GetWorld();if(!World){AddError(TEXT("Isolated audio world unavailable"));return false;}
 ON_SCOPE_EXIT{Instance->Shutdown();GEngine->DestroyWorldContext(World);World->DestroyWorld(false);};
 auto* Mixer=FAudioDeviceManager::GetAudioMixerDeviceFromWorldContext(World);
 if(!Mixer){AddError(TEXT("Requires -DeterministicAudio and a real mixer; no voices were created"));return false;}
 auto* Platform=Mixer->GetAudioMixerPlatform();
 if(!Platform||Platform->GetPlatformApi()!=TEXT("NonRealtime")){AddError(TEXT("Refusing audible device: platform must be NonRealtime before any voice"));return false;}
 auto* Renderer=static_cast<Audio::FMixerPlatformNonRealtime*>(Platform);
 const double ReviewDeadline=FPlatformTime::Seconds()+45.;bool bPumpAborted=false;
 const auto Pump=[&](double Seconds)->bool
 {
  if(bPumpAborted){return false;}
  if(FPlatformTime::Seconds()>ReviewDeadline){AddError(TEXT("Silent mixer review exceeded 45 second wall watchdog"));bPumpAborted=true;return false;}
  Mixer->Update(true);
  // Audio-device updates publish commands; only actual RenderAudio consumes the
  // source-manager double buffer. Never FlushAudioRenderingCommands before it.
  // Avoid FAudioCommandFence: its destructor waits unbounded even after polling.
  auto Published=MakeShared<std::atomic<bool>,ESPMode::ThreadSafe>(false);
  FAudioThread::RunCommandOnAudioThread([Published]{Published->store(true,std::memory_order_release);});
  FAudioThread::ProcessAllCommands();
  const double PublishDeadline=FMath::Min(ReviewDeadline,FPlatformTime::Seconds()+2.);
  while(!Published->load(std::memory_order_acquire))
  {
   if(FPlatformTime::Seconds()>PublishDeadline){AddError(TEXT("Silent mixer audio-command publication exceeded bounded 2 second watchdog"));bPumpAborted=true;return false;}
   FPlatformProcess::SleepNoStats(.001f);
  }
  Renderer->RenderAudio(Seconds);
  return true;
 };

 auto* AutoRender=IConsoleManager::Get().FindConsoleVariable(TEXT("au.nrt.RenderEveryTick"));if(!AutoRender){AddError(TEXT("NonRealtime render control unavailable"));return false;}
 const int32 PriorAuto=AutoRender->GetInt();const float PriorMaster=FApp::GetVolumeMultiplier();const auto PriorOptions=NativeWadOptions::GetAudioPreferences();
 ON_SCOPE_EXIT{AutoRender->Set(PriorAuto,ECVF_SetByCode);FApp::SetVolumeMultiplier(PriorMaster);NativeWadOptions::SetAudioPreferences(PriorOptions);};
 // Explicit synchronous RenderAudio calls produce exact simulation-duration captures; avoid double render on mixer Update.
 AutoRender->Set(0,ECVF_SetByCode);FApp::SetVolumeMultiplier(1);
 auto Options=PriorOptions;Options.bMusic=false;Options.bEffects=true;Options.EffectsVolume=1;NativeWadOptions::SetAudioPreferences(Options);

 const auto* Catalog=LoadObject<UNativeWadHudData>(nullptr,UNativeWadHudData::ObjectPath);const auto* Sample=Catalog?Catalog->SpellFeedbackSounds.Find(2010):nullptr;
 if(!Sample||Sample->UnsignedSamples.IsEmpty()){AddError(TEXT("Actual original 2010 common-area cue is unavailable"));return false;}
 auto* Player=World->SpawnActor<ANativeWadPlayer>();auto* PC=World->SpawnActor<APlayerController>();auto* Level=World->SpawnActor<ANativeWadLevel>(FVector(1000,2000,0),FRotator::ZeroRotator);
 if(!Player||!PC||!Level){AddError(TEXT("Common source-area fixture could not initialize"));return false;}
 World->AddController(PC);PC->Possess(Player);const FTransform Frame=Level->GetActorTransform();
 uint64 TestFrame=GFrameCounter;const auto Advance=[&](double Seconds){const int32 Steps=FMath::CeilToInt(Seconds*60);for(int32 I=0;I<Steps&&!bPumpAborted;++I){{TGuardValue<uint64> ScopedFrame(GFrameCounter,++TestFrame);World->GetTimerManager().Tick(float(Seconds/Steps));}if(!Pump(Seconds/Steps)){return false;}}return !bPumpAborted;};
 const FString Folder=FPaths::ProjectSavedDir()/TEXT("NativeCommonAreaAudio");IFileManager::Get().MakeDirectory(*Folder,true);TArray<TSharedPtr<FJsonValue>> Cases;
 const auto AllVoices=[&](){TSet<UAudioComponent*> Out;for(TObjectIterator<UAudioComponent> It;It;++It){if(It->GetWorld()==World){Out.Add(*It);}}return Out;};
 const auto FindNew=[&](const TSet<UAudioComponent*>& Before){UAudioComponent* Found=nullptr;for(auto* Audio:AllVoices()){if(!Before.Contains(Audio)&&Audio->IsPlaying()){if(Found){AddError(TEXT("One common cue produced multiple live voices"));}Found=Audio;}}return Found;};
 const auto Cue=[&](FVector Ear,int32 Radius=500,uint8 Volume=255)
 {
  Player->SetActorLocation(Frame.TransformPosition(Ear));Player->SetActorRotation(FRotator::ZeroRotator);PC->SetControlRotation(FRotator(80,120,35));
  NativeWadSpellFeedback::FCue C;C.Sound=2010;C.Volume=Volume;C.bAreaSound=true;C.AreaRadius=Radius;
  NativeWadSpellFeedback::PresentAt(*Player,MakeArrayView(&C,1),Frame.TransformPosition(FVector::ZeroVector));
 };
 const auto Record=[&](const TCHAR* Name,UAudioComponent* Audio,int32 ExpectedGain)
 {
  auto Row=MakeShared<FJsonObject>();Row->SetStringField(TEXT("case"),Name);Row->SetNumberField(TEXT("expected_source_integer_gain"),ExpectedGain);
  if(!TestNotNull(TEXT("Actual common-area production voice exists"),Audio)){Cases.Add(MakeShared<FJsonValueObject>(Row));return Row;}
  TestTrue(TEXT("Common route uses exact source XY gain before native mixer"),FMath::IsNearlyEqual(Audio->VolumeMultiplier,ExpectedGain/255.f,1.e-6f));
  TestFalse(TEXT("Common source stereo voice is not re-spatialized in UE3D"),Audio->bAllowSpatialization);
  const auto* Wave=Cast<USoundWave>(Audio->Sound);TestTrue(TEXT("Common route owns source stereo PCM"),Wave&&Wave->NumChannels==2);
  Row->SetNumberField(TEXT("actual_component_gain"),Audio->VolumeMultiplier);Row->SetNumberField(TEXT("pitch"),Audio->PitchMultiplier);
  Mixer->StartRecording(nullptr,.35f);Pump(0);Advance(.35);float Channels=0,Rate=0;auto& PCM=Mixer->StopRecording(nullptr,Channels,Rate);
  double L=0,R=0,Peak=0;TArray<int16> I16;I16.Reserve(PCM.Num());for(int32 I=0;I<PCM.Num();++I){const double V=PCM[I];if(I&1){R+=V*V;}else{L+=V*V;}Peak=FMath::Max(Peak,FMath::Abs(V));I16.Add(int16(FMath::Clamp(FMath::RoundToInt(V*32767),-32768,32767)));}
  if(PCM.Num()>0){L=FMath::Sqrt(L/(PCM.Num()/2));R=FMath::Sqrt(R/(PCM.Num()/2));}
  TArray<uint8> WAV;if(Channels==2&&Rate>0&&!I16.IsEmpty()){SerializeWaveFile(WAV,reinterpret_cast<const uint8*>(I16.GetData()),I16.Num()*2,2,int32(Rate));}
  const bool Saved=!WAV.IsEmpty()&&FFileHelper::SaveArrayToFile(WAV,*(Folder/(FString(Name)+TEXT(".wav"))));
  TestTrue(TEXT("Actual common cue produces bounded nonzero stereo mixer output"),Saved&&PCM.Num()>Rate*.1*2&&L+R>1.e-5);
  TestTrue(TEXT("Isolated common cue has no introduced float clipping"),Peak<1);
  Row->SetNumberField(TEXT("left_rms"),L);Row->SetNumberField(TEXT("right_rms"),R);Row->SetNumberField(TEXT("peak"),Peak);Row->SetNumberField(TEXT("recorded_samples"),PCM.Num());Row->SetBoolField(TEXT("wav_saved"),Saved);Cases.Add(MakeShared<FJsonValueObject>(Row));return Row;
 };
 const auto Capture=[&](const TCHAR* Name,FVector Ear,int32 Expected,int32 Radius=500,uint8 Volume=255)
 {
  const auto Before=AllVoices();Cue(Ear,Radius,Volume);auto* Audio=FindNew(Before);Advance(.1);auto Row=Record(Name,Audio,Expected);if(Audio){Audio->Stop();}Advance(.08);return Row;
 };
 const auto Left=Capture(TEXT("left"),{-100,-100,0},183);const auto Right=Capture(TEXT("right"),{-100,100,0},183);
 const auto Near=Capture(TEXT("near"),{-100,0,0},204);const auto Far=Capture(TEXT("far"),{-250,0,0},127);Capture(TEXT("height"),{-100,0,50000},204);
 Capture(TEXT("source_radius_800"),{-400,0,0},127,800);Capture(TEXT("source_volume_180"),{-250,0,0},90,500,180);
 Capture(TEXT("exact_radius_minimum_once"),{-500,0,0},10);Capture(TEXT("far_outside_minimum_once"),{-2000,0,0},10);
 TestTrue(TEXT("Actual source triangle pan produces opposite stereo dominance"),Left->GetNumberField(TEXT("left_rms"))>2*Left->GetNumberField(TEXT("right_rms"))&&Right->GetNumberField(TEXT("right_rms"))>2*Right->GetNumberField(TEXT("left_rms")));
 TestTrue(TEXT("Actual farther source cue is quieter, with independently varied source pitch reported"),Far->GetNumberField(TEXT("left_rms"))<Near->GetNumberField(TEXT("left_rms")));
 // Source gain0 just inside radius waits WITHOUT a channel, then begins when audible.
 auto Before=AllVoices();Cue({-499,0,0});TestNull(TEXT("Initial source zero-gain area consumes no voice"),FindNew(Before));Advance(.1);Player->SetActorLocation(Frame.TransformPosition({-250,0,0}));Advance(.1);auto* Pending=FindNew(Before);Record(TEXT("initial_zero_pending_becomes_audible"),Pending,127);if(Pending){Pending->Stop();}Advance(.08);
 // Already-started voice follows receiver XY/yaw on the game thread without a restart.
 Before=AllVoices();Cue({-100,0,0});auto* Moving=FindNew(Before);Advance(.1);Player->SetActorLocation(Frame.TransformPosition({-250,0,0}));Player->SetActorRotation({0,90,0});Advance(.1);
 TestTrue(TEXT("Same common voice remains live after normal listener move"),Moving&&Moving->IsPlaying()&&FindNew(Before)==Moving);Record(TEXT("same_voice_moved_and_turned"),Moving,127);if(Moving){Moving->Stop();}Advance(.08);
 auto Root=MakeShared<FJsonObject>();Root->SetBoolField(TEXT("passed"),!HasAnyErrors());Root->SetStringField(TEXT("platform"),Platform->GetPlatformApi());Root->SetBoolField(TEXT("watchdog_aborted"),bPumpAborted);Root->SetNumberField(TEXT("source_sound"),2010);Root->SetArrayField(TEXT("cases"),Cases);Root->SetStringField(TEXT("scope"),TEXT("Actual unchanged original2010 catalog PCM through production common PresentAt area path and silent mixer. Declared isolated translated source frame and normal game-thread timers. Source integer gain, XY/yaw stereo, radius/volume, height, pending0 and moving receiver; local callbacks unchanged. Cosmetic one-shot pitch intentionally independent per cue."));FString JSON;FJsonSerializer::Serialize(Root,TJsonWriterFactory<>::Create(&JSON));FFileHelper::SaveStringToFile(JSON,*(Folder/TEXT("Report.json")));return !HasAnyErrors();
}
