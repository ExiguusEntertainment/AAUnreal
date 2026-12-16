#include "NativeWadParityUIReview.h"
#include "NativeWadPlayer.h"
#include "NativeWadTown.h"
#include "NativeWadOptions.h"
#include "InputKeyEventArgs.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "NativeWadCheckpoint.h"
#include "Containers/Ticker.h"
#include "Dom/JsonObject.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "Serialization/JsonSerializer.h"
#include "UnrealClient.h"
namespace
{
struct FParityUI
{
 FName Context;FString Output;bool Reload=false;int32 Step=0,Frames=0,PageId=INDEX_NONE;double Started=FPlatformTime::Seconds();
 NativeWadOptions::FGameplayPreferences OriginalSettings;bool SettingsActive=false,HeldEscape=false,SettingsChecked=false;
 FKey OriginalUse,OriginalAttack,HeldBinding;int32 BindingStage=0,BindingFrames=0;
 TSharedPtr<FJsonObject> Proof=MakeShared<FJsonObject>();
 FString Manifest()const {return FPaths::ProjectSavedDir()/TEXT("ParityUI-held-witness.json");}
 FString Signature(const ANativeWadPlayer& P)const
 {TArray<FString> Parts;for(int32 I=0;I<P.GetCarriedItems().Num();++I){const auto* D=P.GetCarriedObjectData(I);if(!D){return TEXT("INVALID");}Parts.Add(FString::Printf(TEXT("%d:%d:%d"),D->Type,int32(D->bAccessoryDataRecorded),D->AccessoryData));}return FString::Join(Parts,TEXT(","));}
 bool Write(const FString& Path)
 {FString Text;if(!FJsonSerializer::Serialize(Proof.ToSharedRef(),TJsonWriterFactory<>::Create(&Text))){return false;}IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path),true);return FFileHelper::SaveStringToFile(Text,*Path);}
 bool Finish(const FString& Error=FString())
 {if(HeldBinding.IsValid()&&GEngine){for(const auto& ContextEntry:GEngine->GetWorldContexts()){if(ContextEntry.ContextHandle==Context){if(auto* Controller=ContextEntry.World()?ContextEntry.World()->GetFirstPlayerController():nullptr){Controller->InputKey(FInputKeyEventArgs(nullptr,IPlatformInputDeviceMapper::Get().GetDefaultInputDevice(),HeldBinding,IE_Released,FPlatformTime::Cycles64()));}}}HeldBinding=FKey();}if(SettingsActive){NativeWadOptions::SetGameplayPreferences(OriginalSettings);SettingsActive=false;}Proof->SetBoolField(TEXT("passed"),Error.IsEmpty());Proof->SetBoolField(TEXT("complete"),Error.IsEmpty());Proof->SetBoolField(TEXT("fresh_process_reload"),Reload);Proof->SetStringField(TEXT("error"),Error);Proof->SetStringField(TEXT("scope"),TEXT("Isolated earned save; normal Town and classic HUD clicks, no supplies or positions granted."));if(!Write(FPaths::ChangeExtension(Output,TEXT("json")))){UE_LOG(LogTemp,Error,TEXT("Parity UI result could not be saved to %s."),*Output);}if(!Error.IsEmpty()){UE_LOG(LogTemp,Error,TEXT("Parity UI failed at %d: %s"),Step,*Error);}UE_LOG(LogTemp,Display,TEXT("Native WAD port review finished"));return false;}
 FVector2D Pixel(APlayerController& PC,FVector2D P)
 {int32 W,H;PC.GetViewportSize(W,H);double S=FMath::Min(W/320.0,H/200.0);return (FVector2D(W,H)-FVector2D(320,200)*S)*0.5+P*S;}
 bool Capture()
 {if(++Frames==1){FScreenshotRequest::RequestScreenshot(Output,true,false);}if(Frames<30){return false;}return IFileManager::Get().FileExists(*Output);}
 bool Tick()
 {
 UWorld* W=nullptr;for(const auto& C:GEngine->GetWorldContexts()){if(C.ContextHandle==Context){W=C.World();}}
 auto* P=W?Cast<ANativeWadPlayer>(UGameplayStatics::GetPlayerPawn(W,0)):nullptr;auto* PC=P?P->GetController<APlayerController>():nullptr;
 if(FPlatformTime::Seconds()-Started>120){return Finish(TEXT("Bounded UI journey timeout"));}
 if(!P||!PC||(Step==0&&!P->HasRestoredWadCheckpoint())){return true;}
 if(HeldEscape){PC->InputKey(FInputKeyEventArgs(nullptr,IPlatformInputDeviceMapper::Get().GetDefaultInputDevice(),EKeys::Escape,IE_Released,FPlatformTime::Cycles64()));HeldEscape=false;}
 auto* T=W->GetGameInstance()->GetSubsystem<UNativeWadTravelState>();if(!T||P->IsDefeated()){return Finish(TEXT("Missing live earned character"));}
 if(Step==0)
 {
  if(Reload)
  {FString Text;if(!FFileHelper::LoadFileToString(Text,*Manifest())||!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text),Proof)){return Finish(TEXT("Missing first-process witness"));}
   PageId=int32(Proof->GetNumberField(TEXT("page_id")));if(PageId<0||PageId>=1024){return Finish(TEXT("Invalid original earned journal page witness"));}
   if(Signature(*P)!=Proof->GetStringField(TEXT("held_signature"))||P->GetMouseHandItem()!=373||T->JournalPages.Contains(PageId)||T->Quest.GetWalletCopper()!=int64(Proof->GetNumberField(TEXT("wallet_after_inn")))||P->GetExperience()!=int32(Proof->GetNumberField(TEXT("experience")))){return Finish(TEXT("Fresh process held ownership/wallet/XP mismatch"));}
   Step=10;
  }
  else
  {auto* Town=PC->GetHUD<ANativeWadTownHUD>();if(!Town||T->JournalPages.IsEmpty()||P->GetMouseHandItem()!=0||T->Quest.GetWalletCopper()<200){return Finish(TEXT("Earned Town seed needs an existing journal page, empty hand and actual 200 copper"));}
   TArray<int32> EarnedPages;T->JournalPages.GetKeys(EarnedPages);EarnedPages.Sort();PageId=EarnedPages[0];Proof->SetNumberField(TEXT("page_id"),PageId);
   Proof->SetNumberField(TEXT("character_class"),P->GetCharacterClass());Proof->SetStringField(TEXT("initial_signature"),Signature(*P));Proof->SetNumberField(TEXT("initial_wallet"),T->Quest.GetWalletCopper());Proof->SetNumberField(TEXT("experience"),P->GetExperience());Proof->SetNumberField(TEXT("bank"),T->Quest.BankCopper);
   for(int32 Attempt=0;Attempt<8&&T->Quest.bShowResult;++Attempt){Town->ClickAction(Pixel(*PC,{135,135}));}if(T->Quest.bShowResult){return Finish(TEXT("Normal result dismissal failed"));}
   Town->ClickAction(Pixel(*PC,{60,20}));Town->ClickAction(Pixel(*PC,{50,56}));
   if(T->Quest.GetWalletCopper()!=int64(Proof->GetNumberField(TEXT("initial_wallet")))-200){return Finish(TEXT("Normal Inn click did not spend exact 200 copper"));}
   Proof->SetNumberField(TEXT("wallet_after_inn"),T->Quest.GetWalletCopper());Town->ClickAction(Pixel(*PC,{199,8}));Step=1;return true;
  }
 }
 if(Step==1)
 {auto* Town=PC->GetHUD<ANativeWadTownHUD>();if(!Town){return Finish(TEXT("Lost Town before normal quest departure"));}
  if(T->Quest.Selected!=0){Town->ClickAction(Pixel(*PC,{45,38}));return true;}
  Town->ClickAction(Pixel(*PC,{10,20}));Town->ClickAction(Pixel(*PC,{95,166}));Step=10;return true;
 }
 auto* Hud=PC->GetHUD<ANativeWadHUD>();if(!Hud){return true;}
 if(Step==10&&!Reload&&!SettingsChecked)
 {OriginalSettings=NativeWadOptions::GetGameplayPreferences();OriginalUse=NativeWadOptions::GetGameplayKey(TEXT("Use"));OriginalAttack=NativeWadOptions::GetGameplayKey(TEXT("Attack"));
 if(!OriginalUse.IsValid()||!OriginalAttack.IsValid()){return Finish(TEXT("Key capture review needs valid original Use and Attack bindings"));}
 for(const auto& Action:NativeWadOptions::GameplayActions()){if(Action!=TEXT("Use")&&Action!=TEXT("Attack")&&NativeWadOptions::GetGameplayKey(Action)==EKeys::V){return Finish(TEXT("V belongs to another original action; preserving user assignments"));}}
 SettingsActive=true;PC->InputKey(FInputKeyEventArgs(nullptr,IPlatformInputDeviceMapper::Get().GetDefaultInputDevice(),EKeys::Escape,IE_Pressed,FPlatformTime::Cycles64()));HeldEscape=true;BindingFrames=0;Step=20;return true;}
 if(Step==20)
 {if(++BindingFrames<3){return true;}Hud->ClickHUD(Pixel(*PC,{160,83}));Hud->ClickHUD(Pixel(*PC,{160,119}));
 const auto& New=NativeWadOptions::GetGameplayPreferences();if(New.bInvertMouse==OriginalSettings.bInvertMouse||FMath::IsNearlyEqual(New.MouseSensitivity,OriginalSettings.MouseSensitivity)){return Finish(TEXT("Normal Escape clicks did not change inversion and sensitivity"));}Step=21;return true;}
 if(Step==21)
 {Hud->ClickHUD(Pixel(*PC,{160,83}));for(int32 I=0;I<10&&!FMath::IsNearlyEqual(NativeWadOptions::GetGameplayPreferences().MouseSensitivity,OriginalSettings.MouseSensitivity);++I){Hud->ClickHUD(Pixel(*PC,{160,119}));}
 const auto& New=NativeWadOptions::GetGameplayPreferences();if(New.bInvertMouse!=OriginalSettings.bInvertMouse||!FMath::IsNearlyEqual(New.MouseSensitivity,OriginalSettings.MouseSensitivity)){return Finish(TEXT("Settings did not restore through normal controls"));}Proof->SetBoolField(TEXT("inversion_sensitivity_ui_toggle_and_restore"),true);
 Hud->ClickHUD(Pixel(*PC,{160,44}));Step=30;BindingStage=0;return true;}
 if(Step==30)
 {Hud->ClickHUD(Pixel(*PC,{160,BindingStage%2==0?99.0:89.0}));BindingFrames=0;Step=31;return true;}
 if(Step==31)
 {if(++BindingFrames<3){return true;}HeldBinding=BindingStage<2?EKeys::V:BindingStage==2?OriginalUse:OriginalAttack;
 PC->InputKey(FInputKeyEventArgs(nullptr,IPlatformInputDeviceMapper::Get().GetDefaultInputDevice(),HeldBinding,IE_Pressed,FPlatformTime::Cycles64()));BindingFrames=0;Step=32;return true;}
 if(Step==32)
 {if(++BindingFrames<3){return true;}PC->InputKey(FInputKeyEventArgs(nullptr,IPlatformInputDeviceMapper::Get().GetDefaultInputDevice(),HeldBinding,IE_Released,FPlatformTime::Cycles64()));HeldBinding=FKey();BindingFrames=0;Step=33;return true;}
 if(Step==33)
 {if(++BindingFrames<3){return true;}
 const FKey Use=NativeWadOptions::GetGameplayKey(TEXT("Use")),Attack=NativeWadOptions::GetGameplayKey(TEXT("Attack"));
 if((BindingStage==0&&Use!=EKeys::V)||(BindingStage==1&&(Attack!=EKeys::V||Use.IsValid()))||(BindingStage==2&&Use!=OriginalUse)||(BindingStage==3&&(Use!=OriginalUse||Attack!=OriginalAttack))){return Finish(TEXT("Normal key capture or duplicate clearing did not match source rules"));}
 if(++BindingStage<4){Step=30;return true;}
 Proof->SetBoolField(TEXT("actual_key_capture_duplicate_clear_and_restore"),true);
 Hud->ClickHUD(Pixel(*PC,{160,99}));BindingFrames=0;Step=34;return true;}
 if(Step==34)
 {if(++BindingFrames<3){return true;}PC->InputKey(FInputKeyEventArgs(nullptr,IPlatformInputDeviceMapper::Get().GetDefaultInputDevice(),EKeys::Escape,IE_Pressed,FPlatformTime::Cycles64()));HeldEscape=true;BindingFrames=0;Step=35;return true;}
 if(Step==35)
 {if(++BindingFrames<3){return true;}if(NativeWadOptions::GetGameplayKey(TEXT("Use"))!=OriginalUse||NativeWadOptions::GetGameplayKey(TEXT("Attack"))!=OriginalAttack){return Finish(TEXT("Escape cancellation changed original bindings"));}
 Proof->SetBoolField(TEXT("pending_key_capture_escape_cancelled"),true);
 PC->InputKey(FInputKeyEventArgs(nullptr,IPlatformInputDeviceMapper::Get().GetDefaultInputDevice(),EKeys::Escape,IE_Pressed,FPlatformTime::Cycles64()));HeldEscape=true;BindingFrames=0;Step=36;return true;}
 if(Step==36)
 {if(++BindingFrames<3){return true;}PC->InputKey(FInputKeyEventArgs(nullptr,IPlatformInputDeviceMapper::Get().GetDefaultInputDevice(),EKeys::Escape,IE_Pressed,FPlatformTime::Cycles64()));HeldEscape=true;SettingsActive=false;SettingsChecked=true;Step=10;return true;}
 if(Step==10)
 {Hud->ClickHUD(Pixel(*PC,{47,190}));Step=11;return true;}
 if(Step==11)
 {
  if(!Reload&&Hud->GetJournalPageId()!=PageId)
  {if(Hud->GetJournalPageId()==INDEX_NONE){return Finish(TEXT("Classic Journal failed to open"));}Hud->ClickHUD(Pixel(*PC,{Hud->GetJournalPageId()<PageId?300.0:228.0,133}));return true;}
  Hud->ClickHUD(Pixel(*PC,{260,70}));
  if(Reload)
  {if(P->GetMouseHandItem()!=0||!T->JournalPages.Contains(PageId)||Signature(*P)!=Proof->GetStringField(TEXT("initial_signature"))){return Finish(TEXT("Normal reinsertion changed original carried ownership"));}Proof->SetBoolField(TEXT("earned_page_reinserted_via_classic_ui"),true);}
  else
  {if(P->GetMouseHandItem()!=373||T->JournalPages.Contains(PageId)){return Finish(TEXT("Normal journal withdrawal failed"));}
   bool Found=false;for(int32 I=0;I<P->GetCarriedItems().Num();++I){const auto* D=P->GetCarriedObjectData(I);if(D&&D->Type==373&&D->bAccessoryDataRecorded&&D->AccessoryData==PageId){Found=true;}}
   if(!Found||Signature(*P)!=Proof->GetStringField(TEXT("initial_signature"))+FString::Printf(TEXT(",373:1:%d"),PageId)){return Finish(TEXT("Physical page lost the original accessory data or changed original ownership"));}Proof->SetStringField(TEXT("held_signature"),Signature(*P));if(!P->SaveWadCheckpoint(TEXT("NativeWadParityUIHeld"))||!Write(Manifest())){return Finish(TEXT("Held-page disk checkpoint/witness failed"));}}
  Step=12;Frames=0;return true;
 }
 if(Step==12)
 {if(!Capture()){return true;}if(P->GetExperience()!=int32(Proof->GetNumberField(TEXT("experience")))||T->Quest.BankCopper!=int64(Proof->GetNumberField(TEXT("bank")))){return Finish(TEXT("UI changed earned advancement/bank"));}return Finish();}
 return true;
 }
};
}
bool StartNativeWadParityUIReview(UWorld* W,const FString& Output,bool Reload)
{
 if(!W||!W->IsGameWorld()||!W->URL.HasOption(TEXT("WadParityUI"))){return false;}
 const auto* C=GEngine->GetWorldContextFromWorld(W);if(!C){return false;}
 auto R=MakeShared<FParityUI>();R->Context=C->ContextHandle;R->Output=Output;R->Reload=Reload;
 FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([R](float){return R->Tick();}));return true;
}
