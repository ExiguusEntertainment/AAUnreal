#include "NativeWadArtEditor.h"
#if WITH_EDITOR
#include "NativeWadEncounter.h"
#include "Engine/World.h"
#include "Engine/Level.h"
#include "Json.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonSerializer.h"
#include "UObject/UnrealType.h"
#endif

bool UNativeWadArtEditor::RefreshEvilKnightArmor(const FString& MapPackage,const FString& ReportPath,bool bApply)
{
#if WITH_EDITOR
    if(MapPackage!=TEXT("/Game/Maps/L231")&&MapPackage!=TEXT("/Game/Maps/L75")&&MapPackage!=TEXT("/Game/Maps/L10")){return false;}
    if(ReportPath.IsEmpty()||!FPaths::IsUnderDirectory(FPaths::ConvertRelativePathToFull(ReportPath),FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()))){return false;}
    auto* World=LoadObject<UWorld>(nullptr,*MapPackage);
    const auto* Property=FindFProperty<FStructProperty>(ANativeWadGuardian::StaticClass(),TEXT("Profile"));
    if(!World||World->IsGameWorld()||!World->PersistentLevel||!Property){return false;}
    TArray<ANativeWadGuardian*> Actors;
    for(AActor* A:World->PersistentLevel->Actors)
    {
        auto* G=Cast<ANativeWadGuardian>(A);if(!G||G->GetSourceType()!=4080){continue;}
        if(G->GetEncounterProfile().ArmorClass!=0&&G->GetEncounterProfile().ArmorClass!=2){return false;}
        Actors.Add(G);
    }
    auto Report=MakeShared<FJsonObject>();TArray<TSharedPtr<FJsonValue>> Rows;
    for(auto* G:Actors)
    {
        auto* P=Property->ContainerPtrToValuePtr<FWadEncounterProfile>(G);
        const FWadEncounterProfile Before=*P;auto Expected=Before;Expected.ArmorClass=2;
        auto Row=MakeShared<FJsonObject>();Row->SetStringField(TEXT("actor"),G->GetPathName());
        Row->SetNumberField(TEXT("before_armor"),P->ArmorClass);
        FString BeforeText;Property->ExportTextItem_Direct(BeforeText,&Before,nullptr,G,PPF_None);
        Row->SetStringField(TEXT("before_profile"),BeforeText);
        if(bApply&&P->ArmorClass==0){G->Modify();P->ArmorClass=2;G->MarkPackageDirty();}
        const auto& Wanted=bApply?Expected:Before;
        if(!FWadEncounterProfile::StaticStruct()->CompareScriptStruct(P,&Wanted,0)){return false;}
        Row->SetNumberField(TEXT("after_armor"),P->ArmorClass);Rows.Add(MakeShared<FJsonValueObject>(Row));
    }
    Report->SetStringField(TEXT("map"),MapPackage);Report->SetBoolField(TEXT("applied"),bApply);
    Report->SetBoolField(TEXT("passed"),true);Report->SetNumberField(TEXT("count"),Actors.Num());Report->SetArrayField(TEXT("actors"),Rows);
    FString Text;return FJsonSerializer::Serialize(Report,TJsonWriterFactory<>::Create(&Text))&&FFileHelper::SaveStringToFile(Text,*ReportPath);
#else
    return false;
#endif
}
