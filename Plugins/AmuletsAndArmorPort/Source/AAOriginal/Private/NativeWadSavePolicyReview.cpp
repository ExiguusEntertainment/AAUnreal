#include "NativeWadSavePolicyReview.h"
#include "NativeWadCheckpoint.h"
#include "NativeWadPlayer.h"
#include "NativeWadLevel.h"
#include "NativeWadEncounter.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Containers/Ticker.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/SecureHash.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformProcess.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"

namespace
{
constexpr const TCHAR* PolicySlot=TEXT("NativeWadSavePolicyFixture");
FString BytesDigest(TConstArrayView<uint8> Bytes){FSHAHash H;FSHA1::HashBuffer(Bytes.GetData(),Bytes.Num(),H.Hash);return H.ToString();}
struct FReview
{
    FName Context;FString Output;bool Reload=false;int32 Phase=0;double Began=FPlatformTime::Seconds();
    TArray<TPair<TWeakObjectPtr<AActor>,bool>> Frozen;TWeakObjectPtr<ANativeWadBolt> Bolt;
    TArray<uint8> Initial;TSharedRef<FJsonObject> Proof=MakeShared<FJsonObject>();
    FString Witness()const{return FPaths::ProjectSavedDir()/TEXT("SavePolicyWitness.json");}
    bool ReadDisk(TArray<uint8>& Bytes)const{return UGameplayStatics::LoadDataFromSlot(Bytes,PolicySlot,0);}
    bool Finish(const FString& Error=FString())
    {
        if(Bolt.IsValid()){Bolt->Destroy();}
        for(auto& Entry:Frozen){if(Entry.Key.IsValid()){Entry.Key->SetActorTickEnabled(Entry.Value);}}
        Proof->SetBoolField(TEXT("passed"),Error.IsEmpty());Proof->SetBoolField(TEXT("complete"),true);Proof->SetStringField(TEXT("error"),Error);
        Proof->SetStringField(TEXT("scope"),TEXT("Declared L30 fixture; native NPC/level ticks frozen during policy probes. No earned campaign progress or supplies granted. Ordinary player save and production URL reload."));
        FString Text;FJsonSerializer::Serialize(Proof,TJsonWriterFactory<>::Create(&Text));
        IFileManager::Get().MakeDirectory(*FPaths::GetPath(Output),true);
        const bool Saved=FFileHelper::SaveStringToFile(Text,*FPaths::ChangeExtension(Output,TEXT("json")));
        if(!Error.IsEmpty()||!Saved){UE_LOG(LogTemp,Error,TEXT("Save policy review failed: %s"),*Error);}
        else{UE_LOG(LogTemp,Display,TEXT("Verified save policy grounded/airborne/live-projectile/earthquake refusal, disk preservation and restart=%d."),Reload);}
        UE_LOG(LogTemp,Display,TEXT("Native WAD port review finished"));return false;
    }
    bool Unchanged()const{TArray<uint8> After;return ReadDisk(After)&&After==Initial;}
    bool Tick()
    {
        if(FPlatformTime::Seconds()-Began>60){return Finish(TEXT("Bounded policy fixture timeout"));}
        UWorld* World=nullptr;for(const auto& C:GEngine->GetWorldContexts()){if(C.ContextHandle==Context){World=C.World();break;}}
        auto* Player=World?Cast<ANativeWadPlayer>(UGameplayStatics::GetPlayerPawn(World,0)):nullptr;
        if(!Player){return true;}
        auto* Movement=Player->GetCharacterMovement();
        if(Phase==0)
        {
            if(World->GetTimeSeconds()<0.1||!Movement->IsMovingOnGround()){return true;}
            for(TActorIterator<AActor> It(World);It;++It)
            {
                if(Cast<ANativeWadLevel>(*It)||Cast<ANativeWadGuardian>(*It))
                {Frozen.Add({*It,It->IsActorTickEnabled()});It->SetActorTickEnabled(false);}
            }
            if(Reload)
            {
                FString Text;TSharedPtr<FJsonObject> Before;
                if(!FFileHelper::LoadFileToString(Text,*Witness())||!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text),Before)||!Before.IsValid())
                {return Finish(TEXT("Missing first-process policy witness"));}
                if(int32(Before->GetNumberField(TEXT("pid")))==int32(FPlatformProcess::GetCurrentProcessId())){return Finish(TEXT("Restart requires another native process"));}
                auto* Saved=Cast<UNativeWadCheckpoint>(UGameplayStatics::LoadGameFromSlot(PolicySlot,0));
                TArray<uint8> Bytes;if(!Saved||!ReadDisk(Bytes)||BytesDigest(Bytes)!=Before->GetStringField(TEXT("final_disk_sha1")))
                {return Finish(TEXT("The completed fixture slot changed before restart"));}
                if(!Player->GetActorLocation().Equals(Saved->Position,1.0)||!Player->SaveWadCheckpoint(FString(PolicySlot)+TEXT("ReloadPositive")))
                {return Finish(TEXT("Production URL did not restore a supported grounded checkpoint"));}
                Proof->SetBoolField(TEXT("independent_reload"),true);Proof->SetBoolField(TEXT("completed_disk_bytes_unchanged"),true);
                return Finish();
            }
            if(!Player->SaveWadCheckpoint(PolicySlot)||!ReadDisk(Initial)){return Finish(TEXT("Positive grounded control could not save/read its actual slot"));}
            Proof->SetBoolField(TEXT("grounded_save_and_readback"),true);
            Player->AddWadColorFlash(FIntVector(7,-3,0));
            if(!Player->GetWadColorFlash().IsActive()||!Player->SaveWadCheckpoint(FString(PolicySlot)+TEXT("Palette"))||!Unchanged())
            {return Finish(TEXT("Transient palette flash must allow a separate grounded save without altering the baseline slot"));}
            Proof->SetBoolField(TEXT("transient_palette_flash_save_allowed"),true);
            Player->Jump();Phase=1;return true;
        }
        if(Phase==1)
        {
            if(!Movement->IsFalling()){return true;}
            if(Player->SaveWadCheckpoint(PolicySlot)||!Unchanged()){return Finish(TEXT("Airborne save did not refuse without changing disk"));}
            Player->StopJumping();Proof->SetBoolField(TEXT("airborne_refusal_preserves_disk"),true);Phase=2;return true;
        }
        if(Phase==2)
        {
            if(!Movement->IsMovingOnGround()){return true;}
            auto* Projectile=World->SpawnActor<ANativeWadBolt>(Player->GetPawnViewLocation()+FVector(0,0,50),FRotator::ZeroRotator);
            if(!Projectile){return Finish(TEXT("Could not create declared moving projectile control"));}
            Projectile->Launch(nullptr,nullptr,FVector(0,0,100),0);Bolt=Projectile;
            if(Player->SaveWadCheckpoint(PolicySlot)||!Unchanged()){return Finish(TEXT("Live-projectile save did not refuse without changing disk"));}
            Projectile->Destroy();Bolt.Reset();Proof->SetBoolField(TEXT("moving_projectile_refusal_preserves_disk"),true);
            Player->StartWadEarthquake(0.25);Phase=3;return true;
        }
        if(Phase==3)
        {
            if(!Player->IsWadEarthquakeActive()){return Finish(TEXT("Earthquake control expired before refusal probe"));}
            if(Player->SaveWadCheckpoint(PolicySlot)||!Unchanged()){return Finish(TEXT("Unsaved earthquake state did not refuse without changing disk"));}
            Proof->SetBoolField(TEXT("earthquake_refusal_preserves_disk"),true);Phase=4;return true;
        }
        if(Phase==4)
        {
            if(Player->IsWadEarthquakeActive()||!Movement->IsMovingOnGround()){return true;}
            if(!Player->SaveWadCheckpoint(PolicySlot)||!ReadDisk(Initial)){return Finish(TEXT("Settled state did not resume supported saving"));}
            auto Before=MakeShared<FJsonObject>();Before->SetNumberField(TEXT("pid"),FPlatformProcess::GetCurrentProcessId());Before->SetStringField(TEXT("final_disk_sha1"),BytesDigest(Initial));
            FString Text;FJsonSerializer::Serialize(Before,TJsonWriterFactory<>::Create(&Text));
            if(!FFileHelper::SaveStringToFile(Text,*Witness())){return Finish(TEXT("Policy restart witness could not save"));}
            Proof->SetBoolField(TEXT("settled_save_resumes"),true);return Finish();
        }
        return true;
    }
};
}
bool StartNativeWadSavePolicyReview(UWorld* World,const FString& Output,bool bReload)
{
    if(!World||!GEngine||!World->IsGameWorld()||!World->URL.HasOption(TEXT("WadSavePolicyFixture"))
        ||!FPaths::ProjectSavedDir().Contains(TEXT("HalfBacklog"))||!World->GetMapName().EndsWith(TEXT("L30"))){return false;}
    if(bReload?FString(World->URL.GetOption(TEXT("WadLoad="),TEXT("")))!=PolicySlot:World->URL.HasOption(TEXT("WadLoad="))){return false;}
    const auto* C=GEngine->GetWorldContextFromWorld(World);if(!C){return false;}
    auto Review=MakeShared<FReview>();Review->Context=C->ContextHandle;Review->Output=Output;Review->Reload=bReload;
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Review](float){return Review->Tick();}));return true;
}
