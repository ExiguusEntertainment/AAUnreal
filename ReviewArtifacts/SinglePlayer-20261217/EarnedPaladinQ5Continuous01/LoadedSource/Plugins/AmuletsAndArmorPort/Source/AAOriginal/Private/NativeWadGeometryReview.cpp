#include "NativeWadGeometryReview.h"
#include "NativeWadLevel.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "CollisionQueryParams.h"
#include "CollisionShape.h"
bool NativeWadGeometryReview::Blocks(const ANativeWadLevel& Level,FVector Start,FVector End,const FCollisionShape& Shape,FHitResult* Out)
{
 auto* World=Level.GetWorld();if(!World){return false;}
 FCollisionQueryParams Query(SCENE_QUERY_STAT(ReviewNativeLevelGeometry),true);
 // Ignore actors before the sweep, so an unrelated body cannot conceal a
 // farther native source wall. Keep every native level actor's geometry.
 for(TActorIterator<AActor> Actor(World);Actor;++Actor)
 {if(!Actor->IsA<ANativeWadLevel>()){Query.AddIgnoredActor(*Actor);}}
 FHitResult Hit;const bool Blocked=World->SweepSingleByChannel(Hit,Start,End,FQuat::Identity,ECC_Pawn,Shape,Query);
 if(Out){*Out=Hit;}return Blocked;
}
