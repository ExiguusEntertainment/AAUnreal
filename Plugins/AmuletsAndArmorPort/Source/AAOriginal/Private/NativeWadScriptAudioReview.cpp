#include "NativeWadScriptAudioReview.h"
#include "NativeWadLevel.h"
#include "NativeWadPlayer.h"
#include "NativeWadOptions.h"
#include "NativeWadHudData.h"
#include "Components/AudioComponent.h"
#include "Containers/Ticker.h"
#include "Dom/JsonObject.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Misc/App.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/SecureHash.h"
#include "HAL/FileManager.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "UObject/UnrealType.h"
#include "UObject/UObjectIterator.h"

namespace NativeWadScriptAudioReview
{
    struct FReview
    {
        TWeakObjectPtr<UWorld> World;
        TWeakObjectPtr<ANativeWadPlayer> Player;
        TWeakObjectPtr<ANativeWadLevel> Fixture;
        TWeakObjectPtr<ANativeWadPlayer> SecondVoicePlayer;
        FTransform OriginalTransform;
        bool bMovementTick=true;
        NativeWadOptions::FAudioPreferences Preferences;
        float OriginalMaster=1.0f;
        FString Output;
        double Started=0,PhaseAt=0,VoiceStarted=0,SampleSeconds=0;
        int32 Stage=0;
        FVector Anchor=FVector(100000,100000,50000);
        TArray<TSharedPtr<FJsonValue>> Observations;

