#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "NativeWadArt.h"
#include "NativeWadReservedPalette.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAReservedSourceRoles,"AAOriginal.WAD.Art.ReservedPalette.SourceRoles",
 EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAReservedSourceRoles::RunTest(const FString& Parameters)
{
 TArray<uint8> Shade;const auto Root=FPaths::ProjectDir()/TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Resources/ArtFinal");
 if(!FFileHelper::LoadFileToArray(Shade,*(Root/TEXT("MDAT/PALINDEX.DAT")))||Shade.Num()!=64*256){AddError(TEXT("Original shading table unavailable"));return false;}
 for(int32 I=224;I<256;++I)
 {
  for(int32 L=0;L<64;++L){if(Shade[L*256+I]!=I){AddError(TEXT("Original reserved index was shaded"));return false;}}
  TestEqual(FString::Printf(TEXT("Index %d bypasses source shading"),I),NativeWadArt::ReservedMaskPixel(uint8(I),true).R,uint8(255));
 }
 for(uint8 I:{uint8(224),uint8(225),uint8(255)}){TestEqual(TEXT("Reserved static is not inferred as animated glow"),NativeWadArt::ReservedMaskPixel(I,true).G,uint8(0));}
 for(int32 I=226;I<=233;++I){const auto P=NativeWadArt::ReservedMaskPixel(uint8(I),true);TestEqual(TEXT("Cycle has distinct phase"),P.B,uint8(I-226));TestEqual(TEXT("Cycle role"),P.G,uint8(1));}
 TestEqual(TEXT("Gray flicker is independent from red flicker"),NativeWadArt::ReservedMaskPixel(241,true).G,uint8(5));
 TestEqual(TEXT("White spark has a distinct role"),NativeWadArt::ReservedMaskPixel(245,true).G,uint8(9));
 TestEqual(TEXT("Cyan channel glow has a distinct role"),NativeWadArt::ReservedMaskPixel(253,true).G,uint8(16));
 TestFalse(TEXT("Ordinary palette index is shade exempt"),NativeWadArt::ReservedMaskPixel(223,true).R!=0);
 TArray<uint8> Map;Map.SetNumUninitialized(256);for(int32 I=0;I<256;++I){Map[I]=uint8(I);}Map[0]=253;Map[1]=253;Map[224]=1;Map[2]=0;
 TestEqual(TEXT("Raw zero stays transparent before remapping"),NativeWadArt::ReservedMaskPixel(0,true,Map),FColor(0,0,0,0));
 TestEqual(TEXT("Variant remaps ordinary source into cyan glow"),NativeWadArt::ReservedMaskPixel(1,true,Map),FColor(255,16,0,255));
 TestEqual(TEXT("Variant remaps reserved source into ordinary shading"),NativeWadArt::ReservedMaskPixel(224,true,Map),FColor(0,0,0,255));
 TestEqual(TEXT("Mapped zero from an opaque raw index remains opaque"),NativeWadArt::ReservedMaskPixel(2,true,Map),FColor(0,0,0,255));
 return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAReservedMaskCodec,"AAOriginal.WAD.Art.ReservedPalette.SourceMasks",
 EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAReservedMaskCodec::RunTest(const FString& Parameters)
{
 // Inclusive CPC columns: first has [ordinary,glow], second is empty.
 const TArray<uint8> CPC={2,0,2,0,12,0,0,1,0,0,255,255,12,253};FWadIndexedMipChain Decoded;
 TestTrue(TEXT("Exact inclusive CPC index payload decodes"),NativeWadArt::DecodeSpriteIndices(CPC,Decoded));
 if(Decoded.Mips.Num()!=1){return false;}
 TestTrue(TEXT("CPC converted to row-major original indices"),Decoded.Mips[0].Indices==TArray<uint8>({12,0,253,0}));
 TArray<TArray<FColor>> Masks;int64 Count=-1;
 TestTrue(TEXT("Original index mask decodes"),NativeWadArt::BuildReservedMasks(Decoded,true,{},Masks,Count));
 TestEqual(TEXT("One reserved texel; no RGB inference"),Count,int64(1));
 TestEqual(TEXT("Transparent empty column retained"),Masks[0][1].A,uint8(0));
 const auto Before=Decoded;auto Bad=CPC;Bad[4]=11;
 TestFalse(TEXT("Column cannot overlap directory"),NativeWadArt::DecodeSpriteIndices(Bad,Decoded));
 TestTrue(TEXT("Failed decoder preserves output"),Decoded.Mips[0].Indices==Before.Mips[0].Indices);
 FWadIndexedMipChain Authored;Authored.OriginalSize={16,16};
 for(int32 L=0;L<5;++L){auto& M=Authored.Mips.AddDefaulted_GetRef();M.Size={16>>L,16>>L};M.Indices.Init(L==3?253:12,M.Size.X*M.Size.Y);}
 TestTrue(TEXT("Each authored level classified independently"),NativeWadArt::BuildReservedMasks(Authored,true,{},Masks,Count));
 TestEqual(TEXT("All five authored levels retained"),Masks.Num(),5);TestEqual(TEXT("Glow exists only at source level three"),Count,int64(4));
 TestEqual(TEXT("No regenerated glow in level zero"),Masks[0][0].R,uint8(0));TestEqual(TEXT("Source level three glow preserved"),Masks[3][0].R,uint8(255));
 const auto Good=Masks;const auto GoodCount=Count;Authored.Mips[3].Indices.Pop();
 TestFalse(TEXT("Malformed mip refuses transactionally"),NativeWadArt::BuildReservedMasks(Authored,true,{},Masks,Count));
 TestTrue(TEXT("Failed mip decoder preserves mask"),Masks==Good);TestEqual(TEXT("Failed mip decoder preserves count"),Count,GoodCount);
 return true;
}
