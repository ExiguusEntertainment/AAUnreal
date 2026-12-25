#include "NativeWadForces.h"
#include "NativeWadEncounter.h"
#include "GameFramework/CharacterMovementComponent.h"
void NativeWadForces::AddImpulse(ACharacter& Target,const FVector& Impulse,bool bVelocityChange)
{
    if(auto* Creature=Cast<ANativeWadGuardian>(&Target)) { Creature->ApplySourceExternalImpulse(Impulse,bVelocityChange); }
    else { Target.GetCharacterMovement()->AddImpulse(Impulse,bVelocityChange); }
}
