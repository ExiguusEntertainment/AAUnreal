#pragma once
#include "CoreMinimal.h"
class ANativeWadPlayer;
namespace NativeWadShippingReview
{
    // Explicit CLI-only rehearsal bridge: Shipping deliberately ignores ExecCmds.
    void Start();
    void Stop();
    bool IsActive();
    void Complete(ANativeWadPlayer* Player, const TCHAR* Failure);
}
