#pragma once

#include "GameFramework/Character.h"
#include "NativeWadRules.h"
#include "NativeWadCreatureDeath.h"
#include "NativeWadEncounter.generated.h"

class ANativeWadPlayer;
class ANativeWadScenery;
class ANativeWadLevel;
class UMaterialInterface;
class USphereComponent;
class UStaticMesh;
class UStaticMeshComponent;

struct FWadCreatureTreasure
{
    int32 ItemType = 0;
    int32 AmmoIndex = INDEX_NONE;
    int32 AmmoQuantity = 0;
    // -1 means no source payload; recorded zero is a valid, distinct value.
    int32 AccessoryData = INDEX_NONE;
    int32 AdditionalItemType = 0; // Verified multi-item ordinary treasure (Jugurtha).
    int32 OffsetX = 0;
    int32 OffsetY = 0;
    bool HasAccessoryData() const { return AccessoryData >= 0 && AccessoryData <= MAX_uint16; }
};

// CRELOGIC.C ordinary drops, including Jugurtha's verified two-item case. Full
// source identities: Elymas 50158 must not become Orange Wizard 1006. Quest
// objects remain separate DefeatPickups; Exiguus/Elymas release their extra ring here.
// The helper reproduces branch/table selection, not the original global RNG sequence.
inline FWadCreatureTreasure ResolveWadCreatureTreasure(int32 SourceType, uint16 Roll)
{
    static constexpr int32 BadKnight[12] = {204, 204, 204, 204, 204, 204, 818, 204, 708, 709, 710, 711};
    static constexpr int32 EvilKnight[12] = {102, 102, 102, 204, 204, 204, 102, 204, 708, 709, 710, 711};
    static constexpr int32 Trojan[12] = {37067, 37067, 37067, 104, 104, 104, 105, 12492, 12996, 12997, 12998, 12999};
    static constexpr int32 BronzeKnight[12]={12492,12492,12492,102,102,102,102,12492,12996,12997,12998,12999};
    static constexpr int32 SilverKnight[12]={103,103,103,204,204,204,103,20684,21184,21185,21186,21187};
    static constexpr int32 MithrilKnight[12]={32968,32968,32968,204,204,204,818,32968,708,709,710,711};
    switch (SourceType)
    {
    case 1002: return {(Roll & 1) ? 102 : 362};
    case 1006: return (Roll & 1) ? FWadCreatureTreasure{373, INDEX_NONE, 0, 407} : FWadCreatureTreasure{104};
    case 37866: return {104}; // CREDATA: TREASURE_TYPE_1_GOLD, not orange-wizard random treasure.
    case 37883: return {234}; // Vitorix's ordinary companion page is resolved below.
    case 1016: return {247}; // Elk has four offset pieces, resolved below.
    case 1008: return {147, 2, 6};
    case 1009: return {144, 0, 12};
    case 1011: return {Trojan[Roll % 12]};
    case 1014: return {145, 3, 6}; // Source "fire" quiver; retain the established banner-to-ammo mapping.
    case 1018: return (Roll & 1) ? FWadCreatureTreasure{144, 0, 6} : FWadCreatureTreasure{100};
    case 1019: return {(Roll & 1) ? 202 : 822};
    case 33787: return {(Roll & 1) ? 202 : 825};
    case 46075: return {415, INDEX_NONE, 0, INDEX_NONE, 234};
    case 1032: return {416};
    case 1035: return {BadKnight[Roll % 12]};
    case 1036: return {106};
    case 3000: case 3003: return {101};
    case 3001: case 3002: return {102};
    case 4080: return {EvilKnight[Roll % 12]};
    case 50158: return {417};
    case 16368:return {BronzeKnight[Roll%12]};
    case 24560:return {SilverKnight[Roll%12]};
    case 33803:return {MithrilKnight[Roll%12]};
    case 54268:return {908};
    // Mighty Hunter has no unstolen ordinary-death case;
    // Momma Dragon's key is commented out. Packed-family restoration is separate.
    default: return {};
    }
}

