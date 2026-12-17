#include "NativeWadCorpseMetadata.h"
#if WITH_EDITOR
#include "NativeWadSpriteLighting.h"
#include "NativeWadItemSource.h"
#include "NativeWadArt.h"
#include "Misc/Paths.h"
bool NativeWadCorpseMetadata::Populate(int32 Type,const FString& Text,const FString& List,FWadSourceObjectDescriptor& D,FString& Error)
{
 TArray<FString> Rows;Text.ParseIntoArrayLines(Rows);TArray<int32> V;
 for(auto Row:Rows){FString Left,Right;if(Row.Split(TEXT(";"),&Left,&Right)){Row=Left;}Row.TrimStartAndEndInline();if(Row.IsEmpty()){continue;}int32 Value;if(!LexTryParseString(Value,*Row)){Error=TEXT("Malformed original corpse definition");return false;}V.Add(Value);}
 int32 Picture;if(!ParseWadObjectInitialPicture(V,Picture)){Error=TEXT("Invalid original complete stance/frame structure");return false;}
 TMap<int32,FString> Pictures;Rows.Reset();List.ParseIntoArrayLines(Rows);
 for(const auto& Row:Rows){TArray<FString> W;Row.ParseIntoArrayWS(W);if(W.Num()>1&&W[1].IsNumeric()&&FPaths::GetExtension(W[0]).Equals(TEXT("CPC"),ESearchCase::IgnoreCase)){Pictures.Add(FCString::Atoi(*W[1]),W[0].Replace(TEXT("\\"),TEXT("/")));}}
 const FTCHARToUTF8 OriginalList(*List);D.FrameListSha1=NativeWadArt::SHA1(MakeArrayView(reinterpret_cast<const uint8*>(OriginalList.Get()),OriginalList.Length()));
 D.bHasDeathFrames=false;D.DeathPictureAttributes.Reset();D.DeathFinalAttributes=D.Attributes;
 int32 Cursor=8+V[0]*4;uint16 Attributes=D.Attributes;
 for(int32 Stance=0;Stance<V[0];++Stance)
 {
  const int32 Count=V[8+Stance*4],Headers=Cursor;Cursor+=Count*4;
  for(int32 Frame=0;Frame<Count;++Frame)
  {
   const int32 At=Headers+Frame*4,Angles=V[At];
   if(Stance==3)
   {
    D.bHasDeathFrames=true;Attributes|=uint16(V[At+3]);
    // OBJTYPE.C hardcoded source shadow cleanup on death frames4 and later.
    if((Type&0x0fff)==1003&&Frame>=4){Attributes|=0x1000;}
    D.DeathFinalAttributes=Attributes;
   }
   for(int32 A=0;A<Angles;++A)
   {
    const int32 Id=FMath::Abs(V[Cursor++]);if(Stance!=3){continue;}
    const auto* Name=Pictures.Find(Id);if(!Name){Error=TEXT("Missing original death-frame picture reference");return false;}
    const FString Key=(FPaths::GetPath(D.HeaderPath)/(*Name)).ToUpper();
    // A repeated picture resolves to its last death-frame occurrence, the
    // native static downed presentation. Source flags accumulate with OR.
    D.DeathPictureAttributes.Add(Key,Attributes);
   }
  }
 }
 return Cursor==V.Num();
}
#endif
