#pragma once
#include "NativeWadGameplayRng.h"
#include "GameFramework/Actor.h"

// Explicit deterministic branch fixtures. This selects an existing authoritative
// actor/domain current seed; cosmetics and unrelated owner streams are untouched.
namespace NativeWadGameplayRngFixture
{
inline bool Seed(AActor& Actor,EWadGameplayRng Domain,int32 CurrentSeed)
{
    FString Prefix;
    switch(Domain){case EWadGameplayRng::Combat:Prefix=TEXT("Combat/");break;case EWadGameplayRng::AI:Prefix=TEXT("AI/");break;
        case EWadGameplayRng::Loot:Prefix=TEXT("Loot/");break;case EWadGameplayRng::World:Prefix=TEXT("World/");break;
        case EWadGameplayRng::Character:Prefix=TEXT("Character/");break;default:return false;}
    auto State=NativeWadGameplayRng::Capture(&Actor);
    if(State.Version!=UNativeWadGameplayRng::CurrentVersion){return false;}
    State.CurrentSeeds.Add(Prefix+NativeWadGameplayRng::ActorIdentity(Actor),CurrentSeed);
    return NativeWadGameplayRng::Restore(&Actor,State,FString());
}
// Independent reference for the documented v1 multiply-high interval mapping.
inline int32 ReferenceRange(FRandomStream& Stream,int32 Min,int32 Max)
{return Max<=Min?Min:int32(int64(Min)+int64((uint64(Stream.GetUnsignedInt())*(uint64(int64(Max)-Min)+1))>>32));}
}
