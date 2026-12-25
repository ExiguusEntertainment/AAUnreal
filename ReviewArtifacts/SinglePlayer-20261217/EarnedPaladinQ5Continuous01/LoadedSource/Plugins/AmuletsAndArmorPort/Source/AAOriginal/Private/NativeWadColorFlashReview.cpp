#include "CoreMinimal.h"
#include "NativeWadReview.h"

#include "Components/CapsuleComponent.h"
#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "HAL/FileManager.h"
#include "ImageUtils.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"
#include "InputKeyEventArgs.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "NativeWadHudData.h"
#include "NativeWadLevel.h"
#include "NativeWadPlayer.h"
#include "UnrealClient.h"
#include "WadSurfaceTextures.h"

namespace AAOriginalColorFlashReview
{
    struct FReview : TSharedFromThis<FReview>
    {
        FName WorldHandle;
        FString Output;
        int32 Phase=0,Frames=0,Width=0,Height=0,Peak=0;
        uint32 PeakTick=0;
        double Started=FPlatformTime::Seconds(),WalkStarted=0;
        bool bFixtureQueued=false,bCursorQueued=false,bScreenshot=false,bPaused=false;
        TSet<FKey> Held;
        TWeakObjectPtr<ANativeWadPlayer> Other;
        TArray<FColor> Before;
        TArray<FColor> Ring;
        FIntPoint RingSize=FIntPoint::ZeroValue;
        FVector2D CursorPosition=FVector2D::ZeroVector;
        TSharedPtr<FJsonObject> Proof=MakeShared<FJsonObject>();
        UWorld* World() const
        {
            if (GEngine) { for (const auto& C:GEngine->GetWorldContexts()) { if (C.ContextHandle==WorldHandle) { return C.World(); } } }
            return nullptr;
        }
        void Input(ANativeWadPlayer& Player,FKey Key,EInputEvent Event)
        {
            if (auto* PC=Player.GetController<APlayerController>())
            { PC->InputKey(FInputKeyEventArgs(nullptr,IPlatformInputDeviceMapper::Get().GetDefaultInputDevice(),Key,Event,FPlatformTime::Cycles64())); }
        }
        void Press(ANativeWadPlayer& Player,FKey Key) { Input(Player,Key,IE_Pressed);Held.Add(Key); }
        void Release(ANativeWadPlayer& Player,FKey Key) { Input(Player,Key,IE_Released);Held.Remove(Key); }
        void Pause(UWorld& Current,bool bPause) { UGameplayStatics::SetGamePaused(&Current,bPause);bPaused=bPause; }
        bool Finish(ANativeWadPlayer* Player,const TCHAR* Failure=nullptr)
        {
            FString FinalError=Failure?Failure:TEXT("");
            Proof->SetNumberField(TEXT("phase"),Phase);Proof->SetNumberField(TEXT("width"),Width);Proof->SetNumberField(TEXT("height"),Height);
            Proof->SetNumberField(TEXT("cursor_x"),CursorPosition.X);Proof->SetNumberField(TEXT("cursor_y"),CursorPosition.Y);
            bool ImagesReady=true;
            for(const TCHAR* Name:{TEXT("source-before"),TEXT("source-flash"),TEXT("source-decayed")})
            {const FString File=Filename(Name);const bool Exists=IFileManager::Get().FileSize(*File)>0;Proof->SetStringField(Name,File);Proof->SetBoolField(FString(Name)+TEXT("_exists"),Exists);ImagesReady&=Exists;}
            bool ChecksReady=true;
            for(const TCHAR* Name:{TEXT("cursor_before_passed"),TEXT("cursor_flash_passed"),TEXT("cursor_decayed_passed"),TEXT("hud_flash_passed"),TEXT("hud_decayed_passed"),TEXT("world_flash_passed"),TEXT("source_entry_observed"),TEXT("source_decay_observed"),TEXT("source_once_observed"),TEXT("independent_view_preserved")})
            {bool Value=false;ChecksReady&=Proof->TryGetBoolField(Name,Value)&&Value;}
            if(FinalError.IsEmpty()&&(!ChecksReady||!ImagesReady)){FinalError=TEXT("strict ColorFlash evidence is incomplete");}
            Proof->SetBoolField(TEXT("passed"),FinalError.IsEmpty());Proof->SetBoolField(TEXT("complete"),FinalError.IsEmpty());Proof->SetStringField(TEXT("error"),FinalError);
            Proof->SetStringField(TEXT("scope"),TEXT("Declared L41 normal-input pressure-plate fixture; exact original held bitmap at even integer HUD scale and owner-local final viewport composition, not indexed renderer or campaign progress."));
            FString Json;const bool Written=FJsonSerializer::Serialize(Proof.ToSharedRef(),TJsonWriterFactory<>::Create(&Json))&&FFileHelper::SaveStringToFile(Json,*FPaths::ChangeExtension(Output,TEXT("json")));
            if(!Written){FinalError=TEXT("could not write strict ColorFlash report");}
            Failure=FinalError.IsEmpty()?nullptr:*FinalError;
            if (Player) { for (FKey Key:Held) { Input(*Player,Key,IE_Released); } }
            if (auto* Current=World();Current&&bPaused) { Pause(*Current,false); }
            if (Other.IsValid()) { Other->Destroy(); }
            if (Failure)
            {
                if(Player)
                {
                    ANativeWadLevel* Level=nullptr;
                    if(auto* Current=World()){for(TActorIterator<ANativeWadLevel> It(Current);It;++It){Level=*It;break;}}
                    const FVector Position=Player->GetActorLocation();
                    const FVector Local=Level?Position-Level->GetActorLocation():Position;
                    const auto* PC=Player->GetController<APlayerController>();
                    UE_LOG(LogTemp,Error,TEXT("ColorFlash rendered review failed: %s; phase%d local%s sector%d velocity%s yaw%.2f movement%d W%d S%d bag%d paralyzed%d ignored%d flash%s walkElapsed%.3f."),
                        Failure,Phase,*Local.ToString(),Level?Level->FindWadSector(FVector2D(Position)):INDEX_NONE,
                        *Player->GetVelocity().ToString(),Player->GetControlRotation().Yaw,int32(Player->GetCharacterMovement()->MovementMode),
                        PC&&PC->IsInputKeyDown(EKeys::W),PC&&PC->IsInputKeyDown(EKeys::S),Player->IsInventoryOpen(),Player->IsParalyzed(),
                        PC&&PC->IsMoveInputIgnored(),*Player->GetWadColorFlash().GetOffsets().ToString(),World()?World()->GetTimeSeconds()-WalkStarted:0.0);
                }
                else{UE_LOG(LogTemp,Error,TEXT("ColorFlash rendered review failed: %s; phase%d no player."),Failure,Phase);}
            }
            else { UE_LOG(LogTemp,Display,TEXT("Verified CONTROLLED L41 normal-W activity211 pressure plate, private50RGB flash/70Hz decay/once flag and final HUD/held-cursor/world pixels. Native RGB composition, not indexed DAC parity; this is a fixture, not campaign progress.")); }
            UE_LOG(LogTemp,Display,TEXT("Native WAD port review finished"));return false;
        }
        FString Filename(const TCHAR* Name) const
        { return FPaths::GetPath(Output)/(FPaths::GetBaseFilename(Output)+TEXT("-")+Name+TEXT(".png")); }
        int32 Screenshot(const TCHAR* Name)
        {
            if (!bScreenshot)
            {
                bScreenshot=true;Frames=0;IFileManager::Get().Delete(*Filename(Name));
                FScreenshotRequest::RequestScreenshot(Filename(Name),true,false);return 0;
            }
            if (++Frames<4) { return 0; }
            if (!IFileManager::Get().FileExists(*Filename(Name))) { return Frames>120?-1:0; }
            bScreenshot=false;Frames=0;return 1;
        }
        bool Read(const TCHAR* Name,TArray<FColor>& Pixels,int32& X,int32& Y)
        {
            TArray<uint8> Bytes;FImage Image;
            if (!FFileHelper::LoadFileToArray(Bytes,*Filename(Name))||!FImageUtils::DecompressImage(Bytes.GetData(),Bytes.Num(),Image)
                ||Image.Format!=ERawImageFormat::BGRA8||Image.NumSlices!=1) { return false; }
            X=Image.SizeX;Y=Image.SizeY;const auto Colors=Image.AsBGRA8();Pixels.Append(Colors.GetData(),int32(Colors.Num()));return true;
        }
        FIntPoint At(double X,double Y) const
        {
            const double Scale=FMath::Min(Width/320.0,Height/200.0);
            return {FMath::FloorToInt32((Width-320*Scale)/2+X*Scale),FMath::FloorToInt32((Height-200*Scale)/2+Y*Scale)};
        }
        bool CursorProof(const TArray<FColor>& Pixels,bool bFlashed) const
        {
            const double Scale=FMath::Min(Width/320.0,Height/200.0);
            const FIntPoint Min(FMath::FloorToInt(CursorPosition.X-RingSize.X*Scale/2),FMath::FloorToInt(CursorPosition.Y-RingSize.Y*Scale/2));
            const FIntPoint Max(FMath::FloorToInt(CursorPosition.X+RingSize.X*Scale/2),FMath::FloorToInt(CursorPosition.Y+RingSize.Y*Scale/2));
            int32 Opaque=0,Matched=0,SourceOpaque=0;
            for (const auto C:Ring) { SourceOpaque+=C.A!=0; }
            for (int32 Y=Min.Y;Y<Max.Y;++Y)
            { for (int32 X=Min.X;X<Max.X;++X)
                {
                    const int32 SX=FMath::FloorToInt((X+0.5-CursorPosition.X)/Scale+RingSize.X/2.0);
                    const int32 SY=FMath::FloorToInt((Y+0.5-CursorPosition.Y)/Scale+RingSize.Y/2.0);
                    if (SX<0||SY<0||SX>=RingSize.X||SY>=RingSize.Y) { continue; }
                    const FColor Original=Ring[SY*RingSize.X+SX];if (!Original.A) { continue; }
                    if (X<0||Y<0||X>=Width||Y>=Height) { return false; }
                    const auto C=Pixels[Y*Width+X];++Opaque;
                    if (!bFlashed) { Matched+=C.R==Original.R&&C.G==Original.G&&C.B==Original.B; }
                    else
                    {
                        const auto A=Before[Y*Width+X];
                        Matched+=int32(C.R)>int32(A.R)+15&&int32(C.G)>int32(A.G)+15&&int32(C.B)>int32(A.B)+15;
                    }
                } }
            UE_LOG(LogTemp,Display,TEXT("ColorFlash held original RING17 mask: %d/%d viewport pixels %s, %d source texels, scale%.3f"),Matched,Opaque,bFlashed?TEXT("brightened"):TEXT("exact"),SourceOpaque,Scale);
            const bool Passed=SourceOpaque==24&&Opaque==SourceOpaque*FMath::RoundToInt(Scale)*FMath::RoundToInt(Scale)&&Matched==Opaque;
            const FString Name=Phase==2?TEXT("cursor_before"):bFlashed?TEXT("cursor_flash"):TEXT("cursor_decayed");
            Proof->SetNumberField(Name+TEXT("_opaque_pixels"),Opaque);Proof->SetNumberField(Name+TEXT("_matched_pixels"),Matched);Proof->SetNumberField(Name+TEXT("_source_texels"),SourceOpaque);Proof->SetBoolField(Name+TEXT("_passed"),Passed);
            return Passed;
        }
        bool CompareHUD(const TArray<FColor>& Pixels,bool bFlashed) const
        {
            const FIntPoint Min=At(5,155),Max=At(55,198);int32 Count=0,Matched=0;
            for (int32 Y=Min.Y;Y<Max.Y;++Y)
            { for (int32 X=Min.X;X<Max.X;++X)
                {
                    const auto A=Before[Y*Width+X],B=Pixels[Y*Width+X];++Count;
                    if (!bFlashed) { Matched+=A.R==B.R&&A.G==B.G&&A.B==B.B; }
                    else
                    {
                        const int32 Low=FMath::Min3(int32(A.R),int32(A.G),int32(A.B));
                        Matched+=(Low>220)||(int32(B.R)+2>=A.R&&int32(B.G)+2>=A.G&&int32(B.B)+2>=A.B
                            &&int32(B.R)+B.G+B.B>int32(A.R)+A.G+A.B+25);
                    }
                } }
            UE_LOG(LogTemp,Display,TEXT("ColorFlash static original HUD: %d/%d pixels %s"),Matched,Count,bFlashed?TEXT("brightened"):TEXT("restored"));
            const bool Passed=Count>=1000&&(bFlashed?Matched>=Count*0.98:Matched==Count);const FString Name=bFlashed?TEXT("hud_flash"):TEXT("hud_decayed");
            Proof->SetNumberField(Name+TEXT("_pixels"),Count);Proof->SetNumberField(Name+TEXT("_matched_pixels"),Matched);Proof->SetBoolField(Name+TEXT("_passed"),Passed);return Passed;
        }
        bool CompareWorld(const TArray<FColor>& Pixels) const
        {
            const FIntPoint Min=At(6,12),Max=At(200,145);double A=0,B=0;int32 Count=0;
            for (int32 Y=Min.Y;Y<Max.Y;++Y)
            { for (int32 X=Min.X;X<Max.X;++X)
                { const auto C=Before[Y*Width+X],D=Pixels[Y*Width+X];A+=C.R+C.G+C.B;B+=D.R+D.G+D.B;++Count; } }
            if (!Count) { return false; }A/=3*Count;B/=3*Count;
            UE_LOG(LogTemp,Display,TEXT("ColorFlash actual L41 world mean: %.2f -> %.2f over%d pixels (camera moved through source plate)."),A,B,Count);
            Proof->SetNumberField(TEXT("world_before_mean"),A);Proof->SetNumberField(TEXT("world_flash_mean"),B);Proof->SetNumberField(TEXT("world_pixels"),Count);Proof->SetBoolField(TEXT("world_flash_passed"),B>A+25);
            return B>A+25;
        }
        bool Tick()
        {
            auto* Current=World();auto* PC=Current?Current->GetFirstPlayerController():nullptr;
            auto* Player=PC?Cast<ANativeWadPlayer>(PC->GetPawn()):nullptr;
            if (FPlatformTime::Seconds()-Started>120) { return Finish(Player,TEXT("timed out")); }
            if (!Current||!Player||!PC||!PC->GetHUD<ANativeWadHUD>()||!PC->GetHUD<ANativeWadHUD>()->HasClassicHud()) { return true; }
            if (Held.Contains(EKeys::Tab)) { Release(*Player,EKeys::Tab); }
            if (!Current->URL.HasOption(TEXT("WadColorFlashFixture")))
            {
                if (!bFixtureQueued)
                {
                    bFixtureQueued=true;
                    UGameplayStatics::OpenLevel(Player,FName(TEXT("/Game/Maps/L41")),true,
                        TEXT("WadColorFlashFixture=1?WadCreated=1?WadClass=4?WadLevel=1?WadHealth=30000?WadMaxHealth=30000")
                        TEXT("?WadMana=30000?WadMaxMana=30000?WadFood=0?WadWater=0?WadItems=201,417?WadReady=0?WadMouseHand=1?WadOwnedEffects=1"));
                }
                return true;
            }
            ANativeWadLevel* Level=nullptr;
            for (TActorIterator<ANativeWadLevel> It(Current);It;++It) { Level=*It;break; }
            if (!Level) { return true; }
            if (Other.IsValid()&&Other->GetWadColorFlash().IsActive()) { return Finish(Player,TEXT("an independent view inherited the source flash")); }
            const auto RGB=Player->GetWadColorFlash().GetOffsets();
            if (Phase==0)
            {
                if (++Frames<30) { return true; }
                TSharedPtr<FJsonObject> Script;
                bool bOriginalFlash=false;
                if (FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Level->DescribeWadScriptMissiles()),Script)&&Script)
                {
                    for (const auto& Entry:Script->GetArrayField(TEXT("activities")))
                    {
                        const auto A=Entry->AsObject();if (!A||A->GetIntegerField(TEXT("id"))!=211) { continue; }
                        for (const auto& Value:A->GetArrayField(TEXT("commands")))
                        {
                            const auto C=Value->AsObject();
                            bOriginalFlash|=C&&C->GetIntegerField(TEXT("offset"))==36&&C->GetIntegerField(TEXT("target"))==52
                                &&C->GetStringField(TEXT("command")).Contains(TEXT("Operation=ColorFlash"));
                        }
                    }
                }
                if (!bOriginalFlash) { return Finish(Player,TEXT("saved L41 requires the bounded ColorFlash metadata refresh")); }
                if (Player->GetMouseHandItem()!=417||Player->GetReadyItem()!=201||Player->IsInventoryOpen()||RGB!=FIntVector::ZeroValue)
                { return Finish(Player,TEXT("controlled hand/ready/fresh-flash fixture is invalid")); }
                if (Player->IsMouseLook())
                {
                    if (!bCursorQueued) { Press(*Player,EKeys::Tab);bCursorQueued=true; }
                    return true;
                }
                if (!LoadWadSprite(TEXT("RING17/RING17.CPC"),RingSize,Ring)) { return Finish(Player,TEXT("original ring reference is unavailable")); }
                Player->GetCharacterMovement()->StopMovementImmediately();
                // The old(-200,2928) point intersects source Thing457: solid
                // CHAIR01 at(-196,2926), radius10. Stay in the clear corridor
                // between that chair and the raised plate's east edge X=-288.
                const FVector2D XY(-248,2928);
                if (Level->FindWadSector(XY+FVector2D(Level->GetActorLocation()))!=113) { return Finish(Player,TEXT("source plate approach is no longer sector113")); }
                Player->SetActorLocation(Level->GetActorLocation()+FVector(XY,Level->GetWalkingHeight(113)+Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+2),false,nullptr,ETeleportType::TeleportPhysics);
                PC->SetControlRotation(FRotator(0,180,0));
                PC->GetViewportSize(Width,Height);
                const double HudScale=FMath::Min(Width/320.0,Height/200.0);const int32 IntegerScale=FMath::RoundToInt(HudScale);
                if(IntegerScale<2||!FMath::IsNearlyEqual(HudScale,double(IntegerScale),1.e-9)||(IntegerScale&1))
                {return Finish(Player,TEXT("exact held-bitmap proof requires an even integer HUD scale: use640x400 or1280x800; fractional/odd scaling is valid rendering but has ambiguous nearest-sample boundaries"));}
                Proof->SetNumberField(TEXT("hud_scale"),HudScale);
                const FIntPoint Cursor=At(180,105);PC->SetMouseLocation(Cursor.X,Cursor.Y);
                FActorSpawnParameters Spawn;Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
                Other=Current->SpawnActor<ANativeWadPlayer>(FVector(-10000,-10000,5000),FRotator::ZeroRotator,Spawn);
                if (!Other.IsValid()) { return Finish(Player,TEXT("independent viewer fixture could not spawn")); }
                Other->SetActorEnableCollision(false);
                UE_LOG(LogTemp,Display,TEXT("Starting CONTROLLED ColorFlash fixture: only location/ready201/held417 are provisioned; actual W movement enters source L41 sector350. Pausing is used only to capture comparable frames; no NPC is individually frozen."));
                Frames=0;Phase=1;return true;
            }
            if (Phase==1)
            {
                if (++Frames<30) { return true; }
                if(!PC->GetMousePosition(CursorPosition.X,CursorPosition.Y)
                    ||!FMath::IsNearlyEqual(CursorPosition.X,double(FMath::RoundToInt(CursorPosition.X)),1.e-9)
                    ||!FMath::IsNearlyEqual(CursorPosition.Y,double(FMath::RoundToInt(CursorPosition.Y)),1.e-9))
                {return Finish(Player,TEXT("actual held-bitmap cursor position is unavailable or not pixel-aligned"));}
                UE_LOG(LogTemp,Display,TEXT("ColorFlash exact held-bitmap contract: viewport %dx%d, actual cursor %.1f,%.1f, even integer scale %.1f."),Width,Height,CursorPosition.X,CursorPosition.Y,FMath::Min(Width/320.0,Height/200.0));
                Pause(*Current,true);Phase=2;return true;
            }
            if (Phase==2)
            {
                const int32 R=Screenshot(TEXT("source-before"));if (!R) { return true; }
                if (R<0||!Read(TEXT("source-before"),Before,Width,Height)||!CursorProof(Before,false))
                { return Finish(Player,TEXT("original held ring is not visibly rendered before the source effect")); }
                Pause(*Current,false);WalkStarted=Current->GetTimeSeconds();Press(*Player,EKeys::W);Phase=3;return true;
            }
            if (Phase==3)
            {
                if (RGB.X>0)
                {
                    Release(*Player,EKeys::W);Player->GetCharacterMovement()->StopMovementImmediately();
                    if(Level->FindWadSector(FVector2D(Player->GetActorLocation()))!=350)
                    {return Finish(Player,TEXT("source flash occurred without actual entry into plate sector350"));}
                    if (RGB.X!=RGB.Y||RGB.X!=RGB.Z||RGB.X>50||RGB.X<30) { return Finish(Player,TEXT("normal plate did not produce the authored white50 flash in time")); }
                    Proof->SetBoolField(TEXT("source_entry_observed"),true);
                    Peak=RGB.X;PeakTick=uint32(FMath::FloorToDouble(Current->GetTimeSeconds()*70+1.e-7));
                    Pause(*Current,true);Phase=4;return true;
                }
                if (Current->GetTimeSeconds()-WalkStarted>3) { return Finish(Player,TEXT("normal W movement did not trigger original sector350/activity211")); }
                return true;
            }
            if (Phase==4)
            {
                const int32 R=Screenshot(TEXT("source-flash"));if (!R) { return true; }
                TArray<FColor> Pixels;int32 X=0,Y=0;
                if (R<0||!Read(TEXT("source-flash"),Pixels,X,Y)||X!=Width||Y!=Height
                    ||!CursorProof(Pixels,true)||!CompareHUD(Pixels,true)||!CompareWorld(Pixels))
                { return Finish(Player,TEXT("actual final owner viewport did not brighten world, original HUD and held cursor")); }
                Pause(*Current,false);Phase=5;return true;
            }
            if (Phase==5)
            {
                const uint32 Now=uint32(FMath::FloorToDouble(Current->GetTimeSeconds()*70+1.e-7));
                const int32 Expected=FMath::Max(0,Peak-int32(uint16(Now-PeakTick)));
                if (FMath::Abs(RGB.X-Expected)>1||RGB.X!=RGB.Y||RGB.X!=RGB.Z)
                { return Finish(Player,TEXT("live flash decay does not follow the source70Hz clock")); }
                if (RGB.X>0) { return true; }
                UE_LOG(LogTemp,Display,TEXT("ColorFlash live source timing: initial%d, elapsed%u ticks, all channels returned0."),Peak,Now-PeakTick);
                Proof->SetBoolField(TEXT("source_decay_observed"),true);
                Pause(*Current,true);Phase=6;return true;
            }
            if (Phase==6)
            {
                const int32 R=Screenshot(TEXT("source-decayed"));if (!R) { return true; }
                TArray<FColor> Pixels;int32 X=0,Y=0;
                if (R<0||!Read(TEXT("source-decayed"),Pixels,X,Y)||X!=Width||Y!=Height||!CursorProof(Pixels,false)||!CompareHUD(Pixels,false))
                { return Finish(Player,TEXT("source art/cursor failed to return exactly after the transient flash")); }
                Pause(*Current,false);WalkStarted=Current->GetTimeSeconds();Press(*Player,EKeys::S);Phase=7;return true;
            }
            if (Phase==7)
            {
                // Source plate X[-352,-288], Y[2848,3008], floor20; room113
                // floor0. X>-260 fully clears the plate and avoids the solid
                // chair at-196 that made the old X>-210 threshold unreachable.
                if (Player->GetActorLocation().X-Level->GetActorLocation().X>-260
                    &&Level->FindWadSector(FVector2D(Player->GetActorLocation()))==113)
                {
                    Release(*Player,EKeys::S);Player->GetCharacterMovement()->StopMovementImmediately();
                    UE_LOG(LogTemp,Display,TEXT("ColorFlash normal S left source plate into113 at%s; source once flag will be tested by real W reentry."),
                        *(Player->GetActorLocation()-Level->GetActorLocation()).ToString());
                    Frames=0;Phase=8;return true;
                }
                if (Current->GetTimeSeconds()-WalkStarted>3) { return Finish(Player,TEXT("normal backward movement failed to leave the plate")); }
                return true;
            }
            if (Phase==8)
            {
                if (++Frames<3) { return true; }
                WalkStarted=Current->GetTimeSeconds();Press(*Player,EKeys::W);Phase=9;return true;
            }
            if (Phase==9)
            {
                if (RGB!=FIntVector::ZeroValue) { return Finish(Player,TEXT("source once flag allowed a second flash")); }
                if (Player->GetActorLocation().X-Level->GetActorLocation().X<-305
                    &&Level->FindWadSector(FVector2D(Player->GetActorLocation()))==350)
                {
                    Release(*Player,EKeys::W);Player->GetCharacterMovement()->StopMovementImmediately();
                    UE_LOG(LogTemp,Display,TEXT("ColorFlash normal W reentered source plate350 at%s without a second flash."),
                        *(Player->GetActorLocation()-Level->GetActorLocation()).ToString());
                    Frames=0;Phase=10;return true;
                }
                if (Current->GetTimeSeconds()-WalkStarted>3) { return Finish(Player,TEXT("normal return movement failed to reenter the plate")); }
                return true;
            }
            if (Phase==10)
            {
                if (++Frames<3) { return true; }
                if (RGB!=FIntVector::ZeroValue||Player->GetReadyItem()!=201||Player->GetMouseHandItem()!=417||!Other.IsValid()||Other->GetWadColorFlash().IsActive())
                { return Finish(Player,TEXT("once flag, inventory ownership or independent-view state diverged")); }
                Proof->SetBoolField(TEXT("source_once_observed"),true);Proof->SetBoolField(TEXT("independent_view_preserved"),true);
                return Finish(Player);
            }
            return true;
        }
    };
}

bool StartNativeWadColorFlashReview(UWorld* World,const FString& OutputPath)
{
    if (!World||FParse::Param(FCommandLine::Get(),TEXT("nullrhi"))) { return false; }
    const auto* Context=GEngine?GEngine->GetWorldContextFromWorld(World):nullptr;if (!Context) { return false; }
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(OutputPath),true);
    const auto Review=MakeShared<AAOriginalColorFlashReview::FReview>();Review->WorldHandle=Context->ContextHandle;Review->Output=OutputPath;
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Review](float){return Review->Tick();}));return true;
}
