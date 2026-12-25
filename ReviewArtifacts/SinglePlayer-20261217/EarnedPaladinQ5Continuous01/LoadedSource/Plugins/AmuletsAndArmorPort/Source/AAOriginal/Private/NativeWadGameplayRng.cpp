#include "NativeWadGameplayRng.h"
#include "NativeWadPlayer.h"
#include "NativeWadEncounter.h"
#include "NativeWadCheckpoint.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Misc/SecureHash.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "UObject/Package.h"

namespace
{
FString DomainName(EWadGameplayRng Domain)
{
    switch(Domain){case EWadGameplayRng::Combat:return TEXT("Combat/");case EWadGameplayRng::AI:return TEXT("AI/");
    case EWadGameplayRng::Loot:return TEXT("Loot/");case EWadGameplayRng::World:return TEXT("World/");
    case EWadGameplayRng::Character:return TEXT("Character/");default:return FString();}
}
bool ValidKey(const FString& Key)
{
    const bool Prefix=Key.StartsWith(TEXT("Combat/"))||Key.StartsWith(TEXT("AI/"))||Key.StartsWith(TEXT("Loot/"))
        ||Key.StartsWith(TEXT("World/"))||Key.StartsWith(TEXT("Character/"));
    if(!Prefix||Key.Len()>192||Key.EndsWith(TEXT("/"))){return false;}
    for(TCHAR C:Key){if(C<32||C==127){return false;}}return true;
}
UNativeWadGameplayRng* Find(const UObject* Context)
{UWorld* W=Context?Context->GetWorld():nullptr;return W?W->GetSubsystem<UNativeWadGameplayRng>():nullptr;}
}

