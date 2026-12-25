#pragma once
#include "CoreMinimal.h"
#include "NativeWadCreatureDeath.generated.h"
UENUM()
enum class EWadSourceDeathPhase:uint8 {Alive,Dying,Corpse,Removed};
USTRUCT()
struct AAORIGINAL_API FWadSourceCreatureDeathState
{
 GENERATED_BODY()
 UPROPERTY() int32 Version=0;
 UPROPERTY() EWadSourceDeathPhase Phase=EWadSourceDeathPhase::Alive;
 UPROPERTY() double Age=0;
 UPROPERTY() bool bStarted=false;
 UPROPERTY() int32 PhysicsVersion=0;
 UPROPERTY() FVector Velocity=FVector::ZeroVector;
 UPROPERTY() bool bGrounded=false;
 static FWadSourceCreatureDeathState Alive(){FWadSourceCreatureDeathState S;S.Version=1;return S;}
 bool HasExtraData()const{return Phase==EWadSourceDeathPhase::Alive||Phase==EWadSourceDeathPhase::Dying;}
};
namespace NativeWadCreatureDeath
{
 enum class ELogic:uint8 {None,Decay,Sink};
 struct FRules {bool Registered=false;ELogic Logic=ELogic::None;};
 AAORIGINAL_API FRules Rules(int32 FullType);
 AAORIGINAL_API TArray<int32> RegisteredTypes();
 AAORIGINAL_API bool Validate(const FWadSourceCreatureDeathState& State,bool Defeated);
}
