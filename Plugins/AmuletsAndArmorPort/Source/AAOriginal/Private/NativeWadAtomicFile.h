#pragma once

#include "CoreMinimal.h"

namespace NativeWadAtomicFile
{
    // Windows only. The caller owns routing/directory creation. Publish a fully
    // flushed same-directory generation without first deleting the old file.
    AAORIGINAL_API bool Save(const FString& AbsolutePath, const TArray<uint8>& Bytes);
}
