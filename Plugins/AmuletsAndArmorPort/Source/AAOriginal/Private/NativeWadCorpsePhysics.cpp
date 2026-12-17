#include "NativeWadCorpsePhysics.h"
#include "NativeWadEncounter.h"
#include "NativeWadLevel.h"
#include "NativeWadSpriteLighting.h"
#include "NativeWadArt.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInterface.h"
#include "GameFramework/CharacterMovementComponent.h"
bool NativeWadCorpsePhysics::Attributes(const ANativeWadGuardian& Creature,UMaterialInterface* Downed,int32& Attributes)
{
 const auto* D=NativeWadObjectMetadata::FindDeath(Creature.GetLookSourceType());if(!D||!D->bHasDeathFrames){return false;}
 Attributes=D->DeathFinalAttributes;
 if(Downed)
 {
  TArray<UTexture*> Textures;Downed->GetUsedTextures(Textures,EMaterialQualityLevel::High,true,ERHIFeatureLevel::SM5,true);
  for(UTexture* T:Textures)
  {
   const auto* Texture=Cast<UTexture2D>(T);const auto* Source=Texture?NativeWadArt::GetSource(*Texture):nullptr;
   if(!Source||Source->Encoding!=EWadArtEncoding::Sprite){continue;}
   const FString Key=Source->ResourcePath.Replace(TEXT("\\"),TEXT("/")).ToUpper();
   if(const auto* Found=D->DeathPictureAttributes.Find(Key)){Attributes=*Found;return true;}
  }
 }
 // A custom/missing material retains its art; physical fallback is the
 // declared original final death frame, never guessed from its RGB/name.
 return true;
}
void ANativeWadGuardian::RestoreSourceLivingCollision()
{
 if(bSourceLivingCollisionSaved){GetCapsuleComponent()->SetCollisionResponseToChannels(SourceLivingCollision);bSourceLivingCollisionSaved=false;}
}
void ANativeWadGuardian::ConfigureSourceCorpsePhysics()
{
 auto* Movement=GetCharacterMovement();auto* Capsule=GetCapsuleComponent();
 if(!IsDefeated()||SourceDeathState.Phase==EWadSourceDeathPhase::Removed){return;}
 const auto Rule=NativeWadCreatureDeath::Rules(GetLookSourceType());int32 Attributes=0;
 if(Rule.Logic==NativeWadCreatureDeath::ELogic::Sink||Profile.bDipper||!NativeWadCorpsePhysics::Attributes(*this,DownedMaterial,Attributes))
 {Movement->DisableMovement();Capsule->SetCollisionEnabled(ECollisionEnabled::NoCollision);return;}
 if(Attributes&0x1000){SourceDeathState.Phase=EWadSourceDeathPhase::Removed;SetSpawned(false);return;}
 if(!bSourceLivingCollisionSaved){SourceLivingCollision=Capsule->GetCollisionResponseToChannels();bSourceLivingCollisionSaved=true;}
 Capsule->SetCollisionResponseToChannels(SourceLivingCollision);Capsule->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
 const bool Passable=(Attributes&(0x0001|0x2000))!=0;
 Capsule->SetCollisionResponseToChannel(ECC_Pawn,Passable?ECR_Ignore:ECR_Block);
 Capsule->SetCollisionResponseToChannel(ECC_Visibility,Passable?ECR_Ignore:ECR_Block);
 Capsule->SetCollisionResponseToChannel(ECC_WorldStatic,ECR_Block);Capsule->SetCollisionResponseToChannel(ECC_WorldDynamic,ECR_Block);
 const auto* Definition=NativeWadObjectMetadata::Find(GetLookSourceType());const bool Floats=Definition&&(Definition->MoveAttributes&0x0100);
 Capsule->SetCollisionResponseToChannel(ANativeWadLevel::WaterSurfaceChannel,Floats?ECR_Block:ECR_Ignore);
 Capsule->SetCollisionResponseToChannel(ANativeWadLevel::LavaSurfaceChannel,Floats?ECR_Block:ECR_Ignore);
 ConsumeMovementInputVector();Movement->StopActiveMovement();
 const bool Grounded=Movement->IsMovingOnGround()&&Movement->CurrentFloor.IsWalkableFloor();
 Movement->SetMovementMode(Grounded?MOVE_Walking:MOVE_Falling);
}
bool ANativeWadGuardian::HasConfiguredSourceCorpsePhysics()const
{
 // Only the supported normal-movement branch caches living collision. A
 // metadata-missing/sink fallback must never become physical on reload.
 const auto* Movement=GetCharacterMovement();
 return bSourceLivingCollisionSaved&&IsDefeated()&&!IsHidden()&&SourceDeathState.Phase!=EWadSourceDeathPhase::Removed
  &&GetCapsuleComponent()->GetCollisionEnabled()!=ECollisionEnabled::NoCollision
  &&(Movement->MovementMode==MOVE_Walking||Movement->MovementMode==MOVE_Falling);
}
FWadSourceCreatureDeathState ANativeWadGuardian::GetSourceDeathState()const
{
 auto S=SourceDeathState;
 if(HasConfiguredSourceCorpsePhysics())
 {S.PhysicsVersion=1;S.Velocity=GetCharacterMovement()->Velocity;S.bGrounded=GetCharacterMovement()->IsMovingOnGround();}
 else{S.PhysicsVersion=0;S.Velocity=FVector::ZeroVector;S.bGrounded=false;}return S;
}
