#include "NativeWadCreatureDeath.h"
#include "NativeWadEncounter.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"

NativeWadCreatureDeath::FRules NativeWadCreatureDeath::Rules(int32 Type)
{
 switch(Type)
 {
 case 31: case 88: case 89: case 886: case 887: case 888: case 889: case 890: case 891: case 892: case 1003: case 1010: case 1015: case 1021: case 1026: case 1036: case 4000: case 4001: case 4002: case 4003: case 4004: case 4005: case 4006: case 4007: case 4008: case 4009: case 4010: case 4011: case 4012: case 4013: case 4014: case 4015: case 4016: case 4017: case 4018: case 4019: case 4020: case 4090:return {true,ELogic::None};
 case 1001: case 1002: case 1005: case 1006: case 1007: case 1008: case 1009: case 1011: case 1014: case 1016: case 1017: case 1018: case 1019: case 1020: case 1023: case 1025: case 1032: case 1033: case 1034: case 1035: case 1037: case 3000: case 3001: case 3002: case 3003: case 4080: case 16368: case 24560: case 33787: case 33803: case 37866: case 37883: case 46075: case 50158: case 54268:return {true,ELogic::Decay};
 case 1012: case 1022: case 37886:return {true,ELogic::Sink};
 default:return {};
 }
}
TArray<int32> NativeWadCreatureDeath::RegisteredTypes()
{return {31,88,89,886,887,888,889,890,891,892,1003,1010,1015,1021,1026,1036,4000,4001,4002,4003,4004,4005,4006,4007,4008,4009,4010,4011,4012,4013,4014,4015,4016,4017,4018,4019,4020,4090,1001,1002,1005,1006,1007,1008,1009,1011,1014,1016,1017,1018,1019,1020,1023,1025,1032,1033,1034,1035,1037,3000,3001,3002,3003,4080,16368,24560,33787,33803,37866,37883,46075,50158,54268,1012,1022,37886};}
bool NativeWadCreatureDeath::Validate(const FWadSourceCreatureDeathState& S,bool Defeated)
{
 if(S.PhysicsVersion<0||S.PhysicsVersion>1||S.Velocity.ContainsNaN()||S.Velocity.SizeSquared()>1.e12){return false;}
 if(S.PhysicsVersion==0&&(!S.Velocity.IsZero()||S.bGrounded)){return false;}
 if(S.PhysicsVersion==1&&(!Defeated||S.Phase==EWadSourceDeathPhase::Removed)){return false;}
 if(S.Version==0){return S.PhysicsVersion==0&&S.Phase==EWadSourceDeathPhase::Alive&&S.Age==0&&!S.bStarted;}
 if(S.Version!=1||uint8(S.Phase)>uint8(EWadSourceDeathPhase::Removed)||!FMath::IsFinite(S.Age)||S.Age<0||S.Age>60){return false;}
 if(!S.bStarted&&S.Age!=0){return false;}
 if(!Defeated){return S.Phase==EWadSourceDeathPhase::Alive&&S.Age==0&&!S.bStarted;}
 return S.Phase!=EWadSourceDeathPhase::Alive&&(S.Phase!=EWadSourceDeathPhase::Dying||S.Age<60);
}
bool ANativeWadGuardian::HasSourceCreatureState()const
{return NativeWadCreatureDeath::Rules(GetLookSourceType()).Registered&&SourceDeathState.HasExtraData();}
bool ANativeWadGuardian::RestoreSourceDeathState(const FWadSourceCreatureDeathState& Saved)
{
 if(!NativeWadCreatureDeath::Validate(Saved,IsDefeated())){return false;}
 SourceDeathState=Saved;
 if(Saved.Version==0)
 {
  SourceDeathState=FWadSourceCreatureDeathState::Alive();
  if(IsDefeated())
  {
   // Old static corpses have no reconstructible death age: preserve them as
   // settled detached corpses. Existing sink poses retain their real path.
   SourceDeathState.Phase=IsHidden()?EWadSourceDeathPhase::Removed:
    NativeWadCreatureDeath::Rules(GetLookSourceType()).Logic==NativeWadCreatureDeath::ELogic::Sink?EWadSourceDeathPhase::Dying:EWadSourceDeathPhase::Corpse;
  }
 }
 if(SourceDeathState.Phase==EWadSourceDeathPhase::Removed){SetSpawned(false);return true;}
 if(!ActorHasTag(TEXT("WadDayNightExcluded")))
 {
  SetSpawned(true);
  if(IsDefeated())
  {
   ConfigureSourceCorpsePhysics();
   if(Saved.PhysicsVersion==1&&HasConfiguredSourceCorpsePhysics())
   {
    GetCharacterMovement()->Velocity=Saved.Velocity;
    FFindFloorResult Floor;GetCharacterMovement()->FindFloor(GetActorLocation(),Floor,false);
    GetCharacterMovement()->SetMovementMode(Saved.bGrounded&&Floor.IsWalkableFloor()?MOVE_Walking:MOVE_Falling);
   }
  }
  else
  {
   RestoreSourceLivingCollision();
   GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);Sprite->SetMaterial(0,StandingMaterial);
   if(GetCharacterMovement()->MovementMode==MOVE_None){GetCharacterMovement()->SetMovementMode(Profile.bCanFly?(EarthboundSeconds>0?MOVE_Falling:MOVE_Flying):MOVE_Walking);}
  }
 }
 return true;
}
void ANativeWadGuardian::TickSourceDeath(float Delta)
{
 if(!FMath::IsFinite(Delta)||Delta<=0||SourceDeathState.Phase!=EWadSourceDeathPhase::Dying){return;}
 const auto Rule=NativeWadCreatureDeath::Rules(GetLookSourceType());
 if(Rule.Logic==NativeWadCreatureDeath::ELogic::Sink)
 {
  SourceDeathState.bStarted=true;TickDipper(Delta,false);
  if(IsHidden()){SourceDeathState.Phase=EWadSourceDeathPhase::Removed;SetSpawned(false);}return;
 }
 if(Rule.Logic==NativeWadCreatureDeath::ELogic::None)
 {SourceDeathState.bStarted=true;SourceDeathState.Phase=EWadSourceDeathPhase::Corpse;return;}
 // CRELOGIC.C records timeOfDeath on the first positive dead update.
 if(!SourceDeathState.bStarted){SourceDeathState.bStarted=true;return;}
 SourceDeathState.Age=FMath::Min(60.0,SourceDeathState.Age+double(Delta));
 if(SourceDeathState.Age>=60){SourceDeathState.Phase=EWadSourceDeathPhase::Removed;SetSpawned(false);}
}