inline TArray<FWadCreatureTreasure> ResolveWadUnstolenTreasure(int32 SourceType,uint16 Roll)
{
    // CRELOGIC.C multi-object ordinary death cases carry independent payloads.
    if(SourceType==37883){return {{234},{373,INDEX_NONE,0,672}};}
    if(SourceType==1016){return {{247,INDEX_NONE,0,INDEX_NONE,0,0,-2},
        {247,INDEX_NONE,0,INDEX_NONE,0,2,0},{247,INDEX_NONE,0,INDEX_NONE,0,-2,0},{247,INDEX_NONE,0,INDEX_NONE,0,0,2}};}
    const auto T=ResolveWadCreatureTreasure(SourceType,Roll);
    return {T,{T.AdditionalItemType}};
}

// CRELOGIC.C CreatureStolenFrom is deliberately a different table from death
// treasure: e.g. an Elf Archer yields one copper, not its quiver.
inline int32 ResolveWadStolenTreasure(int32 SourceType, uint16 Roll)
{
    switch (SourceType)
    {
    case 1002: return (Roll & 1) ? 102 : 362;
    case 1006: case 37866: return 104;
    case 1011: case 16368: return 202;
    case 1018: return 100;
    case 1019: return (Roll & 1) ? 202 : 822;
    case 33787: return (Roll & 1) ? 202 : 825;
    case 1032: return 416;
    case 1035: return 818;
    case 1036: return 106;
    case 3000: case 3003: return 101;
    case 3001: case 3002: case 4080: return 102;
    case 24560: return 103;
    case 33803: return 32968;
    case 37883: return 234;
    case 46075: return 415;
    case 50158: return 417;
    case 54268: return 908;
    default: return 0;
    }
}

inline TArray<FWadCreatureTreasure> ResolveWadTreasureAfterTheft(int32 SourceType)
{
    // CRELOGIC.C's stolen-from death branch retains these authored drops.
    // Exiguus' orb and Elymas' notes are the native separate DefeatPickups.
    switch (SourceType)
    {
    case 1008: return {{147, 2, 6}};
    case 1009: return {{144, 0, 12}};
    case 1014: return {{145, 3, 6}};
    case 1015: return {{149, INDEX_NONE, 0, 6}, {373, INDEX_NONE, 0, 644}, {373, INDEX_NONE, 0, 647}};
    case 37883: return {{373, INDEX_NONE, 0, 672}};
    case 46075: return {{234}};
    default: return {};
    }
}

enum class EWadBoltEffect : uint8
{
    Damage,
    Poison,
    Paralyze,
    LockDoor
};

USTRUCT()
struct FWadEncounterProfile
{
    GENERATED_BODY()

    AAORIGINAL_API void ApplySourceRules();

    UPROPERTY()
    FString Name = TEXT("Elf Guardian");
    UPROPERTY()
    int32 SourceType = 0;
    UPROPERTY()
    int32 MaxHealth = NativeWadRules::GuardianHealth;
    UPROPERTY()
    int32 RetreatHealth = 500;
    UPROPERTY()
    int32 MeleeDamage = 100;
    UPROPERTY()
    uint8 MeleeDamageMask = NativeWadRules::NormalDamage;
    UPROPERTY()
    int32 BoltDamage = 300;
    UPROPERTY()
    int32 BoltRange = 2000;
    UPROPERTY()
    int32 MeleeDelayUpdates = 30;
    UPROPERTY()
    int32 RangedDelayUpdates = 50;

