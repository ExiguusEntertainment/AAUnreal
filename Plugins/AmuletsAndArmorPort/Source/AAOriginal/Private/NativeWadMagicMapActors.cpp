#include "NativeWadMagicMapActors.h"
#include "NativeWadSpriteLighting.h"
bool NativeWadMagicMapActors::MakeMarker(int32 Type,FVector Position,FVector Origin,bool ServerId,bool CreatureState,FWadMagicMap::FMarker& Out)
{
 if(!ServerId||Type<=0||Type>MAX_uint16||Position.ContainsNaN()||Origin.ContainsNaN()){return false;}
 const auto* Definition=NativeWadObjectMetadata::Find(Type);if(!Definition||Definition->Radius<0){return false;}
 Out={FVector2D(Position-Origin),double(Definition->Radius),CreatureState,(Definition->Attributes&0x0004)!=0,CreatureState};return true;
}
