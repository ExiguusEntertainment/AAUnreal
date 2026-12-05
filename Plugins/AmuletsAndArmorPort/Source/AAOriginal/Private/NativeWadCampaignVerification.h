#pragma once
#include "CoreMinimal.h"
class UWorld;
class FJsonObject;
class UNativeWadTownData;
// Observe attaches before normal creation. Reload uses its actual final alias.
bool StartNativeWadCampaignVerification(UWorld* World,const FString& OutputPath,const FString& Mode);
AAORIGINAL_API bool ValidateNativeWadCampaignRuns(const FJsonObject& Proof,const UNativeWadTownData& Data,FString& Error);
namespace WadCampaignVerification
{
    // A run may start at the source-authorized resume map. Within that run the
    // authored quest chain remains ordered; repeating a quest starts a new run.
    inline bool AppendRunMap(const TArray<int32>& SourceMaps,TArray<int32>& Visits,int32 Map)
    {
        const int32 Index=SourceMaps.Find(Map);
        if(Index==INDEX_NONE||(!Visits.IsEmpty()&&Index!=SourceMaps.Find(Visits.Last())+1)){return false;}
        Visits.Add(Map);return true;
    }
}