    UPROPERTY()
    float CollisionRadius = 20.0f;
    UPROPERTY()
    float CollisionHalfHeight = 26.0f;
    UPROPERTY()
    FVector2D SpriteSize = FVector2D::ZeroVector;
    UPROPERTY()
    float WalkSpeed = 190.0f;
    UPROPERTY()
    bool bCanFly = false;
    UPROPERTY()
    int32 ChanceAttackCreature = 0;
    UPROPERTY()
    int32 ChanceContinueAttack = 0;
    UPROPERTY()
    int32 UpdateTicks = 5;
    UPROPERTY()
    int32 RegenPerUpdate = 1;
    UPROPERTY()
    float MeleeRange = 60.0f;
    UPROPERTY()
    float MinBoltRange = 250.0f;
    UPROPERTY()
    float VisionHalfAngle = 135.0f;
    UPROPERTY()
    bool bKeepsBoltDistance = false;
    UPROPERTY()
    bool bResistsFire = false;
    UPROPERTY()
    bool bResistsAcidAndPoison = false;
    UPROPERTY()
    int32 ArmorClass = 0;
    UPROPERTY()
    uint8 ResistanceMask = 0;
    UPROPERTY()
    uint8 BoltElement = 0;
    UPROPERTY()
    bool bHomingPlasma = false;
    UPROPERTY()
    int32 HomingMissileType = 0;
    UPROPERTY()
    int32 SourceMissileType = 0;
    UPROPERTY()
    bool bApproachWhileFiring = false;
    UPROPERTY()
    bool bDipper = false;
    UPROPERTY()
    FVector2D RailStart = FVector2D::ZeroVector;
    UPROPERTY()
    FVector2D RailEnd = FVector2D::ZeroVector;
};

UCLASS()
class AAORIGINAL_API ANativeWadGuardian : public ACharacter
{
    GENERATED_BODY()

public:
    explicit ANativeWadGuardian(const FObjectInitializer& ObjectInitializer);
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    virtual void PreReplication(IRepChangedPropertyTracker& ChangedPropertyTracker) override;
    ANativeWadPlayer* FindTargetPlayer() const;
    virtual void LaunchCharacter(FVector LaunchVelocity,bool bXYOverride,bool bZOverride) override;
    void ApplySourceExternalImpulse(FVector Impulse,bool bVelocityChange);
    bool HasSourceExternalGroundMotion() const { return ExternalGroundMotionSeconds>0; }
    void MarkSourceFlowMotion(double Speed,double DeltaSeconds);
    bool CanTakeSourceGroundStep(const FVector& From,const FVector& To) const;
    UFUNCTION() void CheckSourceGroundMovement(float DeltaSeconds,FVector OldLocation,FVector OldVelocity);
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    void Configure(UStaticMesh* Plane, UMaterialInterface* Standing, UMaterialInterface* Downed,
        UMaterialInterface* Attacking, UMaterialInterface* Hurt, UMaterialInterface* Bolt, const FWadEncounterProfile& InProfile);
    void ConfigureFrom(const ANativeWadGuardian& Example);
    bool HasAcquiredTarget() const { return bHasTarget; }
    void ShowSummonPose();
    bool TakeMeleeHit(ANativeWadPlayer& Player, int32 Damage);
    bool TakeHit(int32 Damage, ANativeWadPlayer* Credit = nullptr,
        uint8 DamageMask = NativeWadRules::NormalDamage);
    bool IsDefeated() const { return Health == 0; }
    UFUNCTION(BlueprintPure, Category="WAD|Creature")
    int32 GetEncounterHealth() const { return Health; }
    int32 GetPoisonLevel() const { return PoisonLevel; }
    double GetPoisonTime() const { return PoisonTime; }
    void RestorePoison(int32 Level, double Time);
    double GetSlowSeconds() const { return SlowSeconds; }
    double GetEarthboundSeconds() const { return EarthboundSeconds; }
    void RestoreControlEffects(double Slow, double Earthbound);
    ANativeWadGuardian* GetBerserkTarget() const { return BerserkTarget.Get(); }
    double GetBerserkSeconds() const { return BerserkSeconds; }
    int32 GetCreatureLife() const { return CreatureLife; }
    int32 GetBerserkTargetLife() const { return BerserkTargetLife; }
    void RestoreCreatureLife(int32 Life) { CreatureLife = FMath::Max(0, Life); }
    void RestoreBerserkTarget(ANativeWadGuardian* Target, double Seconds, int32 TargetLife);
    void RestoreEncounterHealth(int32 SavedHealth);
    void SetDefeatPickup(class ANativeWadPickup* Pickup);
    void SetSpawned(bool bSpawned);
    void ResetForGenerator();
    int32 GetBoltsFired() const { return BoltsFired; }
    int32 GetMeleeHits() const { return MeleeHits; }
    int32 GetScreamCount() const { return ScreamsFired; }
    int32 GetRegeneratedHealth() const { return RegeneratedHealth; }
    double GetDipDepth() const;
    bool HasHandledDefeatTreasure() const { return bDefeatTreasureHandled; }
    bool HasBeenStolenFrom() const { return bWasStolenFrom; }
    void RestoreStolenFrom(bool bStolen) { bWasStolenFrom = bStolen; }
    bool StealTreasure(ANativeWadPlayer& Player);
    void AlertToThief(ANativeWadPlayer& Player);
    UFUNCTION(BlueprintPure, Category="WAD|Creature")
    UMaterialInterface* GetPortraitMaterial() const { return StandingMaterial.Get(); }
    FVector2D GetPortraitSize() const;
    UFUNCTION(BlueprintPure, Category="WAD|Creature")
    int32 GetLookSourceType() const;
    bool CanSeePlayer(const ANativeWadPlayer& Player) const;
    const FString& GetEncounterName() const { return Profile.Name; }
    UFUNCTION(BlueprintPure, Category="WAD|Creature")
    int32 GetSourceType() const { return Profile.SourceType; }
    const FWadEncounterProfile& GetEncounterProfile() const { return Profile; }
    FIntVector GetSourceSteeringCounters() const { return SourceSteeringCounters; }
    bool HasSourceSteeringHeading() const { return bSourceSteeringInitialized; }
    bool RestoreSourceSteering(const FIntVector& Counters,bool Initialized);
    void ResetSourceSteering();
    FVector SourceMoveDirection(const AActor& Target,const FVector& Desired,int32 Updates,float DeltaSeconds);
    double GetGameplayRngLogicTime() const { return LogicTime; }
    void RestoreGameplayRngPhase(double Phase,bool HadTarget);
    double GetMagicMapRadius() const { return Profile.CollisionRadius; }
    FWadSourceCreatureDeathState GetSourceDeathState()const;
    bool HasSourceCreatureState()const;
    bool RestoreSourceDeathState(const FWadSourceCreatureDeathState& Saved);

private:
    friend struct FAAWadNativeImport; // Preserve existing packed-encounter art during bounded editor refresh.
    UPROPERTY(ReplicatedUsing=OnRep_Encounter, Transient) int32 SharedHealth = INDEX_NONE;
    UPROPERTY(ReplicatedUsing=OnRep_Encounter, Transient) uint8 SharedPose = 0;
    UFUNCTION() void OnRep_Encounter();
    TWeakObjectPtr<ANativeWadPlayer> MeleeTarget;
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UStaticMeshComponent> Sprite;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> DownedMaterial;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> StandingMaterial;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> AttackingMaterial;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> HurtMaterial;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> BoltMaterial;

