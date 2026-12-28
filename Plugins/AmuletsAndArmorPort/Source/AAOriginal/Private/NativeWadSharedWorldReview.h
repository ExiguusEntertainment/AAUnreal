#pragma once

#if WITH_EDITOR
class ANativeWadLevel;

namespace NativeWadSharedWorldReview
{
    // Called only by the isolated co-op review while peers enter L30.
    // Retry until the client has received the retained world and actor state.
    bool Check(ANativeWadLevel& Level, bool bCreateFixture = true);
}
#endif