        bool Finish(const TCHAR* Error=nullptr)
        {
            if(auto* P=Player.Get())
            {
                P->SetActorTransform(OriginalTransform,false,nullptr,ETeleportType::TeleportPhysics);
                P->GetCharacterMovement()->SetComponentTickEnabled(bMovementTick);
            }
            if(auto* L=Fixture.Get()){L->Destroy();}Fixture.Reset();
            if(auto* Other=SecondVoicePlayer.Get()){Other->Destroy();}
            NativeWadOptions::SetAudioPreferences(Preferences);
            FApp::SetVolumeMultiplier(OriginalMaster);
            auto Root=MakeShared<FJsonObject>();Root->SetBoolField(TEXT("passed"),Error==nullptr);
            Root->SetStringField(TEXT("scope"),TEXT("Controlled remote listener fixture; saved L30 activity15 AreaSound/PCM, no campaign claim, no grants or content writes."));
            Root->SetStringField(TEXT("error"),Error?Error:TEXT(""));Root->SetArrayField(TEXT("observations"),Observations);
            FString Text;FJsonSerializer::Serialize(Root,TJsonWriterFactory<>::Create(&Text));
            const FString Path=FPaths::ChangeExtension(Output,TEXT("json"));IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path),true);
            const bool Saved=FFileHelper::SaveStringToFile(Text,*Path);
            if(Error||!Saved){UE_LOG(LogTemp,Error,TEXT("Script area audio review failed: %s"),Error?Error:TEXT("could not write proof"));}
            else{UE_LOG(LogTemp,Display,TEXT("Verified actual muted AreaSound source gains255/127/10, height independence, live options, natural completion and level shutdown: %s"),*Path);}
            UE_LOG(LogTemp,Display,TEXT("Native WAD port review finished"));return false;
        }

        bool Observe(int32 Expected,float Gain,bool bPlaying=true)
        {
            auto* L=Fixture.Get();if(!L){return false;}TSharedPtr<FJsonObject> Data;
            const FString Text=L->DescribeWadScriptAreaAudio();
            if(!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text),Data)||!Data){return false;}
            const auto& Voices=Data->GetArrayField(TEXT("voices"));
            if(!bPlaying){return Voices.IsEmpty();}
            if(Voices.Num()!=1){return false;}const auto Voice=Voices[0]->AsObject();
            if(!Voice||!Voice->GetBoolField(TEXT("playing"))||Voice->GetBoolField(TEXT("engine_attenuation"))
                ||int32(Voice->GetNumberField(TEXT("source_volume")))!=Expected
                ||!FMath::IsNearlyEqual(float(Voice->GetNumberField(TEXT("effective_gain"))),Gain,0.00001f)){return false;}
            auto Entry=MakeShared<FJsonObject>();Entry->SetNumberField(TEXT("stage"),Stage);
            Entry->SetObjectField(TEXT("actual_voice"),Voice);Entry->SetNumberField(TEXT("master_gain"),FApp::GetVolumeMultiplier());
            Observations.Add(MakeShared<FJsonValueObject>(Entry));return true;
        }

        bool Tick()
        {
            auto* W=World.Get();auto* P=Player.Get();auto* L=Fixture.Get();
            if(!W||!P||!L){return Finish(TEXT("controlled world/player/voice owner disappeared"));}
            const double Now=W->GetTimeSeconds();if(FPlatformTime::Seconds()-Started>15){return Finish(TEXT("bounded audio fixture timed out"));}
            if(Now-PhaseAt<0.08){return true;}
            const float Full=255/255.0f,Half=127/255.0f,Far=10/255.0f;
            switch(Stage)
            {
            case 0:
                if(!Observe(255,Full)){return Finish(TEXT("center gain or active real mixer voice incorrect"));}
                P->SetActorLocation(Anchor+FVector(250,0,0),false,nullptr,ETeleportType::TeleportPhysics);break;
            case 1:
                if(!Observe(127,Half)){return Finish(TEXT("horizontal half-radius gain incorrect"));}
                P->SetActorLocation(Anchor+FVector(250,0,8000),false,nullptr,ETeleportType::TeleportPhysics);break;
            case 2:
                if(!Observe(127,Half)){return Finish(TEXT("height incorrectly attenuated source gain"));}
                P->SetActorLocation(Anchor+FVector(500,0,0),false,nullptr,ETeleportType::TeleportPhysics);break;
            case 3:
                if(!Observe(10,Far)){return Finish(TEXT("distant one-shot did not retain original minimum10"));}
                {auto Muted=Preferences;Muted.bEffects=false;NativeWadOptions::SetAudioPreferences(Muted);}break;
            case 4:
                if(!Observe(10,0)){return Finish(TEXT("options mute discarded voice or failed live gain"));}
                {auto Audible=Preferences;Audible.bEffects=true;Audible.EffectsVolume=0.5f;NativeWadOptions::SetAudioPreferences(Audible);}break;
            case 5:
                if(!Observe(10,Far*0.5f)){return Finish(TEXT("live options did not recombine with authored area gain"));}break;
            case 6:
                if(W->GetTimeSeconds()-VoiceStarted<SampleSeconds+0.15){return true;}
                if(!Observe(0,0,false)){return Finish(TEXT("nonlooping sample did not stop after actual playback duration"));}
                P->SetActorLocation(Anchor,false,nullptr,ETeleportType::TeleportPhysics);
                {auto Audible=Preferences;Audible.bEffects=true;Audible.EffectsVolume=1;NativeWadOptions::SetAudioPreferences(Audible);}
                if(!L->RunWadActivity(15,P)){return Finish(TEXT("second ordinary interpreter dispatch failed"));}break;
            case 7:
                if(!Observe(255,Full)){return Finish(TEXT("second real voice did not start"));}
                {
                    TWeakObjectPtr<UAudioComponent> Actual;
                    for(TObjectIterator<UAudioComponent> Audio;Audio;++Audio)
                    {if(Audio->GetWorld()==W&&Audio->IsPlaying()&&Audio->GetComponentLocation().Equals(Anchor,0.01)){Actual=*Audio;break;}}
                    if(!Actual.IsValid()){return Finish(TEXT("could not observe actual area audio component before shutdown"));}
                    L->EndPlay(EEndPlayReason::LevelTransition);
                    if(Actual.IsValid()&&Actual->IsPlaying()){return Finish(TEXT("EndPlay cleared records without stopping actual audio component"));}
                }
                if(!Observe(0,0,false)){return Finish(TEXT("level transition retained script voice"));}
                break;
            case 8:
                {
                    const auto* Catalog=UNativeWadHudData::LoadCatalog();
                    if(!Catalog||!Catalog->SpellFeedbackSounds.Contains(9020)||!Catalog->SpellFeedbackSounds.Contains(9010)||!Catalog->SpellFeedbackSounds.Contains(2000))
                    {return Finish(TEXT("original jump/hurt/Leap voice PCM is absent"));}
                    auto Muted=Preferences;Muted.bEffects=false;NativeWadOptions::SetAudioPreferences(Muted);
                    if(!P->MakeWadVoiceSound(9020)||P->MakeWadVoiceSound(9010)||P->MakeWadVoiceSound(2000))
                    {return Finish(TEXT("same-player jump/hurt/Leap arbitration did not preserve the active voice"));}
                    auto* Other=W->SpawnActor<ANativeWadPlayer>(Anchor+FVector(1000,0,0),FRotator::ZeroRotator);SecondVoicePlayer=Other;
                    if(!Other){return Finish(TEXT("could not create independent controlled voice owner"));}
                    Other->SetActorTickEnabled(false);Other->GetCharacterMovement()->SetComponentTickEnabled(false);
                    if(!Other->MakeWadVoiceSound(9010)){return Finish(TEXT("another player's voice was incorrectly blocked by the first player's channel"));}
                    SampleSeconds=FMath::Max(Catalog->SpellFeedbackSounds.FindChecked(9020).UnsignedSamples.Num(),Catalog->SpellFeedbackSounds.FindChecked(9010).UnsignedSamples.Num())/11000.0;
                    VoiceStarted=W->GetTimeSeconds();auto Entry=MakeShared<FJsonObject>();
                    Entry->SetStringField(TEXT("voice_gate"),TEXT("jump9020 started; same-owner hurt9010/Leap2000 refused; independent owner hurt9010 started"));
                    Entry->SetNumberField(TEXT("effective_voice_gain"),NativeWadOptions::EffectiveVolume(NativeWadOptions::EAudioChannel::Effects,1));
                    Observations.Add(MakeShared<FJsonValueObject>(Entry));
                }
                break;
            case 9:
                if(Now-VoiceStarted<SampleSeconds+0.15){return true;}
                if(!P->MakeWadVoiceSound(2000)){return Finish(TEXT("natural completion did not release the player's voice channel for Leap"));}
                SampleSeconds=UNativeWadHudData::LoadCatalog()->SpellFeedbackSounds.FindChecked(2000).UnsignedSamples.Num()/11000.0;VoiceStarted=Now;
                {auto Entry=MakeShared<FJsonObject>();Entry->SetStringField(TEXT("voice_gate"),TEXT("after natural jump/hurt completion the first owner started Leap2000"));Observations.Add(MakeShared<FJsonValueObject>(Entry));}
                break;
            case 10:
                if(Now-VoiceStarted<SampleSeconds+0.15){return true;}
                return Finish();
            }
            ++Stage;PhaseAt=Now;return true;
        }
    };
}