    UPROPERTY()
    FWadEncounterProfile Profile;

    UPROPERTY()
    TObjectPtr<class ANativeWadPickup> DefeatPickup;

    void ApplyControlMovement();
    double SlowSeconds = 0.0;
    double EarthboundSeconds = 0.0;
    bool CanSeeTarget(const AActor& Target) const;
    void ClearBerserkTarget();
    TWeakObjectPtr<ANativeWadGuardian> BerserkTarget;
    double BerserkSeconds = 0.0;
    int32 CreatureLife = 0;
    int32 BerserkTargetLife = 0;
    void FireBolt(AActor& Target);
    void DropDefeatTreasure();
    bool bDefeatTreasureHandled = false;
    void TickSourceDeath(float DeltaSeconds);
    void ConfigureSourceCorpsePhysics();
    bool HasConfiguredSourceCorpsePhysics()const;
    void RestoreSourceLivingCollision();
    FCollisionResponseContainer SourceLivingCollision;
    bool bSourceLivingCollisionSaved=false;
    UPROPERTY(Transient) FWadSourceCreatureDeathState SourceDeathState=FWadSourceCreatureDeathState::Alive();
    bool bWasStolenFrom = false;
    bool TickDipper(float DeltaSeconds, bool bRise);
    bool CanMoveOnLiquid(const FVector& Direction, float DeltaSeconds) const;
    TWeakObjectPtr<ANativeWadLevel> DipperLevel;
    double DipperTime = 0.0;
    void TickRailHazard(float DeltaSeconds);
    TWeakObjectPtr<ANativeWadLevel> RailLevel;
    int32 Health = NativeWadRules::GuardianHealth;
    int32 PoisonLevel = 0;
    double PoisonTime = 5.0;
    int32 BoltsFired = 0;
    int32 MeleeHits = 0;
    int32 ScreamsFired = 0;
    int32 RegeneratedHealth = 0;
    int32 MeleeDelay = 5;
    int32 BoltDelay = 5;
    bool bHasTarget = false;
    double ExternalGroundMotionSeconds=0; // Transient provenance; NPC momentum is not checkpointed.
    double HitTime = 0.0;
    double HurtUntil = 0.0;
    double AttackPoseUntil = 0.0;
    double LogicTime = 0.0;
    // Actor yaw is the remembered heading. Runtime counters are serialized by
    // the explicit world checkpoint rather than baked back into map assets.
    UPROPERTY(Transient) FIntVector SourceSteeringCounters=FIntVector::ZeroValue;
    UPROPERTY(Transient) bool bSourceSteeringInitialized=false;
};

