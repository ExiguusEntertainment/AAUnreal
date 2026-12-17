#pragma once
#include "CoreMinimal.h"
struct FWadSourceObjectDescriptor;
#if WITH_EDITOR
namespace NativeWadCorpseMetadata
{bool Populate(int32 Type,const FString& Header,const FString& List,FWadSourceObjectDescriptor& Descriptor,FString& Error);}
#endif
