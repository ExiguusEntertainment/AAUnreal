#include "NativeWadTextPalette.h"
#include "UObject/Object.h"
#include "UObject/WeakObjectPtr.h"
#include "UObject/WeakObjectPtrTemplates.h"

FWadTextPalette::FWadTextPalette(){Reset();}

void FWadTextPalette::Reset(int32 Seed)
{
    Glows=FIntVector(20);Velocity=FIntVector(1,2,3);Bursts=FIntVector::ZeroValue;
    Colors.Init(FIntVector::ZeroValue,29);Cycle.Init(0,8);CycleStart=0;
    LastTick=Accumulated=0;bClockStarted=false;Stream.Initialize(Seed);
    // Start with the first real ColorGlowUpdate, not GAME.PAL's deliberately
    // black placeholders. Subsequent updates follow the source eight-tick gate.
    RandomUpdate();
}

void FWadTextPalette::RandomUpdate()
{
    uint32 Random[9];for(uint32& Value:Random){Value=Stream.GetUnsignedInt();}
    AdvanceUpdate(Random);
}

bool FWadTextPalette::AdvanceUpdate(TConstArrayView<uint32> Random)
{
    if(Random.Num()!=9){return false;}
    for(int32 I=0;I<3;++I)
    {
        Glows[I]+=Velocity[I];
        if(Glows[I]>63){Glows[I]=63;Velocity[I]=-Velocity[I];}
        else if(Glows[I]<20){Glows[I]=20;Velocity[I]=-Velocity[I];}
    }
    int32 N[9];for(int32 I=0;I<8;++I){N[I]=int32(Random[I]&31)+32;}N[8]=int32(Random[8]&63);
    if(N[6]==32){Bursts.X=63;}if(N[7]==32){Bursts.Y=63;}if(N[8]==32){Bursts.Z=63;}
    for(int32 I=0;I<8;++I){Cycle[CycleStart]=(I+1)*6+23;CycleStart=(CycleStart+1)%8;}
    CycleStart=(CycleStart+1)%8;
    Bursts.X=FMath::Max(0,Bursts.X-4);Bursts.Y=FMath::Max(0,Bursts.Y-6);Bursts.Z=FMath::Max(0,Bursts.Z-4);
    const auto Set=[&](int32 Index,FIntVector RGB)
    {Colors[Index-226]={FMath::Clamp(RGB.X,0,63),FMath::Clamp(RGB.Y,0,63),FMath::Clamp(RGB.Z,0,63)};};
    for(int32 I=0;I<8;++I){Set(226+I,{Cycle[I],0,0});}
    Set(234,{N[0],0,0});Set(235,{N[1],0,0});Set(236,{N[2],0,0});
    Set(237,{N[3],N[3]/2,0});Set(238,{N[4],N[4]/2,0});
    Set(239,{N[6],N[6]-10,0});Set(240,{N[7],N[7]-10,0});
    Set(241,FIntVector(N[0]));Set(242,{0,N[3],0});Set(243,{0,0,N[4]});
    Set(244,{Bursts.X,Bursts.X,0});Set(245,FIntVector(Bursts.Y));Set(246,{Bursts.Z,Bursts.Z,0});
    Set(247,Glows);Set(248,FIntVector(Glows.Z));Set(249,{Glows.X,0,Glows.X});
    Set(250,{Glows.X,0,0});Set(251,{Glows.Z,0,Glows.X});Set(252,{0,Glows.Y,0});
    Set(253,{0,Glows.Y,Glows.Z});Set(254,{0,0,Glows.Z});
    return true;
}

void FWadTextPalette::UpdateClock(double Seconds)
{
    if(!FMath::IsFinite(Seconds)||Seconds<0||!FMath::IsFinite(Seconds*70.0)){return;}
    const uint32 Tick=uint32(FMath::Fmod(FMath::FloorToDouble(Seconds*70.0+1.e-7),4294967296.0));
    if(bClockStarted)
    {
        // COLOR.C's word16 delta, and its one update/reset (no catch-up loop).
        Accumulated+=uint16(Tick-LastTick);
        if(Accumulated>=8){RandomUpdate();Accumulated=0;}
    }
    LastTick=Tick;bClockStarted=true;
}

FIntVector FWadTextPalette::GetDAC(int32 Index) const
{return Index>=226&&Index<=254?Colors[Index-226]:FIntVector::ZeroValue;}

TArray<FColor> FWadTextPalette::Compose(TConstArrayView<FColor> BasePalette) const
{
    if(BasePalette.Num()!=256){return {};}
    TArray<FColor> Result;Result.Append(BasePalette.GetData(),BasePalette.Num());
    for(int32 Index=226;Index<=254;++Index)
    {
        const FIntVector RGB=GetDAC(Index);
        Result[Index]=FColor(uint8(RGB.X*255/63),uint8(RGB.Y*255/63),uint8(RGB.Z*255/63),255);
    }
    return Result;
}

TArray<FColor> NativeWadTextPalette::ForView(const UObject& View,TConstArrayView<FColor> BasePalette,double Seconds)
{
    static TMap<TWeakObjectPtr<const UObject>,FWadTextPalette> Views;
    for(auto It=Views.CreateIterator();It;++It){if(!It.Key().IsValid()){It.RemoveCurrent();}}
    auto& Palette=Views.FindOrAdd(TWeakObjectPtr<const UObject>(&View));
    Palette.UpdateClock(Seconds);return Palette.Compose(BasePalette);
}
