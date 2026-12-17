#include "NativeWadItemFeedback.h"
#include "NativeWadPlayer.h"
#include "NativeWadColorFlash.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "NativeWadScript.h"
#include "NativeWadEquipmentFeedback.h"
#include "NativeWadWeaponAudio.h"
#if WITH_EDITOR
#include "NativeWadArt.h"
#include "Dom/JsonObject.h"
#include "Misc/OutputDevice.h"
#include "Misc/PackageName.h"
#include "UObject/Linker.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#include "UObject/UnrealType.h"
#include "Serialization/JsonSerializer.h"
#endif

namespace NativeWadItemFeedback
{
    bool DecodeDescriptor(TConstArrayView<uint8> Bytes,FWadItemFeedbackDescriptor& Out)
    {
        if(Bytes.Num()!=71){return false;}
        FWadItemFeedbackDescriptor Result;
        const auto Word=[&](int32 Offset){return int32(Bytes[Offset])|(int32(Bytes[Offset+1])<<8);};
        for(int32 I=0;I<8;++I)
        {
            if(Bytes[3+I]>6){return false;}
            FWadItemFeedbackRecord R;R.Trigger=Bytes[3+I];R.Opcode=Bytes[11+I];
            R.Data={Word(19+6*I),Word(21+6*I),Word(23+6*I)};
            Result.Records.Add(R);
        }
        Out=MoveTemp(Result);return true;
    }

    static TArray<NativeWadSpellFeedback::FCue> ResolveRecords(const FWadItemFeedbackDescriptor& Descriptor,
        const TMap<int32,FString>& Messages,ETrigger Trigger,FContext& Context)
    {
        using namespace NativeWadSpellFeedback;
        TArray<FCue> Result;
        for(const auto& R:Descriptor.Records)
        {
            if(R.Trigger!=int32(Trigger)){continue;}
            const int32 Power=int16(uint16(R.Data.Z));
            switch(R.Opcode)
            {
            case 1:
                if(const int32 Sound=NativeWadEquipmentFeedback::SheathSound(Context.WeaponSubtype,R.Data.Y,Context.bRebuildingEquipment))
                {Result.Add({FString(),FIntVector::ZeroValue,Sound});}break;
            case 23: // MessageDisplayMessage deliberately does nothing for missing resources.
                if(const auto* Text=Messages.Find(R.Data.X)){Result.Add({*Text});}break;
            case 24: { FCue Cue;Cue.Sound=R.Data.X;Cue.bAreaSound=true;Cue.AreaRadius=R.Data.Y;Result.Add(Cue);break; }
            case 25: { if(!Context.bRebuildingEquipment){FCue Cue;Cue.Sound=R.Data.X;Cue.Volume=uint8(R.Data.Y);Cue.bAreaSound=false;Result.Add(Cue);}break; }
            case 52:
                Result.Add({FString(),{FWadColorFlash::SignedScriptByte(R.Data.X),FWadColorFlash::SignedScriptByte(R.Data.Y),FWadColorFlash::SignedScriptByte(R.Data.Z)}});break;
            case 9: // STATS.C positive health feedback occurs even at maximum health.
                if(Power>0){Result.Add({TEXT("^009You feel healthier!"),{Power>>5,Power>>5,Power>>5},2012,128,false});}break;
            case 10:
                if(Power>0&&Context.Mana<Context.MaxMana)
                {Result.Add({TEXT("^009You feel a surge of power!"),{Power>>6,Power>>6,0},2012,128,false});}
                Context.Mana=FMath::Clamp(Context.Mana+Power,0,Context.MaxMana);break;
            case 12:
                Result.Add({Context.Poison>0?TEXT("^009The poison in your body is less."):TEXT(""),{25,25,25},2001});
                Context.Poison-=Context.Poison>>1;break;
            case 13:
                if(Power==0&&Context.Poison>0){Result.Add({TEXT("^009Your body is cleansed of all poison."),{25,25,25},2001});}
                Context.Poison=uint8(Power);break;
            case 5: if(!Context.bRebuildingEquipment){Result.Append(PlayerEffectStarted(R.Data.X,R.Data.Z));}break;
            }
        }
        return Result;
    }

