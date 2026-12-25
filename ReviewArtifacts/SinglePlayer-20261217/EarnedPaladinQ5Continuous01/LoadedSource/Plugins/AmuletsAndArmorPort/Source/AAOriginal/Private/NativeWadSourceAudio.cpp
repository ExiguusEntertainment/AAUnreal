#include "NativeWadSourceAudio.h"
#include "NativeWadLevel.h"
#include "Components/AudioComponent.h"
#include "GameFramework/Pawn.h"
#include "Sound/SoundWaveProcedural.h"
#include <atomic>
namespace NativeWadSourceAudio
{
 namespace
 {
  constexpr uint16 SourceAngleTable[]={
#include "NativeWadSourceAudioAngles.inl"
  };
  struct FVoice
  {
   TArray<int16> PCM;int32 Cursor=0;bool bLoop=false;
   std::atomic<uint16> PanValue{32768};
  };
  TMap<TWeakObjectPtr<USoundWaveProcedural>,TSharedPtr<FVoice,ESPMode::ThreadSafe>> PrivateStereoVoices;
  TArray<TWeakObjectPtr<UAudioComponent>> TrackedSourceChannels;
 }
 uint16 Pan(FIntPoint Source,FIntPoint Listener,uint16 SourceYaw)
 {
  int32 DX=int16(Source.X-Listener.X),DY=int16(Source.Y-Listener.Y);
  // 3D_TRIG.C MathArcTangent(dx,dy), including signed halving and exact authored table.
  while(DX>127||DX< -127||DY>127||DY< -127){DX>>=1;DY>>=1;}
  const uint16 Angle=uint16(SourceAngleTable[(DX+128)*256+DY+128]-0x4000-SourceYaw);
  const uint16 Folded=(Angle&0x8000)?uint16(1+(0xffff-Angle)):Angle;
  return uint16(Folded<<1); // Retain source uint16 edge wrap, rather than a sinusoidal pan.
 }
 FIntPoint StereoSample(int16 Mono,uint16 PanValue)
 {
  // SOUND.C IMixer signed integer divisions, before unchanged native options/master gain.
  return {int32(Mono)*(65535-int32(PanValue))/65536,int32(Mono)*int32(PanValue)/65536};
 }
 float Pitch(uint32 CosmeticNoise,bool bLoop)
 {return bLoop?1.f:float(11000+int32(CosmeticNoise&1023)-500)/11000.f;}
 USoundWaveProcedural* Make(const FWadSoundSample& Sample,bool bLoop,uint16 InitialPan)
 {
  if(Sample.UnsignedSamples.IsEmpty()){return nullptr;}
  for(auto It=PrivateStereoVoices.CreateIterator();It;++It){if(!It.Key().IsValid()){It.RemoveCurrent();}}
  auto State=MakeShared<FVoice,ESPMode::ThreadSafe>();State->bLoop=bLoop;State->PanValue.store(InitialPan);
  State->PCM.Reserve(Sample.UnsignedSamples.Num());for(uint8 Byte:Sample.UnsignedSamples){State->PCM.Add(int16((int32(Byte)-128)*256));}
  auto* Wave=NewObject<USoundWaveProcedural>();Wave->SetSampleRate(11000);Wave->NumChannels=2;Wave->bLooping=bLoop;
  Wave->Duration=bLoop?INDEFINITELY_LOOPING_DURATION:float(State->PCM.Num())/11000.f;
  Wave->VirtualizationMode=EVirtualizationMode::PlayWhenSilent;
  // Callback reads only owned immutable PCM, cursor and atomic pan. No actor/world/controller or gameplay RNG access.
  Wave->OnSoundWaveProceduralUnderflow.BindLambda([State](USoundWaveProcedural* Sound,int32 SamplesRequested)
  {
   const int32 Frames=FMath::DivideAndRoundUp(FMath::Max(0,SamplesRequested),2);TArray<int16> Stereo;Stereo.Reserve(Frames*2);
   for(int32 I=0;I<Frames;++I)
   {
    if(State->Cursor>=State->PCM.Num()){if(!State->bLoop){break;}State->Cursor=0;}
    const auto Pair=StereoSample(State->PCM[State->Cursor++],State->PanValue.load(std::memory_order_relaxed));Stereo.Add(int16(Pair.X));Stereo.Add(int16(Pair.Y));
   }
   if(!Stereo.IsEmpty()){Sound->QueueAudio(reinterpret_cast<const uint8*>(Stereo.GetData()),Stereo.Num()*sizeof(int16));}
  });
  PrivateStereoVoices.Add(Wave,State);return Wave;
 }
 uint16 ForListener(FIntPoint Source,const FTransform& Level,const APawn& Listener)
 {
  const FVector Local=Level.InverseTransformPosition(Listener.GetActorLocation());
  const FRotator Root=Level.InverseTransformRotation(Listener.GetActorQuat()).Rotator();
  const uint16 Yaw=uint16(FMath::RoundToInt(Root.Yaw*65536./360.));
  return Pan(Source,{int16(FMath::FloorToInt(Local.X)),int16(FMath::FloorToInt(Local.Y))},Yaw);
 }
 void Update(UAudioComponent* Audio,FIntPoint Source,const FTransform& Level,const APawn& Listener)
 {
  if(!Audio){return;}auto* Wave=Cast<USoundWaveProcedural>(Audio->Sound);const auto* State=PrivateStereoVoices.Find(Wave);if(!State){return;}
  (*State)->PanValue.store(ForListener(Source,Level,Listener),std::memory_order_relaxed);
 }
 bool AdmitTrackedVoice(UAudioComponent* Audio)
 {
  if(!IsValid(Audio)){return false;}
  TrackedSourceChannels.RemoveAll([](const auto& Voice){return !Voice.IsValid()||!Voice->IsPlaying();});
  for(const auto& Voice:TrackedSourceChannels){if(Voice.Get()==Audio){return true;}}
  int32 Count=0;for(const auto& Voice:TrackedSourceChannels){if(Voice->GetWorld()==Audio->GetWorld()){++Count;}}
  if(Count>=32){Audio->Stop();return false;}TrackedSourceChannels.Add(Audio);return true;
 }
}
