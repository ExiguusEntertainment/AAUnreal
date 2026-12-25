#include "NativeWadDamageFeedback.h"
#include "NativeWadPlayer.h"
#include "NativeWadRules.h"

TArray<FIntVector> NativeWadDamageFeedback::TypedFlashes(int32 Amount,uint8 Mask)
{
    using namespace NativeWadRules;
    TArray<FIntVector> Out;
    if(Amount<0||(Mask&SpecialDamage)){return Out;}
    const int32 Effects=FMath::CountBits(Mask&127);
    if(Effects==0){return Out;}
    Amount/=Effects;
    const int32 Positive=Amount>>3;
    const int32 Negative=-int32((int64(Amount)+7)/8); // (-amt)>>3, not -(amt>>3).
    if(Mask&NormalDamage){Out.Add({Positive,Negative,Negative});}
    if(Mask&DamageFlag(EProjectileDamage::Fire)){Out.Add({Positive,Negative,Negative});}
    if(Mask&DamageFlag(EProjectileDamage::Acid)){Out.Add({Positive,Positive,Positive});}
    if(Mask&DamageFlag(EProjectileDamage::Poison)){Out.Add({Negative,Positive,Negative});}
    if(Mask&DamageFlag(EProjectileDamage::Electricity)){Out.Add({Positive,Positive,Negative});}
    if(Mask&DamageFlag(EProjectileDamage::ManaDrain)){Out.Add({Positive,Negative,Positive});}
    if(Mask&DamageFlag(EProjectileDamage::Piercing)){Out.Add({0,0,Positive});}
    return Out;
}
void NativeWadDamageFeedback::Present(ANativeWadPlayer& Player,int32 Amount,uint8 Mask)
{for(const FIntVector RGB:TypedFlashes(Amount,Mask)){Player.AddWadColorFlash(RGB);}}
