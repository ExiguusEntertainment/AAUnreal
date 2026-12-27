#include "NativeWadCampaignRetry.h"
#include "NativeWadCheckpoint.h"
#include "NativeWadDeathDrops.h"
#include "NativeWadPlayer.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Json.h"
#include "UObject/ObjectKey.h"

namespace NativeWadCampaignRetry
{
    // Source: CLIENT.C ClientDied/ClientDropAll (3077..3179) drops owned
    // equipment, bolts and loose coins; keyboard release at 1875 calls
    // ClientRevive, which teleports to a current-map start (3182..3228).
    // NativeWadPlayer.cpp JumpOrRevive is bound to Space press and additionally
    // rejects an occupied/closed entrance. This controller follows that existing
    // production path; its pause, limits and no-progress rules are review policy.
    bool FIdentity::operator==(const FIdentity& Other) const
    {
        return World == Other.World && Pawn == Other.Pawn && Quest == Other.Quest
            && Run == Other.Run && Map == Other.Map && ResumeMap == Other.ResumeMap;
    }
    bool FOwnership::operator==(const FOwnership& Other) const
    {
        return Items == Other.Items && Objects == Other.Objects && Ammo == Other.Ammo && Wallet == Other.Wallet
            && Bank == Other.Bank && Experience == Other.Experience;
    }
    bool ValidateDefeatOwnership(const FOwnership& Before, const FOwnership& After, FString& Error)
    {
        const auto Fail = [&](const TCHAR* Message) { Error = Message; return false; };
        if (Before.Wallet < 0 || After.Wallet < 0 || After.Wallet > Before.Wallet
            || Before.Bank < 0 || After.Bank != Before.Bank || After.Experience != Before.Experience)
        { return Fail(TEXT("Defeat changed bank/XP or increased the loose wallet.")); }
        if (Before.Ammo.Num() != 7 || After.Ammo.Num() != 7)
        { return Fail(TEXT("Defeat has no complete seven-type ammunition witness.")); }
        for (int32 Index = 0; Index < 7; ++Index)
        {
            if (Before.Ammo[Index] < 0 || After.Ammo[Index] < 0 || After.Ammo[Index] > Before.Ammo[Index])
            { return Fail(TEXT("Defeat increased or invalidated ammunition ownership.")); }
        }
        TMap<int32, int32> Counts;
        if (Before.Objects.Num() != Before.Items.Num() || After.Objects.Num() != After.Items.Num())
        { return Fail(TEXT("Defeat has no complete per-object accessory witness.")); }
        TArray<FWadCarriedObjectData> Remaining = Before.Objects;
        for (int32 Index = 0; Index < Before.Items.Num(); ++Index)
        {
            const int32 Type = Before.Items[Index];
            if (Type <= 0 || Type > MAX_uint16) { return Fail(TEXT("Invalid full item type before defeat.")); }
            if (Before.Objects[Index].Type != Type) { return Fail(TEXT("Mismatched accessory owner before defeat.")); }
            ++Counts.FindOrAdd(Type);
        }
        for (int32 Index = 0; Index < After.Items.Num(); ++Index)
        {
            const int32 Type = After.Items[Index];
            int32* Count = Counts.Find(Type);
            if (!Count || *Count <= 0) { return Fail(TEXT("Defeat created an item owner or changed a packed type.")); }
            const int32 Match = Remaining.Find(After.Objects[Index]);
            if (After.Objects[Index].Type != Type || Match == INDEX_NONE)
            { return Fail(TEXT("Defeat changed a retained object's accessory identity.")); }
            Remaining.RemoveAt(Match);
            --*Count;
        }
        for (const auto& Entry : Counts)
        {
            if (Entry.Key >= 300 && Entry.Key <= 317 && Entry.Value != 0)
            { return Fail(TEXT("Defeat lost a retained source rune owner.")); }
        }
        Error.Reset(); return true;
    }
    bool ValidateRecoveryObjects(const FEvent& Event, TConstArrayView<FWadBagPlacement> Placements,
        TConstArrayView<FWadCarriedObjectData> Drops, TConstArrayView<FWadCarriedObjectData> Recovered, FString& Error)
    {
        const FOwnership& Before = Event.Before;
        if (!ValidateDefeatOwnership(Before, Event.AfterDefeat, Error)) { return false; }
        NativeWadDeathDrops::FPlan Plan;
        // Acid destruction is never a way to qualify for normal gear recovery.
        if (!NativeWadDeathDrops::Resolve(Before.Items, Placements, Before.Ammo, Before.Wallet, false, Plan, Error))
        { return false; }

        // CLIENT.C ClientDropInventoryItem destroys an entire inventory row after
        // emitting at most three copies. Never infer loss just from missing items.
        // If placement failed and some owners of that type stayed on the player,
        // keep the full requirement rather than guessing which row was retained.
        TSet<int32> CappedTypes;
        for (const auto& Row : Plan.Rows)
        {
            if (Row.Slots.Num() > Row.DroppedSlots.Num() && !Event.AfterDefeat.Items.Contains(Row.Type))
            { CappedTypes.Add(Row.Type); }
        }
        TArray<FWadCarriedObjectData> Required, Unverified;
        for (const auto& Row : Plan.Rows)
        {
            const bool Capped = CappedTypes.Contains(Row.Type);
            for (int32 Slot : (Capped ? Row.DroppedSlots : Row.Slots))
            {
                Required.Add(Before.Objects[Slot]);
                if (Capped) { Unverified.Add(Before.Objects[Slot]); }
            }
        }
        for (int32 Slot : Plan.RetainedRuneSlots) { Required.Add(Before.Objects[Slot]); }
        for (const auto& Drop : Drops)
        {
            if (CappedTypes.Contains(Drop.Type) && !Unverified.RemoveSingleSwap(Drop))
            { Error = TEXT("New death drops do not match the capped inventory rows."); return false; }
        }
        if (!Unverified.IsEmpty())
        { Error = TEXT("Missing physical death drop from a capped inventory row."); return false; }

        for (const auto& Object : Recovered)
        {
            if (!Required.RemoveSingleSwap(Object))
            { Error = TEXT("Drop recovery added an owner or changed its type or accessory."); return false; }
        }
        if (!Required.IsEmpty())
        {
            Error = FString::Printf(TEXT("Drop recovery is missing %d recoverable objects including type %d."),
                                    Required.Num(), int32(Required[0].Type));
            return false;
        }
        Error.Reset();
        return true;
    }
    EProgress ClassifyProgress(int32 PreviousFarthestDefeat, int32 CurrentPoint)
    {
        return PreviousFarthestDefeat == INDEX_NONE ? EProgress::FirstDefeat
            : CurrentPoint > PreviousFarthestDefeat ? EProgress::Advanced : EProgress::NoProgress;
    }
    FPolicy::FPolicy(const FLimits& InLimits) : Limits(InLimits) {}
    FDecision FPolicy::Stop(const FString& Reason)
    {
        bStopped = true; StopReason = Reason; return {EAction::Stop, StopReason};
    }
    FDecision FPolicy::Tick(const FObservation& Observation)
    {
        if (bStopped) { return {EAction::Stop, StopReason}; }
        if (!FMath::IsFinite(Observation.Now) || Observation.Now < 0 || Observation.Now < LastTime)
        { return Stop(TEXT("Retry clock is invalid or moved backwards.")); }
        LastTime = Observation.Now;
        if (Limits.TotalDefeats <= 0 || Limits.DefeatsPerQuest <= 0 || Limits.ConsecutiveNoProgress < 0
            || Limits.SpaceAttempts <= 0 || !FMath::IsFinite(Limits.PauseSeconds) || Limits.PauseSeconds < 0
            || !FMath::IsFinite(Limits.SpaceInterval) || Limits.SpaceInterval <= 0
            || !FMath::IsFinite(Limits.RevivalTimeout) || Limits.RevivalTimeout <= Limits.PauseSeconds)
        { return Stop(TEXT("Retry limits are invalid.")); }
        if (!bWaiting && !Observation.bDefeated)
        { LastAlive = Observation; bHaveAlive = true; return {}; }
        if (!bWaiting)
        {
            if (!Events.IsEmpty() && Events.Last().bRevived && !Events.Last().bRecovered)
            { return Stop(TEXT("A second defeat occurred before normal recovery was verified.")); }
            if (!bHaveAlive || !(LastAlive.Identity == Observation.Identity)
                || Observation.Identity.World == 0 || Observation.Identity.Pawn == 0
                || Observation.Identity.Quest < 0 || Observation.Identity.Run < 0 || Observation.Identity.Map <= 0
                || Observation.Identity.ResumeMap != Observation.Identity.Map || Observation.RoutePoint < 0)
            { return Stop(TEXT("Defeat has no matching live active-quest/map/entrance witness.")); }
            if (!(ProgressIdentity == Observation.Identity))
            { ProgressIdentity = Observation.Identity; FarthestDefeat = INDEX_NONE; NoProgressDefeats = 0; }
            FEvent Event;
            Event.Identity = Observation.Identity; Event.Before = LastAlive.Ownership;
            Event.AfterDefeat = Observation.Ownership; Event.RoutePoint = Observation.RoutePoint;
            Event.DefeatedAt = Observation.Now; Event.Progress = ClassifyProgress(FarthestDefeat, Observation.RoutePoint);
            Events.Add(MoveTemp(Event));
            const int32 Count = ++QuestDefeats.FindOrAdd(Observation.Identity.Quest);
            if (Events.Last().Progress == EProgress::NoProgress) { ++NoProgressDefeats; }
            else { NoProgressDefeats = 0; }
            FarthestDefeat = FMath::Max(FarthestDefeat, Observation.RoutePoint);
            FString Error;
            if (!ValidateDefeatOwnership(LastAlive.Ownership, Observation.Ownership, Error)) { return Stop(Error); }
            if (Events.Num() > Limits.TotalDefeats || Count > Limits.DefeatsPerQuest
                || NoProgressDefeats > Limits.ConsecutiveNoProgress)
            { return Stop(TEXT("The declared defeat/no-progress retry limit was exceeded.")); }
            if (!Observation.bRecoverySupported)
            { return Stop(TEXT("Defeat recorded; this changed map has no supported normal entrance/drop-recovery route.")); }
            bWaiting = true; LastSpaceAt = -1;
        }
        FEvent& Event = Events.Last();
        if (!(Event.Identity == Observation.Identity))
        { return Stop(TEXT("World, pawn, quest, run or resume map changed during same-world revival.")); }
        if (!(Event.AfterDefeat == Observation.Ownership))
        { return Stop(TEXT("Ownership changed between defeat and entrance revival; recovery needs a separate normal route.")); }
        if (!Observation.bDefeated)
        {
            if (Event.SpaceAttempts == 0) { return Stop(TEXT("Revival occurred without a declared normal Space request.")); }
            Event.bRevived = true; Event.RevivedAt = Observation.Now;
            bWaiting = false; LastAlive = Observation; bHaveAlive = true;
            return {EAction::RestartSameMap, TEXT("Normal Space revived in the unchanged world; restart controller navigation at this map's entrance.")};
        }
        if (Observation.Now - Event.DefeatedAt >= Limits.RevivalTimeout)
        { return Stop(TEXT("Normal entrance revival remained blocked beyond the bounded timeout.")); }
        if (Observation.Now - Event.DefeatedAt < Limits.PauseSeconds || !Observation.bReadyForSpace)
        { return {EAction::Wait, TEXT("Release controller inputs while waiting for ordinary revival readiness.")}; }
        if (LastSpaceAt >= 0 && Observation.Now - LastSpaceAt < Limits.SpaceInterval)
        { return {EAction::Wait, TEXT("Waiting after the previous normal Space request.")}; }
        if (Event.SpaceAttempts >= Limits.SpaceAttempts)
        { return {EAction::Wait, TEXT("Bounded Space requests exhausted; waiting for the revival timeout.")}; }
        LastSpaceAt = Observation.Now; ++Event.SpaceAttempts;
        return {EAction::PressSpace, TEXT("Send one ordinary Space press/release pair; the production player validates its entrance.")};
    }
    namespace
    {
    bool SampleRetry(UWorld& World, ANativeWadPlayer& Player, int32 Map,
        int32 Run, int32 RoutePoint, bool bRecoverySupported, double Now, FObservation& Observation)
    {
        auto* Instance = World.GetGameInstance();
        auto* Travel = Instance ? Instance->GetSubsystem<UNativeWadTravelState>() : nullptr;
        if (!Travel || Player.GetWorld() != &World) { return false; }
        Observation.Identity.World = reinterpret_cast<UPTRINT>(&World);
        Observation.Identity.Pawn = reinterpret_cast<UPTRINT>(&Player);
        Observation.Identity.Quest = Travel->Quest.Active; Observation.Identity.Run = Run;
        Observation.Identity.Map = Map; Observation.Identity.ResumeMap = Travel->Quest.ResumeMaps.FindRef(Travel->Quest.Active);
        Observation.Ownership.Items = Player.GetCarriedItems();
        for (int32 Slot = 0; Slot < Observation.Ownership.Items.Num(); ++Slot)
        {
            const auto* Object = Player.GetCarriedObjectData(Slot);
            if (!Object) { return false; }
            Observation.Ownership.Objects.Add(*Object);
        }
        // Loose reserves are separate owners. GetAmmoCount also counts bag
        // quivers/bolts, already witnessed in Items/Objects above.
        for (int32 Index = 0; Index < 7; ++Index) { Observation.Ownership.Ammo.Add(Player.GetAmmoReserve(Index)); }
        Observation.Ownership.Wallet = Travel->Quest.GetWalletCopper(); Observation.Ownership.Bank = Travel->Quest.BankCopper;
        Observation.Ownership.Experience = Player.GetExperience(); Observation.RoutePoint = RoutePoint; Observation.Now = Now;
        Observation.bDefeated = Player.IsDefeated(); Observation.bReadyForSpace = Player.GetController() != nullptr;
        Observation.bRecoverySupported = bRecoverySupported;
        return true;
    }
    TMap<FObjectKey, TSharedPtr<FJsonObject>> RetryReports;
    }
    FDecision FPolicy::Tick(UWorld& World, ANativeWadPlayer& Player, int32 Map,
        int32 Run, int32 RoutePoint, bool bRecoverySupported, double Now)
    {
        FObservation Observation;
        if (!SampleRetry(World, Player, Map, Run, RoutePoint, bRecoverySupported, Now, Observation))
        { return Stop(TEXT("Retry cannot witness the live player, travel or accessory ownership.")); }
        return Tick(Observation);
    }
    bool FPolicy::MarkRecoveryComplete(const FObservation& Observation, FString& Error)
    {
        const auto Fail = [&](const TCHAR* Reason) { Error = Reason; Stop(Error); return false; };
        if (bStopped || bWaiting || Events.IsEmpty() || !Events.Last().bRevived || Events.Last().bRecovered)
        { return Fail(TEXT("Recovery completion has no pending declared entrance revival.")); }
        FEvent& Event = Events.Last();
        if (Observation.bDefeated || !(Observation.Identity == Event.Identity) || Observation.RoutePoint != Event.RoutePoint
            || !FMath::IsFinite(Observation.Now) || Observation.Now < LastTime)
        { return Fail(TEXT("Recovery changed identity/pending point, remained defeated or used an invalid clock.")); }
        // Normal recovery combat can earn XP, but cannot remove it. The observer
        // separately audits earned progression; this ledger only bounds owners.
        FOwnership Recovered = Observation.Ownership;
        if (Recovered.Experience < Event.AfterDefeat.Experience)
        { return Fail(TEXT("Recovery lost earned experience.")); }
        Recovered.Experience = Event.Before.Experience;
        if (!ValidateDefeatOwnership(Event.Before, Recovered, Error)
            || !ValidateDefeatOwnership(Recovered, Event.AfterDefeat, Error))
        { Stop(Error); return false; }
        Event.AfterRecovery = Observation.Ownership; Event.bRecovered = true; Event.RecoveredAt = Observation.Now;
        LastAlive = Observation; bHaveAlive = true; LastTime = Observation.Now;
        Error.Reset(); return true;
    }
    bool FPolicy::MarkRecoveryComplete(UWorld& World, ANativeWadPlayer& Player, int32 Map,
        int32 Run, int32 PendingPoint, double Now, FString& Error)
    {
        FObservation Observation;
        if (!SampleRetry(World, Player, Map, Run, PendingPoint, true, Now, Observation))
        { Error = TEXT("Recovery completion lost its live ownership witness."); Stop(Error); return false; }
        return MarkRecoveryComplete(Observation, Error);
    }
    namespace
    {
        TSharedRef<FJsonObject> RetryOwnershipJson(const FOwnership& Ownership)
        {
            auto Result = MakeShared<FJsonObject>(); TArray<TSharedPtr<FJsonValue>> Objects, Ammo;
            for (const auto& Object : Ownership.Objects)
            {
                auto Row = MakeShared<FJsonObject>(); Row->SetNumberField(TEXT("type"), Object.Type);
                Row->SetBoolField(TEXT("recorded"), Object.bAccessoryDataRecorded);
                Row->SetNumberField(TEXT("accessory"), Object.AccessoryData); Objects.Add(MakeShared<FJsonValueObject>(Row));
            }
            for (int32 Quantity : Ownership.Ammo) { Ammo.Add(MakeShared<FJsonValueNumber>(Quantity)); }
            Result->SetArrayField(TEXT("objects"), Objects); Result->SetArrayField(TEXT("ammo"), Ammo);
            Result->SetNumberField(TEXT("wallet"), Ownership.Wallet); Result->SetNumberField(TEXT("bank"), Ownership.Bank);
            Result->SetNumberField(TEXT("xp"), Ownership.Experience); return Result;
        }
        bool RetryInteger(const FJsonObject& Row, const TCHAR* Key, int64 Maximum, int64& Out)
        {
            double Value = 0;
            if (!Row.TryGetNumberField(Key, Value) || !FMath::IsFinite(Value) || Value < 0 || Value > Maximum
                || Value != FMath::FloorToDouble(Value)) { return false; }
            Out = int64(Value); return true;
        }
        bool RetryHexIdentity(const FString& Value)
        {
            if (Value.IsEmpty() || Value.Len() > 16 || Value == TEXT("0")) { return false; }
            bool Nonzero = false;
            for (TCHAR Ch : Value)
            {
                if (!((Ch >= TEXT('0') && Ch <= TEXT('9')) || (Ch >= TEXT('A') && Ch <= TEXT('F')))) { return false; }
                Nonzero |= Ch != TEXT('0');
            }
            return Nonzero;
        }
        bool ReadRetryOwnership(const FJsonObject& Parent, const TCHAR* Key, FOwnership& Out)
        {
            const TSharedPtr<FJsonObject>* Row = nullptr;
            if (!Parent.TryGetObjectField(Key, Row) || !Row || !Row->IsValid()) { return false; }
            int64 Wallet = 0, Bank = 0, XP = 0;
            const TArray<TSharedPtr<FJsonValue>>* Objects = nullptr; const TArray<TSharedPtr<FJsonValue>>* Ammo = nullptr;
            if (!RetryInteger(**Row, TEXT("wallet"), FWadQuestProgress::WalletLimit, Wallet)
                || !RetryInteger(**Row, TEXT("bank"), 9007199254740991LL, Bank) || !RetryInteger(**Row, TEXT("xp"), MAX_int32, XP)
                || !(*Row)->TryGetArrayField(TEXT("objects"), Objects) || Objects->Num() > FWadCarriedObjectState::MaxItems
                || !(*Row)->TryGetArrayField(TEXT("ammo"), Ammo) || Ammo->Num() != 7) { return false; }
            Out.Wallet = Wallet; Out.Bank = Bank; Out.Experience = int32(XP);
            for (const auto& Value : *Objects)
            {
                const TSharedPtr<FJsonObject>* Object = nullptr; int64 Type = 0, Accessory = 0; bool Recorded = false;
                if (!Value.IsValid() || !Value->TryGetObject(Object) || !Object || !Object->IsValid()
                    || !RetryInteger(**Object, TEXT("type"), MAX_uint16, Type) || Type == 0
                    || !RetryInteger(**Object, TEXT("accessory"), MAX_uint16, Accessory)
                    || !(*Object)->TryGetBoolField(TEXT("recorded"), Recorded)) { return false; }
                Out.Items.Add(int32(Type)); Out.Objects.Add({uint16(Type), uint16(Accessory), Recorded});
            }
            for (const auto& Value : *Ammo)
            {
                double Number = 0;
                if (!Value.IsValid() || !Value->TryGetNumber(Number) || !FMath::IsFinite(Number) || Number < 0
                    || Number > MAX_uint16 || Number != FMath::FloorToDouble(Number)) { return false; }
                Out.Ammo.Add(int32(Number));
            }
            return true;
        }
    }
    TSharedRef<FJsonObject> FPolicy::Describe(bool bRecovering) const
    {
        auto Result = MakeShared<FJsonObject>(); TArray<TSharedPtr<FJsonValue>> Rows;
        Result->SetNumberField(TEXT("schema"), 1); Result->SetBoolField(TEXT("stopped"), bStopped);
        Result->SetStringField(TEXT("error"), StopReason); Result->SetBoolField(TEXT("recovering"), bRecovering || bWaiting);
        Result->SetNumberField(TEXT("total_limit"), Limits.TotalDefeats);
        Result->SetNumberField(TEXT("quest_limit"), Limits.DefeatsPerQuest);
        Result->SetNumberField(TEXT("no_progress_limit"), Limits.ConsecutiveNoProgress);
        for (const FEvent& Event : Events)
        {
            auto Row = MakeShared<FJsonObject>();
            Row->SetStringField(TEXT("world"), FString::Printf(TEXT("%llX"), uint64(Event.Identity.World)));
            Row->SetStringField(TEXT("pawn"), FString::Printf(TEXT("%llX"), uint64(Event.Identity.Pawn)));
            Row->SetNumberField(TEXT("quest"), Event.Identity.Quest); Row->SetNumberField(TEXT("run"), Event.Identity.Run);
            Row->SetNumberField(TEXT("map"), Event.Identity.Map); Row->SetNumberField(TEXT("resume_map"), Event.Identity.ResumeMap);
            Row->SetNumberField(TEXT("pending_point"), Event.RoutePoint); Row->SetNumberField(TEXT("progress"), int32(Event.Progress));
            Row->SetNumberField(TEXT("space_attempts"), Event.SpaceAttempts);
            Row->SetNumberField(TEXT("defeated_at"), Event.DefeatedAt); Row->SetNumberField(TEXT("revived_at"), Event.RevivedAt);
            Row->SetNumberField(TEXT("recovered_at"), Event.RecoveredAt); Row->SetBoolField(TEXT("revived"), Event.bRevived);
            Row->SetBoolField(TEXT("recovered"), Event.bRecovered);
            Row->SetObjectField(TEXT("before"), RetryOwnershipJson(Event.Before));
            Row->SetObjectField(TEXT("after_defeat"), RetryOwnershipJson(Event.AfterDefeat));
            if (Event.bRecovered) { Row->SetObjectField(TEXT("after_recovery"), RetryOwnershipJson(Event.AfterRecovery)); }
            Rows.Add(MakeShared<FJsonValueObject>(Row));
        }
        Result->SetArrayField(TEXT("events"), Rows); return Result;
    }
    void Publish(UWorld& World, const FPolicy& Policy, bool bRecovering)
    { if(auto* Instance=World.GetGameInstance()){RetryReports.Add(FObjectKey(Instance), Policy.Describe(bRecovering));} }
    TSharedPtr<FJsonObject> CaptureJson(const UWorld& World)
    {
        const auto* Instance=World.GetGameInstance();if(!Instance){return nullptr;}
        const auto* Report = RetryReports.Find(FObjectKey(Instance)); if (!Report) { return nullptr; }
        FString Text; TSharedPtr<FJsonObject> Copy;
        if (!FJsonSerializer::Serialize(Report->ToSharedRef(), TJsonWriterFactory<>::Create(&Text))
            || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Copy)) { return nullptr; }
        return Copy;
    }
    bool ValidateJson(const FJsonObject& Report, FString& Error, bool bRequireComplete)
    {
        const auto Fail = [&](const TCHAR* Reason) { Error = Reason; return false; };
        int64 Schema = 0, Total = 0, PerQuest = 0, NoProgressLimit = 0;
        bool Stopped = false, Recovering = false; const TArray<TSharedPtr<FJsonValue>>* Rows = nullptr;
        if (!RetryInteger(Report, TEXT("schema"), 1, Schema) || Schema != 1
            || !RetryInteger(Report, TEXT("total_limit"), 3, Total) || Total == 0
            || !RetryInteger(Report, TEXT("quest_limit"), 3, PerQuest) || PerQuest == 0
            || !RetryInteger(Report, TEXT("no_progress_limit"), 3, NoProgressLimit)
            || !Report.TryGetBoolField(TEXT("stopped"), Stopped) || !Report.TryGetBoolField(TEXT("recovering"), Recovering)
            || !Report.TryGetArrayField(TEXT("events"), Rows) || Rows->Num() > Total)
        { return Fail(TEXT("Retry report schema, limits or event count is invalid.")); }
        if (Stopped || (bRequireComplete && Recovering)) { return Fail(TEXT("Retry policy stopped or final recovery is unfinished.")); }
        TMap<int32, int32> Counts; FString PreviousIdentity; int32 Farthest = INDEX_NONE, NoProgress = 0;
        double PreviousTime = -1;
        for (const auto& Value : *Rows)
        {
            const TSharedPtr<FJsonObject>* Row = nullptr;
            if (!Value.IsValid() || !Value->TryGetObject(Row) || !Row || !Row->IsValid()) { return Fail(TEXT("Invalid retry event.")); }
            int64 Quest = 0, Run = 0, Map = 0, Resume = 0, Point = 0, Progress = 0, Attempts = 0;
            FString World, Pawn; bool Revived = false, Recovered = false; double DeathAt = 0, ReviveAt = 0, RecoverAt = 0;
            if (!RetryInteger(**Row, TEXT("quest"), MAX_int32, Quest) || !RetryInteger(**Row, TEXT("run"), MAX_int32, Run)
                || !RetryInteger(**Row, TEXT("map"), MAX_int32, Map) || Map == 0
                || !RetryInteger(**Row, TEXT("resume_map"), MAX_int32, Resume) || Resume != Map
                || !RetryInteger(**Row, TEXT("pending_point"), MAX_int32, Point)
                || !RetryInteger(**Row, TEXT("progress"), 2, Progress) || !RetryInteger(**Row, TEXT("space_attempts"), 4, Attempts)
                || !(*Row)->TryGetStringField(TEXT("world"), World) || !RetryHexIdentity(World)
                || !(*Row)->TryGetStringField(TEXT("pawn"), Pawn) || !RetryHexIdentity(Pawn)
                || !(*Row)->TryGetBoolField(TEXT("revived"), Revived) || !(*Row)->TryGetBoolField(TEXT("recovered"), Recovered)
                || !(*Row)->TryGetNumberField(TEXT("defeated_at"), DeathAt) || !FMath::IsFinite(DeathAt) || DeathAt < 0 || DeathAt < PreviousTime
                || !(*Row)->TryGetNumberField(TEXT("revived_at"), ReviveAt) || !FMath::IsFinite(ReviveAt)
                || !(*Row)->TryGetNumberField(TEXT("recovered_at"), RecoverAt) || !FMath::IsFinite(RecoverAt))
            { return Fail(TEXT("Retry event identity, time or pending point is malformed.")); }
            if (++Counts.FindOrAdd(int32(Quest)) > PerQuest) { return Fail(TEXT("Per-quest defeat limit exceeded.")); }
            const FString Identity = FString::Printf(TEXT("%s/%s/%lld/%lld/%lld"), *World, *Pawn, Quest, Run, Map);
            if (Identity != PreviousIdentity) { Farthest = INDEX_NONE; NoProgress = 0; PreviousIdentity = Identity; }
            const EProgress Expected = ClassifyProgress(Farthest, int32(Point));
            if (Progress != int32(Expected)) { return Fail(TEXT("Retry event falsely claims authored route progress.")); }
            NoProgress = Expected == EProgress::NoProgress ? NoProgress + 1 : 0; Farthest = FMath::Max(Farthest, int32(Point));
            if (NoProgress > NoProgressLimit) { return Fail(TEXT("No-progress defeat limit exceeded.")); }
            if ((Recovered && !Revived) || (Revived && (Attempts == 0 || ReviveAt < DeathAt))
                || (Recovered && RecoverAt < ReviveAt) || (bRequireComplete && (!Revived || !Recovered)))
            { return Fail(TEXT("Retry event lacks declared Space revival and completed normal recovery.")); }
            FOwnership Before, After, RecoveredOwners;
            if (!ReadRetryOwnership(**Row, TEXT("before"), Before) || !ReadRetryOwnership(**Row, TEXT("after_defeat"), After)
                || !ValidateDefeatOwnership(Before, After, Error)) { return Fail(TEXT("Retry defeat ownership ledger is invalid.")); }
            if (Recovered)
            {
                if (!ReadRetryOwnership(**Row, TEXT("after_recovery"), RecoveredOwners) || RecoveredOwners.Experience < After.Experience)
                { return Fail(TEXT("Retry recovery ownership witness is incomplete.")); }
                RecoveredOwners.Experience = Before.Experience;
                if (!ValidateDefeatOwnership(Before, RecoveredOwners, Error) || !ValidateDefeatOwnership(RecoveredOwners, After, Error))
                { return Fail(TEXT("Retry recovery created owners or lost retained ownership.")); }
            }
            PreviousTime = Recovered ? RecoverAt : Revived ? ReviveAt : DeathAt;
        }
        Error.Reset(); return true;
    }
}
