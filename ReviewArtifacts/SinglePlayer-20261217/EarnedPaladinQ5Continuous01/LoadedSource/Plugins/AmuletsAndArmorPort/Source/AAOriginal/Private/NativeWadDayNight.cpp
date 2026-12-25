#include "NativeWadDayNight.h"
#include "NativeWadLevel.h"
#include "NativeWadEncounter.h"
#include "NativeWadCheckpoint.h"
#include "EngineUtils.h"

bool NativeWadDayNight::IsDayAtSourceTicks(uint32 Ticks,uint32 Offset)
{
    // MAP.C MapIsDay uses this mask as both mask and divisor, not 0x80000.
    const uint32 Minutes=(((Ticks+Offset)&0x7ffffu)*1440u)/0x7ffffu;
    const uint32 Hour=Minutes/60;
    return !(Hour>=14&&Hour<=28);
}
bool NativeWadDayNight::IsDayAtCivilHour(double Hours)
{
    if(!FMath::IsFinite(Hours)){return true;}
    // Native clock is civil time; source phase zero denotes 06:00.
    const double Phase=FMath::Fmod(FMath::Fmod(Hours-6.0,24.0)+24.0,24.0);
    return FMath::FloorToInt(Phase)<14;
}
bool NativeWadDayNight::PlaceAuthoredObject(bool SpecialMap,bool Creature,uint16 AccData,bool Day)
{return !SpecialMap||!Creature||((AccData==0)==Day);}

void ANativeWadLevel::ConfigureSourceDayNightCreatures(bool Enabled,const TMap<FName,uint16>& AccData)
{
    bSourceDayNightCreatures=Enabled;SourceDayNightCreatureAccData=AccData;
    DayNightSelectionVersion=0;DayNightExcludedCreatures.Reset();
}
void ANativeWadLevel::ApplySourceDayNightExclusions()
{
    for(TActorIterator<ANativeWadGuardian> It(GetWorld());It;++It)
    {
        if(It->Tags.IsEmpty()){continue;}
        const bool WasExcluded=It->Tags.Contains(NativeWadDayNight::ExcludedTag);
        const bool Excluded=DayNightExcludedCreatures.Contains(It->Tags[0]);
        It->Tags.Remove(NativeWadDayNight::ExcludedTag);
        if(Excluded){It->Tags.Add(NativeWadDayNight::ExcludedTag);It->SetSpawned(false);}
        else if(WasExcluded){It->SetSpawned(true);}
    }
}
void ANativeWadLevel::InitializeSourceDayNightSelection()
{
    if(!bSourceDayNightCreatures||DayNightSelectionVersion!=0){return;}
    bSourceArrivalDay=NativeWadDayNight::IsDayAtCivilHour(GetTimeOfDayHours());
    DayNightSelectionVersion=1;DayNightExcludedCreatures.Reset();
    for(const auto& Pair:SourceDayNightCreatureAccData)
    {if(!NativeWadDayNight::PlaceAuthoredObject(true,true,Pair.Value,bSourceArrivalDay)){DayNightExcludedCreatures.Add(Pair.Key);}}
    ApplySourceDayNightExclusions();
}
bool ANativeWadLevel::ValidateSourceDayNightCheckpoint(const FWadLevelCheckpoint& State) const
{
    if(State.DayNightSelectionVersion==0){return State.DayNightExcludedCreatures.IsEmpty();}
    if(State.DayNightSelectionVersion!=1||!bSourceDayNightCreatures){return false;}
    TSet<FName> Expected;
    for(const auto& Pair:SourceDayNightCreatureAccData)
    {if(!NativeWadDayNight::PlaceAuthoredObject(true,true,Pair.Value,State.bSourceArrivalDay)){Expected.Add(Pair.Key);}}
    if(Expected.Num()!=State.DayNightExcludedCreatures.Num()){return false;}
    for(const FName Name:Expected)
    {if(!State.DayNightExcludedCreatures.Contains(Name)||State.Encounters.Contains(Name)){return false;}}
    return true;
}
void ANativeWadLevel::RestoreSourceDayNightSelection(const FWadLevelCheckpoint& State)
{
    // A legacy checkpoint already owns its actor census. Never retroactively
    // apply the new arrival filter to that completed or partially played world.
    DayNightSelectionVersion=State.DayNightSelectionVersion;
    bSourceArrivalDay=State.bSourceArrivalDay;
    DayNightExcludedCreatures=State.DayNightExcludedCreatures;
    if(State.DayNightSelectionVersion==0)
    {
        for(TActorIterator<ANativeWadGuardian> It(GetWorld());It;++It)
        {
            if(It->Tags.IsEmpty()||!It->ActorHasTag(NativeWadDayNight::ExcludedTag)){continue;}
            It->Tags.Remove(NativeWadDayNight::ExcludedTag);
            // Restore only lives actually recorded by the older checkpoint.
            // Clearing the new arrival filter must not resurrect an absent life.
            // Generator state restoration can still release its own saved pool.
            It->SetSpawned(State.Encounters.Contains(It->Tags[0]));
        }
        return;
    }
    ApplySourceDayNightExclusions();
}
