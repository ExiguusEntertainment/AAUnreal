#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Internationalization/Regex.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "NativeWadCreatureDeath.h"
#include "NativeWadEncounter.h"
#include "NativeWadLevel.h"
#include "NativeWadPlayer.h"
#include "UObject/UnrealType.h"
#include "../../AAOriginal/Private/NativeWadCheckpoint.h"
#include "../../AAOriginal/Private/NativeWadMagicMapActors.h"
#include "../../AAOriginal/Private/NativeWadSpriteLighting.h"

namespace
{
struct FDeathMapFixture
{
 UGameInstance* Instance=NewObject<UGameInstance>(GEngine);UWorld* World=nullptr;
 ANativeWadLevel* Level=nullptr;ANativeWadGuardian* Creature=nullptr;ANativeWadPlayer* Player=nullptr;
 const FVector Origin=FVector(1000,-300,200);
 explicit FDeathMapFixture(int32 Type=1002)
 {
  Instance->InitializeStandalone();World=Instance->GetWorld();if(!World){return;}
  World->URL=FURL(nullptr,TEXT("/Game/Maps/L30?WadRngSeed=723?WadCreated=1?WadClass=2?WadItems=300?WadReady=-1?WadRuneRules=1"),TRAVEL_Absolute);
  Level=World->SpawnActor<ANativeWadLevel>(Origin,FRotator::ZeroRotator);
  const auto* Property=FindFProperty<FArrayProperty>(ANativeWadLevel::StaticClass(),TEXT("Sectors"));if(!Level||!Property){return;}
  auto& Sector=Property->ContainerPtrToValuePtr<TArray<FAAWadNativeSector>>(Level)->AddDefaulted_GetRef();
  Sector.RepairedBoundaryPoints={{-500,-500},{500,-500},{500,-500},{500,500},{500,500},{-500,500},{-500,500},{-500,-500}};
  for(int32 I=0;I<2;++I){auto* Surface=NewObject<UStaticMeshComponent>(Level);Surface->SetupAttachment(Level->GetRootComponent());Surface->SetRelativeLocation(FVector(0,0,I?256:0));Surface->RegisterComponent();if(I){Sector.Ceiling=Surface;}else{Sector.Floor=Surface;}}
  Level->SetSectorFloorZ(0,0);
  Creature=World->SpawnActor<ANativeWadGuardian>(Origin+FVector(160,0,32),FRotator::ZeroRotator);if(!Creature){return;}
  FWadEncounterProfile Profile;Profile.SourceType=Type;Profile.MaxHealth=1000;Profile.CollisionRadius=16;Profile.CollisionHalfHeight=32;
  Creature->Configure(nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,Profile);Creature->Tags.Add(TEXT("MagicDeathFixtureCreature"));Creature->DispatchBeginPlay();
  Player=World->SpawnActor<ANativeWadPlayer>(Origin+FVector(-300,0,32),FRotator::ZeroRotator);auto* PC=World->SpawnActor<APlayerController>();if(!Player||!PC){return;}
  World->AddController(PC);PC->Possess(Player);Player->DispatchBeginPlay();
 }
 ~FDeathMapFixture(){Instance->Shutdown();if(World){GEngine->DestroyWorldContext(World);World->DestroyWorld(false);}}
 bool Valid()const{return Creature&&Player&&Level;}
};
bool SameDeath(const FWadSourceCreatureDeathState& A,const FWadSourceCreatureDeathState& B)
{return FWadSourceCreatureDeathState::StaticStruct()->CompareScriptStruct(&A,&B,0);}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalSourceDeathCensus,"AAOriginal.WAD.Gameplay.SourceDeathCensus",
 EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalSourceDeathCensus::RunTest(const FString&)
{
 FString Text;const FString Root=FPaths::ProjectDir()/TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor");
 if(!FFileHelper::LoadFileToString(Text,*(Root/TEXT("Include/CREDATA.H")))){return false;}
 for(int32 Start=Text.Find(TEXT("/*"));Start!=INDEX_NONE;Start=Text.Find(TEXT("/*")))
 {const int32 End=Text.Find(TEXT("*/"),ESearchCase::CaseSensitive,ESearchDir::FromStart,Start+2);if(End==INDEX_NONE){return false;}Text.RemoveAt(Start,End+2-Start);}
 TArray<FString> Lines;Text.ParseIntoArrayLines(Lines);Text.Reset();for(auto Line:Lines){FString Left,Right;if(Line.Split(TEXT("//"),&Left,&Right)){Line=Left;}Text+=Line+TEXT("\n");}
 FRegexMatcher Records(FRegexPattern(TEXT("\\{\\s*([0-9]+)\\s*,([^{}]*)\\}")),Text);
 TSet<int32> SourceIds;int32 None=0,Decay=0,Sink=0;
 while(Records.FindNext())
 {
  TArray<FString> F;(Records.GetCaptureGroup(1)+TEXT(",")+Records.GetCaptureGroup(2)).ParseIntoArray(F,TEXT(","),true);
  for(auto& V:F){V.TrimStartAndEndInline();}F.RemoveAll([](const FString& V){return V.IsEmpty();});if(!TestEqual(TEXT("Independent source death record retains all43fields"),F.Num(),43)){return false;}
  const int32 Type=FCString::Atoi(*F[0]);SourceIds.Add(Type);const auto Rule=NativeWadCreatureDeath::Rules(Type);
  TestTrue(TEXT("Every independent original record is registered exactly"),Rule.Registered);TestEqual(TEXT("All shipped decayObject fields are zero"),F[36],FString(TEXT("0")));
  if(F[35]==TEXT("DEATH_LOGIC_NONE")){++None;TestTrue(TEXT("Exact source NONE classification"),Rule.Logic==NativeWadCreatureDeath::ELogic::None);}
  else if(F[35]==TEXT("DEATH_LOGIC_NORMAL_DECAY")){++Decay;TestTrue(TEXT("Exact source DECAY classification"),Rule.Logic==NativeWadCreatureDeath::ELogic::Decay);}
  else if(F[35]==TEXT("DEATH_LOGIC_SINK")){++Sink;TestTrue(TEXT("Exact source SINK classification"),Rule.Logic==NativeWadCreatureDeath::ELogic::Sink);}
  else{AddError(TEXT("Unexpected original death kind"));return false;}
 }
 TestEqual(TEXT("Complete independent shipped logic census"),SourceIds.Num(),76);TestEqual(TEXT("Exact source NONE census"),None,38);TestEqual(TEXT("Exact source DECAY census"),Decay,35);TestEqual(TEXT("Exact source SINK census"),Sink,3);
 const auto Runtime=NativeWadCreatureDeath::RegisteredTypes();TestEqual(TEXT("Runtime registration has no extra fabricated records"),Runtime.Num(),76);for(int32 Type:Runtime){TestTrue(TEXT("Runtime entry exists in independent original"),SourceIds.Contains(Type));}
 TestFalse(TEXT("Full-type source lookup never invents base-color creature state"),NativeWadCreatureDeath::Rules(4096+1002).Registered);
 return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalSourceDeathCheckpoint,"AAOriginal.WAD.Checkpoint.SourceDeathCheckpoint",
 EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalSourceDeathCheckpoint::RunTest(const FString&)
{
 FDeathMapFixture F;if(!TestTrue(TEXT("Source death fixture initializes actual level/player/creature"),F.Valid())){return false;}
 if(!TestTrue(TEXT("Actual unresisted source hit defeats decay fixture"),F.Creature->TakeHit(100000))){return false;}
 TestTrue(TEXT("New actual defeat retains source creature extraData during dying"),F.Creature->HasSourceCreatureState());
 TestTrue(TEXT("Actual death enters versioned Dying phase"),F.Creature->GetSourceDeathState().Version==1&&F.Creature->GetSourceDeathState().Phase==EWadSourceDeathPhase::Dying);
 F.Creature->Tick(1.0f/70);F.Creature->Tick(59);
 TestTrue(TEXT("Decay body remains visible and attached before source60seconds"),!F.Creature->IsHidden()&&F.Creature->HasSourceCreatureState());
 TestEqual(TEXT("Death clock begins at first dead update, not the lethal hit"),F.Creature->GetSourceDeathState().Age,59.0);
 FWadLevelCheckpoint State;if(!TestTrue(TEXT("Actual dying-life checkpoint captures"),F.Level->WriteCheckpoint(State,true))){return false;}
 auto* Save=NewObject<UNativeWadCheckpoint>();Save->Level=State;TArray<uint8> Bytes;
 if(!TestTrue(TEXT("Actual dying-life snapshot serializes to tagged SaveGame bytes"),UGameplayStatics::SaveGameToMemory(Save,Bytes))){return false;}
 auto* Read=Cast<UNativeWadCheckpoint>(UGameplayStatics::LoadGameFromMemory(Bytes));FDeathMapFixture Fresh;
 if(!TestTrue(TEXT("Actual tagged dying snapshot decodes and fresh fixture initializes"),Read&&Fresh.Valid())){return false;}
 if(!TestTrue(TEXT("Fresh world restores actual dying-life snapshot"),Fresh.Level->RestoreCheckpoint(Read->Level))){return false;}
 TestTrue(TEXT("Actual tagged save and fresh world preserve complete death phase/age"),SameDeath(F.Creature->GetSourceDeathState(),Fresh.Creature->GetSourceDeathState()));
 TestEqual(TEXT("Restored source REDWIZ final corpse remains nonblocking to players"),Fresh.Creature->GetCapsuleComponent()->GetCollisionResponseToChannel(ECC_Pawn),ECR_Ignore);
 TestEqual(TEXT("Restored passable corpse retains physical floor support"),Fresh.Creature->GetCapsuleComponent()->GetCollisionResponseToChannel(ECC_WorldStatic),ECR_Block);
 F.Creature->Tick(1);Fresh.Creature->Tick(1);
 TestTrue(TEXT("Both real dead actor updates remove body at source expiry"),F.Creature->IsHidden()&&Fresh.Creature->IsHidden()&&!Fresh.Creature->HasSourceCreatureState());
 FWadLevelCheckpoint Removed;if(!TestTrue(TEXT("Actual completed decay snapshot captures hidden defeated life"),Fresh.Level->WriteCheckpoint(Removed,true))){return false;}
 const auto* RemovedLife=Removed.Encounters.Find(TEXT("MagicDeathFixtureCreature"));
 TestTrue(TEXT("Removed hidden life stays in checkpoint and cannot respawn through omission"),RemovedLife&&RemovedLife->Health==0&&RemovedLife->SourceDeath.Phase==EWadSourceDeathPhase::Removed);
 FDeathMapFixture RemovedReload;if(!TestTrue(TEXT("Removed-life fresh fixture initializes"),RemovedReload.Valid())){return false;}
 if(!TestTrue(TEXT("Removed-life fresh checkpoint restoration succeeds"),RemovedReload.Level->RestoreCheckpoint(Removed))){return false;}
 TestTrue(TEXT("Fresh removed-body restore remains hidden and defeated"),RemovedReload.Creature->IsHidden()&&RemovedReload.Creature->IsDefeated());
 const int32 Life=RemovedReload.Creature->GetCreatureLife();RemovedReload.Creature->ResetForGenerator();RemovedReload.Creature->SetSpawned(true);
 TestTrue(TEXT("Actual generator reuse clears death phase without changing source identity"),RemovedReload.Creature->HasSourceCreatureState()&&!RemovedReload.Creature->IsDefeated()&&RemovedReload.Creature->GetSourceType()==1002&&RemovedReload.Creature->GetCreatureLife()==Life+1);
 auto Legacy=State;for(auto& E:Legacy.Encounters){E.Value.SourceDeath={};}FDeathMapFixture LegacyReload;
 if(!TestTrue(TEXT("Legacy dead-life fresh fixture initializes"),LegacyReload.Valid())){return false;}
 if(!TestTrue(TEXT("Legacy missing death age migrates through actual level restore"),LegacyReload.Level->RestoreCheckpoint(Legacy))){return false;}
 TestTrue(TEXT("Legacy unknown-age static corpse migrates to settled detached state"),LegacyReload.Creature->GetSourceDeathState().Phase==EWadSourceDeathPhase::Corpse&&!LegacyReload.Creature->HasSourceCreatureState());
 LegacyReload.Creature->Tick(120);TestFalse(TEXT("Legacy unknown age does not fabricate a new decay deadline"),LegacyReload.Creature->IsHidden());
 auto Bad=State;Bad.Encounters.FindChecked(TEXT("MagicDeathFixtureCreature")).SourceDeath.Age=61;
 Bad.Encounters.FindChecked(TEXT("MagicDeathFixtureCreature")).Transform.SetLocation(FVector(9999,9999,9999));
 const auto Before=LegacyReload.Creature->GetActorTransform();
 TestFalse(TEXT("Malformed death age is rejected before any world restoration"),LegacyReload.Level->RestoreCheckpoint(Bad));
 TestTrue(TEXT("Rejected death payload leaves actual actor transform untouched"),Before.Equals(LegacyReload.Creature->GetActorTransform()));
 FDeathMapFixture NoneFixture(1010);if(!TestTrue(TEXT("Source NONE actual fixture initializes and accepts unresisted hit"),NoneFixture.Valid()&&NoneFixture.Creature->TakeHit(100000))){return false;}
 TestTrue(TEXT("Source NONE retains extraData until actual next update"),NoneFixture.Creature->HasSourceCreatureState());
 NoneFixture.Creature->Tick(0);TestTrue(TEXT("Zero elapsed time cannot run death completion"),NoneFixture.Creature->HasSourceCreatureState());
 NoneFixture.Creature->Tick(1.0f/70);
 TestTrue(TEXT("Source NONE leaves visible detached corpse after first update"),!NoneFixture.Creature->IsHidden()&&!NoneFixture.Creature->HasSourceCreatureState()&&NoneFixture.Creature->GetSourceDeathState().Phase==EWadSourceDeathPhase::Corpse);
 FDeathMapFixture SinkFixture(1012);if(!TestTrue(TEXT("Source SINK actual Banshee fixture initializes"),SinkFixture.Valid())){return false;}
 SinkFixture.Creature->SetActorLocation(SinkFixture.Origin+FVector(160,0,160));
 // CREDATA1012 resists normal/piercing/mana/poison; use real unresisted fire.
 if(!TestTrue(TEXT("Actual Banshee accepts ordinary unresisted fire damage"),SinkFixture.Creature->TakeHit(100000,nullptr,NativeWadRules::DamageFlag(NativeWadRules::EProjectileDamage::Fire)))){return false;}
 TestTrue(TEXT("Actually raised sink body initially retains creature state"),SinkFixture.Creature->HasSourceCreatureState());
 SinkFixture.Creature->Tick(10);
 TestTrue(TEXT("Existing actual sink completion drives Removed phase and clears extraData"),SinkFixture.Creature->IsHidden()&&!SinkFixture.Creature->HasSourceCreatureState()&&SinkFixture.Creature->GetSourceDeathState().Phase==EWadSourceDeathPhase::Removed);
 FWadLevelCheckpoint SinkState;if(!TestTrue(TEXT("Actual completed sink snapshot captures"),SinkFixture.Level->WriteCheckpoint(SinkState,true))){return false;}
 FDeathMapFixture SinkReload(1012);if(!TestTrue(TEXT("Source sink fresh reload fixture initializes"),SinkReload.Valid())){return false;}
 if(!TestTrue(TEXT("Actual completed sink snapshot restores"),SinkReload.Level->RestoreCheckpoint(SinkState))){return false;}
 TestTrue(TEXT("Actual checkpoint restores completed sink removal without marker resurrection"),SinkReload.Creature->IsHidden()&&!SinkReload.Creature->HasSourceCreatureState());
 return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalMagicMapProjectileAdapters,"AAOriginal.WAD.Gameplay.MagicMapProjectileAdapters",
 EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalMagicMapProjectileAdapters::RunTest(const FString&)
{
 FDeathMapFixture F;if(!F.Valid()){return false;}
 FWadMagicMap::FMarker Marker;
 TestFalse(TEXT("Original fake body parts without server identity are never invented as markers"),NativeWadMagicMapActors::MakeMarker(511,F.Origin,F.Origin,false,false,Marker));
 TestFalse(TEXT("Unknown projectile identity cannot receive an invented source radius"),NativeWadMagicMapActors::MakeMarker(0,F.Origin,F.Origin,true,false,Marker));
 const auto* Descriptor=NativeWadObjectMetadata::Find(4011);if(!TestNotNull(TEXT("Cooked exact projectile metadata must be refreshed"),Descriptor)){return false;}
 FString Header;if(!FFileHelper::LoadFileToString(Header,*(FPaths::ProjectDir()/TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Resources/ArtFinal")/Descriptor->HeaderPath))){return false;}
 TArray<FString> Rows;Header.ParseIntoArrayLines(Rows);TArray<int32> Values;for(auto Row:Rows){FString Left,Right;if(Row.Split(TEXT(";"),&Left,&Right)){Row=Left;}Row.TrimStartAndEndInline();if(!Row.IsEmpty()){Values.Add(FCString::Atoi(*Row));}}
 if(Values.Num()<8){return false;}
 TestEqual(TEXT("Projectile map radius uses original INF, not native collision/blast scale"),Descriptor->Radius,Values[1]);TestEqual(TEXT("Projectile invisible flags use original INF attributes"),int32(Descriptor->Attributes),Values[2]);
 auto* Bolt=F.World->SpawnActor<ANativeWadBolt>(F.Origin+FVector(-160,0,45),FRotator::ZeroRotator);if(!Bolt){return false;}Bolt->SetSourceProjectileType(4011);
 const auto Markers=F.Player->GetMagicMapMarkers();const auto* Actual=Markers.FindByPredicate([](const auto& M){return M.Position.Equals(FVector2D(-160,0),0.01);});
 if(!TestNotNull(TEXT("Actual source-identified active bolt reaches player's map adapter"),Actual)){return false;}
 TestTrue(TEXT("Original registered missiles have creature extraData and feature gating"),Actual->bCreature&&Actual->bExtraData);
 TestEqual(TEXT("Translated level uses correct local projectile position"),Actual->Position,FVector2D(-160,0));TestEqual(TEXT("Actual bolt marker retains exact authored radius"),Actual->Radius,double(Values[1]));TestEqual(TEXT("Actual bolt keeps original invisibility bit"),Actual->bInvisible,(Values[2]&4)!=0);
 FWadMagicMap Map;Map.Features=FWadMagicMap::Objects;const auto Empty=Map.Rasterize(TEXT("L30"),{},{},{},0,FWadMagicMap::PlayerRadius);
 TestTrue(TEXT("Objects-only map cannot leak source creature projectiles"),Map.Rasterize(TEXT("L30"),{},MakeArrayView(Actual,1),{},0,FWadMagicMap::PlayerRadius)==Empty);
 FWadMagicMap::FMarker Visible=*Actual;Visible.bInvisible=false;Map.Features|=FWadMagicMap::Creatures;
 TestTrue(TEXT("Creatures feature permits actual visible projectile pixels"),Map.Rasterize(TEXT("L30"),{},MakeArrayView(&Visible,1),{},0,FWadMagicMap::PlayerRadius)!=Empty);
 Visible.bInvisible=true;TestTrue(TEXT("Source invisible projectile stays hidden even with creature features"),Map.Rasterize(TEXT("L30"),{},MakeArrayView(&Visible,1),{},0,FWadMagicMap::PlayerRadius)==Empty);
 // The source predicate distinguishes a dying creature from a detached corpse.
 if(!F.Creature->TakeHit(100000)){return false;}
 FWadMagicMap::FMarker Dying,Corpse;
 if(!NativeWadMagicMapActors::MakeMarker(1002,F.Creature->GetActorLocation(),F.Origin,true,F.Creature->HasSourceCreatureState(),Dying)){return false;}
 TestTrue(TEXT("Actual dying state remains creature-filtered"),Dying.bCreature&&Dying.bExtraData);
 FDeathMapFixture Settled(1010);if(!Settled.Valid()||!Settled.Creature->TakeHit(100000)){return false;}Settled.Creature->Tick(1.0f/70);
 if(!NativeWadMagicMapActors::MakeMarker(1010,Settled.Creature->GetActorLocation(),Settled.Origin,true,Settled.Creature->HasSourceCreatureState(),Corpse)){return false;}
 TestFalse(TEXT("Actually detached visible corpse is an ordinary object marker"),Corpse.bCreature||Corpse.bExtraData);
 return true;
}