UCLASS()
class AAORIGINAL_API ANativeWadBolt : public AActor
{
    GENERATED_BODY()

public:
    ANativeWadBolt();
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    void Launch(UStaticMesh* Plane, UMaterialInterface* Image, const FVector& Velocity, int32 Damage,
        EWadBoltEffect Effect = EWadBoltEffect::Damage, ANativeWadLevel* ScriptLevel = nullptr);
    void SetHomingTarget(AActor* Target) { HomingTarget = Target; }
    void SetBlastRadius(float Radius) { BlastRadius = Radius; }
    void SetSourceProjectileType(int32 Type) { SourceProjectileType=Type; }
    int32 GetSourceProjectileType() const { return SourceProjectileType; }
    void SetDamageType(NativeWadRules::EProjectileDamage Element)
    {
        SetDamageMask(NativeWadRules::NormalDamage | NativeWadRules::DamageFlag(Element));
    }
    void SetDamageMask(uint8 Mask) { DamageMask = Mask; }
    virtual void Tick(float DeltaSeconds) override;

private:
    void ApplyBlast(const FVector& Origin);
    void ApplyForce(ACharacter& Target, const FVector& Origin) const;
    void DamagePlayer(ANativeWadPlayer& Player) const;

    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> Sprite;

    FVector Velocity = FVector::ZeroVector;
    UPROPERTY(Replicated) int32 SourceProjectileType=0;
    UPROPERTY(ReplicatedUsing=OnRep_BoltArt, Transient) TObjectPtr<UMaterialInterface> BoltArt;
    UFUNCTION() void OnRep_BoltArt();
    float BlastRadius = 0.0f;
    uint8 DamageMask = NativeWadRules::NormalDamage;
    int32 Damage = 0;
    EWadBoltEffect Effect = EWadBoltEffect::Damage;
    TWeakObjectPtr<ANativeWadLevel> ScriptTrap;
    TWeakObjectPtr<AActor> HomingTarget;
};