bool FWadGameplayRngState::IsValid() const
{
    if(Version==0){return RootSeed==0&&CurrentSeeds.IsEmpty();}
    if(Version!=UNativeWadGameplayRng::CurrentVersion||CurrentSeeds.Num()>4096){return false;}
    for(const auto& P:CurrentSeeds){if(!ValidKey(P.Key)){return false;}}return true;
}
bool UNativeWadGameplayRng::IsAuthoritative() const{return GetWorld()&&GetWorld()->GetNetMode()!=NM_Client;}
bool UNativeWadGameplayRng::DoesSupportWorldType(const EWorldType::Type Type) const
{return Type==EWorldType::Game||Type==EWorldType::PIE||Type==EWorldType::GamePreview||Type==EWorldType::Editor||Type==EWorldType::EditorPreview;}
bool UNativeWadGameplayRng::IsRestorePending() const
{
    if(bRestoreCompleted||!GetWorld()){return false;}
    if(GetWorld()->URL.HasOption(TEXT("WadLoad"))||GetWorld()->URL.HasOption(TEXT("WadAbortQuest"))){return true;}
    const auto* GI=GetWorld()->GetGameInstance();const auto* Travel=GI?GI->GetSubsystem<UNativeWadTravelState>():nullptr;
    return Travel&&Travel->VisitedLevels.Contains(GetWorld()->URL.Map);
}
int32 UNativeWadGameplayRng::StableSeed(const FString& Identity)
{
    const FTCHARToUTF8 Bytes(*Identity);uint8 Hash[20];FSHA1::HashBuffer(Bytes.Get(),Bytes.Length(),Hash);
    return int32(uint32(Hash[0])|(uint32(Hash[1])<<8)|(uint32(Hash[2])<<16)|(uint32(Hash[3])<<24));
}
void UNativeWadGameplayRng::EnsureInitialized()
{
    if(State.Version){return;}State.Version=CurrentVersion;
    auto* GI=GetWorld()->GetGameInstance();auto* Travel=GI?GI->GetSubsystem<UNativeWadTravelState>():nullptr;
    if(!GetWorld()->URL.HasOption(TEXT("WadLoad"))&&GetWorld()->URL.Map.EndsWith(TEXT("WadTown"))
        &&Travel&&Travel->TownGameplayRng.Version==CurrentVersion&&Travel->TownGameplayRng.IsValid())
    {Restore(Travel->TownGameplayRng,FString());return;}
    FString Identity=TEXT("NativeWadGameplayRng:v1:")+GetWorld()->URL.ToString();
    const TCHAR* Explicit=GetWorld()->URL.GetOption(TEXT("WadRngSeed="),nullptr);int32 Seed=0;
    if(Explicit&&LexTryParseString(Seed,Explicit)){State.RootSeed=Seed;}
    else
    {
        // New authoritative instances receive one fresh seed. Explicit test
        // mode is deterministic by world entry context; no process/pointer key.
        if(GetWorld()->IsGameWorld()&&!FParse::Param(FCommandLine::Get(),TEXT("FixedSeed"))&&!Explicit){Identity+=TEXT("|")+FGuid::NewGuid().ToString();}
        State.RootSeed=StableSeed(Identity);
    }
}
uint32 UNativeWadGameplayRng::Draw(EWadGameplayRng Domain,const FString& Owner)
{
    const FString Key=DomainName(Domain)+Owner;
    if(!IsAuthoritative()||IsRestorePending()||!ValidKey(Key)){return 0;}EnsureInitialized();
    if(!Streams.Contains(Key))
    {
        if(Streams.Num()>=4096){return 0;}
        const int32* Saved=State.CurrentSeeds.Find(Key);
        Streams.Add(Key,FRandomStream(Saved?*Saved:StableSeed(FString::Printf(TEXT("%d/"),State.RootSeed)+Key)));
    }
    const uint32 Result=Streams.FindChecked(Key).GetUnsignedInt();
    if(GetWorld()->URL.Map.EndsWith(TEXT("WadTown")))
    {if(auto* GI=GetWorld()->GetGameInstance()){if(auto* Travel=GI->GetSubsystem<UNativeWadTravelState>()){Travel->TownGameplayRng=Capture();}}}
    return Result;
}
FWadGameplayRngState UNativeWadGameplayRng::Capture()
{
    EnsureInitialized();auto Result=State;
    for(const auto& P:Streams){Result.CurrentSeeds.Add(P.Key,P.Value.GetCurrentSeed());}return Result;
}
bool UNativeWadGameplayRng::Restore(const FWadGameplayRngState& Saved,const FString& LegacyIdentity)
{
    if(!IsAuthoritative()||!Saved.IsValid()){return false;}
    FWadGameplayRngState Replacement=Saved;
    if(Saved.Version==0){Replacement.Version=CurrentVersion;Replacement.RootSeed=StableSeed(TEXT("NativeWadLegacyRng:v1:")+LegacyIdentity);}
    TMap<FString,FRandomStream> ReplacementStreams;
    for(const auto& P:Replacement.CurrentSeeds){ReplacementStreams.Add(P.Key,FRandomStream(P.Value));}
    State=MoveTemp(Replacement);Streams=MoveTemp(ReplacementStreams);bRestoreCompleted=true;return true;
}
bool NativeWadGameplayRng::HasAuthority(const UObject* Context)
{const auto* R=Find(Context);return R&&R->IsAuthoritative();}
bool NativeWadGameplayRng::IsRestorePending(const UObject* Context)
{const auto* R=Find(Context);return R&&R->IsRestorePending();}
FString NativeWadGameplayRng::ActorIdentity(const AActor& Actor)
{
    if(const auto* Player=Cast<ANativeWadPlayer>(&Actor)){return FString::Printf(TEXT("Player:%d:%s"),Player->GetCharacterSlot(),*Player->GetCharacterName());}
    // First tags are the stable native map/checkpoint and generator-pool IDs.
    const FString Base=!Actor.Tags.IsEmpty()?Actor.Tags[0].ToString():Actor.GetFName().ToString();
    if(const auto* Creature=Cast<ANativeWadGuardian>(&Actor))
    {return Base+FString::Printf(TEXT("#%d:life:%d"),Creature->GetLookSourceType(),Creature->GetCreatureLife());}
    // Test/standalone actors without a native map still have a stable name;
    // never use pointer addresses or process IDs as seeds.
    return Base;
}
uint32 NativeWadGameplayRng::Draw(const UObject* Context,EWadGameplayRng Domain,const FString& Owner)
{auto* R=Find(Context);return R?R->Draw(Domain,Owner):0;}
uint32 NativeWadGameplayRng::Draw(const AActor* Actor,EWadGameplayRng Domain)
{return Actor?Draw(Actor,Domain,ActorIdentity(*Actor)):0;}
int32 NativeWadGameplayRng::Range(const UObject* Context,EWadGameplayRng Domain,const FString& Owner,int32 Min,int32 Max)
{if(Max<=Min){return Min;}const uint64 Span=uint64(int64(Max)-Min)+1;return int32(int64(Min)+int64((uint64(Draw(Context,Domain,Owner))*Span)>>32));}
int32 NativeWadGameplayRng::Range(const AActor* Actor,EWadGameplayRng Domain,int32 Min,int32 Max)
{return Actor?Range(Actor,Domain,ActorIdentity(*Actor),Min,Max):Min;}
FWadGameplayRngState NativeWadGameplayRng::Capture(const UObject* Context)
{
    if(auto* R=Find(Context)){return R->Capture();}
    // Read-only saved-map inspection can use an inactive asset world whose
    // subsystem collection is not initialized. It owns no gameplay draws.
    FWadGameplayRngState State;const auto* W=Context?Context->GetWorld():nullptr;
    if(W&&!W->IsGameWorld()){State.Version=UNativeWadGameplayRng::CurrentVersion;State.RootSeed=UNativeWadGameplayRng::StableSeed(TEXT("EditorCapture|")+W->GetOutermost()->GetName());}
    return State;
}
bool NativeWadGameplayRng::Restore(const UObject* Context,const FWadGameplayRngState& State,const FString& LegacyIdentity)
{auto* R=Find(Context);return R&&R->Restore(State,LegacyIdentity);}
NativeWadGameplayRng::FRestoreTransaction::FRestoreTransaction(const UObject* Context,const FWadGameplayRngState& Saved,const FString& LegacyIdentity)
{
    Rng=Find(Context);if(!Rng){return;}Before=Rng->Capture();bWasRestored=Rng->bRestoreCompleted;bValid=Rng->Restore(Saved,LegacyIdentity);
}
NativeWadGameplayRng::FRestoreTransaction::~FRestoreTransaction()
{
    if(!Rng||!bValid||bCommitted){return;}
    Rng->State=Before;Rng->Streams.Reset();for(const auto& P:Before.CurrentSeeds){Rng->Streams.Add(P.Key,FRandomStream(P.Value));}Rng->bRestoreCompleted=bWasRestored;
}
