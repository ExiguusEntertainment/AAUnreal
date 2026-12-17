#include "NativeWadCreaturePhysics.h"
#include "NativeWadCreatureDeath.h"
#include "NativeWadCreatureTerrain.h"
#include "NativeWadSpriteLighting.h"
#include "NativeWadEncounter.h"
#include "NativeWadLevel.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/PlatformTime.h"
namespace
{
 struct FFootprintCache
 {TWeakObjectPtr<ANativeWadLevel> Level;FVector2D XY;double Radius=0;int32 Count=0;TArray<int32> Sectors;};
 TMap<TWeakObjectPtr<const ANativeWadGuardian>,FFootprintCache> Footprints;
}
bool NativeWadCreaturePhysics::Query(const ANativeWadGuardian& Creature,FEnvironment& Out)
{
 Out=FEnvironment();if(Creature.IsHidden()||(Creature.IsDefeated()&&(Creature.GetEncounterProfile().bDipper||NativeWadCreatureDeath::Rules(Creature.GetLookSourceType()).Logic==NativeWadCreatureDeath::ELogic::Sink))){return false;}
 const auto* Descriptor=NativeWadObjectMetadata::Find(Creature.GetLookSourceType());if(!Descriptor){return false;}
 const TActorIterator<ANativeWadLevel> It(Creature.GetWorld());if(!It){return false;}const auto& Level=**It;
 const auto* Capsule=Creature.GetCapsuleComponent();const auto* Movement=Creature.GetCharacterMovement();if(!Capsule||!Movement){return false;}
 const FVector Position=Creature.GetActorLocation();auto& Cache=Footprints.FindOrAdd(&Creature);
 const FVector2D XY(Position);const double Radius=Capsule->GetScaledCapsuleRadius();
 if(Cache.Level.Get()!=&Level||Cache.XY!=XY||Cache.Radius!=Radius||Cache.Count!=Level.GetSectors().Num())
 {
  Cache.Level=const_cast<ANativeWadLevel*>(&Level);Cache.XY=XY;Cache.Radius=Radius;Cache.Count=Level.GetSectors().Num();Cache.Sectors.Reset();
  NativeWadCreatureTerrain::GetSquareSectors(Level,Position,Radius,Cache.Sectors);
 }
 double Highest=-DBL_MAX;
 for(int32 Sector:Cache.Sectors)
 {if(Level.GetWalkingHeight(Sector)>Highest){Highest=Level.GetWalkingHeight(Sector);Out.Sector=Sector;}}
 if(!Level.GetSectors().IsValidIndex(Out.Sector)){return false;}
 const auto& Sector=Level.GetSectors()[Out.Sector];if(!Sector.Floor){return false;}
 Out.MoveAttributes=Descriptor->MoveAttributes;
 // Ordinary lethal CRELOGIC clears IGNORE_GRAVITY; dead update clears
 // IGNORE_Z_UPDATES. Retain authored friction, flow and low-gravity flags.
 if(Creature.IsDefeated()){Out.MoveAttributes&=~uint16(0x0008|0x2000);}
 Out.SourceFriction=(Out.MoveAttributes&0x0010)?12:Sector.SourceFriction;
 FVector Feet=Position-FVector(0,0,Capsule->GetScaledCapsuleHalfHeight());
 // Remove only the actual walkable support clearance maintained by UE. A
 // higher solid object still keeps the feet above the liquid and prevents flow.
 if(Movement->IsMovingOnGround()&&Movement->CurrentFloor.IsWalkableFloor())
 {Feet.Z-=FMath::Max(0.f,Movement->CurrentFloor.FloorDist);}
 const double SourceFeet=FMath::FloorToDouble(Level.GetActorTransform().InverseTransformPosition(Feet).Z);
 const bool InLiquid=SourceFeet<=Sector.Floor->GetRelativeLocation().Z;
 if(!(Out.MoveAttributes&0x4000)&&(!(Sector.bWater||Sector.bLava)||InLiquid))
 {
  // OBJMOVE.C: XV += xVelAdd<<12 per source tick; XY advance divides by 8.
  constexpr double AccelerationPerUnit=70.0*70.0/(16.0*8.0);
  Out.FlowAcceleration=Level.GetActorTransform().TransformVectorNoScale(FVector(Sector.FlowImpulse,0))*AccelerationPerUnit;
 }
 static double NextCleanup=0;const double Now=FPlatformTime::Seconds();
 if(Now>=NextCleanup)
 {NextCleanup=Now+1;for(auto C=Footprints.CreateIterator();C;++C){if(!C.Key().IsValid()||!C.Value().Level.IsValid()){C.RemoveCurrent();}}}
 return true;
}