    TArray<NativeWadSpellFeedback::FCue> Resolve(const FWadItemFeedbackDescriptor& Descriptor,
        const TMap<int32,FString>& Messages,ETrigger Trigger,FContext Context)
    {return ResolveRecords(Descriptor,Messages,Trigger,Context);}

    FPhasedCues SplitUse(const FWadItemFeedbackDescriptor& Descriptor,
        const TMap<int32,FString>& Messages,EUseBarrier Barrier,FContext Context)
    {
        int32 Boundary=INDEX_NONE;
        for(int32 I=0;I<Descriptor.Records.Num();++I)
        {
            const auto& R=Descriptor.Records[I];if(R.Trigger!=int32(ETrigger::Use)){continue;}
            if((Barrier==EUseBarrier::Experience&&R.Opcode==37)
                ||(Barrier==EUseBarrier::TypedDamage&&R.Opcode>=38&&R.Opcode<=45)
                ||(Barrier==EUseBarrier::RawHealthDamage&&R.Opcode==9&&int16(uint16(R.Data.Z))<0))
            {Boundary=I;break;}
        }
        FWadItemFeedbackDescriptor Before,After;
        for(int32 I=0;I<Descriptor.Records.Num();++I)
        {(Boundary!=INDEX_NONE&&I<Boundary?Before:After).Records.Add(Descriptor.Records[I]);}
        FPhasedCues Result;
        Result.BeforeAction=ResolveRecords(Before,Messages,ETrigger::Use,Context);
        Result.AfterAction=ResolveRecords(After,Messages,ETrigger::Use,Context);
        return Result;
    }

    FPhasedCues CaptureUse(const ANativeWadPlayer& Player,int32 Type,EUseBarrier Barrier)
    {
        const auto* Catalog=UNativeWadHudData::LoadCatalog();
        const auto* Descriptor=Catalog?Catalog->ItemFeedback.Find(Type):nullptr;
        if(!Descriptor||Player.CanChooseWadClass()){return {};}
        return SplitUse(*Descriptor,Catalog->CannedMessages,Barrier,{Player.GetMana(),Player.GetMaxMana(),Player.GetPoisonLevel()});
    }

    TArray<NativeWadSpellFeedback::FCue> Capture(const ANativeWadPlayer& Player,int32 Type,ETrigger Trigger)
    {
        const auto* Catalog=UNativeWadHudData::LoadCatalog();
        const auto* Descriptor=Catalog?Catalog->ItemFeedback.Find(Type):nullptr;
        if(!Descriptor){return {};}
        // Creation installs starter equipment silently; native load/travel reconstructs
        // ownership without replaying READY. This is not the user's sound preference.
        if(Player.CanChooseWadClass()){return {};}
        return Resolve(*Descriptor,Catalog->CannedMessages,Trigger,{Player.GetMana(),Player.GetMaxMana(),Player.GetPoisonLevel(),
            NativeWadWeaponAudio::Subtype(Type),NativeWadEquipmentFeedback::IsRebuilding(Player)});
    }

    bool Present(ANativeWadPlayer& Player,int32 Type,ETrigger Trigger)
    {
        const auto Cues=Capture(Player,Type,Trigger);
        if(Cues.IsEmpty()){return false;}
        NativeWadSpellFeedback::Present(Player,Cues);return true;
    }

