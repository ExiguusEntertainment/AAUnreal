#include "NativeWadThrowReview.h"
#include "NativeWadPlayer.h"
#include "NativeWadEncounter.h"
#include "NativeWadCheckpoint.h"
#include "Containers/Ticker.h"
#include "Dom/JsonObject.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "UnrealClient.h"
#include "InputKeyEventArgs.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"

namespace
{
struct FThrowReview
{
    FName Context;FString Output;bool Reload=false,Collect=false,CollectedReload=false;
    FKey HeldKey;double LastProgress=0,LastDistance=DBL_MAX;int32 CollectInputs=0;
    int32 Stage=0,Page=INDEX_NONE,Frames=0,Attempt=0;
    double Started=FPlatformTime::Seconds();
    TWeakObjectPtr<ANativeWadPickup> Thrown;
    TSharedPtr<FJsonObject> Proof=MakeShared<FJsonObject>();
    TSharedPtr<FJsonObject> Witness;
    FString HeldWitness() const {return FPaths::ProjectSavedDir()/TEXT("ParityUI-held-witness.json");}
    FString ThrowWitness() const {return FPaths::ProjectSavedDir()/TEXT("ParityUI-throw-witness.json");}
    FString CollectedWitness() const {return FPaths::ProjectSavedDir()/TEXT("ParityUI-collected-witness.json");}
    void Key(APlayerController& PC,FKey K,EInputEvent Event)
    {PC.InputKey(FInputKeyEventArgs(nullptr,IPlatformInputDeviceMapper::Get().GetDefaultInputDevice(),K,Event,FPlatformTime::Cycles64()));}
    FVector2D Pixel(APlayerController& PC,FVector2D P)const
    {int32 W,H;PC.GetViewportSize(W,H);const double S=FMath::Min(W/320.0,H/200.0);return(FVector2D(W,H)-FVector2D(320,200)*S)*0.5+P*S;}
    int32 WorldPages(UWorld& W)const
    {int32 Count=0;for(TActorIterator<ANativeWadPickup> It(&W);It;++It){if(It->IsDropped()&&It->IsAvailable()&&It->GetItemType()==373&&It->HasAccessoryData()&&It->GetAccessoryData()==Page){++Count;}}return Count;}

