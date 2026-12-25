#include "Misc/AutomationTest.h"
#include "../../AAOriginal/Private/NativeWadSpriteLighting.h"
#include "NativeWadLevel.h"
#include "../../AAOriginal/Private/NativeWadHudData.h"
#include "Engine/StaticMesh.h"
#include "Materials/Material.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "UObject/UnrealType.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/SecureHash.h"
#include "Misc/PackageName.h"
#include "Misc/OutputDeviceNull.h"
#include "EngineUtils.h"
#include "UObject/Package.h"
#if WITH_DEV_AUTOMATION_TESTS
#if WITH_EDITOR
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalSpritePromotionConflict,"AAOriginal.WAD.Presentation.SpritePromotionConflict",
 EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalSpritePromotionConflict::RunTest(const FString&)
{
 const FString Package=TEXT("/Game/Maps/L30");
 auto* World=LoadObject<UWorld>(nullptr,TEXT("/Game/Maps/L30.L30"));
 if(!TestNotNull(TEXT("Actual L30 world is available"),World)){return false;}
 TActorIterator<ANativeWadLevel> It(World);
 if(!TestTrue(TEXT("L30 contains its native level"),bool(It))){return false;}
 auto* Level=*It;const bool OriginalMode=Level->IsSourceLightFeedbackEnabled();
 auto* MapPackage=World->GetOutermost();const bool WasDirty=MapPackage->IsDirty();
 const FString File=FPackageName::LongPackageNameToFilename(Package,FPackageName::GetMapPackageExtension());
 TArray<uint8> Before,After;
 if(!TestTrue(TEXT("Read actual map bytes before rejected promotion"),FFileHelper::LoadFileToArray(Before,*File))){return false;}
 FActorSpawnParameters Params;Params.ObjectFlags|=RF_Transient;
 auto* Probe=World->SpawnActor<AActor>(Params);
 if(!TestNotNull(TEXT("Transient custom-depth probe exists"),Probe)){return false;}
 auto* Primitive=NewObject<UStaticMeshComponent>(Probe,NAME_None,RF_Transient);
 Probe->AddInstanceComponent(Primitive);Primitive->SetRenderCustomDepth(true);Primitive->SetCustomDepthStencilValue(64);
 struct FGuardOutput : FOutputDevice
 {
  FString Text;
  virtual void Serialize(const TCHAR* Message,ELogVerbosity::Type,const FName&) override {Text+=Message;}
 } Output;
 // Invalid WAD/report paths are deliberate: the reservation guard must reject
 // before either path is used. No positive promotion is exercised by this test.
 TestFalse(TEXT("Native promotion rejects reserved stencil ownership"),NativeWadSpriteLighting::Promote(Package,TEXT(""),TEXT(""),Output));
 TestTrue(TEXT("The stencil guard is the actual rejection reason"),Output.Text.Contains(TEXT("active custom-depth conflict")));
 TestEqual(TEXT("Rejected promotion leaves source mode unchanged"),Level->IsSourceLightFeedbackEnabled(),OriginalMode);
 TestTrue(TEXT("Read actual map bytes after rejected promotion"),FFileHelper::LoadFileToArray(After,*File));
 TestTrue(TEXT("Rejected promotion never writes the actual map"),Before==After);
 TestEqual(TEXT("Rejected promotion does not dirty the map"),MapPackage->IsDirty(),WasDirty);
 World->DestroyActor(Probe);MapPackage->SetDirtyFlag(WasDirty);
 return true;
}
#endif
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalSpriteShadeRules,"AAOriginal.WAD.Presentation.SpriteShadeRules",
 EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalSpriteShadeRules::RunTest(const FString&)
{
 using namespace NativeWadSpriteLighting;
 TestEqual(TEXT("Source NO_SHADING is object attribute0x40, not a movement flag"),NoShading,uint16(0x40));
 TestEqual(TEXT("Ordinary objects respond to sector darkness"),Emission(0,0),0.0f);
 TestTrue(TEXT("Full sector illumination retains approved legacy emission"),FMath::IsNearlyEqual(Emission(255,0),0.35f));
 TestEqual(TEXT("Source draw quantizes low2 light bits"),Emission(128,0),Emission(131,0));
 TestTrue(TEXT("Next source shade step is brighter"),Emission(132,0)>Emission(131,0));
 TestTrue(TEXT("No shading keeps intentional flames bright even in a dark sector"),FMath::IsNearlyEqual(Emission(0,NoShading),0.35f));
 TestEqual(TEXT("Move raised flag is not NO_SHADING"),Emission(0,0x0400),0.0f);
 TestEqual(TEXT("Invalid negative light is bounded"),Emission(-1,0),0.0f);
 TestEqual(TEXT("Dark source shade is encoded without destroying the raw texture color"),ShadeStencil(0,0),32);
 TestEqual(TEXT("Full illumination encodes source shade63"),ShadeStencil(255,0),95);
 TestEqual(TEXT("NO_SHADING retains full source shade even in darkness"),ShadeStencil(0,NoShading),95);
 for(int32 Shade=0;Shade<64;++Shade){TestEqual(TEXT("Every source shade decodes exactly"),DecodeShadeStencil(ShadeStencil(Shade*4,0)),Shade);}
 TestEqual(TEXT("Default UI stencil is not a world sprite shade"),DecodeShadeStencil(0),INDEX_NONE);
 TestEqual(TEXT("Private visible-sky stencil remains distinct"),DecodeShadeStencil(254),INDEX_NONE);

 return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalSpriteShadeRuntime,"AAOriginal.WAD.Presentation.SpriteShadeRuntime",
 EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalSpriteShadeRuntime::RunTest(const FString&)
{
 using namespace NativeWadSpriteLighting;
 auto* World=UWorld::CreateWorld(EWorldType::Game,false);if(!World){return false;}
 auto* Level=World->SpawnActor<ANativeWadLevel>(FVector(200,-100,50),FRotator::ZeroRotator);
 const auto* Property=FindFProperty<FArrayProperty>(ANativeWadLevel::StaticClass(),TEXT("Sectors"));
 auto& Sectors=*Property->ContainerPtrToValuePtr<TArray<FAAWadNativeSector>>(Level);
 for(int32 I=0;I<2;++I)
 {
  auto& S=Sectors.AddDefaulted_GetRef();const double L=I*100,R=L+100;
  S.RepairedBoundaryPoints={{L,0},{R,0},{R,0},{R,100},{R,100},{L,100},{L,100},{L,0}};S.Light=I==0?64:192;
  S.Floor=NewObject<UStaticMeshComponent>(Level);S.Ceiling=NewObject<UStaticMeshComponent>(Level);
  for(auto* C:{S.Floor.Get(),S.Ceiling.Get()}){C->SetupAttachment(Level->GetRootComponent());C->RegisterComponent();}
  S.Ceiling->SetRelativeLocation(FVector(0,0,128));
 }
 Level->SetSectorFloorZ(0,0);
 auto* Owner=World->SpawnActor<AActor>();auto* Sprite=NewObject<UStaticMeshComponent>(Owner);
 Sprite->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane")));Sprite->RegisterComponent();
 const auto* Catalog=LoadObject<UNativeWadHudData>(nullptr,UNativeWadHudData::ObjectPath);const auto* Details=Catalog?Catalog->ItemDetails.Find(200):nullptr;
 auto* Parent=Details?Details->WorldMaterial.LoadSynchronous():nullptr;
 if(!TestNotNull(TEXT("Real migrated Iron Dagger source parent exists after sprite refresh"),Parent)){World->DestroyWorld(false);return false;}
 Sprite->SetMaterial(0,Parent);Sprite->SetRenderCustomDepth(false);Sprite->SetCustomDepthStencilValue(11);Sprite->SetCustomDepthStencilWriteMask(ERendererStencilMask::ERSM_2);
 Sprite->SetDefaultCustomPrimitiveDataFloat(3,0.37f);const auto Defaults=Sprite->GetDefaultCustomPrimitiveData().Data;const auto Before=Sprite->GetCustomPrimitiveData().Data;
 const FVector Left=Level->GetActorLocation()+FVector(50,50,0),Right=Level->GetActorLocation()+FVector(150,50,0);
 TestFalse(TEXT("Legacy map remains fixed emission with no CPD mutation"),Apply(*Sprite,*Level,Left,0));
 TestTrue(TEXT("Legacy mode preserves current CPD bytes"),Sprite->GetCustomPrimitiveData().Data==Before);
 // Declared unit mode fixture exercises sprite response only; the independent
 // source-feedback metadata/kernel tests verify enabling a real accepted map.
 const auto* Mode=FindFProperty<FBoolProperty>(ANativeWadLevel::StaticClass(),TEXT("bUseSourceLightFeedback"));Mode->SetPropertyValue_InContainer(Level,true);
 TestTrue(TEXT("Accepted source-feedback mode enables actual world primitive data"),Apply(*Sprite,*Level,Left,0));
 TestEqual(TEXT("Dark sector retains raw texture emission for per-view shading"),Sprite->GetCustomPrimitiveData().Data[EmissionIndex],0.35f);
 TestTrue(TEXT("Source sprite is tagged in the depth pass"),Sprite->bRenderCustomDepth);
 TestEqual(TEXT("Dark center encodes shade16 in reserved stencil range"),Sprite->CustomDepthStencilValue,48);
 TestTrue(TEXT("Moving center changes the selected sector"),Apply(*Sprite,*Level,Right,0));
 TestEqual(TEXT("Bright sector owns the moved sprite shade tag"),Sprite->CustomDepthStencilValue,80);
 Sectors[1].Light=32;Apply(*Sprite,*Level,Right,0);
 TestEqual(TEXT("Stationary sprite responds to live sector changes without material replacement"),Sprite->CustomDepthStencilValue,40);
 Sectors[1].Light=0;Apply(*Sprite,*Level,Right,0);
 TestEqual(TEXT("Zero sector light preserves raw color for another viewer's Night Vision"),Sprite->GetCustomPrimitiveData().Data[EmissionIndex],0.35f);
 TestEqual(TEXT("Zero light changes only the per-view source shade tag"),Sprite->CustomDepthStencilValue,32);
 Apply(*Sprite,*Level,Right,NoShading);
 TestTrue(TEXT("Original unshaded owner remains bright"),FMath::IsNearlyEqual(Sprite->GetCustomPrimitiveData().Data[EmissionIndex],0.35f));
 TestEqual(TEXT("NO_SHADING emits full source shade tag"),Sprite->CustomDepthStencilValue,95);
 TestEqual(TEXT("Unrelated CPD3 remains unchanged while owned"),Sprite->GetCustomPrimitiveData().Data[3],Before[3]);
 TestTrue(TEXT("Artist/default primitive data stays intact"),Sprite->GetDefaultCustomPrimitiveData().Data==Defaults);
 Mode->SetPropertyValue_InContainer(Level,false);Apply(*Sprite,*Level,Right,0);
 TestEqual(TEXT("Disabling candidate mode restores legacy shader branch"),Sprite->GetCustomPrimitiveData().Data[EnableIndex],0.0f);
 TestFalse(TEXT("Mode off restores prior depth rendering exactly"),Sprite->bRenderCustomDepth);
 TestEqual(TEXT("Mode off restores dormant artist stencil exactly"),Sprite->CustomDepthStencilValue,11);
 TestEqual(TEXT("Mode off restores prior stencil write mask exactly"),int32(Sprite->CustomDepthStencilWriteMask),int32(ERendererStencilMask::ERSM_2));
 Mode->SetPropertyValue_InContainer(Level,true);
 Sprite->SetRenderCustomDepth(true);Sprite->SetCustomDepthStencilValue(7);Sprite->SetCustomDepthStencilWriteMask(ERendererStencilMask::ERSM_1);
 const auto ArtistData=Sprite->GetCustomPrimitiveData().Data;
 TestFalse(TEXT("Active artist custom depth ownership is preserved instead of claimed"),Apply(*Sprite,*Level,Right,0));
 TestTrue(TEXT("Artist depth remains enabled"),Sprite->bRenderCustomDepth);
 TestEqual(TEXT("Artist depth stencil remains untouched"),Sprite->CustomDepthStencilValue,7);
 TestEqual(TEXT("Artist write mask remains untouched"),int32(Sprite->CustomDepthStencilWriteMask),int32(ERendererStencilMask::ERSM_1));
 TestTrue(TEXT("Unsupported depth owner makes no primitive-data writes"),Sprite->GetCustomPrimitiveData().Data==ArtistData);
 TestTrue(TEXT("Unsupported artist owner is reported for acceptance"),UnsupportedDepthOwners(World)>0);
 Sprite->SetRenderCustomDepth(false);Sprite->SetCustomDepthStencilValue(11);Sprite->SetCustomDepthStencilWriteMask(ERendererStencilMask::ERSM_2);
 TestTrue(TEXT("Source ownership can resume after the artist conflict is removed"),Apply(*Sprite,*Level,Right,0));
 auto* Override=UMaterial::GetDefaultMaterial(MD_Surface);Sprite->SetMaterial(0,Override);
 TestFalse(TEXT("Arbitrary lit or PBR frame override is not shaded as a source parent"),Apply(*Sprite,*Level,Right,0));
 TestFalse(TEXT("Switching to artist material restores the prior depth state"),Sprite->bRenderCustomDepth);
 TestEqual(TEXT("Artist material retains prior stencil"),Sprite->CustomDepthStencilValue,11);
 TestEqual(TEXT("Artist material retains prior mask"),int32(Sprite->CustomDepthStencilWriteMask),int32(ERendererStencilMask::ERSM_2));
 TestTrue(TEXT("Material override identity is preserved"),Sprite->GetMaterial(0)==Override);

 World->DestroyWorld(false);return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalSpriteSourceFlags,"AAOriginal.WAD.Presentation.SpriteSourceFlagsMetadata",
 EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalSpriteSourceFlags::RunTest(const FString&)
{
 auto* Data=LoadObject<UNativeWadSpriteLightingData>(nullptr,UNativeWadSpriteLightingData::ObjectPath,nullptr,LOAD_NoWarn|LOAD_Quiet);
 if(!TestNotNull(TEXT("Generated cooked sprite flag metadata exists after the bounded Editor refresh"),Data)){return false;}
 const FString Root=FPaths::ProjectDir()/TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Resources/ArtFinal/OBJS");
 FString List;if(!TestTrue(TEXT("Original source object list is available"),FFileHelper::LoadFileToString(List,*(Root/TEXT("OBJS.FL"))))){return false;}
 FTCHARToUTF8 Bytes(*List);FSHAHash Hash;FSHA1::HashBuffer(Bytes.Get(),Bytes.Length(),Hash.Hash);
 TestEqual(TEXT("Cooked metadata records the original decoded-UTF8 object-list SHA1"),Data->ObjectListSha1,Hash.ToString());
 TArray<FString> Rows;List.ParseIntoArrayLines(Rows);TMap<int32,int32> Expected;int32 Missing=0,Malformed=0;
 for(const FString& Row:Rows)
 {
  TArray<FString> Words;Row.ParseIntoArrayWS(Words);int32 Type=0;
  if(Words.Num()<2||!LexTryParseString(Type,*Words[1])||!Words[0].EndsWith(TEXT(".res"),ESearchCase::IgnoreCase)){continue;}
  const FString ResourcePath=Words[0].Replace(TEXT("\\"),TEXT("/"));const FString Resource=FPaths::GetPath(ResourcePath).ToUpper();
  const FString Name=Resource==TEXT("DEAD01")?TEXT("DEAD"):FPaths::GetBaseFilename(ResourcePath).ToUpper();
  const FString HeaderPath=Root/Resource/(Name+TEXT(".INF"));FString Text;
  if(!FFileHelper::LoadFileToString(Text,*HeaderPath)){++Missing;AddError(TEXT("Missing original header: ")+HeaderPath);continue;}
  TArray<FString> Lines;Text.ParseIntoArrayLines(Lines);TArray<int32> Header;
  for(FString Line:Lines)
  {
   int32 Comment=INDEX_NONE;if(Line.FindChar(';',Comment)){Line=Line.Left(Comment);}Line.TrimStartAndEndInline();if(Line.IsEmpty()){continue;}
   int32 Value=0;if(!LexTryParseString(Value,*Line)){break;}Header.Add(Value);if(Header.Num()==3){break;}
  }
  if(Header.Num()!=3||Header[2]<0||Header[2]>MAX_uint16){++Malformed;AddError(TEXT("Malformed source object header: ")+HeaderPath);continue;}
  Expected.Add(Type,Header[2]);const int32* Actual=Data->ObjectAttributes.Find(Type);
  if(!Actual||*Actual!=Header[2]){AddError(FString::Printf(TEXT("Source object %d flags mismatch: original %d, cooked %d."),Type,Header[2],Actual?*Actual:-1));}
 }
 TestEqual(TEXT("All 542 original header definitions are independently parsed"),Expected.Num(),542);
 TestEqual(TEXT("Cooked table has neither missing nor extra definitions"),Data->ObjectAttributes.Num(),Expected.Num());
 TestEqual(TEXT("No source headers were silently skipped"),Missing+Malformed,0);
 FString Table;TArray<int32> Keys;Expected.GetKeys(Keys);Keys.Sort();for(int32 Type:Keys){Table+=FString::Printf(TEXT("%d:%d\n"),Type,Expected[Type]);}
 FTCHARToUTF8 TableBytes(*Table);FSHAHash TableHash;FSHA1::HashBuffer(TableBytes.Get(),TableBytes.Length(),TableHash.Hash);
 AddInfo(FString::Printf(TEXT("Sprite flags census: original %d, cooked %d, missing %d, malformed %d, list SHA1 %s, sorted flag table SHA1 %s."),Expected.Num(),Data->ObjectAttributes.Num(),Missing,Malformed,*Data->ObjectListSha1,*TableHash.ToString()));
 TestEqual(TEXT("Runtime lookup retains intentionally unshaded Fire object flags"),NativeWadSpriteLighting::Attributes(88),uint16(Expected.FindChecked(88)));
 TestEqual(TEXT("Packed Elymas uses original low 12-bit art flags without changing full identity"),NativeWadSpriteLighting::Attributes(50158),uint16(Expected.FindChecked(1006)));
 return true;
}
#endif
