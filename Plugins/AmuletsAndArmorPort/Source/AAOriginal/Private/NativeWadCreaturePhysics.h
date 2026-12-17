#pragma once
#include "CoreMinimal.h"
class ANativeWadGuardian;
namespace NativeWadCreaturePhysics
{
 struct FEnvironment
 {
  uint16 MoveAttributes=0;int32 SourceFriction=12,Sector=INDEX_NONE;
  FVector FlowAcceleration=FVector::ZeroVector;
 };
 AAORIGINAL_API bool Query(const ANativeWadGuardian& Creature,FEnvironment& Out);
}
