#include "NativeWadRecoveryBodyReview.h"
#include "NativeWadPlayer.h"
#include "NativeWadEncounter.h"
#include "NativeWadRules.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"

namespace NativeWadRecoveryBodyReview
{
    ANativeWadGuardian* FindBlocker(ANativeWadPlayer& Player,const FVector& Pending,int32 Map)
    {
        const auto* Capsule=Player.GetCapsuleComponent();const FVector Start=Player.GetActorLocation();
        FHitResult Hit;FCollisionQueryParams Query(SCENE_QUERY_STAT(RecoveryPhysicalBody),false,&Player);Query.bFindInitialOverlaps=false;
        if(!Player.GetWorld()->SweepSingleByChannel(Hit,Start,FVector(Pending.X,Pending.Y,Start.Z),FQuat::Identity,
            ECC_Pawn,Capsule->GetCollisionShape(),Query,FCollisionResponseParams(Capsule->GetCollisionResponseToChannels()))||Hit.Distance>=96){return nullptr;}
        auto* Body=Cast<ANativeWadGuardian>(Hit.GetActor());
        if(!Body||Body->IsDefeated()||Body->IsHidden()||Body->GetEncounterProfile().RailStart!=Body->GetEncounterProfile().RailEnd){return nullptr;}
        const int32 Type=Body->GetSourceType();
        return (Map==12&&Type==1025)||(Map==22&&(Type==1019||Type==33787||Type==46075))?Body:nullptr;
    }
    void FPush::ObserveCast(const ANativeWadPlayer& Player)
    {
        // The body may clear the corridor before the next retry is due. Keep
        // observing that real target even when no further Push is requested.
        if(!Audit.IsEmpty())
        {
            if(const auto* Body=Threat.Get())
            {
                auto& Event=Audit.Last();Event.PositionObserved=Body->GetActorLocation();
                Event.MotionObserved=Event.Confirmed&&FVector::DistSquared(Event.PositionObserved,Event.PositionBefore)>=1;
            }
        }
        if(!Awaiting){return;}
        Launched=Player.GetSuccessfulCasts()>CastsBefore;Awaiting=false;
        if(!Audit.IsEmpty())
        {
            auto& Event=Audit.Last();Event.ManaObserved=Player.GetMana();Event.CastsObserved=Player.GetSuccessfulCasts();Event.Confirmed=Launched;
            Event.MotionObserved=Event.Confirmed&&FVector::DistSquared(Event.PositionObserved,Event.PositionBefore)>=1;
        }
        UE_LOG(LogTemp,Display,TEXT("Recovery Push request %d native cast confirmed %d; mana %d, feedback %s."),Attempts,Launched,Player.GetMana(),*Player.GetInteractionMessage());
    }
    void FPush::ObserveImmediateInput(const ANativeWadPlayer& Player)
    {if(!Audit.IsEmpty()){Audit.Last().ManaImmediate=Player.GetMana();Audit.Last().CastsImmediate=Player.GetSuccessfulCasts();}}
    FRequest FPush::Next(ANativeWadPlayer& Player,ANativeWadGuardian& Blocker,double Now)
    {
        if(Threat.Get()!=&Blocker){Threat=&Blocker;Attempts=0;RetryAt=0;Observed=0;NoMotion=0;Audit.Reset();}
        if(Now<RetryAt){return {};}
        if(Observed!=Attempts)
        {
            Observed=Attempts;
            if(!Audit.IsEmpty()){Audit.Last().PositionObserved=Blocker.GetActorLocation();Audit.Last().MotionObserved=Launched&&FVector::DistSquared(Blocker.GetActorLocation(),Before)>=1;}
            if(Launched){NoMotion=FVector::DistSquared(Blocker.GetActorLocation(),Before)<1?NoMotion+1:0;}
            if(NoMotion>=2){return {EInput::Stop,{},TEXT("two ordinary Push casts produced no actual blocker movement")};}
        }
        if(Attempts>=12){return {EInput::Stop,{},TEXT("physical recovery blocker exhausted twelve ordinary owned Push casts")};}
        const NativeWadRules::FWadSpell* Spell=nullptr;
        for(const auto& Row:NativeWadRules::SupportedSpells)
        {if(Row.School==NativeWadRules::ESpellSchool::Cleric&&FCString::Strcmp(Row.Runes,TEXT("43"))==0){Spell=&Row;break;}}
        if(!Spell){return {EInput::Stop,{},TEXT("source Cleric Push definition is unavailable")};}
        const FString Runes=Player.GetRunes();const int32 Remaining=Spell->Mana+(Runes==TEXT("43")?0:Runes==TEXT("4")?25:50);
        if(!Player.HasRune(3)||!Player.HasRune(4)||Player.GetMana()<=1050+Remaining){return {};}
        if(Player.IsInventoryOpen()){return {EInput::CloseBag};}
        if(Runes.IsEmpty()){return {EInput::RuneFour};}
        if(Runes==TEXT("4")){return {EInput::RuneThree};}
        if(Runes!=TEXT("43")){return {EInput::ClearRunes};}
        Before=Blocker.GetActorLocation();CastsBefore=Player.GetSuccessfulCasts();Awaiting=true;Launched=false;
        RetryAt=Now+0.75;++Attempts;
        auto& Event=Audit.AddDefaulted_GetRef();Event.ManaBefore=Event.ManaImmediate=Event.ManaObserved=Player.GetMana();
        Event.CastsBefore=Event.CastsImmediate=Event.CastsObserved=CastsBefore;Event.PositionBefore=Event.PositionObserved=Before;
        return {EInput::Cast,Before+FVector::UpVector*Blocker.GetCapsuleComponent()->GetScaledCapsuleHalfHeight()*0.65};
    }
}
