#include "NativeWadPlayer.h"
#include "NativeWadGameplayRng.h"
#include "NativeWadEncounter.h"
#include "NativeWadLevel.h"
#include "NativeWadRules.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"

bool ANativeWadGuardian::StealTreasure(ANativeWadPlayer& Player)
{
    if (!HasAuthority() || IsHidden() || IsDefeated()) { return false; }
    if (bWasStolenFrom)
    {
        Player.ShowInteractionMessage(TEXT("Nothing to steal!"));
        return true;
    }
    const int32 Item = ResolveWadStolenTreasure(GetLookSourceType(), uint16(NativeWadGameplayRng::Draw(this,EWadGameplayRng::Loot)));
    if (Item == 0)
    {
        bWasStolenFrom = true; // The source also records a successful empty search.
        Player.ShowInteractionMessage(TEXT("Nothing to steal!"));
        return true;
    }
    // INVENTOR.C InventoryCreateObjectInHand executes GET before returning;
    // stolen source coins therefore enter the purse, not carried inventory.
    const bool bCreated = NativeWadRules::CoinValueCopper(Item) > 0
        ? Player.CollectItem(Item) : Player.CreateWadItemInMouseHand(Item);
    if (bCreated)
    {
        bWasStolenFrom = true;
        Player.ShowInteractionMessage(TEXT("Stole item!"));
        return true;
    }
    // Source falls back to an ordinary world drop when creation in hand fails.
    // Commit the creature's ownership only once one of the destinations exists.
    const TActorIterator<ANativeWadLevel> Level(GetWorld());
    const FVector Feet = Player.GetActorLocation()
        - FVector(0, 0, Player.GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
    if (Level && ANativeWadPickup::SpawnDropped(**Level, Item, Feet))
    {
        bWasStolenFrom = true;
        Player.ShowInteractionMessage(TEXT("Stolen item dropped."));
        return true;
    }
    Player.ShowInteractionMessage(TEXT("There is no room for the stolen item."));
    return false;
}

void ANativeWadGuardian::AlertToThief(ANativeWadPlayer& Player)
{
    if (!HasAuthority() || IsHidden() || IsDefeated()) { return; }
    ClearBerserkTarget();
    bHasTarget = true;
    SetActorRotation((Player.GetActorLocation() - GetActorLocation()).Rotation());
}

bool ANativeWadPlayer::TryWadThieving()
{
    using namespace NativeWadRules;
    if (IsDefeated() || IsInventoryOpen() || GetReadyItem() != 143 || !HasAuthority()) { return false; }
    const int32 Class = GetCharacterClass();
    if (Class != RogueClass && Class != MagicianClass && Class != MercenaryClass)
    {
        ShowInteractionMessage(TEXT("Your class doesn't have any thieving abilities."));
        return false;
    }
    const int32 Skill = GetEffectiveAttribute(StealthAttribute) / (Class == RogueClass ? 1 : 2);
    const FVector Forward = FRotator(0, GetControlRotation().Yaw, 0).Vector();
    const FVector Position = GetActorLocation()
        - FVector(0, 0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight()) + FVector(0, 0, 30);
    const FVector Search = Position + Forward * 50.0;
    ANativeWadGuardian* Victim = nullptr;
    for (TActorIterator<ANativeWadGuardian> Enemy(GetWorld()); Enemy; ++Enemy)
    {
        if (Enemy->IsHidden() || Enemy->IsDefeated()) { continue; }
        const double Radius = Enemy->GetCapsuleComponent()->GetScaledCapsuleRadius() + 15.0;
        const double HalfHeight = Enemy->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 15.0;
        if (FVector::DistSquared2D(Search, Enemy->GetActorLocation()) <= FMath::Square(Radius)
            && FMath::Abs(Search.Z - Enemy->GetActorLocation().Z) <= HalfHeight)
        {
            Victim = *Enemy;
            break;
        }
    }
    const double Now = GetWorld()->GetTimeSeconds();
    if (Now < LastWadThievingTime) { LastWadThievingTime = Now; }
    if (Victim)
    {
        if (GetMouseHandItem() != 0)
        {
            ShowInteractionMessage(TEXT("Cannot steal with item in mouse hand!"));
            return false;
        }
        if (Now - LastWadThievingTime < 2.0)
        {
            ShowInteractionMessage(TEXT("Cannot steal right now.  Wait a moment."));
            return false;
        }
        LastWadThievingTime = Now;
        if (NativeWadGameplayRng::Range(this,EWadGameplayRng::Combat,0,99) < Skill) { return Victim->StealTreasure(*this); }
        if (NativeWadGameplayRng::Range(this,EWadGameplayRng::Combat,0,99) * 4 < 120 - Skill)
        {
            for (TActorIterator<ANativeWadGuardian> Enemy(GetWorld()); Enemy; ++Enemy)
            {
                if (FVector::DistSquared2D(GetActorLocation(), Enemy->GetActorLocation()) <= FMath::Square(100.0))
                { Enemy->AlertToThief(*this); }
            }
            ShowInteractionMessage(TEXT("Oh oh!  You failed to steal and were noticed!"));
        }
        else { ShowInteractionMessage(TEXT("You failed to steal")); }
        return false;
    }
    ANativeWadLevel* Level = NativeLevel.Get();
    const int32 Sector = Level ? Level->FindDoorFromView(Position, Forward, 50.0, this) : INDEX_NONE;
    if (Sector == INDEX_NONE)
    {
        ShowInteractionMessage(TEXT("No door to unlock or person to steal."));
        return false;
    }
    const int32 Lock = Level->GetDoorLockStrength(Sector);
    if (Lock == 0)
    {
        ShowInteractionMessage(TEXT("Door is already unlocked."));
        return false;
    }
    if (Now - LastWadThievingTime < 2.0)
    {
        ShowInteractionMessage(TEXT("Cannot pick lock right now.  Wait a moment."));
        return false;
    }
    LastWadThievingTime = Now;
    if (NativeWadGameplayRng::Range(this,EWadGameplayRng::Combat,0,99) >= Skill)
    {
        ShowInteractionMessage(TEXT("You failed to pick the lock"));
        return false;
    }
    if (Lock == AbsoluteDoorLock && NativeWadGameplayRng::Range(this,EWadGameplayRng::Combat,0,99) != 0)
    {
        ShowInteractionMessage(TEXT("Door appears to have a superior lock"));
        return false;
    }
    // CLIENT.C's Mercenary exclusion is only a comment. Its actual dispatch
    // uses the same half-skill door path as Magician, which is retained here.
    if (!Level->PickDoorLock(Sector)) { return false; }
    ShowInteractionMessage(Lock == AbsoluteDoorLock ? TEXT("Door jimmied open without key!")
        : Level->GetDoorLockStrength(Sector) == 0 ? TEXT("Door is now unlocked") : TEXT("Lock on door is decreased"));
    return true;
}
