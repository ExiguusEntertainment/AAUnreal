#include "NativeWadControlsReview.h"
#include "NativeWadPlayer.h"
#include "NativeWadHudData.h"
#include "NativeWadOptions.h"
#include "NativeWadArt.h"
#include "Engine/Texture2D.h"
#include "Containers/Ticker.h"
#include "Dom/JsonObject.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "InputKeyEventArgs.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "Serialization/JsonSerializer.h"
#include "UnrealClient.h"
#include "DynamicRHI.h"

namespace
{
struct FControlsReview
{
    FName Context;FString Output;int32 Step=0,Wait=0,Phase=0,Page=0,Option=0;
    double Started=FPlatformTime::Seconds();bool bCapturedPreferences=false,bRightHeld=false;
    FVector2D QuickPoint;int32 QuickFood=0,QuickReady=0,ExpectedReady=201;bool bPackedPaletteFixture=false;FWadCarriedObjectData QuickReadyData;
    NativeWadOptions::FGameplayPreferences Before;FKey Held;
    TSharedPtr<FJsonObject> Proof=MakeShared<FJsonObject>();
    FVector2D Pixel(APlayerController& PC,FVector2D P)const
    {int32 X,Y;PC.GetViewportSize(X,Y);const double S=FMath::Min(X/320.0,Y/200.0);return (FVector2D(X,Y)-FVector2D(320,200)*S)*0.5+P*S;}
    void Key(APlayerController& PC,FKey K,EInputEvent Event)
    {PC.InputKey(FInputKeyEventArgs(nullptr,IPlatformInputDeviceMapper::Get().GetDefaultInputDevice(),K,Event,FPlatformTime::Cycles64()));}
    bool Stroke(APlayerController& PC,FKey K)
    {
        if(Wait==0){Held=K;Key(PC,K,IE_Pressed);}
        if(++Wait<3){return false;}
        Key(PC,Held,IE_Released);Held=FKey();Wait=0;return true;
    }
    bool Click(APlayerController& PC,FVector2D P)
    {const FVector2D At=Pixel(PC,P);PC.SetMouseLocation(FMath::RoundToInt(At.X),FMath::RoundToInt(At.Y));return Stroke(PC,EKeys::LeftMouseButton);}
    bool Image(const FString& Name)
    {if(Wait==0){FScreenshotRequest::RequestScreenshot(FPaths::GetPath(Output)/(Name+TEXT(".png")),true,false);}return ++Wait>=12?(Wait=0,true):false;}
    bool Finish(APlayerController* PC,ANativeWadPlayer* Player,const FString& Error=FString())
    {
        if(PC&&Held.IsValid()){Key(*PC,Held,IE_Released);}if(PC&&bRightHeld){Key(*PC,EKeys::RightMouseButton,IE_Released);}
        if(bCapturedPreferences){NativeWadOptions::SetGameplayPreferences(Before);if(Player){Player->RefreshWadKeyBindings();}}
        Proof->SetBoolField(TEXT("passed"),Error.IsEmpty());Proof->SetStringField(TEXT("error"),Error);
        Proof->SetStringField(TEXT("scope"),TEXT("Declared rendered controls fixture; actual viewport mouse/key input; user settings restored; no character/world grants."));
        FString Text;FJsonSerializer::Serialize(Proof.ToSharedRef(),TJsonWriterFactory<>::Create(&Text));
        IFileManager::Get().MakeDirectory(*FPaths::GetPath(Output),true);FFileHelper::SaveStringToFile(Text,*FPaths::ChangeExtension(Output,TEXT("json")));
        if(!Error.IsEmpty()){UE_LOG(LogTemp,Error,TEXT("Controls review failed at step %d: %s"),Step,*Error);}
        UE_LOG(LogTemp,Display,TEXT("Native WAD port review finished"));return false;
    }
    bool Tick()
    {
        UWorld* W=nullptr;for(const auto& C:GEngine->GetWorldContexts()){if(C.ContextHandle==Context){W=C.World();}}
        auto* P=W?Cast<ANativeWadPlayer>(UGameplayStatics::GetPlayerPawn(W,0)):nullptr;
        auto* PC=P?P->GetController<APlayerController>():nullptr;auto* H=PC?PC->GetHUD<ANativeWadHUD>():nullptr;
        if(FPlatformTime::Seconds()-Started>90){return Finish(PC,P,TEXT("Bounded normal-input controls timeout"));}
        if(!P||!PC||!H){return true;}
        if(Step==0)
        {
            if(P->IsDefeated()||P->IsInventoryOpen()){return Finish(PC,P,TEXT("Fixture needs living player with closed inventory"));}
            const auto* Art=UNativeWadHudData::LoadCatalog();
            if(!Art||!Art->Pictures.Contains(TEXT("KEYBUT"))||!Art->Pictures.Contains(TEXT("ESCMLINE"))||!Art->Normal.Atlas){return Finish(PC,P,TEXT("Refresh original escape-menu art before rendered review"));}
            if(W->URL.HasOption(TEXT("WadControlsReadyType")))
            {
                const TCHAR* Value=W->URL.GetOption(TEXT("WadControlsReadyType="),nullptr);
                if(!W->URL.HasOption(TEXT("WadControlsQuickUseFixture"))||!Value||!LexTryParseString(ExpectedReady,Value)
                    ||ExpectedReady<1||ExpectedReady>MAX_uint16||FString(Value)!=LexToString(ExpectedReady))
                {return Finish(PC,P,TEXT("WadControlsReadyType requires a canonical full uint16 type and the explicit quick-use fixture."));}
                UTexture2D* Icon=Art->Items.FindRef(ExpectedReady);const auto* Source=Icon?NativeWadArt::GetSource(*Icon):nullptr;
                if(!Art->ItemDetails.Contains(ExpectedReady)||!P->CanUseWadItem(ExpectedReady)||P->GetReadyItem()!=ExpectedReady
                    ||P->GetItemCount(ExpectedReady)!=2||!Source||Source->Encoding!=EWadArtEncoding::Sprite
                    ||Source->Palette!=EWadArtPalette::InterfaceGame||!Source->SourceTypes.Contains(ExpectedReady)
                    ||(ExpectedReady>255&&Source->ColorTable.Num()!=256))
                {return Finish(PC,P,TEXT("Strict ready palette fixture requires usable exact full-type ready/bag copies and original interface provenance; no fallback."));}
                bPackedPaletteFixture=true;auto A=MakeShared<FJsonObject>();
                A->SetNumberField(TEXT("full_source_type"),ExpectedReady);A->SetNumberField(TEXT("character_class"),P->GetCharacterClass());
                A->SetStringField(TEXT("texture"),Icon->GetPathName());A->SetStringField(TEXT("original_cpc"),Source->ResourcePath);
                A->SetStringField(TEXT("source_sha1"),Source->SourceSHA1);A->SetNumberField(TEXT("palette_domain"),int32(Source->Palette));
                if(!Source->MipSHA1.IsEmpty()){A->SetStringField(TEXT("uploaded_mip_sha1"),Source->MipSHA1[0]);}
                if(!Source->ColorTable.IsEmpty()){A->SetStringField(TEXT("variant_table_sha1"),NativeWadArt::SHA1(Source->ColorTable));}
                TArray<TSharedPtr<FJsonValue>> Types;for(int32 Type:Source->SourceTypes){Types.Add(MakeShared<FJsonValueNumber>(Type));}A->SetArrayField(TEXT("provenance_full_types"),Types);
                Proof->SetObjectField(TEXT("packed_ready_and_bag_icon"),A);Proof->SetBoolField(TEXT("strict_ready_type_override"),true);
            }
            Before=NativeWadOptions::GetGameplayPreferences();bCapturedPreferences=true;
            if(!NativeWadOptions::GetGameplayKey(TEXT("Use")).IsValid()||!NativeWadOptions::GetGameplayKey(TEXT("Attack")).IsValid()){return Finish(PC,P,TEXT("Fixture needs valid original Use and Attack keys"));}
            for(FName A:NativeWadOptions::GameplayActions()){if(NativeWadOptions::GetGameplayKey(A)==EKeys::V){return Finish(PC,P,TEXT("V already owned; fixture preserves unrelated user bindings"));}}
            Step=1;
        }
        if(Step==1){if(!Stroke(*PC,EKeys::Escape)){return true;}Step=2;}
        else if(Step==2){if(!Click(*PC,{160,40})){return true;}Step=3;}
        else if(Step==3){if(H->GetEscapeMenuPage()!=3||H->GetControlPage()!=0){return Finish(PC,P,TEXT("Viewport Configure Keyboard click failed"));}if(!Image(TEXT("Controls-page1"))){return true;}Step=4;}
        else if(Step==4){if(!Click(*PC,{287,92})){return true;}Step=5;}
        else if(Step==5){if(H->GetPendingControlAction()!=TEXT("Use")){return Finish(PC,P,TEXT("Source Use key button not selected"));}if(!Image(TEXT("Controls-assignment"))){return true;}Step=6;}
        else if(Step==6){if(!Click(*PC,{72,140})){return true;}if(NativeWadOptions::GetGameplayKey(TEXT("Use")).IsValid()){return Finish(PC,P,TEXT("Normal No Key click failed"));}Proof->SetBoolField(TEXT("normal_no_key"),true);Step=7;}
        else if(Step==7){if(!Click(*PC,{287,92})){return true;}Step=8;}
        else if(Step==8){if(++Wait<3){return true;}Wait=0;Step=9;}
        else if(Step==9){if(!Stroke(*PC,EKeys::V)){return true;}Step=10;}
        else if(Step==10){if(NativeWadOptions::GetGameplayKey(TEXT("Use"))!=EKeys::V){return Finish(PC,P,TEXT("Normal Use capture failed"));}if(!Click(*PC,{287,101})){return true;}Step=11;}
        else if(Step==11){if(++Wait<3){return true;}Wait=0;Step=12;}
        else if(Step==12){if(!Stroke(*PC,EKeys::V)){return true;}Step=13;}
        else if(Step==13)
        {
            if(NativeWadOptions::GetGameplayKey(TEXT("Attack"))!=EKeys::V||NativeWadOptions::GetGameplayKey(TEXT("Use")).IsValid()){return Finish(PC,P,TEXT("Normal duplicate clear failed"));}
            Proof->SetBoolField(TEXT("normal_duplicate_reassignment"),true);
            // Exact original snapshot also restores unrelated keys in case a deliberately custom profile overlaps defaults.
            NativeWadOptions::SetGameplayPreferences(Before);P->RefreshWadKeyBindings();Step=14;
        }
        else if(Step==14){if(!Click(*PC,{287,92})){return true;}Step=15;}
        else if(Step==15){if(!Stroke(*PC,EKeys::Escape)){return true;}if(!H->GetPendingControlAction().IsNone()||H->GetEscapeMenuPage()!=3){return Finish(PC,P,TEXT("Escape assignment cancellation failed"));}Proof->SetBoolField(TEXT("normal_escape_cancel"),true);Step=16;}
        else if(Step==16){if(!Click(*PC,{287,140})){return true;}++Page;Step=17;}
        else if(Step==17){if(H->GetControlPage()!=Page){return Finish(PC,P,TEXT("Normal source page navigation failed"));}if(!Image(FString::Printf(TEXT("Controls-page%d"),Page+1))){return true;}Step=Page<4?16:18;}
        else if(Step==18){if(!Click(*PC,{33,140})){return true;}Step=19;}
        else if(Step==19){if(!Click(*PC,{160,51})){return true;}Step=20;}
        else if(Step==20){if(H->GetEscapeMenuPage()!=4){return Finish(PC,P,TEXT("Normal Game Play click failed"));}if(!Image(TEXT("Controls-gameplay"))){return true;}Step=21;}
        else if(Step==21)
        {
            if(!Click(*PC,{287,29.0+Option*9})){return true;}
            ++Option;if(Option<5){return true;}
            const auto& After=NativeWadOptions::GetGameplayPreferences();
            if(After.bHeadBob==Before.bHeadBob||After.bInvertMouse==Before.bInvertMouse||After.bDyingDropsItems==Before.bDyingDropsItems
                ||After.MouseSensitivity==Before.MouseSensitivity||After.KeyboardTurnDegrees==Before.KeyboardTurnDegrees){return Finish(PC,P,TEXT("Source gameplay buttons did not update actual persisted preferences"));}
            Proof->SetBoolField(TEXT("all_five_source_gameplay_buttons"),true);Step=22;
        }
        else if(Step==22){if(!Click(*PC,{33,140})){return true;}Step=23;}
        else if(Step==23){if(!Click(*PC,{160,29})){return true;}Step=24;}
        else if(Step==24)
        {
            if(H->GetEscapeMenuPage()!=0||W->IsPaused()){return Finish(PC,P,TEXT("Normal Resume left menu or pause active"));}
            for(const TCHAR* Name:{TEXT("Controls-page1"),TEXT("Controls-page2"),TEXT("Controls-page3"),TEXT("Controls-page4"),TEXT("Controls-page5"),TEXT("Controls-assignment"),TEXT("Controls-gameplay")})
            {if(!IFileManager::Get().FileExists(*(FPaths::GetPath(Output)/(FString(Name)+TEXT(".png"))))){return Finish(PC,P,TEXT("Expected rendered control screenshot was not written."));}}
            Proof->SetBoolField(TEXT("seven_rendered_control_images_written"),true);
            if(!W->URL.HasOption(TEXT("WadControlsQuickUseFixture"))){return Finish(PC,P);}
            if(P->GetItemCount(243)!=2||P->GetReadyItem()!=ExpectedReady||P->GetMouseHandItem()!=0||!NativeWadOptions::GetGameplayKey(TEXT("Inventory")).IsValid())
            {return Finish(PC,P,TEXT("Quick-use fixture requires two bag berries, a readied expected item and empty mouse hand, with Inventory key bound."));}
            QuickFood=P->GetFood();QuickReady=P->GetReadyItem();QuickReadyData=*P->GetCarriedObjectData(P->GetReadySlot());Step=25;

        }
        else if(Step==25){if(!Stroke(*PC,NativeWadOptions::GetGameplayKey(TEXT("Inventory")))){return true;}Step=26;}
        else if(Step==26)
        {
            if(!P->IsInventoryOpen()){return Finish(PC,P,TEXT("Normal Inventory key did not open the bag."));}
            const int32 Slot=P->GetCarriedItems().Find(243);const auto& Layout=P->GetBagLayout();const int32 Leader=Layout.LeaderOf(Slot);
            if(bPackedPaletteFixture)
            {
                int32 Visible=INDEX_NONE;
                for(int32 I=0;I<P->GetCarriedItems().Num();++I)
                {
                    const int32 L=Layout.LeaderOf(I);
                    if(P->GetCarriedItems()[I]==ExpectedReady&&I!=P->GetReadySlot()&&L!=INDEX_NONE&&Layout.GetPlacements()[L].Page==P->GetBagPage()){Visible=I;break;}
                }
                if(Visible==INDEX_NONE){return Finish(PC,P,TEXT("Packed variant's second copy is not visible in the current classic bag."));}
                Proof->SetNumberField(TEXT("packed_bag_slot_before_use"),Visible);Proof->SetNumberField(TEXT("packed_ready_slot_before_use"),P->GetReadySlot());
                Proof->SetBoolField(TEXT("packed_ready_and_bag_copy_visible"),true);
            }
            if(Leader==INDEX_NONE||Layout.GetPlacements()[Leader].Page!=P->GetBagPage()){return Finish(PC,P,TEXT("Declared quick-use berry is not on current visible bag page."));}
            const auto& Entry=Layout.GetPlacements()[Leader];const auto Items=P->GetBagItems();const FIntPoint Offset=FWadBagLayout::BitmapOffset(Items[Leader].Bitmap);
            QuickPoint={213.0+Entry.X*17+Offset.X+Items[Leader].Bitmap.X/2.0,16.0+Entry.Y*14+Offset.Y+Items[Leader].Bitmap.Y/2.0};
            if(P->BagItemAt(P->GetBagPage(),QuickPoint)!=Leader){return Finish(PC,P,TEXT("Quick-use fixture point misses actual bag bitmap."));}
            if(!Image(TEXT("Controls-bag-before"))){return true;}Step=27;
        }
        else if(Step==27)
        {
            const FVector2D At=Pixel(*PC,QuickPoint);PC->SetMouseLocation(FMath::RoundToInt(At.X),FMath::RoundToInt(At.Y));
            Key(*PC,EKeys::RightMouseButton,IE_Pressed);bRightHeld=true;Wait=0;Step=28;
        }
        else if(Step==28){if(++Wait<3){return true;}Wait=0;if(!H->IsPointerLookHeld()){return Finish(PC,P,TEXT("Normal right press did not enter source LOOK."));}Step=29;}
        else if(Step==29){if(!Click(*PC,QuickPoint)){return true;}Key(*PC,EKeys::RightMouseButton,IE_Released);bRightHeld=false;Step=30;}
        else if(Step==30)
        {
            const auto* Data=P->GetCarriedObjectData(P->GetReadySlot());
            if(P->GetItemCount(243)!=1||P->GetFood()!=FMath::Min(NativeWadRules::MaxFood,QuickFood+NativeWadRules::BerryFood)
                ||P->GetReadyItem()!=QuickReady||!Data||Data->Type!=QuickReadyData.Type||Data->AccessoryData!=QuickReadyData.AccessoryData
                ||Data->bAccessoryDataRecorded!=QuickReadyData.bAccessoryDataRecorded||P->GetMouseHandItem()!=0||!P->IsInventoryOpen()||H->IsLookOpen())
            {return Finish(PC,P,TEXT("Normal two-button bag USE changed wrong ownership/readiness or failed exact one use."));}
            if(bPackedPaletteFixture&&(P->GetItemCount(ExpectedReady)!=2||P->GetReadyItem()!=ExpectedReady))
            {return Finish(PC,P,TEXT("Packed ready/bag ownership changed while using the separate berry."));}
            if(!Image(TEXT("Controls-bag-after"))){return true;}
            Proof->SetBoolField(TEXT("normal_two_button_look_bag_quick_use"),true);
            if(bPackedPaletteFixture){Proof->SetBoolField(TEXT("packed_ready_and_bag_ownership_preserved"),P->GetItemCount(ExpectedReady)==2&&P->GetReadyItem()==ExpectedReady);}Proof->SetNumberField(TEXT("berry_count_after"),1);Step=31;
        }
        else if(Step==31){if(!Stroke(*PC,NativeWadOptions::GetGameplayKey(TEXT("Inventory")))){return true;}return Finish(PC,P);}
        return true;
    }
};
}
bool StartNativeWadControlsReview(UWorld* W,const FString& Output)
{
    if(!W||!W->IsGameWorld()||!W->URL.HasOption(TEXT("WadControlsFixture"))||GUsingNullRHI){return false;}
    const auto* C=GEngine->GetWorldContextFromWorld(W);if(!C){return false;}
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Output),true);
    auto R=MakeShared<FControlsReview>();R->Context=C->ContextHandle;R->Output=Output;
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([R](float){return R->Tick();}));return true;
}
