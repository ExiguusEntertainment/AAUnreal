#pragma once
#include "CoreMinimal.h"
#include "DummyViewport.h"
class APlayerController;class UWorld;
namespace NativeWadLogicalCampaignViewport
{
 class FViewport final:public FDummyViewport
 {
 public:
  explicit FViewport(FViewportClient* Client):FDummyViewport(Client){SizeX=640;SizeY=400;}
  int32 GetMouseX()const override{return Mouse.X;}int32 GetMouseY()const override{return Mouse.Y;}
  void GetMousePos(FIntPoint& Out,const bool Local=true)override{Out=Mouse;}
  void SetMouse(int32 X,int32 Y)override{Mouse={FMath::Clamp(X,0,639),FMath::Clamp(Y,0,399)};}
  void InitRHI(FRHICommandListBase&)override{++UnexpectedRhiInitializations;}
  int32 UnexpectedRhiInitializations=0;
 private:FIntPoint Mouse{320,200};
 };
 AAORIGINAL_API bool ValidateProjection(APlayerController& Player,FString& Error);
 bool Begin(UWorld& World,const FString& Mode);
 bool Check(UWorld& World);
 void Stop();
}