    NativeWadSpellFeedback::FCue Advancement()
    {return {TEXT("^036You feel more experienced!!!"),{40,40,40},6014,255,false};}

#if WITH_EDITOR
    bool ImportCatalog(UNativeWadHudData& Catalog,FOutputDevice& Output)
    {
        const FString Root=FPaths::ProjectDir()/TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Resources/ArtFinal");
        TArray<FString> Files;IFileManager::Get().FindFiles(Files,*(Root/TEXT("INVDESC/DES*.TXT")),true,false);
        Files.Sort();TMap<int32,FWadItemFeedbackDescriptor> Descriptors;TMap<int32,FString> Messages;
        TSet<int32> RequiredSounds{6014,6011};int32 MissingMessages=0; // SOUND_DING: selected crossbow ammunition refusal.
        for(const auto& File:Files)
        {
            const FString Stem=FPaths::GetBaseFilename(File);int32 Type=0;
            if(!Stem.StartsWith(TEXT("DES"))||!LexTryParseString(Type,*Stem.Mid(3))||Type<0||Type>MAX_uint16){return false;}
            TArray<uint8> Bytes;FWadItemFeedbackDescriptor Descriptor;
            if(!FFileHelper::LoadFileToArray(Bytes,*(Root/TEXT("INVDESC")/Stem))||!DecodeDescriptor(Bytes,Descriptor))
            {Output.Logf(TEXT("Invalid original item feedback record %s."),*Stem);return false;}
            for(const auto& R:Descriptor.Records)
            {
                if(R.Opcode==24||R.Opcode==25){RequiredSounds.Add(R.Data.X);}
                if(R.Opcode==5)
                {for(const auto& Cue:NativeWadSpellFeedback::PlayerEffectStarted(R.Data.X,R.Data.Z)){if(Cue.Sound){RequiredSounds.Add(Cue.Sound);}}}
                if(R.Opcode==23&&!Messages.Contains(R.Data.X))
                {
                    FString Text;
                    if(!FFileHelper::LoadFileToString(Text,*(Root/TEXT("MESSAGES")/FString::Printf(TEXT("MSG%05d.TXT"),R.Data.X))))
                    {
                        // MSG00012 is also absent from the shipped PICS.RES: original PictureExist fails.
                        if(R.Data.X!=12){Output.Logf(TEXT("Missing original canned message%d."),R.Data.X);return false;}
                        ++MissingMessages;continue;
                    }
                    Text.TrimEndInline();Messages.Add(R.Data.X,MoveTemp(Text));
                }
            }
            Descriptors.Add(Type,MoveTemp(Descriptor));
        }
        if(Descriptors.IsEmpty()){return false;}
        // Intrinsic positive health/mana and poison/player-effect cues use existing spell samples.
        RequiredSounds.Add(2012);RequiredSounds.Add(2001);
        TMap<int32,FWadSoundSample> Samples;
        const int32 SourceMissingSounds[]={1036}; // DES00028/SOUND_LATCH has no entry in the shipped SOUNDS.RES.
        if(!ImportWadSoundSamples(FPaths::ProjectDir()/TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Exe/SOUNDS.RES"),RequiredSounds,Samples,Output,SourceMissingSounds))
        {
            for(int32 Id:RequiredSounds)
            {if(Id!=1036&&!Samples.Contains(Id)){Output.Logf(TEXT("Missing required original item feedback sample%d; catalog not changed."),Id);}}
            return false;
        }
        Catalog.ItemFeedback=MoveTemp(Descriptors);Catalog.CannedMessages=MoveTemp(Messages);
        for(const auto& Pair:Samples)
        {if(!Catalog.SpellFeedbackSounds.Contains(Pair.Key)||Catalog.SpellFeedbackSounds[Pair.Key].UnsignedSamples.IsEmpty()){Catalog.SpellFeedbackSounds.Add(Pair.Key,Pair.Value);}}
        Output.Logf(TEXT("Imported %d original item feedback descriptors, %d canned messages, %d required sounds; %d source-missing MSG00012 references remain no-ops."),
            Catalog.ItemFeedback.Num(),Catalog.CannedMessages.Num(),Samples.Num(),MissingMessages);
        return true;
    }

    bool RefreshCrossbowDing(const FString& ReportPath,bool Apply,FOutputDevice& Output)
    {
        if(ReportPath.IsEmpty()){return false;}
        auto* Catalog=LoadObject<UNativeWadHudData>(nullptr,UNativeWadHudData::ObjectPath);if(!Catalog){return false;}
        TMap<int32,FWadSoundSample> Source;
        const FString Archive=FPaths::ProjectDir()/TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Exe/SOUNDS.RES");
        if(!ImportWadSoundSamples(Archive,{6011},Source,Output)||!Source.Contains(6011)||Source[6011].UnsignedSamples.IsEmpty()){return false;}
        const auto Protected=[&]()
        {
            auto Sounds=Catalog->SpellFeedbackSounds;Sounds.Remove(6011);FString Text;
            for(TFieldIterator<FProperty> P(Catalog->GetClass());P;++P)
            {
                if(P->HasAnyPropertyFlags(CPF_Transient)){continue;}Text+=P->GetName()+TEXT("=");
                const void* Value=P->GetName()==TEXT("SpellFeedbackSounds")?static_cast<const void*>(&Sounds):P->ContainerPtrToValuePtr<void>(Catalog);
                P->ExportTextItem_Direct(Text,Value,nullptr,Catalog,PPF_None);Text+=TEXT("\n");
            }
            return Text;
        };
        const FString Before=Protected();const auto* Existing=Catalog->SpellFeedbackSounds.Find(6011);
        const bool HadSample=Existing&&!Existing->UnsignedSamples.IsEmpty();const bool Override=HadSample&&Existing->UnsignedSamples!=Source[6011].UnsignedSamples;
        bool Saved=false;FString Error;
        if(Apply&&!HadSample)
        {
            Catalog->Modify();Catalog->SpellFeedbackSounds.Add(6011,Source[6011]);Catalog->MarkPackageDirty();
            auto* Package=Catalog->GetOutermost();Package->FullyLoad();
            const FString File=FPackageName::LongPackageNameToFilename(Package->GetName(),FPackageName::GetAssetPackageExtension());
            for(int32 Attempt=0;Attempt<2&&!Saved;++Attempt)
            {
                ResetLoaders(Package);FSavePackageArgs Args;Args.TopLevelFlags=RF_Public|RF_Standalone;Args.SaveFlags=SAVE_NoError;FStringOutputDevice Errors;Args.Error=&Errors;
                Saved=UPackage::SavePackage(Package,Catalog,*File,Args);if(!Saved){Error=Errors;Output.Logf(TEXT("Crossbow Ding catalog save attempt %d refused: %s"),Attempt+1,*Errors);}
            }
            if(Saved){Error.Reset();}
        }
        const bool Preserved=Before==Protected();const auto* Actual=Catalog->SpellFeedbackSounds.Find(6011);
        auto Report=MakeShared<FJsonObject>();Report->SetBoolField(TEXT("applied"),Apply);Report->SetBoolField(TEXT("saved"),Saved);
        Report->SetBoolField(TEXT("other_catalog_fields_exact"),Preserved);Report->SetBoolField(TEXT("existing_nonempty_sample_preserved"),HadSample);
        Report->SetBoolField(TEXT("artist_sample_preserved"),Override);Report->SetBoolField(TEXT("sample_present"),Actual&&!Actual->UnsignedSamples.IsEmpty());
        Report->SetStringField(TEXT("source_pcm_sha1"),NativeWadArt::SHA1(Source[6011].UnsignedSamples));
        Report->SetStringField(TEXT("actual_pcm_sha1"),Actual?NativeWadArt::SHA1(Actual->UnsignedSamples):FString());
        Report->SetNumberField(TEXT("source_pcm_bytes"),Source[6011].UnsignedSamples.Num());Report->SetNumberField(TEXT("sound"),6011);
        const bool Passed=Preserved&&(!Apply||HadSample||Saved);Report->SetBoolField(TEXT("passed"),Passed);Report->SetStringField(TEXT("error"),Error);
        FString Text;IFileManager::Get().MakeDirectory(*FPaths::GetPath(ReportPath),true);
        const bool Wrote=FJsonSerializer::Serialize(Report,TJsonWriterFactory<>::Create(&Text))&&FFileHelper::SaveStringToFile(Text,*ReportPath);
        if(Passed&&Wrote){Output.Logf(TEXT("Crossbow Ding bounded refresh passed; applied %d, saved %d, original or preserved sample present %d."),Apply,Saved,Actual&&!Actual->UnsignedSamples.IsEmpty());}
        return Passed&&Wrote;
    }
#endif
}