UCLASS()
class AAORIGINAL_API ANativeWadPickup : public AActor
{
    GENERATED_BODY()

public:
    ANativeWadPickup();
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    virtual void PreReplication(IRepChangedPropertyTracker& ChangedPropertyTracker) override;
    virtual void Tick(float DeltaSeconds) override;
    void Configure(UStaticMesh* Plane, UMaterialInterface* Image, int32 InType, int32 InCheckpointRevision = 0);
    void ConfigureAuthored(UStaticMesh* Plane, UMaterialInterface* Image, int32 InType, int32 InCheckpointRevision,
        FIntPoint Size, int32 Radius, bool bPassable, ANativeWadScenery* InScenery);
    virtual void Destroyed() override;
    void SetAvailable(bool bAvailable);
    bool IsAvailable() const { return !IsHidden(); }
    bool Collect(ANativeWadPlayer& Player, bool bAutoEquip = false);
    UFUNCTION(BlueprintPure, Category="WAD|Pickups")
    int32 GetItemType() const { return ItemType; }
    int32 GetCheckpointRevision() const { return CheckpointRevision; }
    bool SetAccessoryData(int32 Value);
    uint16 GetAccessoryData() const { return AccessoryData; }
    UFUNCTION(BlueprintPure, Category="WAD|Pickups")
    int32 GetSourceAccessoryData() const { return int32(AccessoryData); }
    UFUNCTION(BlueprintPure, Category="WAD|Pickups")
    bool HasAccessoryData() const { return bAccessoryDataRecorded; }
    void RestoreAccessoryData(uint16 Value, bool bRecorded);
    void SetAuthoredAmmo(int32 Index, int32 Quantity) { AmmoIndex = Index; AmmoQuantity = Quantity; }
    int32 GetAmmoIndex() const;
    int32 GetAmmoQuantity() const;
    static constexpr ECollisionChannel InteractionChannel = ECC_GameTraceChannel1;
    static ANativeWadPickup* SpawnDropped(ANativeWadLevel& Level, int32 Type, const FVector& Position);
    UFUNCTION(BlueprintPure, Category="WAD|Pickups")
    bool IsDropped() const { return bDropped; }
    double GetMagicMapRadius() const;
    bool IsMagicMapInvisible() const;
    ANativeWadScenery* GetSourceScenery() const { return Scenery; }
    bool HasSourceSupportCache() const { return bSourceSupportCached; }
    bool IsSourceHanging() const;
    uint16 GetSourceMoveAttributes() const { return SourceMoveAttributes; }
    void SetSourceMoveAttributes(uint16 Flags) { SourceMoveAttributes=Flags; }
    void InitializeSourceSupport(ANativeWadLevel& Level,int32 Sector,double Offset,double Height,int32 Radius,uint16 Attributes,
        uint16 MoveFlags,TConstArrayView<ANativeWadScenery*> Candidates);
    UFUNCTION(BlueprintPure,Category="WAD|Pickups")
    int32 GetSupportThingId() const { return SupportThing; }
    UFUNCTION(BlueprintPure,Category="WAD|Pickups")
    double GetSupportLift() const { return SupportLift; }
    void UpdateSourceSupport();
    void StartThrow(ANativeWadLevel& Level,const FVector& Velocity,double Phase=0);
    void AdvanceThrow(float DeltaSeconds);
    FVector GetThrowVelocity() const {return ThrowVelocity;}
    double GetThrowPhase() const {return ThrowPhase;}


private:
    friend struct FAAWadNativeImport; // Bounded editor art migration preserves actor/state identity.
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<USphereComponent> HitTarget;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UStaticMeshComponent> Sprite;

    UPROPERTY(ReplicatedUsing=OnRep_Pickup)
    int32 ItemType = 0;

    UPROPERTY()
    int32 CheckpointRevision = 0;
    UPROPERTY(Replicated)
    int32 AmmoIndex = INDEX_NONE;
    UPROPERTY(Replicated)
    int32 AmmoQuantity = 0;
    UPROPERTY(Replicated)
    bool bAccessoryDataRecorded = false;
    UPROPERTY(Replicated)
    uint16 AccessoryData = 0;
    bool bCollectionCommitted = false;
    UPROPERTY(ReplicatedUsing=OnRep_Pickup, Transient) bool bDropped = false;
    UPROPERTY(ReplicatedUsing=OnRep_Pickup, Transient) uint8 SharedPresence = 0;
    UFUNCTION() void OnRep_Pickup();
    TWeakObjectPtr<ANativeWadLevel> ThrowLevel;
    FVector ThrowVelocity=FVector::ZeroVector;
    double ThrowPhase=0;
    UPROPERTY() uint16 SourceMoveAttributes=0;
    bool bSourceSupportCached=false;
    bool bInitialSourceSupport=true;
    TWeakObjectPtr<ANativeWadLevel> SupportLevel;
    TArray<TWeakObjectPtr<ANativeWadScenery>> SupportCandidates;
    int32 SupportSector=INDEX_NONE;
    int32 SupportThing=INDEX_NONE;
    double SupportBaseOffset=0;
    double SourceSupportHeight=0;
    int32 SourceSupportRadius=0;
    double SupportLift=0;
    double LastSupportZ=0;
    double LastSupportAttachmentZ=0;
    uint16 SourceSupportAttributes=0;

    UPROPERTY()
    TObjectPtr<ANativeWadScenery> Scenery;
};