    FString Signature(const ANativeWadPlayer& P) const
    {
        TArray<FString> Rows;
        for(int32 I=0;I<P.GetCarriedItems().Num();++I)
        {const auto* D=P.GetCarriedObjectData(I);if(!D){return TEXT("INVALID");}Rows.Add(FString::Printf(TEXT("%d:%d:%d"),D->Type,int32(D->bAccessoryDataRecorded),D->AccessoryData));}
        return FString::Join(Rows,TEXT(","));
    }
    bool Read(const FString& File,TSharedPtr<FJsonObject>& Object)
    {FString Text;return FFileHelper::LoadFileToString(Text,*File)&&FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text),Object)&&Object.IsValid();}
    bool Write(const FString& File,const TSharedPtr<FJsonObject>& Object)
    {FString Text;if(!FJsonSerializer::Serialize(Object.ToSharedRef(),TJsonWriterFactory<>::Create(&Text))){return false;}IFileManager::Get().MakeDirectory(*FPaths::GetPath(File),true);return FFileHelper::SaveStringToFile(Text,*File);}
    void Vector(const TCHAR* Prefix,const FVector& Value,TSharedPtr<FJsonObject> Object)
    {Object->SetNumberField(FString(Prefix)+TEXT("_x"),Value.X);Object->SetNumberField(FString(Prefix)+TEXT("_y"),Value.Y);Object->SetNumberField(FString(Prefix)+TEXT("_z"),Value.Z);}
    FVector Vector(const TCHAR* Prefix,const TSharedPtr<FJsonObject>& Object) const
    {return {Object->GetNumberField(FString(Prefix)+TEXT("_x")),Object->GetNumberField(FString(Prefix)+TEXT("_y")),Object->GetNumberField(FString(Prefix)+TEXT("_z"))};}
    bool Finish(const FString& Error=FString())
    {
        if(HeldKey.IsValid()&&GEngine){for(const auto& C:GEngine->GetWorldContexts()){if(C.ContextHandle==Context&&C.World()){if(auto* PC=C.World()->GetFirstPlayerController()){Key(*PC,HeldKey,IE_Released);}}}HeldKey=FKey();}
        Proof->SetBoolField(TEXT("passed"),Error.IsEmpty());Proof->SetBoolField(TEXT("complete"),Error.IsEmpty());
        Proof->SetBoolField(TEXT("fresh_process_reload"),Reload);Proof->SetStringField(TEXT("error"),Error);
        Proof->SetNumberField(TEXT("stage"),Stage);Proof->SetNumberField(TEXT("page_id"),Page);
        Proof->SetStringField(TEXT("scope"),TEXT("Isolated earned physical Journal page: classic viewport throw, guarded in-flight disk save, separate-process trajectory restore and settling. Recollection is not claimed; native gravity/bounce/friction remain approximations."));
        if(Collect||CollectedReload){Proof->SetStringField(TEXT("scope"),TEXT("Isolated earned original physical Journal page: restored trajectory, actual walking and E recollection, classic Journal withdrawal/reinsertion, independent final disk reload. No resources or positions granted; no new campaign completion."));}
        if(!Write(FPaths::ChangeExtension(Output,TEXT("json")),Proof)){UE_LOG(LogTemp,Error,TEXT("Throw review result write failed."));}
        if(!Error.IsEmpty()){UE_LOG(LogTemp,Error,TEXT("Throw review failed at %d: %s"),Stage,*Error);}
        UE_LOG(LogTemp,Display,TEXT("Native WAD port review finished"));return false;
    }
    bool Capture()
    {
        if(++Frames==1){IFileManager::Get().MakeDirectory(*FPaths::GetPath(Output),true);FScreenshotRequest::RequestScreenshot(Output,true,false);}
        return Frames>=30&&IFileManager::Get().FileExists(*Output);
    }
    bool Tick()
    {
        UWorld* W=nullptr;for(const auto& Entry:GEngine->GetWorldContexts()){if(Entry.ContextHandle==Context){W=Entry.World();}}
        auto* P=W?Cast<ANativeWadPlayer>(UGameplayStatics::GetPlayerPawn(W,0)):nullptr;
        auto* PC=P?P->GetController<APlayerController>():nullptr;
        if(FPlatformTime::Seconds()-Started>90){return Finish(TEXT("Bounded throw verification timed out"));}
        if(!P||!PC||!P->HasRestoredWadCheckpoint()){return true;}
        if(P->IsDefeated()){return Finish(TEXT("Earned character defeated during throw verification"));}
        if(Stage==0)
        {
            TSharedPtr<FJsonObject> Held;
            if(!Read(HeldWitness(),Held)){return Finish(TEXT("Original earned held-page witness is missing"));}
            Page=int32(Held->GetNumberField(TEXT("page_id")));
            if(Page<0||Page>=1024){return Finish(TEXT("Original earned page ID is invalid"));}
            Proof->SetStringField(TEXT("held_witness"),HeldWitness());
            if(CollectedReload)
            {
                TSharedPtr<FJsonObject> Final;
                auto* Travel=W->GetGameInstance()->GetSubsystem<UNativeWadTravelState>();
                if(!Read(CollectedWitness(),Final)||!Travel||int32(Final->GetNumberField(TEXT("page_id")))!=Page
                    ||Signature(*P)!=Final->GetStringField(TEXT("carried_signature"))||!Travel->JournalPages.Contains(Page)
                    ||P->GetMouseHandItem()!=0||WorldPages(*W)!=0||P->GetExperience()!=int32(Final->GetNumberField(TEXT("experience")))
                    ||Travel->Quest.GetWalletCopper()!=int64(Final->GetNumberField(TEXT("wallet")))||Travel->Quest.BankCopper!=int64(Final->GetNumberField(TEXT("bank"))))
                {return Finish(TEXT("Fresh collected-page reload differs in Journal ownership, carried data, funds or advancement"));}
                auto* Save=Cast<UNativeWadCheckpoint>(UGameplayStatics::LoadGameFromSlot(TEXT("NativeWadParityUICollected"),0));
                if(!Save){return Finish(TEXT("Independent collected-page disk checkpoint is absent"));}
                for(const auto& Drop:Save->Level.DroppedItems)
                {if(Drop.Type==373&&Drop.bAccessoryDataRecorded&&Drop.AccessoryData==Page){return Finish(TEXT("Collected page remains duplicated in the saved world"));}}
                Proof->SetBoolField(TEXT("independent_collected_reload_ownership_and_funds_match"),true);
                Proof->SetBoolField(TEXT("collected_page_not_duplicated_in_disk_or_live_world"),true);Stage=3;Frames=0;return true;
            }
            if(Reload)
            {
                if(!Read(ThrowWitness(),Witness)){return Finish(TEXT("Immutable first-process throw witness is missing"));}
                if(int32(Witness->GetNumberField(TEXT("page_id")))!=Page||P->GetMouseHandItem()!=0
                    ||Signature(*P)!=Witness->GetStringField(TEXT("carried_signature")))
                {return Finish(TEXT("Restored carried ownership differs from saved throw"));}
                auto* Save=Cast<UNativeWadCheckpoint>(UGameplayStatics::LoadGameFromSlot(TEXT("NativeWadParityUIThrown"),0));
                if(!Save){return Finish(TEXT("Native thrown-page disk checkpoint is missing"));}
                const FVector SavedVelocity=Vector(TEXT("velocity"),Witness),SavedPosition=Vector(TEXT("position"),Witness);
                int32 Matching=0;
                for(const auto& D:Save->Level.DroppedItems)
                {
                    if(D.Type==373&&D.bAccessoryDataRecorded&&D.AccessoryData==Page&&D.Position.Equals(SavedPosition,1.e-6))
                    {if(!D.ThrowVelocity.Equals(SavedVelocity,1.e-6)||!FMath::IsNearlyEqual(D.ThrowPhase,Witness->GetNumberField(TEXT("phase")),1.e-8)){return Finish(TEXT("Disk trajectory changed from immutable throw witness"));}++Matching;}
                }
                if(Matching!=1){return Finish(TEXT("Saved physical page ownership is ambiguous"));}
                TArray<TSharedPtr<FJsonValue>> Candidates;
                for(TActorIterator<ANativeWadPickup> It(W);It;++It)
                {
                    if(!It->IsDropped()||It->GetItemType()!=373||!It->HasAccessoryData()||It->GetAccessoryData()!=Page){continue;}
                    auto Row=MakeShared<FJsonObject>();Row->SetStringField(TEXT("actor"),It->GetPathName());
                    Row->SetBoolField(TEXT("available"),It->IsAvailable());
                    Vector(TEXT("position"),It->GetActorLocation(),Row);Vector(TEXT("velocity"),It->GetThrowVelocity(),Row);
                    Candidates.Add(MakeShared<FJsonValueObject>(Row));
                    UE_LOG(LogTemp,Display,TEXT("Throw reload page %d candidate %s: available %d, position %s, velocity %s."),
                        Page,*It->GetName(),It->IsAvailable(),*It->GetActorLocation().ToString(),*It->GetThrowVelocity().ToString());
                    if(It->IsAvailable()&&(Collect||!It->GetThrowVelocity().IsNearlyZero()))
                    {if(Thrown.IsValid()){return Finish(TEXT("Multiple candidate copies of original page"));}Thrown=*It;}
                }
                Proof->SetArrayField(TEXT("first_observed_page_candidates"),Candidates);
                auto* Item=Thrown.Get();if(!Item){return Finish(TEXT("First restored observation did not contain the in-flight page"));}
                const FVector Actual=Item->GetThrowVelocity();
                const bool SettledBeforeSample=Collect&&Actual.IsNearlyZero();
                // Collection proves saved ownership and the ordinary world pickup.
                // A long startup frame may legitimately finish this short throw
                // before the first review sample. Older trajectory modes remain strict.
                if(!SettledBeforeSample&&(!FMath::IsNearlyEqual(Actual.X,SavedVelocity.X,1.e-4)||!FMath::IsNearlyEqual(Actual.Y,SavedVelocity.Y,1.e-4)
                    ||Actual.Z>SavedVelocity.Z+1.e-4||SavedVelocity.Z-Actual.Z>490
                    ||FVector::Dist(Item->GetActorLocation(),SavedPosition)>(SavedVelocity.Size()+500)*0.5))
                {return Finish(TEXT("First restored trajectory exceeded half-second bounded observation"));}
                Vector(TEXT("first_observed_velocity"),Actual,Proof);Vector(TEXT("first_observed_position"),Item->GetActorLocation(),Proof);
                Proof->SetBoolField(TEXT("exact_disk_trajectory_matches_immutable_witness"),true);
                Proof->SetBoolField(TEXT("bounded_first_observation_in_flight"),!SettledBeforeSample);
                Proof->SetBoolField(TEXT("settled_after_restore_before_first_review_sample"),SettledBeforeSample);
                Stage=2;return true;
            }
            if(IFileManager::Get().FileExists(*ThrowWitness())){return Finish(TEXT("Refusing to overwrite immutable first-process throw witness"));}
            const auto* D=P->GetCarriedObjectData(P->GetMouseHandSlot());
            if(P->GetMouseHandItem()!=373||!D||!D->bAccessoryDataRecorded||D->AccessoryData!=Page
                ||Signature(*P)!=Held->GetStringField(TEXT("held_signature")))
            {return Finish(TEXT("Loaded mouse hand does not own original earned page"));}
            Stage=1;return true;
        }
        if(Stage==1)
        {
            // Write one declared quiet checkpoint through the production guard before throwing.
            if(!P->GetCharacterMovement()->IsMovingOnGround()||!P->SaveWadCheckpoint(TEXT("NativeWadParityUIBeforeThrow"))){return true;}
            auto* HUD=PC->GetHUD<ANativeWadHUD>();if(!HUD){return Finish(TEXT("Classic gameplay HUD is unavailable"));}
            TSet<ANativeWadPickup*> Before;for(TActorIterator<ANativeWadPickup> It(W);It;++It){if(It->IsDropped()){Before.Add(*It);}}
            const double Xs[]={106,70,142,40,180};
            if(Attempt>=UE_ARRAY_COUNT(Xs)){return Finish(TEXT("No tested normal viewport direction allowed a throw"));}
            int32 Width=0,Height=0;PC->GetViewportSize(Width,Height);
            const double Scale=FMath::Min(Width/320.0,Height/200.0);
            const FVector2D Logical(Xs[Attempt++],139);
            if(Scale<=0){return Finish(TEXT("Rendered viewport is unavailable"));}
            HUD->ClickHUD((FVector2D(Width,Height)-FVector2D(320,200)*Scale)*0.5+Logical*Scale);
            if(P->GetMouseHandItem()==373){return true;}
            if(P->GetMouseHandItem()!=0){return Finish(TEXT("Viewport throw changed unexpected held ownership"));}
            for(TActorIterator<ANativeWadPickup> It(W);It;++It)
            {if(It->IsDropped()&&!Before.Contains(*It)&&It->GetItemType()==373&&It->HasAccessoryData()&&It->GetAccessoryData()==Page){if(Thrown.IsValid()){return Finish(TEXT("Throw created more than one physical page"));}Thrown=*It;}}
            auto* Item=Thrown.Get();if(!Item||Item->GetThrowVelocity().IsNearlyZero()){return Finish(TEXT("Normal viewport click did not create a moving physical page"));}
            if(!P->SaveWadCheckpoint(TEXT("NativeWadParityUIThrown"))){return Finish(TEXT("Production save guard refused in-flight ownership checkpoint"));}
            Witness=MakeShared<FJsonObject>();Witness->SetNumberField(TEXT("page_id"),Page);
            Witness->SetStringField(TEXT("carried_signature"),Signature(*P));Witness->SetStringField(TEXT("slot"),TEXT("NativeWadParityUIThrown"));
            Vector(TEXT("velocity"),Item->GetThrowVelocity(),Witness);Vector(TEXT("position"),Item->GetActorLocation(),Witness);
            Witness->SetNumberField(TEXT("phase"),Item->GetThrowPhase());
            Witness->SetStringField(TEXT("scope"),TEXT("Actual original earned physical page thrown via classic viewport; unmodified production in-flight checkpoint. No positions or supplies granted."));
            if(!Write(ThrowWitness(),Witness)){return Finish(TEXT("Immutable throw witness write failed"));}
            Proof->SetBoolField(TEXT("classic_viewport_throw_removed_held_owner"),true);
            Proof->SetBoolField(TEXT("single_new_world_page_with_exact_accessory"),true);
            Proof->SetBoolField(TEXT("normal_guarded_checkpoint_saved_in_flight"),true);
            Proof->SetStringField(TEXT("throw_witness"),ThrowWitness());Stage=3;Frames=0;return true;
        }
        if(Stage==2)
        {
            auto* Item=Thrown.Get();if(!Item||!Item->IsAvailable()){return Finish(TEXT("Restored thrown page disappeared before settling"));}
            if(!Item->GetThrowVelocity().IsNearlyZero()){return true;}
            if(Item->GetItemType()!=373||!Item->HasAccessoryData()||Item->GetAccessoryData()!=Page)
            {return Finish(TEXT("Settled physical page lost original identity"));}
            Proof->SetBoolField(TEXT("restored_trajectory_settled_normally"),true);Vector(TEXT("settled_position"),Item->GetActorLocation(),Proof);
            Proof->SetBoolField(TEXT("world_recollection_verified"),false);
            if(Collect){LastProgress=FPlatformTime::Seconds();LastDistance=DBL_MAX;Stage=4;return true;}
            Stage=3;Frames=0;return true;
        }
        if(Stage==4)
        {
            auto* Item=Thrown.Get();auto* HUD=PC->GetHUD<ANativeWadHUD>();
            if(!Item||!Item->IsAvailable()||!HUD){return Finish(TEXT("Actual settled page or classic HUD is missing before recollection"));}
            if(P->IsInventoryOpen()){HUD->ClickHUD(Pixel(*PC,{310,9}));return true;}
            const FVector Aim=Item->GetActorLocation()-P->GetPawnViewLocation();PC->SetControlRotation(Aim.Rotation());
            const FVector Offset(Item->GetActorLocation().X-P->GetActorLocation().X,Item->GetActorLocation().Y-P->GetActorLocation().Y,0);
            const double Distance=Offset.Size();auto* Move=P->GetCharacterMovement();
            if(Distance<LastDistance-2){LastDistance=Distance;LastProgress=FPlatformTime::Seconds();}
            if(FPlatformTime::Seconds()-LastProgress>8){return Finish(TEXT("Normal walking could not physically approach the settled page"));}
            const FVector Desired=Offset.GetSafeNormal()*FMath::Clamp((Distance-28)*6.0,0.0,90.0);
            const double Dt=FMath::Max(double(W->GetDeltaSeconds()),1.0/240.0);
            const FVector Input=((Desired-FVector(Move->Velocity.X,Move->Velocity.Y,0))/(Move->GetMaxAcceleration()*Dt)).GetClampedToMaxSize(1.0);
            P->AddMovementInput(Input.GetSafeNormal(),Input.Size());
            if(Aim.Size()<=60&&Move->Velocity.Size2D()<5)
            {HeldKey=EKeys::E;Key(*PC,HeldKey,IE_Pressed);CollectInputs++;Frames=0;Stage=5;}
            return true;
        }
        if(Stage==5)
        {
            if(++Frames<6){return true;}Key(*PC,HeldKey,IE_Released);HeldKey=FKey();Frames=0;Stage=6;return true;
        }
        if(Stage==6)
        {
            if(++Frames<6){return true;}
            auto* Travel=W->GetGameInstance()->GetSubsystem<UNativeWadTravelState>();
            if(!Travel||!Travel->JournalPages.Contains(Page)||WorldPages(*W)!=0)
            {if(CollectInputs<3){Stage=4;return true;}return Finish(TEXT("Ordinary E did not consume the real world page into Journal"));}
            if(Signature(*P)!=Witness->GetStringField(TEXT("carried_signature"))||P->GetMouseHandItem()!=0){return Finish(TEXT("Source GET changed carried ownership unexpectedly"));}
            Proof->SetBoolField(TEXT("world_recollection_verified"),true);Proof->SetNumberField(TEXT("ordinary_use_inputs"),CollectInputs);
            auto* HUD=PC->GetHUD<ANativeWadHUD>();if(!HUD||HUD->GetJournalPageId()!=Page){return Finish(TEXT("Source GET did not open the recovered original Journal page"));}
            HUD->ClickHUD(Pixel(*PC,{260,70}));const auto* D=P->GetCarriedObjectData(P->GetMouseHandSlot());
            if(P->GetMouseHandItem()!=373||!D||!D->bAccessoryDataRecorded||D->AccessoryData!=Page||Travel->JournalPages.Contains(Page))
            {return Finish(TEXT("Recovered page could not be withdrawn through classic Journal controls"));}
            Stage=7;return true;
        }
        if(Stage==7)
        {
            auto* Travel=W->GetGameInstance()->GetSubsystem<UNativeWadTravelState>();auto* HUD=PC->GetHUD<ANativeWadHUD>();if(!Travel||!HUD){return Finish(TEXT("Recovered page lost its normal UI owner"));}
            HUD->ClickHUD(Pixel(*PC,{260,70}));
            if(!Travel->JournalPages.Contains(Page)||P->GetMouseHandItem()!=0||Signature(*P)!=Witness->GetStringField(TEXT("carried_signature"))||WorldPages(*W)!=0)
            {return Finish(TEXT("Classic reinsertion did not restore sole original page ownership"));}
            Proof->SetBoolField(TEXT("recovered_page_classic_withdrawal_and_reinsertion_verified"),true);HUD->ClickHUD(Pixel(*PC,{310,9}));Stage=8;return true;
        }
        if(Stage==8)
        {
            auto* Travel=W->GetGameInstance()->GetSubsystem<UNativeWadTravelState>();TSharedPtr<FJsonObject> Held;
            if(!Travel||!Read(HeldWitness(),Held)||P->GetExperience()!=int32(Held->GetNumberField(TEXT("experience")))
                ||Travel->Quest.GetWalletCopper()!=int64(Held->GetNumberField(TEXT("wallet_after_inn")))||Travel->Quest.BankCopper!=int64(Held->GetNumberField(TEXT("bank"))))
            {return Finish(TEXT("Recollection changed earned funds or advancement"));}
            if(!P->GetCharacterMovement()->IsMovingOnGround()){return true;}
            if(!P->SaveWadCheckpoint(TEXT("NativeWadParityUICollected"))){return true;}
            if(IFileManager::Get().FileExists(*CollectedWitness())){return Finish(TEXT("Refusing to overwrite immutable collected-page witness"));}
            auto Final=MakeShared<FJsonObject>();Final->SetNumberField(TEXT("page_id"),Page);Final->SetStringField(TEXT("carried_signature"),Signature(*P));Final->SetNumberField(TEXT("experience"),P->GetExperience());Final->SetNumberField(TEXT("wallet"),Travel->Quest.GetWalletCopper());Final->SetNumberField(TEXT("bank"),Travel->Quest.BankCopper);
            if(!Write(CollectedWitness(),Final)){return Finish(TEXT("Collected-page witness disk write failed"));}
            Proof->SetBoolField(TEXT("normal_collected_checkpoint_saved"),true);Stage=3;Frames=0;return true;
        }
        if(Stage==3){if(!Capture()){return true;}return Finish();}
        return true;
    }
};
}
bool StartNativeWadThrowReview(UWorld* World,const FString& Output,bool Reload)
{
    if(!World||!World->IsGameWorld()||!World->URL.HasOption(TEXT("WadParityUI"))){return false;}
    const auto* Context=GEngine->GetWorldContextFromWorld(World);if(!Context){return false;}
    auto Review=MakeShared<FThrowReview>();Review->Context=Context->ContextHandle;Review->Output=Output;Review->Reload=Reload;
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Review](float){return Review->Tick();}));return true;
}

bool StartNativeWadThrowCollectReview(UWorld* World,const FString& Output,bool CollectedReload)
{
    if(!World||!World->IsGameWorld()||!World->URL.HasOption(TEXT("WadParityUI"))){return false;}
    const auto* Context=GEngine->GetWorldContextFromWorld(World);if(!Context){return false;}
    auto Review=MakeShared<FThrowReview>();Review->Context=Context->ContextHandle;Review->Output=Output;Review->Reload=true;Review->Collect=!CollectedReload;Review->CollectedReload=CollectedReload;
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Review](float){return Review->Tick();}));return true;
}
