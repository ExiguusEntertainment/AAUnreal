#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Internationalization/Regex.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"
#include "NativeWadEncounter.h"
#include "NativeWadPlayer.h"
#include "NativeWadGameplayRng.h"
#include "../../AAOriginal/Private/NativeWadCreatureFlight.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalCreatureMissileIdentity,"AAOriginal.WAD.Combat.CreatureProjectileOriginalIdentity",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalCreatureMissileIdentity::RunTest(const FString&)
{
 FString Source;if(!FFileHelper::LoadFileToString(Source,*(FPaths::ProjectDir()/TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Include/CREDATA.H")))){return false;}
 FString Clean;int32 End=0;FRegexMatcher Comments(FRegexPattern(TEXT("/\\*[\\s\\S]*?\\*/|//[^\\r\\n]*")),Source);
 while(Comments.FindNext()){Clean+=Source.Mid(End,Comments.GetMatchBeginning()-End);End=Comments.GetMatchEnding();}Clean+=Source.Mid(End);
 FRegexMatcher Records(FRegexPattern(TEXT("\\{\\s*([0-9]+\\s*,[^{}]+)\\}")),Clean);int32 Count=0;
 while(Records.FindNext())
 {
  TArray<FString> F;Records.GetCaptureGroup(1).ParseIntoArray(F,TEXT(","),true);for(auto& V:F){V.TrimStartAndEndInline();}while(!F.IsEmpty()&&F.Last().IsEmpty()){F.Pop();}
  if(F.Num()!=43){return false;}const int32 Type=FCString::Atoi(*F[0]);if(Type<1000||(Type>=4000&&Type<=4020)){continue;}++Count;
  TestEqual(TEXT("Missing source projectile identity resolves actual original CREDATA missileType"),NativeWadCreatureFlight::ProjectileIdentity(Type,0),FCString::Atoi(*F[16]));
  TestEqual(TEXT("Explicit custom projectile identity is never overwritten"),NativeWadCreatureFlight::ProjectileIdentity(Type,12345),12345);
 }
 TestEqual(TEXT("Independent original creature missile census"),Count,45);
 TestEqual(TEXT("Unknown custom source profile retains unknown identity"),NativeWadCreatureFlight::ProjectileIdentity(65500,0),0);
 return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalCreatureMissileLaunch,"AAOriginal.WAD.Combat.CreatureProjectileActualLaunchIdentity",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalCreatureMissileLaunch::RunTest(const FString&)
{
 UWorld* W=UWorld::CreateWorld(EWorldType::Game,false);if(!W){return false;}W->SetGameInstance(NewObject<UGameInstance>());
 auto* P=W->SpawnActor<ANativeWadPlayer>(FVector(500,0,50),FRotator::ZeroRotator);auto* C=W->SpawnActor<APlayerController>();W->AddController(C);C->Possess(P);
 auto* Shooter=W->SpawnActor<ANativeWadGuardian>(FVector(0,0,50),FRotator::ZeroRotator);
 auto* Plane=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane"));auto* M=LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/EngineMaterials/DefaultMaterial.DefaultMaterial"));
 FWadEncounterProfile Profile;Profile.SourceType=1002;Profile.MaxHealth=5000;Profile.RetreatHealth=0;Profile.SourceMissileType=0;Profile.BoltDamage=77;Profile.MeleeDamage=0;Profile.MeleeRange=0;Profile.MinBoltRange=0;Profile.BoltRange=2000;Profile.RangedDelayUpdates=1;
 Shooter->Configure(Plane,M,M,M,M,M,Profile);Shooter->DispatchBeginPlay();
 TestTrue(TEXT("Declared ordinary AI fixture is authoritative"),NativeWadGameplayRng::HasAuthority(Shooter));
 // Preserve the real initial five-update ranged delay and normal acquisition.
 // Stop on the first actual shot, rather than clearing a private cooldown.
 for(int32 I=0;I<12&&Shooter->GetBoltsFired()==0;++I)
 {W->DeltaTimeSeconds=.1f;W->TimeSeconds+=.1f;Shooter->Tick(.1f);}
 AddInfo(FString::Printf(TEXT("Projectile identity fixture target %d visible %d phase %.6f shots %d source %d damage %d"),Shooter->HasAcquiredTarget(),Shooter->CanSeePlayer(*P),Shooter->GetGameplayRngLogicTime(),Shooter->GetBoltsFired(),Shooter->GetEncounterProfile().SourceMissileType,Shooter->GetEncounterProfile().BoltDamage));
 ANativeWadBolt* Bolt=nullptr;int32 Count=0;for(TActorIterator<ANativeWadBolt> I(W);I;++I){Bolt=*I;++Count;}
 TestEqual(TEXT("Actual ordinary source creature AI launches one projectile"),Count,1);
 if(Bolt)
 {
  TestEqual(TEXT("Actual zero-ID Blue Wizard projectile receives original Acid Ball identity"),Bolt->GetSourceProjectileType(),4004);
  TestEqual(TEXT("Identity repair does not rewrite the authored/custom numeric damage"),Shooter->GetEncounterProfile().BoltDamage,77);
  TestEqual(TEXT("Profile payload handling is not silently normalized by a presentation fallback"),Shooter->GetEncounterProfile().SourceMissileType,0);
  auto* Victim=W->SpawnActor<ANativeWadGuardian>(FVector(250,0,50),FRotator::ZeroRotator);FWadEncounterProfile V;V.Name=TEXT("Declared identity payload witness");V.MaxHealth=1000;V.RetreatHealth=0;V.ResistanceMask=0;V.ArmorClass=0;
  Victim->Configure(nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,V);Victim->DispatchBeginPlay();const int32 Before=Victim->GetEncounterHealth();Bolt->Tick(.2f);
  TestEqual(TEXT("Real collision retains the existing 77-point normal payload"),Victim->GetEncounterHealth(),Before-77);
 }
 W->DestroyWorld(false);return true;
}
