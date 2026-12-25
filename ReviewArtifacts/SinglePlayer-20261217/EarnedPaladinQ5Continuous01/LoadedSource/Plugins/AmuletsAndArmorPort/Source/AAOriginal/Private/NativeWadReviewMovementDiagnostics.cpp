#include "NativeWadReviewMovementDiagnostics.h"
#include "NativeWadPlayer.h"
#include "NativeWadEncounter.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "Engine/OverlapResult.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Json.h"
#include "Misc/FileHelper.h"

void CaptureNativeWadReviewMovementFailure(ANativeWadPlayer& P,FVector2D Target,
    const FString& Path,bool Walking,bool Backing,const FString& HeldKey)
{
    auto* W=P.GetWorld();auto* M=P.GetCharacterMovement();auto* C=P.GetController<APlayerController>();
    auto* Capsule=P.GetCapsuleComponent();if(!W||!M||!C||!Capsule){return;}
    auto Report=MakeShared<FJsonObject>();
    Report->SetStringField(TEXT("scope"),TEXT("Read-only movement snapshot before review input cleanup; no actor movement or resource changes."));
    Report->SetStringField(TEXT("map"),W->GetMapName());
    Report->SetStringField(TEXT("position"),P.GetActorLocation().ToString());
    Report->SetStringField(TEXT("target"),Target.ToString());
    Report->SetNumberField(TEXT("distance"),FVector2D::Distance(FVector2D(P.GetActorLocation()),Target));
    Report->SetStringField(TEXT("view_rotation"),C->GetControlRotation().ToString());
    const FVector2D Offset=Target-FVector2D(P.GetActorLocation());
    const FVector2D Desired=Offset.GetClampedToMaxSize(M->GetMaxSpeed()/6.0)*6.0;
    const FVector2D Error=Desired-FVector2D(P.GetVelocity());
    Report->SetStringField(TEXT("close_desired_velocity"),Desired.ToString());
    Report->SetStringField(TEXT("close_velocity_error"),Error.ToString());
    Report->SetNumberField(TEXT("close_requested_scale"),FMath::Min(1.0,Error.Size()/FMath::Max(1.0,double(M->GetMaxAcceleration())*FMath::Max(.001f,W->GetDeltaSeconds()))));
    Report->SetStringField(TEXT("velocity"),P.GetVelocity().ToString());
    Report->SetStringField(TEXT("acceleration"),M->GetCurrentAcceleration().ToString());
    Report->SetStringField(TEXT("pending_input"),P.GetPendingMovementInputVector().ToString());
    Report->SetStringField(TEXT("last_input"),P.GetLastMovementInputVector().ToString());
    Report->SetBoolField(TEXT("inventory_open"),P.IsInventoryOpen());
    Report->SetBoolField(TEXT("paralyzed"),P.IsParalyzed());
    Report->SetBoolField(TEXT("move_input_ignored"),C->IsMoveInputIgnored());
    Report->SetBoolField(TEXT("grounded"),M->IsMovingOnGround());
    Report->SetNumberField(TEXT("movement_mode"),int32(M->MovementMode));
    Report->SetNumberField(TEXT("max_speed"),M->GetMaxSpeed());
    Report->SetNumberField(TEXT("max_acceleration"),M->GetMaxAcceleration());
    Report->SetNumberField(TEXT("delta_seconds"),W->GetDeltaSeconds());
    Report->SetNumberField(TEXT("capsule_radius"),Capsule->GetScaledCapsuleRadius());
    Report->SetNumberField(TEXT("capsule_half_height"),Capsule->GetScaledCapsuleHalfHeight());
    Report->SetBoolField(TEXT("driver_walking"),Walking);Report->SetBoolField(TEXT("driver_backing"),Backing);
    Report->SetStringField(TEXT("driver_held_key"),HeldKey);
    Report->SetBoolField(TEXT("key_w"),C->IsInputKeyDown(EKeys::W));
    Report->SetBoolField(TEXT("key_s"),C->IsInputKeyDown(EKeys::S));
    Report->SetBoolField(TEXT("key_a"),C->IsInputKeyDown(EKeys::A));
    Report->SetBoolField(TEXT("key_d"),C->IsInputKeyDown(EKeys::D));
    const auto ActorJson=[](AActor* Actor,UPrimitiveComponent* Component)
    {
        auto Row=MakeShared<FJsonObject>();Row->SetStringField(TEXT("actor"),GetNameSafe(Actor));
        Row->SetStringField(TEXT("component"),GetNameSafe(Component));
        if(Actor){Row->SetStringField(TEXT("class"),Actor->GetClass()->GetName());Row->SetStringField(TEXT("position"),Actor->GetActorLocation().ToString());}
        if(Component){Row->SetNumberField(TEXT("pawn_response"),int32(Component->GetCollisionResponseToChannel(ECC_Pawn)));}
        if(const auto* Enemy=Cast<ANativeWadGuardian>(Actor))
        {Row->SetNumberField(TEXT("source_type"),Enemy->GetSourceType());Row->SetNumberField(TEXT("health"),Enemy->GetEncounterHealth());Row->SetBoolField(TEXT("defeated"),Enemy->IsDefeated());}
        return Row;
    };
    const FVector Start=P.GetActorLocation();FCollisionQueryParams Query(SCENE_QUERY_STAT(ReviewMovementFailure),false,&P);
    Query.bFindInitialOverlaps=true;
    TArray<FHitResult> Hits;
    W->SweepMultiByChannel(Hits,Start,FVector(Target,Start.Z),FQuat::Identity,ECC_Pawn,
        Capsule->GetCollisionShape(),Query,FCollisionResponseParams(Capsule->GetCollisionResponseToChannels()));
    TArray<TSharedPtr<FJsonValue>> Rows;
    for(const auto& Hit:Hits)
    {
        auto Row=ActorJson(Hit.GetActor(),Hit.GetComponent());Row->SetBoolField(TEXT("blocking"),Hit.bBlockingHit);
        Row->SetBoolField(TEXT("initial_penetration"),Hit.bStartPenetrating);Row->SetNumberField(TEXT("distance"),Hit.Distance);
        Row->SetNumberField(TEXT("time"),Hit.Time);Row->SetStringField(TEXT("normal"),Hit.ImpactNormal.ToString());
        Rows.Add(MakeShared<FJsonValueObject>(Row));
    }
    Report->SetArrayField(TEXT("sweep_hits"),Rows);Rows.Reset();
    TArray<FOverlapResult> Overlaps;
    W->OverlapMultiByChannel(Overlaps,Start,FQuat::Identity,ECC_Pawn,Capsule->GetCollisionShape(),Query,
        FCollisionResponseParams(Capsule->GetCollisionResponseToChannels()));
    for(const auto& Overlap:Overlaps)
    {auto Row=ActorJson(Overlap.GetActor(),Overlap.GetComponent());Row->SetBoolField(TEXT("blocking"),Overlap.bBlockingHit);Rows.Add(MakeShared<FJsonValueObject>(Row));}
    Report->SetArrayField(TEXT("current_overlaps"),Rows);
    Report->SetStringField(TEXT("floor_component"),GetNameSafe(M->CurrentFloor.HitResult.GetComponent()));
    Report->SetStringField(TEXT("floor_normal"),M->CurrentFloor.HitResult.ImpactNormal.ToString());
    Report->SetNumberField(TEXT("floor_distance"),M->CurrentFloor.FloorDist);
    FString Text;FJsonSerializer::Serialize(Report,TJsonWriterFactory<>::Create(&Text));
    if(!FFileHelper::SaveStringToFile(Text,*Path)){UE_LOG(LogTemp,Warning,TEXT("Could not save read-only review movement diagnostics."));}
}
