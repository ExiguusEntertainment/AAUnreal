#include "NativeWadLogicalCampaignViewport.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Framework/Application/SlateApplication.h"
#include "SceneView.h"
#include "RHI.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "Json.h"
namespace NativeWadLogicalCampaignViewport
{
 namespace
 {
  TUniquePtr<FViewport> Owned;TWeakObjectPtr<UGameViewportClient> Client;::FViewport* Previous=nullptr;
  bool PriorRendering=true;int32 TravelChecks=0;FString LastError;
  bool Requested(){return FParse::Param(FCommandLine::Get(),TEXT("WadReviewLogicalCampaignViewport"));}
  bool Fail(const FString& E){LastError=E;UE_LOG(LogTemp,Error,TEXT("Logical campaign viewport: %s"),*E);return false;}
 }
 bool ValidateProjection(APlayerController& PC,FString& Error)
 {
  auto* LP=PC.GetLocalPlayer();int32 W=0,H=0;PC.GetViewportSize(W,H);
  FSceneViewProjectionData Data;
  if(!LP||!LP->ViewportClient||W!=640||H!=400||!LP->GetProjectionData(LP->ViewportClient->Viewport,Data))
  {Error=TEXT("Actual Engine viewport/projection unavailable");return false;}
  const FIntPoint Before=LP->ViewportClient->Viewport->GetSizeXY();
  double OldX=0,OldY=0;const bool HadMouse=PC.GetMousePosition(OldX,OldY);
  PC.SetMouseLocation(117,93);double X=0,Y=0;const bool Mouse=PC.GetMousePosition(X,Y)&&X==117&&Y==93;
  if(HadMouse){PC.SetMouseLocation(int32(OldX),int32(OldY));}
  if(!Mouse){Error=TEXT("Actual Engine mouse roundtrip unavailable (Slate mouse attachment required)");return false;}
  FVector Eye;FRotator View;PC.GetPlayerViewPoint(Eye,View);const FVector Target=Eye+View.Vector()*200;
  FVector2D Pixel;FVector Origin,Direction;
  if(!PC.ProjectWorldLocationToScreen(Target,Pixel)||!PC.DeprojectScreenPositionToWorld(Pixel.X,Pixel.Y,Origin,Direction)
   ||FVector::DotProduct((Target-Origin).GetSafeNormal(),Direction)<.9999||Before!=FIntPoint(640,400))
  {Error=TEXT("Actual camera project/deproject roundtrip failed");return false;}return true;
 }
 bool Begin(UWorld& World,const FString& Mode)
 {
  if(!Requested()){return true;}
  if(Owned){return Check(World);}
  FString User;FParse::Value(FCommandLine::Get(),TEXT("UserDir="),User);FPaths::NormalizeDirectoryName(User);const FString Name=FPaths::GetCleanFilename(User);
  // Existing earned-checkpoint routes keep their own map/slot/identity and
  // paid-preparation guards. These modes are diagnostics, not fresh evidence.
  const bool HasEarnedSlot=FCString::Strlen(World.URL.GetOption(TEXT("WadLoad="),TEXT("")))>0;
  const bool EarnedRoute=HasEarnedSlot&&FParse::Param(FCommandLine::Get(),TEXT("WadReviewNamedTactics"))
   &&(Mode==TEXT("campaignl72chain")||Mode==TEXT("campaignl73chain")||Mode==TEXT("campaignl51chain")||Mode==TEXT("campaignl52chain")||Mode==TEXT("campaignl60chain")||Mode==TEXT("campaignl34chain")||Mode==TEXT("campaignl151chain")||Mode==TEXT("campaignl12chain")||Mode==TEXT("campaignl74chain")||Mode==TEXT("campaignl40chain")||Mode==TEXT("campaignl44chain"));
  const bool EarnedTown=HasEarnedSlot&&(Mode==TEXT("andrewpreparedchain")||Mode==TEXT("elmorepreparedchain")
   ||Mode==TEXT("undeadpreparedchain")||Mode==TEXT("templepreparedchain")
   ||Mode==TEXT("lostcitypreparedchain")||Mode==TEXT("destructionpreparedchain"));
  const bool EarnedRecoveryBody=HasEarnedSlot&&Mode==TEXT("l12recoverybody")
   &&FParse::Param(FCommandLine::Get(),TEXT("WadReviewNamedTactics"))
   &&FParse::Param(FCommandLine::Get(),TEXT("WadReviewL12RecoveryBody"))
   &&World.GetMapName().EndsWith(TEXT("L12"))
   &&FString(World.URL.GetOption(TEXT("WadLoad="),TEXT("")))==TEXT("NativeWadL12RecoveryBodyReview");
  if(!GUsingNullRHI||!Name.StartsWith(TEXT("Loop13-"))||!Name.Contains(TEXT("ShippingRehearsal"))
   ||!(Mode==TEXT("campaign")||Mode==TEXT("loop13reload")||Mode==TEXT("namedcampaignchain")||Mode==TEXT("namedl30checkpoint")||Mode==TEXT("namedquestl531")||EarnedRoute||EarnedTown||EarnedRecoveryBody))
  {return Fail(TEXT("Explicit logical viewport requires NullRHI and isolated campaign rehearsal mode/profile"));}
  auto* PC=World.GetFirstPlayerController();auto* LP=PC?PC->GetLocalPlayer():nullptr;UGameViewportClient* VC=LP?LP->ViewportClient.Get():nullptr;
  if(!VC||!FSlateApplication::IsInitialized()||!FSlateApplication::Get().IsMouseAttached()){return Fail(TEXT("Real local viewport client/Slate mouse unavailable"));}
  if(VC->Viewport&&VC->Viewport->GetSizeXY().X>0&&VC->Viewport->GetSizeXY().Y>0){return Fail(TEXT("Refusing to replace a valid existing viewport"));}
  Previous=VC->Viewport;Client=VC;PriorRendering=::FViewport::IsGameRenderingEnabled();TravelChecks=0;LastError.Reset();
  // Prevent FViewport::Draw from reaching scene/HUD/RHI work. This switch
  // belongs solely to the explicit isolated NullRHI rehearsal and is restored.
  ::FViewport::SetGameRenderingEnabled(false);
  Owned=MakeUnique<FViewport>(VC);VC->SetViewport(Owned.Get());VC->LayoutPlayers();
  FString Error;if(!ValidateProjection(*PC,Error)){Fail(Error);Stop();return false;}return true;
 }
 bool Check(UWorld& World)
 {
  if(!Requested()){return true;}
  auto* PC=World.GetFirstPlayerController();auto* LP=PC?PC->GetLocalPlayer():nullptr;
  if(!Owned||!Client.IsValid()||!LP||LP->ViewportClient!=Client.Get()||Client->Viewport!=Owned.Get())
  {return Fail(TEXT("Logical viewport ownership changed across travel"));}
  if(::FViewport::IsGameRenderingEnabled()||Owned->UnexpectedRhiInitializations!=0){return Fail(TEXT("Unexpected render/RHI work on logical viewport"));}
  ++TravelChecks;return true;
 }
 void Stop()
 {
  if(!Owned){return;}
  const bool Restorable=Client.IsValid()&&Client->Viewport==Owned.Get();
  if(Restorable){Client->SetViewport(Previous);}
  const int32 Rhi=Owned->UnexpectedRhiInitializations;Owned.Reset();Client.Reset();Previous=nullptr;
  ::FViewport::SetGameRenderingEnabled(PriorRendering);
  auto Report=MakeShared<FJsonObject>();Report->SetBoolField(TEXT("logical_viewport"),true);Report->SetBoolField(TEXT("rendered_frame_proof"),false);
  Report->SetBoolField(TEXT("original_viewport_restored"),Restorable);Report->SetNumberField(TEXT("rhi_initializations"),Rhi);
  Report->SetBoolField(TEXT("no_draw_path"),Rhi==0);Report->SetBoolField(TEXT("rendering_flag_restored"),::FViewport::IsGameRenderingEnabled()==PriorRendering);
  Report->SetNumberField(TEXT("ownership_checks"),TravelChecks);Report->SetStringField(TEXT("error"),LastError);
  FString Text;FJsonSerializer::Serialize(Report,TJsonWriterFactory<>::Create(&Text));FFileHelper::SaveStringToFile(Text,*(FPaths::ProjectSavedDir()/TEXT("LogicalCampaignViewport.json")));
 }
}
