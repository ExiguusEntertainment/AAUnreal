#include "NativeWadMusicTransportReview.h"
#if WITH_EDITOR
#include "NativeWadCheckpoint.h"
#include "NativeWadOptions.h"
#include "NativeWadHudData.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundWave.h"
#include "AudioDeviceManager.h"
#include "AudioMixerDevice.h"
#include "AudioMixerPlatformNonRealtime.h"
#include "AudioThread.h"
#include "Audio.h"
#include "Misc/App.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "Misc/OutputDevice.h"
#include "Misc/OutputDeviceNull.h"
#include "Misc/AutomationTest.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformProcess.h"
#include "HAL/PlatformTime.h"
#include "UObject/Package.h"
#include "UObject/UnrealType.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"
#include <atomic>
bool ReviewNativeWadMusicTransport(const FString& ReportPath,FOutputDevice& Output)
{
 auto Report=MakeShared<FJsonObject>();TArray<TSharedPtr<FJsonValue>> Cases,Errors;bool OK=true;
 IFileManager::Get().MakeDirectory(*FPaths::GetPath(ReportPath),true);
 const auto Check=[&](bool Condition,const FString& Message){if(!Condition){OK=false;Errors.Add(MakeShared<FJsonValueString>(Message));Output.Logf(TEXT("Music transport failure: %s"),*Message);}return Condition;};
 const auto Finish=[&](){Report->SetBoolField(TEXT("passed"),OK);Report->SetArrayField(TEXT("cases"),Cases);Report->SetArrayField(TEXT("errors"),Errors);Report->SetStringField(TEXT("scope"),TEXT("Declared isolated cue-runtime/real silent mixer fixture, not an earned campaign. Actual supplied six runtime PCM tracks + TITLE and source-bank native OPL L1. No subjective listening or original SOS device bit-parity claim."));FString Text;const bool Saved=FJsonSerializer::Serialize(Report,TJsonWriterFactory<>::Create(&Text))&&IFileManager::Get().MakeDirectory(*FPaths::GetPath(ReportPath),true)&&FFileHelper::SaveStringToFile(Text,*ReportPath);return OK&&Saved;};
 auto* Instance=NewObject<UGameInstance>(GEngine);Instance->InitializeStandalone();UWorld* World=Instance->GetWorld();if(!Check(World!=nullptr,TEXT("No isolated World"))){return Finish();}
 ON_SCOPE_EXIT{Instance->Shutdown();GEngine->DestroyWorldContext(World);World->DestroyWorld(false);};
 auto* Mixer=FAudioDeviceManager::GetAudioMixerDeviceFromWorldContext(World);if(!Check(Mixer&&Mixer->GetAudioMixerPlatform()&&Mixer->GetAudioMixerPlatform()->GetPlatformApi()==TEXT("NonRealtime"),TEXT("Requires actual silent NonRealtime platform before voices; use -DeterministicAudio, no -nosound"))){return Finish();}
 auto* Renderer=static_cast<Audio::FMixerPlatformNonRealtime*>(Mixer->GetAudioMixerPlatform());
 auto* Auto=IConsoleManager::Get().FindConsoleVariable(TEXT("au.nrt.RenderEveryTick"));auto* Delay=IConsoleManager::Get().FindConsoleVariable(TEXT("s.StreamableDelegateDelayFrames"));
 if(!Check(Auto&&Delay,TEXT("Required bounded fixture render/delegate controls unavailable"))){return Finish();}
 const int32 PriorAuto=Auto->GetInt(),PriorDelay=Delay->GetInt();const float PriorMaster=FApp::GetVolumeMultiplier();const auto PriorOptions=NativeWadOptions::GetAudioPreferences();
 ON_SCOPE_EXIT{Auto->Set(PriorAuto,ECVF_SetByCode);Delay->Set(PriorDelay,ECVF_SetByCode);FApp::SetVolumeMultiplier(PriorMaster);NativeWadOptions::SetAudioPreferences(PriorOptions);};
 Auto->Set(0,ECVF_SetByCode);Delay->Set(0,ECVF_SetByCode);FApp::SetVolumeMultiplier(1);
 auto Options=PriorOptions;Options.bEffects=false;Options.bMusic=true;Options.MusicVolume=1;NativeWadOptions::SetAudioPreferences(Options);
 const double Deadline=FPlatformTime::Seconds()+90.;bool Aborted=false;
 const auto Pump=[&](double Seconds)
 {
  if(Aborted){return false;}if(!Check(FPlatformTime::Seconds()<Deadline,TEXT("Music review exceeded 90 second wall watchdog"))){Aborted=true;return false;}
  Mixer->Update(true);auto Published=MakeShared<std::atomic<bool>,ESPMode::ThreadSafe>(false);FAudioThread::RunCommandOnAudioThread([Published]{Published->store(true,std::memory_order_release);});FAudioThread::ProcessAllCommands();
  const double PublishDeadline=FMath::Min(Deadline,FPlatformTime::Seconds()+2.);
  while(!Published->load(std::memory_order_acquire)){if(!Check(FPlatformTime::Seconds()<PublishDeadline,TEXT("Audio command publication exceeded two seconds"))){Aborted=true;return false;}FPlatformProcess::SleepNoStats(.001f);}
  Renderer->RenderAudio(Seconds);return true;
 };
 const auto Advance=[&](double Time){const int32 Steps=FMath::CeilToInt(Time*30);for(int32 I=0;I<Steps;++I){if(!Pump(Time/Steps)){return false;}}return true;};
 auto* Travel=Instance->GetSubsystem<UNativeWadTravelState>();if(!Check(Travel!=nullptr,TEXT("Actual travel subsystem unavailable"))){return Finish();}
 const auto* MusicProperty=FindFProperty<FObjectProperty>(UNativeWadTravelState::StaticClass(),TEXT("BackgroundMusic"));
 if(!Check(MusicProperty!=nullptr,TEXT("Actual runtime music component metadata unavailable"))){return Finish();}
 const auto Voice=[&](){return Cast<UAudioComponent>(MusicProperty->GetObjectPropertyValue_InContainer(Travel));};
 ON_SCOPE_EXIT{if(auto* Audio=Voice()){Audio->Stop();}Pump(.2);};
 TMap<FName,TObjectPtr<USoundWave>> Tracks;
 for(const TCHAR* Name:{TEXT("TITLE"),TEXT("MUSIC1"),TEXT("MUSIC2"),TEXT("MUSIC3"),TEXT("MUSIC4"),TEXT("MUSIC5"),TEXT("MUSIC6"),TEXT("L1")})
 {
  auto* Track=LoadObject<USoundWave>(nullptr,*FString::Printf(TEXT("/Game/WadInterface/Music/%s.%s"),Name,Name));
  if(!Check(Track&&Track->bLooping&&Track->GetSoundAssetCompressionType()==ESoundAssetCompressionType::PCM,FString::Printf(TEXT("Actual saved PCM looping track unavailable: %s"),Name))){return Finish();}Tracks.Add(Name,Track);
 }
 const auto* Catalog=UNativeWadHudData::LoadCatalog();if(!Check(Catalog&&!Catalog->MusicByMap.FindRef(FName(TEXT("WadTown"))).ToSoftObjectPath().IsValid(),TEXT("Fixture expects source default fresh-Town TITLE; explicit artist Town override is preserved and must be reviewed separately"))){return Finish();}
 const FString Prefix=FString::Printf(TEXT("WadMusicFixture_%s_"),*FGuid::NewGuid().ToString(EGuidFormats::Digits));World->StreamingLevelsPrefix=Prefix;
 const auto Select=[&](const TCHAR* Map,const TCHAR* Expected)
 {
  auto* Package=World->GetOutermost();if(!Check(Package&&Package!=GetTransientPackage(),TEXT("Unsafe isolated world package"))){return false;}
  if(!Check(Package->Rename(*(TEXT("/Game/Maps/")+Prefix+Map),nullptr,REN_DontCreateRedirectors|REN_NonTransactional),TEXT("Private world cue-name fixture could not rename"))){return false;}
  Travel->UpdateBackgroundMusic(*World);Advance(.4);
  return Check(Travel->IsBackgroundMusicPlaying()&&Travel->BackgroundMusicName()==FName(Expected)&&Voice()&&Voice()->Sound==Tracks.FindRef(Expected),FString::Printf(TEXT("Actual playing source cue mismatch for %s -> %s"),Map,Expected));
 };
 const auto Capture=[&](const FString& Name,double Time)
 {
  Mixer->StartRecording(nullptr,float(Time));Pump(0.0);Advance(Time);float Channels=0,Rate=0;auto& PCM=Mixer->StopRecording(nullptr,Channels,Rate);
  double Energy=0,Peak=0;int32 Rails=0;TArray<int16> I16;I16.Reserve(PCM.Num());for(float V:PCM){Energy+=double(V)*V;Peak=FMath::Max(Peak,double(FMath::Abs(V)));Rails+=FMath::Abs(V)>=1.f;I16.Add(int16(FMath::Clamp(FMath::RoundToInt(V*32767),-32768,32767)));}
  const double Rms=PCM.IsEmpty()?0:FMath::Sqrt(Energy/PCM.Num());const FString WAVPath=FPaths::GetPath(ReportPath)/(Name+TEXT(".wav"));TArray<uint8> WAV;
  if(Channels==2&&Rate>0&&!I16.IsEmpty()){SerializeWaveFile(WAV,reinterpret_cast<const uint8*>(I16.GetData()),I16.Num()*2,2,int32(Rate));}
  const bool Saved=!WAV.IsEmpty()&&FFileHelper::SaveArrayToFile(WAV,*WAVPath);
  Check(Saved&&Rms>1.e-5&&PCM.Num()>Rate*.1*2,TEXT("Actual PCM mixer output missing/silent: ")+Name);
  auto Row=MakeShared<FJsonObject>();Row->SetStringField(TEXT("case"),Name);Row->SetStringField(TEXT("playing_track"),Travel->BackgroundMusicName().ToString());Row->SetNumberField(TEXT("rms"),Rms);Row->SetNumberField(TEXT("peak"),Peak);Row->SetNumberField(TEXT("rail_samples"),Rails);Row->SetNumberField(TEXT("recorded_samples"),PCM.Num());Row->SetNumberField(TEXT("rate"),Rate);Row->SetStringField(TEXT("wav"),WAVPath);Row->SetBoolField(TEXT("wav_saved"),Saved);Row->SetBoolField(TEXT("component_playing"),Travel->IsBackgroundMusicPlaying());Cases.Add(MakeShared<FJsonValueObject>(Row));return Row;
 };
 if(!Select(TEXT("WadTown"),TEXT("TITLE"))){return Finish();}Capture(TEXT("fresh_town_TITLE"),.7);
 const TCHAR* Maps[]={TEXT("L153"),TEXT("L30"),TEXT("L301"),TEXT("L10"),TEXT("L12"),TEXT("L22"),TEXT("L61")};
 const TCHAR* Names[]={TEXT("MUSIC1"),TEXT("MUSIC2"),TEXT("MUSIC3"),TEXT("MUSIC4"),TEXT("MUSIC5"),TEXT("MUSIC6"),TEXT("L1")};
 TArray<TSharedPtr<FJsonValue>> Bindings;
 for(int32 I=0;I<7;++I)
 {
  const FSoftObjectPath Actual=Catalog->MusicByMap.FindRef(FName(Maps[I])).ToSoftObjectPath();
  const FString Expected=FString::Printf(TEXT("/Game/WadInterface/Music/%s.%s"),Names[I],Names[I]);
  auto Row=MakeShared<FJsonObject>();Row->SetStringField(TEXT("map"),Maps[I]);Row->SetStringField(TEXT("catalog_music_path"),Actual.ToString());Row->SetStringField(TEXT("expected_source_path"),Expected);Bindings.Add(MakeShared<FJsonValueObject>(Row));
  Check(Actual.ToString()==Expected,FString::Printf(TEXT("Actual catalog key %s must match original .I cue %s; fixture will not alter overrides"),Maps[I],Names[I]));
 }
 Report->SetArrayField(TEXT("source_cue_bindings"),Bindings);if(!OK){return Finish();}

 for(int32 I=0;I<7&&!Aborted;++I)
 {
  if(!Select(Maps[I],Names[I])){break;}auto Row=Capture(FString::Printf(TEXT("map_%s_%s"),Maps[I],Names[I]),.7);auto* Before=Voice();
  if(!Select(TEXT("WadTown"),Names[I])){break;}Check(Voice()==Before,TEXT("Returning Town restarted/replaced adventure music"));Row->SetBoolField(TEXT("town_retained_same_component"),Voice()==Before);Capture(FString::Printf(TEXT("town_retained_%s"),Names[I]),.35);
  if(I==6)
  {
   // The normal L1 component began at zero and has already played1.85 seconds.
   const double Duration=Tracks.FindRef(TEXT("L1"))->Duration;
   Check(Duration>1&&Duration<300,TEXT("Bounded actual L1 duration invalid"));
   if(!Aborted&&Duration>1&&Duration<300){Advance(Duration+0.25);auto Loop=Capture(TEXT("L1_after_full_loop"),.8);Check(Voice()==Before&&Travel->IsBackgroundMusicPlaying(),TEXT("Actual L1 component did not continue through its first full loop"));Loop->SetNumberField(TEXT("source_duration_seconds"),Duration);Loop->SetBoolField(TEXT("same_component_after_full_loop"),Voice()==Before);}
  }
 }
 Report->SetBoolField(TEXT("platform_initialized"),Mixer->GetAudioMixerPlatform()->IsInitialized());Report->SetStringField(TEXT("platform"),Mixer->GetAudioMixerPlatform()->GetPlatformApi());Report->SetBoolField(TEXT("watchdog_aborted"),Aborted);Report->SetNumberField(TEXT("source_asset_count"),Tracks.Num());Report->SetNumberField(TEXT("streamable_delegate_delay_fixture"),Delay->GetInt());return Finish();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalObjectiveMusicTransport,"AAOriginalObjective.MusicTransport",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalObjectiveMusicTransport::RunTest(const FString&)
{
 const FString Path=FPaths::ProjectSavedDir()/TEXT("NativeMusicTransport/Report.json");FOutputDeviceNull Output;
 const bool Passed=ReviewNativeWadMusicTransport(Path,Output);
 if(!Passed)
 {
  FString Text;TSharedPtr<FJsonObject> Report;
  if(FFileHelper::LoadFileToString(Text,*Path)&&FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text),Report)&&Report)
  {const TArray<TSharedPtr<FJsonValue>>* Errors=nullptr;if(Report->TryGetArrayField(TEXT("errors"),Errors)){for(const auto& Error:*Errors){AddError(Error->AsString());}}}
  AddError(TEXT("Actual silent music transport proof failed: ")+Path);
 }
 return Passed;
}
#endif
