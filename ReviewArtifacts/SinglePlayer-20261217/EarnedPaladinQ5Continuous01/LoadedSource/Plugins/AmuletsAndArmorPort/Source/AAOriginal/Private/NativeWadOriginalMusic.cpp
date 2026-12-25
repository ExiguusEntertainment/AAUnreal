#include "NativeWadOriginalMusic.h"
#if WITH_EDITOR
#include "Sound/SoundWave.h"
#include "Audio.h"
#include "Misc/FileHelper.h"
#include "Misc/OutputDevice.h"
#include "Memory/SharedBuffer.h"
#include "Misc/Paths.h"
#include "Misc/SecureHash.h"
#include "HAL/FileManager.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"
namespace
{
 FString MusicHash(TConstArrayView<uint8> Bytes)
 {FSHAHash Hash;FSHA1::HashBuffer(Bytes.GetData(),Bytes.Num(),Hash.Hash);return Hash.ToString();}
}
bool VerifyNativeOriginalMusicPCM(const FString& AssetPath,const FString& SourcePCM,
 const FString& ReportPath,FOutputDevice& Output)
{
 auto R=MakeShared<FJsonObject>();FString Error;TArray<uint8> Original;
 auto* Wave=LoadObject<USoundWave>(nullptr,*AssetPath,nullptr,LOAD_NoWarn|LOAD_Quiet);
 R->SetStringField(TEXT("asset"),AssetPath);R->SetStringField(TEXT("original_pcm"),SourcePCM);
 if(!Wave||!SourcePCM.EndsWith(TEXT(".MUS"),ESearchCase::IgnoreCase)||!FFileHelper::LoadFileToArray(Original,*SourcePCM)
  ||Original.IsEmpty()||Original.Num()>64*1024*1024||Original.Num()%2)
 {Error=TEXT("Bounded original PCM or in-memory imported SoundWave unavailable");}
 if(Error.IsEmpty())
 {
  // EPayloadFlags::None is important: ReturnCopyWithTransformationData calls
  // CreateCueAndSampleChunks and a float/int16 roundtrip even with no cues.
  const FSharedBuffer Buffer=Wave->RawData.GetPayload(USoundWave::FEditorAudioBulkData::EPayloadFlags::None).Get();
  if(Buffer.IsNull()||Buffer.GetSize()>MAX_int32){Error=TEXT("Stored original WAV payload unavailable");}
  else
  {
   const auto Bytes=MakeArrayView(static_cast<const uint8*>(Buffer.GetData()),int32(Buffer.GetSize()));
   FWaveModInfo Info;FString ParseError;
   if(!Info.ReadWaveInfo(Bytes.GetData(),Bytes.Num(),&ParseError)||!Info.pFormatTag||*Info.pFormatTag!=FWaveModInfo::WAVE_INFO_FORMAT_PCM
    ||*Info.pChannels!=1||*Info.pBitsPerSample!=16||*Info.pSamplesPerSec!=22050||Info.SampleDataSize!=uint32(Original.Num()))
   {Error=TEXT("Stored source WAV format/frame count differs from signed16 mono22050 original: ")+ParseError;}
   else
   {
    const auto PCM=MakeArrayView(Info.SampleDataStart,int32(Info.SampleDataSize));
    const bool Exact=FMemory::Memcmp(PCM.GetData(),Original.GetData(),Original.Num())==0;
    R->SetStringField(TEXT("original_pcm_sha1"),MusicHash(Original));R->SetStringField(TEXT("stored_wav_sha1"),MusicHash(Bytes));
    R->SetStringField(TEXT("stored_pcm_sha1"),MusicHash(PCM));R->SetBoolField(TEXT("stored_pcm_byte_exact"),Exact);
    R->SetNumberField(TEXT("channels"),1);R->SetNumberField(TEXT("rate"),22050);R->SetNumberField(TEXT("frames"),Original.Num()/2);
    R->SetNumberField(TEXT("duration_seconds"),Original.Num()/(2.*22050));
    if(!Exact){Error=TEXT("Actual stored source PCM differs byte-for-byte from supplied original");}
    TArray<uint8> Imported;uint32 Rate=0;uint16 Channels=0;
    const bool ImportedOK=Wave->GetImportedSoundWaveData(Imported,Rate,Channels)&&Rate==22050&&Channels==1&&Imported==Original;
    R->SetBoolField(TEXT("get_imported_data_byte_exact"),ImportedOK);R->SetStringField(TEXT("get_imported_pcm_sha1"),MusicHash(Imported));
    if(!ImportedOK&&Error.IsEmpty()){Error=TEXT("Public GetImportedSoundWaveData differs from supplied original PCM");}
   }
  }
 }
 R->SetStringField(TEXT("proof_path"),TEXT("Stored RawData default payload plus independent public GetImportedSoundWaveData; NOT the transformation/cue exporter. No sample tolerance, normalization, synthesis or asset mutation."));
 R->SetBoolField(TEXT("passed"),Error.IsEmpty());R->SetStringField(TEXT("error"),Error);
 FString Text;const bool Written=FJsonSerializer::Serialize(R,TJsonWriterFactory<>::Create(&Text))
  &&IFileManager::Get().MakeDirectory(*FPaths::GetPath(ReportPath),true)&&FFileHelper::SaveStringToFile(Text,*ReportPath);
 Output.Logf(TEXT("Original music PCM verification %s: %s (%s)"),Error.IsEmpty()?TEXT("passed"):TEXT("failed"),*AssetPath,*Error);
 return Error.IsEmpty()&&Written;
}
bool VerifyNativeRenderedMusicPCM(const FString& AssetPath,const FString& SourceWAV,
 const FString& ReportPath,FOutputDevice& Output)
{
 auto R=MakeShared<FJsonObject>();FString Error;TArray<uint8> Original;
 auto* Wave=LoadObject<USoundWave>(nullptr,*AssetPath,nullptr,LOAD_NoWarn|LOAD_Quiet);
 R->SetStringField(TEXT("asset"),AssetPath);R->SetStringField(TEXT("source_wave"),SourceWAV);
 R->SetStringField(TEXT("source_kind"),TEXT("Supplied source-bank native OPL reinterpretation, not original SOS/device bit-parity"));
 TArray<uint8> SourceBytes;FWaveModInfo SourceInfo;FString SourceError;
 if(!Wave||!SourceWAV.EndsWith(TEXT(".wav"),ESearchCase::IgnoreCase)||!FFileHelper::LoadFileToArray(SourceBytes,*SourceWAV)
  ||SourceBytes.IsEmpty()||SourceBytes.Num()>64*1024*1024||!SourceInfo.ReadWaveInfo(SourceBytes.GetData(),SourceBytes.Num(),&SourceError)
  ||!SourceInfo.pFormatTag||*SourceInfo.pFormatTag!=FWaveModInfo::WAVE_INFO_FORMAT_PCM
  ||!SourceInfo.pChannels||*SourceInfo.pChannels!=2||!SourceInfo.pBitsPerSample||*SourceInfo.pBitsPerSample!=16
  ||!SourceInfo.pSamplesPerSec||*SourceInfo.pSamplesPerSec!=44100||SourceInfo.SampleDataSize==0||SourceInfo.SampleDataSize%4)
 {Error=TEXT("Bounded rendered source WAV must be stereo signed16 PCM44100: ")+SourceError;}
 else{Original.Append(SourceInfo.SampleDataStart,int32(SourceInfo.SampleDataSize));R->SetStringField(TEXT("source_wav_sha1"),MusicHash(SourceBytes));}
 if(Error.IsEmpty())
 {
  // EPayloadFlags::None is important: ReturnCopyWithTransformationData calls
  // CreateCueAndSampleChunks and a float/int16 roundtrip even with no cues.
  const FSharedBuffer Buffer=Wave->RawData.GetPayload(USoundWave::FEditorAudioBulkData::EPayloadFlags::None).Get();
  if(Buffer.IsNull()||Buffer.GetSize()>MAX_int32){Error=TEXT("Stored original WAV payload unavailable");}
  else
  {
   const auto Bytes=MakeArrayView(static_cast<const uint8*>(Buffer.GetData()),int32(Buffer.GetSize()));
   FWaveModInfo Info;FString ParseError;
   if(!Info.ReadWaveInfo(Bytes.GetData(),Bytes.Num(),&ParseError)||!Info.pFormatTag||*Info.pFormatTag!=FWaveModInfo::WAVE_INFO_FORMAT_PCM
    ||*Info.pChannels!=2||*Info.pBitsPerSample!=16||*Info.pSamplesPerSec!=44100||Info.SampleDataSize!=uint32(Original.Num()))
   {Error=TEXT("Stored source WAV format/frame count differs from signed16 stereo44100 candidate: ")+ParseError;}
   else
   {
    const auto PCM=MakeArrayView(Info.SampleDataStart,int32(Info.SampleDataSize));
    const bool Exact=FMemory::Memcmp(PCM.GetData(),Original.GetData(),Original.Num())==0;
    R->SetStringField(TEXT("original_pcm_sha1"),MusicHash(Original));R->SetStringField(TEXT("stored_wav_sha1"),MusicHash(Bytes));
    R->SetStringField(TEXT("stored_pcm_sha1"),MusicHash(PCM));R->SetBoolField(TEXT("stored_pcm_byte_exact"),Exact);
    R->SetNumberField(TEXT("channels"),2);R->SetNumberField(TEXT("rate"),44100);R->SetNumberField(TEXT("frames"),Original.Num()/4);
    R->SetNumberField(TEXT("duration_seconds"),Original.Num()/(4.*44100));
    if(!Exact){Error=TEXT("Actual stored source PCM differs byte-for-byte from accepted rendered candidate");}
    TArray<uint8> Imported;uint32 Rate=0;uint16 Channels=0;
    const bool ImportedOK=Wave->GetImportedSoundWaveData(Imported,Rate,Channels)&&Rate==44100&&Channels==2&&Imported==Original;
    R->SetBoolField(TEXT("get_imported_data_byte_exact"),ImportedOK);R->SetStringField(TEXT("get_imported_pcm_sha1"),MusicHash(Imported));
    if(!ImportedOK&&Error.IsEmpty()){Error=TEXT("Public GetImportedSoundWaveData differs from accepted rendered candidate PCM");}
   }
  }
 }
 R->SetStringField(TEXT("proof_path"),TEXT("Stored RawData default payload plus independent public GetImportedSoundWaveData; NOT the transformation/cue exporter. No sample tolerance, normalization or asset mutation. Verifies a separately accepted native OPL render; no original runtime PCM claim."));
 R->SetBoolField(TEXT("passed"),Error.IsEmpty());R->SetStringField(TEXT("error"),Error);
 FString Text;const bool Written=FJsonSerializer::Serialize(R,TJsonWriterFactory<>::Create(&Text))
  &&IFileManager::Get().MakeDirectory(*FPaths::GetPath(ReportPath),true)&&FFileHelper::SaveStringToFile(Text,*ReportPath);
 Output.Logf(TEXT("Rendered music PCM verification %s: %s (%s)"),Error.IsEmpty()?TEXT("passed"):TEXT("failed"),*AssetPath,*Error);
 return Error.IsEmpty()&&Written;
}
#endif
