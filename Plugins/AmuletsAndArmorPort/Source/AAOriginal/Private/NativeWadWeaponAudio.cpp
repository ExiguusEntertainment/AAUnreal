#include "NativeWadWeaponAudio.h"
#include "NativeWadPlayer.h"
#include "NativeWadHudData.h"
#include "NativeWadArt.h"
#if WITH_EDITOR
#include "NativeWadScript.h"
#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/PackageName.h"
#include "Misc/OutputDevice.h"
#include "HAL/FileManager.h"
#include "Serialization/JsonSerializer.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#include "UObject/Linker.h"
#include "UObject/UnrealType.h"
#endif
namespace NativeWadWeaponAudio
{
int32 Subtype(int32 FullType)
{
    if(FullType==0){return INDEX_NONE;}
    if(FullType<0||FullType>MAX_uint16){return 0;}
    // Independently checked against all 474 compiled INVDESC records: every
    // one of the 91 original weapons retains its basic type's subtype.
    switch(FullType&0x0fff)
    {
    case 28:return 7;
    case 109:case 205:case 228:case 232:return 1;
    case 200:case 210:case 214:case 215:case 220:case 223:case 227:case 230:return 2;
    case 29:case 204:case 212:case 213:case 217:case 226:return 3;
    case 203:case 211:case 216:case 221:return 4;
    case 201:case 224:case 231:case 234:return 5;
    case 202:case 219:case 225:case 233:return 6;
    default:return 0;
    }
}
TArray<NativeWadSpellFeedback::FCue> Attack(int32 Kind,int32 Variation,int32 CryRoll,int32 CryVariation)
{
    TArray<NativeWadSpellFeedback::FCue> Out;
    if(Variation<0||Variation>2||CryRoll<0||CryRoll>9||CryVariation<0||CryVariation>2){return Out;}
    if(Kind==INDEX_NONE){Out.Add({TEXT(""),{},4045+Variation,200,false});return Out;}
    if(Kind<1||Kind>8){return Out;}
    if(Kind!=7&&CryRoll==1){Out.Add({TEXT(""),{},9000+CryVariation,255,false});}
    const int32 Sound=Kind==2?4006+Variation:Kind==1||Kind==3?4003+Variation
        :Kind==7?4021:Kind==8?4022:4000+Variation;
    Out.Add({TEXT(""),{},Sound,uint8(Kind==7||Kind==8?255:200),false});return Out;
}
TArray<NativeWadSpellFeedback::FCue> Hit(int32 Kind,int32 Variation)
{
    if(Variation<0||Variation>2||Kind<INDEX_NONE||Kind>8){return {};}
    const int32 Base=Kind==2?4015:Kind==5||Kind==6?4018:Kind==1||Kind==3||Kind==4?4012:4042;
    return {{TEXT(""),{},Base+Variation,255,false}};
}
TSet<int32> Samples()
{
    TSet<int32> Out{4021,4022,4009,4010,4011}; // Original short/long/dagger sheath READY cues.
    for(int32 I=0;I<3;++I){for(int32 Base:{4000,4003,4006,4045,4012,4015,4018,4042,9000}){Out.Add(Base+I);}}
    return Out;
}
void AttackStarted(ANativeWadPlayer& Player)
{
    // Cosmetic draws are deliberately independent of saved gameplay streams.
    // Resolve before presentation so -nosound never changes gameplay outcomes.
    const int32 Kind=Subtype(Player.GetReadyItem());
    const auto Cues=Attack(Kind,FMath::RandRange(0,2),FMath::RandRange(0,9),FMath::RandRange(0,2));
    NativeWadSpellFeedback::Present(Player,Cues);
    UE_LOG(LogTemp,Display,TEXT("WAD weapon attack audio: full type %d, subtype %d, cues %d."),Player.GetReadyItem(),Kind,Cues.Num());
}
void MeleeContact(ANativeWadPlayer& Player)
{
    const int32 Kind=Subtype(Player.GetReadyItem());const auto Cues=Hit(Kind,FMath::RandRange(0,2));
    NativeWadSpellFeedback::Present(Player,Cues);
    UE_LOG(LogTemp,Display,TEXT("WAD weapon contact audio: full type %d, subtype %d, cues %d."),Player.GetReadyItem(),Kind,Cues.Num());
}
#if WITH_EDITOR
bool RefreshCatalog(const FString& ReportPath,bool Apply,FOutputDevice& Output)
{
    auto* Catalog=LoadObject<UNativeWadHudData>(nullptr,UNativeWadHudData::ObjectPath);
    if(!Catalog||ReportPath.IsEmpty()){return false;}
    const auto Required=Samples();TMap<int32,FWadSoundSample> Original;
    if(!ImportWadSoundSamples(FPaths::ProjectDir()/TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Exe/SOUNDS.RES"),Required,Original,Output)
        ||Original.Num()!=Required.Num()){return false;}
    const auto Protected=[&]()
    {
        auto OtherSounds=Catalog->SpellFeedbackSounds;for(int32 Id:Required){OtherSounds.Remove(Id);}FString Text;
        for(TFieldIterator<FProperty> P(Catalog->GetClass());P;++P)
        {
            if(P->HasAnyPropertyFlags(CPF_Transient)){continue;}
            Text+=P->GetName()+TEXT("=");const void* Value=P->GetFName()==TEXT("SpellFeedbackSounds")
                ?static_cast<const void*>(&OtherSounds):P->ContainerPtrToValuePtr<void>(Catalog);
            P->ExportTextItem_Direct(Text,Value,nullptr,Catalog,PPF_None);Text+=TEXT("\n");
        }return Text;
    };
    const FString Before=Protected();const auto BeforeSounds=Catalog->SpellFeedbackSounds;
    const bool WasDirty=Catalog->GetOutermost()->IsDirty();int32 Added=0,Overrides=0;TArray<TSharedPtr<FJsonValue>> Rows;
    TArray<int32> Ids=Required.Array();Ids.Sort();
    for(int32 Id:Ids)
    {
        auto* Existing=Catalog->SpellFeedbackSounds.Find(Id);const bool Present=Existing&&!Existing->UnsignedSamples.IsEmpty();
        const bool Custom=Present&&Existing->UnsignedSamples!=Original[Id].UnsignedSamples;
        if(!Present){++Added;if(Apply){Catalog->SpellFeedbackSounds.Add(Id,Original[Id]);Existing=Catalog->SpellFeedbackSounds.Find(Id);}}
        if(Custom){++Overrides;}auto Row=MakeShared<FJsonObject>();Row->SetNumberField(TEXT("sound"),Id);
        Row->SetStringField(TEXT("source_pcm_sha1"),NativeWadArt::SHA1(Original[Id].UnsignedSamples));
        Row->SetStringField(TEXT("saved_pcm_sha1"),Existing?NativeWadArt::SHA1(Existing->UnsignedSamples):FString());
        Row->SetNumberField(TEXT("source_bytes"),Original[Id].UnsignedSamples.Num());Row->SetBoolField(TEXT("artist_override_preserved"),Custom);
        Row->SetBoolField(TEXT("present"),Present||Apply);Rows.Add(MakeShared<FJsonValueObject>(Row));
    }
    bool Saved=false;FString Error;const bool Preserved=Before==Protected();
    if(!Preserved){Error=TEXT("Non-audio catalog state changed");}
    if(Error.IsEmpty()&&Apply&&Added>0)
    {
        auto* Package=Catalog->GetOutermost();Package->FullyLoad();Catalog->MarkPackageDirty();
        const FString File=FPackageName::LongPackageNameToFilename(Package->GetName(),FPackageName::GetAssetPackageExtension());
        for(int32 Attempt=0;Attempt<2&&!Saved;++Attempt)
        {
            ResetLoaders(Package);FStringOutputDevice Errors;FSavePackageArgs Args;
            Args.TopLevelFlags=RF_Public|RF_Standalone;Args.SaveFlags=SAVE_NoError;Args.Error=&Errors;
            Saved=UPackage::SavePackage(Package,Catalog,*File,Args);if(!Saved){Error=Errors;}
        }
        if(Saved){Error.Reset();}
    }
    if(!Error.IsEmpty()){Catalog->SpellFeedbackSounds=BeforeSounds;Catalog->GetOutermost()->SetDirtyFlag(WasDirty);}
    auto Report=MakeShared<FJsonObject>();Report->SetBoolField(TEXT("passed"),Error.IsEmpty());Report->SetBoolField(TEXT("applied"),Apply);
    Report->SetBoolField(TEXT("other_catalog_fields_exact"),Preserved);Report->SetBoolField(TEXT("saved"),Saved);
    Report->SetNumberField(TEXT("required"),Required.Num());Report->SetNumberField(TEXT("missing_before"),Added);
    Report->SetNumberField(TEXT("artist_overrides_preserved"),Overrides);Report->SetArrayField(TEXT("samples"),Rows);Report->SetStringField(TEXT("error"),Error);
    FString Text;IFileManager::Get().MakeDirectory(*FPaths::GetPath(ReportPath),true);
    const bool Written=FJsonSerializer::Serialize(Report,TJsonWriterFactory<>::Create(&Text))&&FFileHelper::SaveStringToFile(Text,*ReportPath);
    Output.Logf(TEXT("Weapon audio catalog: required %d, missing before %d, saved %d, passed %d."),Required.Num(),Added,Saved,Error.IsEmpty()&&Written);
    return Error.IsEmpty()&&Written;
}
#endif
}
