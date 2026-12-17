#include "NativeWadDamageView.h"

bool FWadDamageView::ShouldSmack(int32 Damage,int32 Health,int32 Gate)
{return Damage>=400&&(Gate%1500<Damage||Damage>(Health>>2));}
uint16 FWadDamageView::SmackUnits(int32 First,int32 Second)
{
    const int32 Difference=FMath::Clamp(First,0,32767)-FMath::Clamp(Second,0,32767);
    // STATS.C shifts the signed difference BEFORE taking its absolute value.
    const int32 Shifted=Difference>=0?Difference/32:-int32((int64(-Difference)+31)/32);
    return uint16(FMath::Abs(Shifted));
}
void FWadDamageView::NotifyHit(int32 Damage,int32 Health)
{
    if(Damage<400){return;}
    // Cosmetic state is independent of saved gameplay streams and audio mute.
    const int32 Gate=FMath::RandRange(0,32767);
    if(ShouldSmack(Damage,Health,Gate))
    {
        const int32 First=FMath::RandRange(0,32767);
        const int32 Second=FMath::RandRange(0,32767);
        Queue(SmackUnits(First,Second));
    }
}
uint16 FWadDamageView::ConsumeForView(uint64 Frame,bool Paused)
{
    if(Paused){return 0;}
    if(ActiveFrame!=Frame)
    {
        ActiveFrame=Frame;ActiveUnits=bPending?PendingUnits:0;
        PendingUnits=0;bPending=false;
    }
    return ActiveUnits;
}
FWadColorFlash FWadDamageView::ComposeFlash(const FWadColorFlash& Transient,bool Defeated)
{
    FWadColorFlash Copy=Transient;
    Copy.AddGlobalRGB(DefeatFilter(Defeated));return Copy;
}
