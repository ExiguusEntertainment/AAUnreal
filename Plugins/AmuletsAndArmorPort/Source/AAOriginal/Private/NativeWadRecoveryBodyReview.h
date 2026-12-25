#pragma once
#include "CoreMinimal.h"
#include "UObject/WeakObjectPtr.h"

class ANativeWadPlayer;
class ANativeWadGuardian;

namespace NativeWadRecoveryBodyReview
{
    enum class EInput:uint8 { None, CloseBag, ClearRunes, RuneFour, RuneThree, Cast, Stop };
    struct FAttempt
    {
        int32 ManaBefore=0,ManaImmediate=0,ManaObserved=0,CastsBefore=0,CastsImmediate=0,CastsObserved=0;
        FVector PositionBefore=FVector::ZeroVector,PositionObserved=FVector::ZeroVector;
        bool Confirmed=false,MotionObserved=false;
    };
    struct FRequest {EInput Input=EInput::None;FVector Aim=FVector::ZeroVector;FString Error;};
    AAORIGINAL_API ANativeWadGuardian* FindBlocker(ANativeWadPlayer& Player,const FVector& Pending,int32 Map);
    struct AAORIGINAL_API FPush
    {
        TWeakObjectPtr<ANativeWadGuardian> Threat;
        int32 Attempts=0,Observed=0,NoMotion=0,CastsBefore=0;
        double RetryAt=0;
        FVector Before=FVector::ZeroVector;
        bool Awaiting=false,Launched=false;
        TArray<FAttempt> Audit;
        void ObserveCast(const ANativeWadPlayer& Player);
        void ObserveImmediateInput(const ANativeWadPlayer& Player);
        FRequest Next(ANativeWadPlayer& Player,ANativeWadGuardian& Blocker,double Now);
    };
}