bool StartNativeWadScriptAudioReview(UWorld* World,const FString& Output)
{
    if(!World||!World->IsGameWorld()||!World->URL.HasOption(TEXT("WadScriptAudioReview")))
    {UE_LOG(LogTemp,Error,TEXT("Script area audio review requires explicit ?WadScriptAudioReview controlled fixture."));return false;}
    auto* P=Cast<ANativeWadPlayer>(World->GetFirstPlayerController()?World->GetFirstPlayerController()->GetPawn():nullptr);
    const TActorIterator<ANativeWadLevel> Original(World);
    const auto* A=FindFProperty<FArrayProperty>(ANativeWadLevel::StaticClass(),TEXT("ImportedActivities"));
    const auto* S=FindFProperty<FMapProperty>(ANativeWadLevel::StaticClass(),TEXT("ActivitySounds"));
    if(!P||!Original||!A||!S||!World->GetMapName().EndsWith(TEXT("L30"))||!World->GetAudioDevice())
    {UE_LOG(LogTemp,Error,TEXT("Script audio review requires L30 plus an ACTIVE audio mixer; -nosound cannot prove playback."));return false;}
    const auto& Activities=*A->ContainerPtrToValuePtr<TArray<FWadScriptActivity>>(*Original);
    const auto* Activity=Activities.FindByPredicate([](const auto& Entry){return Entry.Id==15;});
    const auto* Command=Activity?Activity->Commands.FindByPredicate([](const auto& C){return C.Operation==EWadScriptOperation::PlayAreaSound;}):nullptr;
    const auto& Samples=*S->ContainerPtrToValuePtr<TMap<int32,FWadSoundSample>>(*Original);
    const auto* Sample=Command?Samples.Find(Command->Target):nullptr;
    FString SampleHash;
    if(Sample&&!Sample->UnsignedSamples.IsEmpty())
    {
        uint8 Hash[FSHA1::DigestSize];FSHA1::HashBuffer(Sample->UnsignedSamples.GetData(),Sample->UnsignedSamples.Num(),Hash);
        SampleHash=BytesToHex(Hash,UE_ARRAY_COUNT(Hash));
    }
    // Independent shipped SOUNDS.RES snd#5003 bytes, not an invented replacement.
    if(!Command||Command->Target!=5003||Command->Position!=FIntVector(139,1433,0)||Command->Ticks!=500||Command->Value!=255
        ||!Sample||Sample->UnsignedSamples.Num()!=19770||SampleHash!=TEXT("6A626775812D5688EBC211272D6AE66A1CB23D11"))
    {
        TArray<FString> Ids;for(const auto& Entry:Activities){Ids.Add(FString::FromInt(Entry.Id));}
        UE_LOG(LogTemp,Error,TEXT("L30 saved source activity15/sample5003 differs; activities%d [%s], selected%d commands%d, samples%d, command%d target%d position%s radius%d volume%d sampleExists%d bytes%d sha1%s. No substitute fixture allowed."),
            Activities.Num(),*FString::Join(Ids,TEXT(",")),Activity!=nullptr,Activity?Activity->Commands.Num():0,Samples.Num(),Command!=nullptr,
            Command?Command->Target:INDEX_NONE,Command?*Command->Position.ToString():TEXT("absent"),Command?Command->Ticks:INDEX_NONE,
            Command?Command->Value:INDEX_NONE,Sample!=nullptr,Sample?Sample->UnsignedSamples.Num():0,*SampleHash);
        return false;
    }
    UE_LOG(LogTemp,Display,TEXT("Script audio fixture uses saved S30 activity15: sound%d position%s radius%d volume%d PCM%d bytes; %d saved activities."),
        Command->Target,*Command->Position.ToString(),Command->Ticks,Command->Value,Sample->UnsignedSamples.Num(),Activities.Num());
    auto R=MakeShared<NativeWadScriptAudioReview::FReview>();R->World=World;R->Player=P;R->Output=Output;
    R->OriginalMaster=FApp::GetVolumeMultiplier();R->Preferences=NativeWadOptions::GetAudioPreferences();
    R->OriginalTransform=P->GetActorTransform();R->bMovementTick=P->GetCharacterMovement()->IsComponentTickEnabled();
    FApp::SetVolumeMultiplier(0);auto Audible=R->Preferences;Audible.bEffects=true;Audible.EffectsVolume=1;NativeWadOptions::SetAudioPreferences(Audible);
    P->GetCharacterMovement()->SetComponentTickEnabled(false);P->SetActorLocation(R->Anchor,false,nullptr,ETeleportType::TeleportPhysics);
    auto* Fixture=World->SpawnActor<ANativeWadLevel>(R->Anchor-FVector(Command->Position),FRotator::ZeroRotator);R->Fixture=Fixture;
    if(!Fixture){R->Finish(TEXT("could not create transient source sound fixture"));return false;}
    auto& TestActivities=*A->ContainerPtrToValuePtr<TArray<FWadScriptActivity>>(Fixture);auto& TestActivity=TestActivities.AddDefaulted_GetRef();
    TestActivity.Id=15;TestActivity.Commands.Add(*Command);
    S->ContainerPtrToValuePtr<TMap<int32,FWadSoundSample>>(Fixture)->Add(Command->Target,*Sample);
    R->SampleSeconds=Sample->UnsignedSamples.Num()/11000.0;R->VoiceStarted=World->GetTimeSeconds();
    if(!Fixture->RunWadActivity(15,P)){R->Finish(TEXT("ordinary interpreter dispatch refused source fixture"));return false;}
    R->Started=FPlatformTime::Seconds();R->PhaseAt=World->GetTimeSeconds();
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([R](float){return R->Tick();}));return true;
}
