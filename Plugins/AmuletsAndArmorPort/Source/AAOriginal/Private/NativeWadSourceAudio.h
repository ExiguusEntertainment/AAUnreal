#pragma once
#include "CoreMinimal.h"
class UAudioComponent;class USoundWaveProcedural;class APawn;struct FWadSoundSample;
namespace NativeWadSourceAudio
{
 AAORIGINAL_API uint16 Pan(FIntPoint Source,FIntPoint Listener,uint16 SourceYaw);
 AAORIGINAL_API FIntPoint StereoSample(int16 Mono,uint16 PanValue);
 AAORIGINAL_API float Pitch(uint32 CosmeticNoise,bool bLoop);
 // Each local voice owns its own atomic pan and PCM lifetime. No shared actor motion.
 AAORIGINAL_API USoundWaveProcedural* Make(const FWadSoundSample& Sample,bool bLoop,uint16 InitialPan);
 AAORIGINAL_API uint16 ForListener(FIntPoint Source,const FTransform& Level,const APawn& Listener);
 AAORIGINAL_API void Update(UAudioComponent* Audio,FIntPoint Source,const FTransform& Level,const APawn& Listener);
 // SOUND.C IAllocateBuffer refuses a new voice when all32 are allocated, never steals.
 // Options integration covers tracked native Effects voices, per World/device owner.
 AAORIGINAL_API bool AdmitTrackedVoice(UAudioComponent* Audio);
}
