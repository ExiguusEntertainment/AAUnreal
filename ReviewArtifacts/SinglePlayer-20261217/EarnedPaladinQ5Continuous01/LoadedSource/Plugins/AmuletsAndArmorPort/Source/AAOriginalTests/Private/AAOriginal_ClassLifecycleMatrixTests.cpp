#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/SecureHash.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Components/InputComponent.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Serialization/JsonSerializer.h"
#include "Dom/JsonObject.h"
#include "UObject/Package.h"
#include "NativeWadPlayer.h"
#include "../../AAOriginal/Private/NativeWadCharacters.h"
#include "../../AAOriginal/Private/NativeWadCheckpoint.h"
#include "../../AAOriginal/Private/NativeWadTown.h"
#include "../../AAOriginal/Private/NativeWadOptions.h"
namespace WadClassLifecycleMatrix
{
 FString Hash(TConstArrayView<uint8> Bytes){FSHAHash H;FSHA1::HashBuffer(Bytes.GetData(),Bytes.Num(),H.Hash);return H.ToString();}
 struct FFixture
 {
  UGameInstance* Instance=nullptr;UWorld* World=nullptr;ANativeWadPlayer* Player=nullptr;
  ANativeWadTownHUD* HUD=nullptr;UInputComponent* Input=nullptr;
  explicit FFixture(const FString& Load=FString())
  {
   Instance=NewObject<UGameInstance>(GEngine);Instance->InitializeStandalone();World=Instance->GetWorld();if(!World){return;}
   const FString URL=Load.IsEmpty()?TEXT("/Game/Maps/WadTown?WadClass=0?WadCreated=0?WadRuneRules=1?WadLevel=1?WadXP=0?WadNextXP=2000?WadItems=?WadReady=-1?WadReview")
    :TEXT("/Game/Maps/WadTown?WadLoad=")+Load+TEXT("?WadReview");
   World->URL=FURL(nullptr,*URL,TRAVEL_Absolute);
   if(!World->SetGameMode(FURL(nullptr,TEXT("/Game/Maps/WadTown?game=/Script/AAOriginal.NativeWadTownGameMode"),TRAVEL_Absolute))){return;}
   // Same private-world naming convention already exercised by CharacterBeginDestination.
   // No shipped map or transient global package is renamed.
   auto* Package=World->GetOutermost();if(!Package||Package==GetTransientPackage()){return;}
   if(!Package->Rename(*FString::Printf(TEXT("/Game/Maps/UEDPIE_%u_WadTown"),FGuid::NewGuid().A&0x7fffffffu),nullptr,REN_DontCreateRedirectors|REN_NonTransactional)){return;}
   Player=World->SpawnActor<ANativeWadPlayer>();auto* PC=World->SpawnActor<APlayerController>();if(!Player||!PC){return;}
   World->AddController(PC);PC->Possess(Player);Player->DispatchBeginPlay();
   Input=NewObject<UInputComponent>(Player);Player->SetupPlayerInputComponent(Input);
   if(!Load.IsEmpty()){Player->Tick(0.f);return;}
   auto* Class=FindObject<UClass>(nullptr,TEXT("/Script/AAOriginal.NativeWadTownHUD"));if(!Class){return;}
   FActorSpawnParameters Params;Params.Owner=PC;HUD=static_cast<ANativeWadTownHUD*>(World->SpawnActor<AHUD>(Class,FTransform::Identity,Params));
   if(HUD){HUD->PostInitializeComponents();HUD->OpenCharacterRoster();}
  }
  ~FFixture(){if(Instance){Instance->Shutdown();}if(World){GEngine->DestroyWorldContext(World);World->DestroyWorld(false);}}
  bool Valid(bool Frontend=true)const{return Player&&Input&&(!Frontend||HUD);}
  UNativeWadTravelState* Travel()const{return Instance?Instance->GetSubsystem<UNativeWadTravelState>():nullptr;}
  bool Press(FKey Key)const
  {for(const auto& B:Input->KeyBindings){if(B.KeyEvent==IE_Pressed&&B.Chord==FInputChord(Key)){B.KeyDelegate.Execute(Key);return true;}}return false;}
 };
 // Source-owned rune input belongs to gameplay, never the Town hard-form key map.
 struct FRuneFixture
 {
  UGameInstance* Instance=nullptr;UWorld* World=nullptr;ANativeWadPlayer* Player=nullptr;UInputComponent* Input=nullptr;
  explicit FRuneFixture(const ANativeWadPlayer& Created)
  {
   Instance=NewObject<UGameInstance>(GEngine);Instance->InitializeStandalone();World=Instance->GetWorld();if(!World){return;}
   const FString TransferSlot=TEXT("ClassMatrixRuneTransfer");
   if(!Created.SaveWadCheckpoint(TransferSlot)){return;}
   const auto* Saved=Cast<UNativeWadCheckpoint>(UGameplayStatics::LoadGameFromSlot(TransferSlot,0));if(!Saved){return;}
   // Transfer only exact public, serialized source-owned state; no private API or grants.
   const FString URL=TEXT("/Game/Maps/L30Native")+Saved->PlayerOptions;World->URL=FURL(nullptr,*URL,TRAVEL_Absolute);
   // No Town game mode: this is a declared, isolated gameplay-input fixture.
   Player=World->SpawnActor<ANativeWadPlayer>();auto* PC=World->SpawnActor<APlayerController>();if(!Player||!PC){return;}
   World->AddController(PC);PC->Possess(Player);Player->DispatchBeginPlay();Input=NewObject<UInputComponent>(Player);Player->SetupPlayerInputComponent(Input);
  }
  ~FRuneFixture(){if(Instance){Instance->Shutdown();}if(World){GEngine->DestroyWorldContext(World);World->DestroyWorld(false);}}
  bool Press(FKey Key)const
  {if(!Input){return false;}for(const auto& B:Input->KeyBindings){if(B.KeyEvent==IE_Pressed&&B.Chord==FInputChord(Key)){B.KeyDelegate.Execute(Key);return true;}}return false;}
 };
 TArray<int32> Numbers(const TArray<TSharedPtr<FJsonValue>>& Values)
 {TArray<int32> Out;for(const auto& V:Values){Out.Add(int32(V->AsNumber()));}return Out;}
 TArray<TSharedPtr<FJsonValue>> JsonNumbers(TConstArrayView<int32> Values)
 {TArray<TSharedPtr<FJsonValue>> Out;for(int32 V:Values){Out.Add(MakeShared<FJsonValueNumber>(V));}return Out;}
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAAOriginalClassLifecycleMatrix,"AAOriginal.WAD.Gameplay.ClassLifecycleMatrix",
 EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAAOriginalClassLifecycleMatrix::RunTest(const FString&)
{
 using namespace WadClassLifecycleMatrix;using namespace NativeWadCharacters;
 const FString Folder=FPaths::ProjectDir()/TEXT("ReviewArtifacts/SinglePlayer-20261217/ClassMatrix");
 FString Text;TSharedPtr<FJsonObject> Source;
 if(!FFileHelper::LoadFileToString(Text,*(Folder/TEXT("SourceExpected.json")))||!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text),Source)||!Source)
 {AddError(TEXT("Independent original class source snapshot is unavailable"));return false;}
 for(const auto& Entry:Source->GetObjectField(TEXT("source_files"))->Values)
 {
  TArray<uint8> Bytes;if(!FFileHelper::LoadFileToArray(Bytes,*(FPaths::ProjectDir()/Entry.Key))||Hash(Bytes)!=Entry.Value->AsString())
  {AddError(TEXT("Original source changed; regenerate the independently audited class snapshot: ")+Entry.Key);return false;}
 }
 const auto& Classes=Source->GetArrayField(TEXT("classes"));if(Classes.Num()!=11){AddError(TEXT("Source matrix must contain all eleven classes"));return false;}
 TArray<TSharedPtr<FJsonValue>> Rows;bool All=true;
 for(const auto& Value:Classes)
 {
  const auto& Expected=*Value->AsObject();const int32 Class=int32(Expected.GetNumberField(TEXT("class")));
  auto Row=MakeShared<FJsonObject>();Row->SetNumberField(TEXT("class"),Class);Row->SetStringField(TEXT("name"),Expected.GetStringField(TEXT("name")));Row->SetStringField(TEXT("source_school"),Expected.GetStringField(TEXT("school")));
  FScopedTestStorage Storage; // Every class has a fresh five-slot namespace; no original profile is opened.
  const auto Run=[&]()->bool
  {
   TArray<int32> SavedItems,SavedAttributes,SavedWorn;int32 SavedReady=-1,SavedHP=0,SavedMP=0,SavedMaxHP=0,SavedMaxMP=0;
   FString CharacterName=FString::Printf(TEXT("Matrix %d"),Class);TArray<uint8> DiskBefore;
   {
    FFixture F;if(!TestTrue(TEXT("Actual isolated Town frontend exists"),F.Valid())){return false;}
    F.HUD->CharacterKey(EKeys::C,true);for(int32 I=0;I<Class;++I){F.HUD->CharacterKey(EKeys::Right);}
    for(TCHAR C:CharacterName){F.HUD->CharacterChar(C);}F.HUD->CharacterKey(EKeys::Enter);
    bool OK=true;
    OK&=TestEqual(TEXT("Normal frontend acceptance reaches source preview"),F.HUD->GetCharacterFrontendPage(),FString(TEXT("Preview")));
    OK&=TestEqual(TEXT("Frontend selected the independent source class"),F.Player->GetCharacterClass(),Class);
    OK&=TestEqual(TEXT("Canonical name preserved"),F.Player->GetCharacterName(),CharacterName);
    OK&=TestTrue(TEXT("Creation copied the six original base attributes"),TArray<int32>(F.Player->GetAttributes())==Numbers(Expected.GetArrayField(TEXT("base_attributes"))));
    OK&=TestEqual(TEXT("Source initial health"),F.Player->GetHealth(),int32(Expected.GetNumberField(TEXT("initial_health"))));
    OK&=TestEqual(TEXT("Source initial mana"),F.Player->GetMana(),int32(Expected.GetNumberField(TEXT("initial_mana"))));
    OK&=TestEqual(TEXT("No creation XP"),F.Player->GetExperience(),0);
    auto* Travel=F.Travel();if(!Travel){return false;}
    OK&=TestEqual(TEXT("Source common purse is granted once"),Travel->Quest.GetWalletCopper(),int64(400));
    const auto Foods=Numbers(Expected.GetArrayField(TEXT("random_food_types")));int32 FoodCount=0,FixedCount=0;
    const auto& Fixed=Expected.GetObjectField(TEXT("fixed_item_counts"))->Values;TSet<int32> Types;
    for(const auto& Pair:Fixed){const int32 Type=FCString::Atoi(*Pair.Key),Count=int32(Pair.Value->AsNumber());Types.Add(Type);FixedCount+=Count;OK&=TestEqual(TEXT("Original fixed starter quantity"),F.Player->GetItemCount(Type),Count);}
    for(int32 Type:Foods){FoodCount+=F.Player->GetItemCount(Type);Types.Add(Type);}
    OK&=TestEqual(TEXT("Exactly five original random foods"),FoodCount,5);
    OK&=TestEqual(TEXT("No extra starter objects"),F.Player->GetCarriedItems().Num(),FixedCount+5);
    for(int32 Type:F.Player->GetCarriedItems()){OK&=TestTrue(TEXT("All carried types are source starter identities"),Types.Contains(Type));}
    const auto Ammo=Numbers(Expected.GetArrayField(TEXT("ammo")));for(int32 I=0;I<Ammo.Num();++I){OK&=TestEqual(TEXT("Source initial ammunition"),F.Player->GetAmmoReserve(I),Ammo[I]);}
    const auto CreationItems=F.Player->GetCarriedItems();
    OK&=TestFalse(TEXT("Occupied canonical slot refuses another creation"),F.Player->CreateNamedWadCharacter(0,Class,TEXT("Duplicate")));
    OK&=TestFalse(TEXT("Created avatar cannot run the starter grant again"),F.Player->ChooseWadClass(Class));
    OK&=TestTrue(TEXT("Refused creation preserves exact starter order"),F.Player->GetCarriedItems()==CreationItems);
    OK&=TestEqual(TEXT("Refused creation grants no purse money"),Travel->Quest.GetWalletCopper(),int64(400));
    F.HUD->CharacterKey(EKeys::Escape);F.HUD->CharacterKey(EKeys::Escape);
    OK&=TestFalse(TEXT("Normal frontend cancel returns to Town after creation"),F.HUD->IsCharacterFrontendOpen());
    const int32 Weapon=int32(Expected.GetNumberField(TEXT("first_ready_weapon")));
    OK&=TestEqual(TEXT("Original first allowed starter weapon is readied"),F.Player->GetReadyItem(),Weapon);
    OK&=TestTrue(TEXT("Real ready-to-mouse transfer"),F.Player->SwapMouseAndReady());
    OK&=TestEqual(TEXT("The same owned weapon moved to the retained hand"),F.Player->GetMouseHandItem(),Weapon);
    OK&=TestTrue(TEXT("Real allowed ready transaction"),F.Player->SwapMouseAndReady());
    OK&=TestEqual(TEXT("Allowed ready returns the same source weapon"),F.Player->GetReadyItem(),Weapon);
    const int32 Refused=int32(Expected.GetNumberField(TEXT("refused_ready_probe")));
    // Explicit controlled proficiency probe, removed before the canonical witness.
    if(!F.Player->CollectItem(Refused)||!F.Player->TakeInventoryItem(F.Player->GetCarriedItems().Num()-1)){AddError(TEXT("Controlled refused-equipment probe setup failed"));return false;}
    const auto ProbeItems=F.Player->GetCarriedItems();
    OK&=TestFalse(TEXT("Source class proficiency refuses this actual item"),F.Player->CanUseWadItem(Refused));
    OK&=TestFalse(TEXT("Actual ready transaction refuses the prohibited item"),F.Player->SwapMouseAndReady());
    OK&=TestTrue(TEXT("Refusal preserves all ownership"),F.Player->GetCarriedItems()==ProbeItems);
    OK&=TestEqual(TEXT("Refusal retains the prohibited object in the mouse hand"),F.Player->GetMouseHandItem(),Refused);
    OK&=TestEqual(TEXT("Refusal does not displace the allowed weapon"),F.Player->GetReadyItem(),Weapon);
    F.Player->StoreMouseHandInInventory();if(!F.Player->ConsumeItem(Refused)){return false;}
    {
     FRuneFixture Rune(*F.Player);
     if(!Rune.Player||!Rune.Input){AddError(TEXT("Independent gameplay rune fixture could not initialize"));return false;}
     OK&=TestTrue(TEXT("Gameplay rune fixture retains actual frontend-created ownership"),Rune.Player->GetCarriedItems()==F.Player->GetCarriedItems());
    const auto RuneTypes=Numbers(Expected.GetArrayField(TEXT("rune_item_types")));
    for(int32 I=0;I<9;++I)
    {
     const bool Owned=Rune.Player->GetItemCount(RuneTypes[I])>0;const int32 Mana=Rune.Player->GetMana();
     OK&=TestEqual(TEXT("Rune access uses actual owned source school identity"),Rune.Player->HasRune(I+1),Owned);
     if(!Rune.Press(NativeWadOptions::GetGameplayKey(TEXT("AbortSpell")))||!Rune.Press(NativeWadOptions::GetGameplayKey(*FString::Printf(TEXT("Rune%d"),I+1)))){AddError(FString::Printf(TEXT("Class %d gameplay rune fixture failed during real key/ownership probe"),Class));return false;}
     OK&=TestEqual(TEXT("Actual rune binding enters only an owned source rune"),Rune.Player->GetRunes(),Owned?FString::FromInt(I+1):FString());
     OK&=TestEqual(TEXT("Owned entry pays 25; missing rune pays nothing"),Rune.Player->GetMana(),Mana-(Owned?25:0));
    }
    // Controlled ownership exchange distinguishes all three school grids without
    // URL grants or an earned-spell/campaign claim. Return starter counts afterward.
    const int32 Correct=RuneTypes[4],Wrong=Expected.GetStringField(TEXT("school"))==TEXT("Mage")?313:304;
    const bool Had=Rune.Player->GetItemCount(Correct)>0;if(Had&&!Rune.Player->ConsumeItem(Correct)){AddError(FString::Printf(TEXT("Class %d gameplay rune fixture failed during real key/ownership probe"),Class));return false;}
    if(!Rune.Player->CollectItem(Wrong)){AddError(FString::Printf(TEXT("Class %d gameplay rune fixture failed during real key/ownership probe"),Class));return false;}OK&=TestFalse(TEXT("A different school's fifth rune does not unlock this key"),Rune.Player->HasRune(5));
    if(!Rune.Player->ConsumeItem(Wrong)||!Rune.Player->CollectItem(Correct)){AddError(FString::Printf(TEXT("Class %d gameplay rune fixture failed during real key/ownership probe"),Class));return false;}
    OK&=TestTrue(TEXT("Owning the exact source school rune unlocks the key"),Rune.Player->HasRune(5));
    if(!Rune.Press(NativeWadOptions::GetGameplayKey(TEXT("AbortSpell")))||!Rune.Press(NativeWadOptions::GetGameplayKey(TEXT("Rune5")))){AddError(FString::Printf(TEXT("Class %d gameplay rune fixture failed during real key/ownership probe"),Class));return false;}
    OK&=TestEqual(TEXT("Correct owned fifth rune enters through the real binding"),Rune.Player->GetRunes(),FString(TEXT("5")));
    if(!Had&&!Rune.Player->ConsumeItem(Correct)){AddError(FString::Printf(TEXT("Class %d gameplay rune fixture failed during real key/ownership probe"),Class));return false;}Rune.Press(NativeWadOptions::GetGameplayKey(TEXT("AbortSpell")));
     Row->SetBoolField(TEXT("source_owned_gameplay_rune_input"),OK);
    }
    const int32 HP=F.Player->GetHealth(),MP=F.Player->GetMana();const auto Before=TArray<int32>(F.Player->GetAttributes());
    // Declared focused advancement fixture. Exact weighted branch distributions
    // are independently covered by existing CharacterSourceGrowth for all 11.
    F.Player->AwardExperience(2000);int32 Gain=0;
    for(int32 I=0;I<6;++I){const int32 Delta=F.Player->GetAttributes()[I]-Before[I];OK&=TestTrue(TEXT("Every source attribute receives its flat two-point growth"),Delta>=2);Gain+=Delta;}
    OK&=TestEqual(TEXT("Source advancement adds twelve flat and six weighted points"),Gain,18);
    OK&=TestEqual(TEXT("Exact original first threshold advances once"),F.Player->GetCharacterLevel(),2);
    OK&=TestEqual(TEXT("Next cumulative threshold"),F.Player->GetExperienceNeeded(),36000);
    OK&=TestEqual(TEXT("Source HP growth does not refill current health"),F.Player->GetHealth(),HP);
    OK&=TestEqual(TEXT("Source MP growth does not refill current mana"),F.Player->GetMana(),MP);
    OK&=TestEqual(TEXT("Updated CON drives maximum HP"),F.Player->GetMaxHealth(),int32(Expected.GetNumberField(TEXT("initial_health")))+(F.Player->GetAttributes()[5]+10)*10);
    OK&=TestEqual(TEXT("Updated MAG drives maximum MP"),F.Player->GetMaxMana(),int32(Expected.GetNumberField(TEXT("initial_mana")))+(F.Player->GetAttributes()[2]+10)*10);
    SavedItems=F.Player->GetCarriedItems();SavedAttributes=TArray<int32>(F.Player->GetAttributes());SavedReady=F.Player->GetReadySlot();
    for(int32 I=0;I<6;++I){SavedWorn.Add(F.Player->GetWornSlot(I));}
    SavedHP=F.Player->GetHealth();SavedMP=F.Player->GetMana();SavedMaxHP=F.Player->GetMaxHealth();SavedMaxMP=F.Player->GetMaxMana();
    if(!F.Player->SaveWadCheckpoint()||!UGameplayStatics::LoadDataFromSlot(DiskBefore,CanonicalSlot(0),0)){AddError(TEXT("Actual canonical disk checkpoint failed"));return false;}
    Row->SetStringField(TEXT("canonical_disk_sha1_before_restore"),Hash(DiskBefore));Row->SetArrayField(TEXT("saved_items"),JsonNumbers(SavedItems));Row->SetArrayField(TEXT("saved_attributes"),JsonNumbers(SavedAttributes));
    Row->SetBoolField(TEXT("frontend_source_creation"),OK);if(!OK){return false;}
   }
   // The original World AND GameInstance have been destroyed. Normal WadLoad
   // and the real first player Tick restore from the canonical file, not URL stats.
   FFixture Fresh(CanonicalSlot(0));if(!Fresh.Valid(false)||!Fresh.Travel()){return false;}
   bool OK=true;OK&=TestTrue(TEXT("Independent world executed production disk restore"),Fresh.Player->HasRestoredWadCheckpoint());
   OK&=TestEqual(TEXT("Restored class identity"),Fresh.Player->GetCharacterClass(),Class);OK&=TestEqual(TEXT("Restored character name"),Fresh.Player->GetCharacterName(),CharacterName);
   OK&=TestTrue(TEXT("Restored exact source inventory/order with no duplicate grant"),Fresh.Player->GetCarriedItems()==SavedItems);
   OK&=TestTrue(TEXT("Restored advancement attributes"),TArray<int32>(Fresh.Player->GetAttributes())==SavedAttributes);
   OK&=TestEqual(TEXT("Restored ready ownership"),Fresh.Player->GetReadySlot(),SavedReady);for(int32 I=0;I<6;++I){OK&=TestEqual(TEXT("Restored worn ownership"),Fresh.Player->GetWornSlot(I),SavedWorn[I]);}
   OK&=TestEqual(TEXT("Restored health"),Fresh.Player->GetHealth(),SavedHP);OK&=TestEqual(TEXT("Restored mana"),Fresh.Player->GetMana(),SavedMP);
   OK&=TestEqual(TEXT("Restored maximum health"),Fresh.Player->GetMaxHealth(),SavedMaxHP);OK&=TestEqual(TEXT("Restored maximum mana"),Fresh.Player->GetMaxMana(),SavedMaxMP);
   OK&=TestEqual(TEXT("Restored cumulative XP"),Fresh.Player->GetExperience(),2000);OK&=TestEqual(TEXT("Restored level"),Fresh.Player->GetCharacterLevel(),2);
   OK&=TestEqual(TEXT("Restore grants no extra four-gold purse"),Fresh.Travel()->Quest.GetWalletCopper(),int64(400));
   OK&=TestFalse(TEXT("Restored class cannot replay starter creation"),Fresh.Player->ChooseWadClass(Class));
   const auto RuneTypes=Numbers(Expected.GetArrayField(TEXT("rune_item_types")));for(int32 I=0;I<9;++I){OK&=TestEqual(TEXT("Restored rune access retains exact school ownership"),Fresh.Player->HasRune(I+1),Fresh.Player->GetItemCount(RuneTypes[I])>0);}
   TArray<uint8> DiskAfter;if(!UGameplayStatics::LoadDataFromSlot(DiskAfter,CanonicalSlot(0),0)){return false;}
   OK&=TestTrue(TEXT("Restore itself leaves canonical file bytes unchanged"),DiskAfter==DiskBefore);
   Row->SetStringField(TEXT("canonical_disk_sha1_after_restore"),Hash(DiskAfter));Row->SetBoolField(TEXT("independent_world_disk_restore"),OK);return OK;
  };
  const bool Passed=Run();All&=Passed;Row->SetBoolField(TEXT("passed"),Passed);Rows.Add(MakeShared<FJsonValueObject>(Row));
 }
 auto Report=MakeShared<FJsonObject>();Report->SetBoolField(TEXT("passed"),All);Report->SetNumberField(TEXT("classes"),Rows.Num());Report->SetArrayField(TEXT("rows"),Rows);
 Report->SetStringField(TEXT("scope"),TEXT("Original Town key-handler creation plus canonical disk/world lifecycle for all eleven classes. Headless native input callbacks, not rendered Slate/pixels. Proficiency/rune probes and 2000XP are explicit isolated fixtures; no earned-campaign claim. FScopedTestStorage preserves original profiles."));
 FString Output;FJsonSerializer::Serialize(Report,TJsonWriterFactory<>::Create(&Output));FFileHelper::SaveStringToFile(Output,*(Folder/TEXT("NativeEvidence.json")));return All;
}
