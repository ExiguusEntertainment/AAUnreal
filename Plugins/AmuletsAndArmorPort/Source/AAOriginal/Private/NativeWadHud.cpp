#include "NativeWadPlayer.h"
#include "NativeWadCoop.h"
#include "NativeWadInterface.h"
#include "NativeWadCom.h"
#include "NativeWadFormField.h"

#include "Engine/Canvas.h"
#include "Misc/ScopeExit.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Components/InputComponent.h"
#include "GameFramework/PlayerController.h"
#include "Framework/Application/SlateApplication.h"
#include "InputCoreTypes.h"
#include "NativeWadCheckpoint.h"
#include "NativeWadEncounter.h"
#include "NativeWadHudData.h"
#include "NativeWadInventoryView.h"
#include "NativeWadNotes.h"
#include "NativeWadOptions.h"
#include "NativeWadControls.h"
#include "NativeWadLook.h"
#include "NativeWadPicking.h"
#include "NativeWadScenery.h"
#include "NativeWadLevel.h"
#include "NativeWadEffectIcons.h"
#include "NativeWadEquipmentView.h"
#include "NativeWadTextPalette.h"
#include "Materials/MaterialInterface.h"
#include "TextureResource.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    using NativeWadInventoryView::Ready;
    using NativeWadInventoryView::ArmorBoxes;
    using NativeWadInventoryView::JewelryBoxes;
    using NativeWadInventoryView::SlotBox;
    using NativeWadInventoryView::SlotsPerPage;
    using FInventoryView = NativeWadInventoryView::FView;
    using FInventoryCell = NativeWadInventoryView::FCell;

    constexpr int32 Width = 320;
    constexpr int32 Height = 200;
    constexpr uint8 White = 31;
    const FBox2D ViewOpening({4, 3}, {316, 151});
    const FBox2D Use({93, 186}, {131, 196});
    const FBox2D CastButton({240, 181}, {259, 196});
    const FBox2D InventoryButton({5, 155}, {21, 168});
    const FBox2D EquipmentButton({22, 155}, {38, 168});
    const FBox2D StatisticsButton({39, 155}, {55, 168});
    const FBox2D OptionsButton({5, 169}, {21, 182});
    const FBox2D ComButton({22, 169}, {38, 182});
    const FBox2D FinancesButton({39, 169}, {55, 182});
    const FBox2D AmmoButton({5, 183}, {21, 196});
    const FBox2D NotesButton({22, 183}, {38, 196});
    const FBox2D JournalButton({39, 183}, {55, 196});
    const FBox2D NotesField({214, 16}, {306, 136});
    const FBox2D NotesUp({308, 16}, {315, 25});
    const FBox2D NotesDown({308, 128}, {315, 137});
    const FBox2D Close({304, 4}, {315, 15});
    const FBox2D PreviousPage({267, 129}, {277, 137});
    const FBox2D NextPage({277, 129}, {287, 137});
    const FBox2D BagEquipmentButton({214, 140}, {315, 149});
    const FBox2D FinancesPanel({214, 18}, {315, 147});
    const FBox2D EscapeResume({14, 25}, {306, 35});
    const FBox2D EscapeAbort({14, 58}, {306, 68});
    const FBox2D EscapeCancel({14, 136}, {52, 146});
    const FBox2D EscapeConfirm({268, 136}, {306, 146});
    const TCHAR* const CoinButtons[][2] = {
        {TEXT("PGET1"), TEXT("PGET5")}, {TEXT("GGET1"), TEXT("GGET5")},
        {TEXT("SGET1"), TEXT("SGET5")}, {TEXT("CGET1"), TEXT("CGET5")},
    };
    constexpr int32 RuneCount = 9;

    FVector2D CoinButtonPosition(int32 Row, int32 Column)
    {
        return {215.0 + 12.0 * Column, 32.0 + 12.0 * Row};
    }

    FBox2D RuneButton(int32 Index)
    {
        const FVector2D Corner(265 + 17 * (Index % 3), 183 - 14 * (Index / 3));
        return {Corner, Corner + FVector2D(16, 13)};
    }

    FName RunePicture(int32 Index, NativeWadRules::ESpellSchool School, bool bPressed)
    {
        static const TArray<FName> Pictures = []
        {
            TArray<FName> Names;
            for (const TCHAR* Prefix : {TEXT("RUNBUT"), TEXT("RUDBUT")})
            {
                for (int32 Art = 0; Art < 2 * RuneCount; ++Art)
                {
                    Names.Emplace(*FString::Printf(TEXT("%s%02d"), Prefix, Art));
                }
            }
            return Names;
        }();
        using NativeWadRules::ESpellSchool;
        const int32 Offset = School == ESpellSchool::Cleric ? RuneCount : School == ESpellSchool::Arcane && Index >= 4 ? 5 : 0;
        return Pictures[Index + Offset + (bPressed ? 2 * RuneCount : 0)];
    }

    struct FJournalButton
    {
        const TCHAR* Picture;
        int32 X;
        int32 Pages;
    };
    constexpr FJournalButton JournalButtons[] = {
        {TEXT("RWND"), 214, -5}, {TEXT("LTARROW"), 224, -1}, {TEXT("RTARROW"), 296, 1}, {TEXT("FFWD"), 306, 5}
    };

    struct FHudLayout
    {
        FHudLayout(double ViewWidth, double ViewHeight)
            : Scale(FMath::Min(ViewWidth / Width, ViewHeight / Height))
            , Origin((ViewWidth - Width * Scale) * 0.5, (ViewHeight - Height * Scale) * 0.5)
        {
        }

        FVector2D At(FVector2D Point) const { return Origin + Point * Scale; }

        double Scale;
        FVector2D Origin;
    };

    FHudLayout InputLayout(const APlayerController* Controller)
    {
        int32 X = 0;
        int32 Y = 0;
        if (Controller)
        {
            Controller->GetViewportSize(X, Y);
        }
        return FHudLayout(X, Y);
    }

    struct FHudCanvas
    {
        UCanvas& Canvas;
        const UNativeWadHudData& Data;
        FHudLayout Layout;
        TArray<FColor> TextPalette;
        ANativeWadHUD& HUD;

        FLinearColor Color(uint8 Index) const
        {
            return FLinearColor::FromSRGBColor(Data.Palette[Index]);
        }

        void Rect(FBox2D Box, FLinearColor Ink) const
        {
            FCanvasTileItem Tile(Layout.At(Box.Min), Box.GetSize() * Layout.Scale, Ink);
            Tile.BlendMode = SE_BLEND_Translucent;
            Canvas.DrawItem(Tile);
        }

        void Line(FVector2D From, FVector2D To, FLinearColor Ink) const
        {
            FCanvasLineItem Item(Layout.At(From), Layout.At(To));
            Item.SetColor(Ink);
            Item.LineThickness = Layout.Scale;
            Canvas.DrawItem(Item);
        }

        void Texture(const UTexture2D& Image, FBox2D Box, FVector2D UV = {0, 0}, FVector2D UVEnd = {1, 1}) const
        {
            if (const FTexture* Resource = Image.GetResource())
            {
                FCanvasTileItem Tile(Layout.At(Box.Min), Resource, Box.GetSize() * Layout.Scale, UV, UVEnd, FLinearColor::White);
                Tile.BlendMode = SE_BLEND_Translucent;
                Canvas.DrawItem(Tile);
            }
        }

        const UTexture2D* FindPicture(FName Name) const
        {
            if (const UTexture2D* Image = Data.Pictures.FindRef(Name)) { return Image; }
            return NativeWadInterface::BannerPicture(Name);
        }

        void Picture(FName Name, FVector2D At) const
        {
            if (const UTexture2D* Image = FindPicture(Name))
            {
                Texture(*Image, {At, At + FVector2D(Image->GetSizeX(), Image->GetSizeY())});
            }
        }

        int32 Button(FName Name, FVector2D At, bool bOnPress = false) const
        {
            const UTexture2D* Image = FindPicture(Name);
            if (!Image) { return 0; }
            const FVector2D Size(Image->GetSizeX(), Image->GetSizeY());
            const bool Down = HUD.DrawButtonDown(Name, At, Size, bOnPress);
            if (Down) { Rect({At, At + Size}, FLinearColor::Black); At += FVector2D(1,1); }
            Picture(Name, At);
            if (Down) { Rect({At, At + Size}, FLinearColor(0,0,0,0.35f)); }
            return Down ? 1 : 0;
        }

        // MAINBACK has the menu, use and cast controls baked into the bitmap.
        void BackgroundButton(FBox2D Box, bool bSelected = false) const
        {
            const auto* Image = Data.Pictures.FindRef(TEXT("MAINBACK")).Get();
            if (!Image || (!HUD.DrawButtonDown(TEXT("MAINBACK"), Box.Min, Box.GetSize(), true) && !bSelected)) { return; }
            Rect(Box, FLinearColor::Black);
            const FVector2D Offset(1,1);
            Texture(*Image, {Box.Min + Offset, Box.Max + Offset}, Box.Min / FVector2D(Width, Height), Box.Max / FVector2D(Width, Height));
            Rect({Box.Min + Offset, Box.Max + Offset}, FLinearColor(0,0,0,0.35f));
        }

        void Frame() const
        {
            const UTexture2D* Background = Data.Pictures.FindRef(TEXT("MAINBACK"));
            if (!Background)
            {
                return;
            }
            // Draw around the original view opening so the native camera remains visible through it.
            for (const FBox2D& Border : {
                FBox2D({0, 0}, {Width, ViewOpening.Min.Y}), FBox2D({0, ViewOpening.Max.Y}, {Width, Height}),
                FBox2D({0, ViewOpening.Min.Y}, {ViewOpening.Min.X, ViewOpening.Max.Y}),
                FBox2D({ViewOpening.Max.X, ViewOpening.Min.Y}, {Width, ViewOpening.Max.Y})})
            {
                Texture(*Background, Border, Border.Min / FVector2D(Width, Height), Border.Max / FVector2D(Width, Height));
            }
        }

        void Text(const FString& Value, int32 X, int32 Y, int32 AvailableWidth, int32 Rows = 1, bool bCenter = false) const
        {
            DrawWadBitmapText(Canvas, Data.Tiny, TextPalette, Value, Layout.At({double(X), double(Y)}),
                Layout.Scale, AvailableWidth, Rows, 0, bCenter, White);
        }

        void NormalText(const FString& Value,int32 X,int32 Y,int32 AvailableWidth,int32 Rows=1,bool bCenter=false) const
        {
            DrawWadBitmapText(Canvas,Data.Normal.Atlas?Data.Normal:Data.Medium,TextPalette,Value,Layout.At({double(X),double(Y)}),
                Layout.Scale,AvailableWidth,Rows,0,bCenter,White);
        }

        void Item(int32 Type, FBox2D Box) const
        {
            if (const UTexture2D* Image = Data.Items.FindRef(Type))
            {
                const FIntPoint Bitmap = Data.GetItemBitmapSize(Type);
                const FVector2D NaturalSize(Bitmap);
                const FVector2D Room = Box.GetSize() - FVector2D(2, 2);
                const double Fit = FMath::Min3(1.0, Room.X / NaturalSize.X, Room.Y / NaturalSize.Y);
                const FVector2D Size = NaturalSize * Fit;
                const FVector2D Start = Box.GetCenter() - Size * 0.5;
                Texture(*Image, {Start, Start + Size});
                NativeWadItemGlow::Draw(Canvas, Type, Bitmap, Layout.At(Start), Layout.Scale * Fit, TextPalette);
            }
            else if (Type > 0)
            {
                Text(TEXT("?"), int32(Box.Min.X), int32(Box.GetCenter().Y) - 3, int32(Box.GetSize().X), 1, true);
            }
        }

        void Gauges(const ANativeWadPlayer& Player, double Time) const
        {
            const double Fractions[] = {
                double(Player.GetHealth()) / Player.GetMaxHealth(),
                double(Player.GetMana()) / Player.GetMaxMana(),
                double(Player.GetFood()) / NativeWadRules::MaxFood,
                double(Player.GetWater()) / NativeWadRules::MaxFood
            };
            const int32 Frame = FMath::FloorToInt(Time * (70.0 / 9.0)) % 8;
            Picture(FName(*FString::Printf(TEXT("POTION%d"), Frame)), {61, 155});
            for (int32 Index = 0; Index < UE_ARRAY_COUNT(Fractions); ++Index)
            {
                const double Depth = FMath::FloorToDouble((1.0 - FMath::Clamp(Fractions[Index], 0.0, 1.0)) * 35.0);
                const double X = 65.0 + Index * 7.0;
                Rect({{X, 157}, {X + 2, 158 + Depth}}, Color(77));
                Rect({{X - 1, 157}, {X + 3, 158}}, Color(77));
                if (Depth > 32.0)
                {
                    Rect({{X - 1, 189}, {X + 3, 190 + (Depth - 32)}}, Color(77));
                }
            }

            // Private source palette225: rune accepted/refused feedback stays
            // confined to the mana panel, without changing other players/art.
            Rect({{177, 156}, {258, 179}}, FLinearColor::FromSRGBColor(Player.GetWadManaBackColor()));
            const double Mana = FMath::Clamp(Fractions[1], 0.0, 1.0);
            for (int32 Trail = 3; Trail >= 0; --Trail)
            {
                const auto Wave = [&](int32 X)
                {
                    return FVector2D(177 + X, 167 + FMath::RoundToInt(FMath::Sin(X * 0.29 - Time * 10.0 + Trail * 0.22) * Mana * 9));
                };
                const FLinearColor Ink = Color(Trail == 0 && Mana > 0.9 ? 32 : 38 + Trail);
                for (int32 X = 0; X < 80; X += 5)
                {
                    Line(Wave(X), Wave(X + 5), Ink);
                }
            }
        }
    };
}

ANativeWadHUD::ANativeWadHUD()
{
    PrimaryActorTick.bTickEvenWhenPaused=true;
    static ConstructorHelpers::FObjectFinderOptional<UNativeWadHudData> Art(UNativeWadHudData::ObjectPath);
    ClassicData = Art.Get();
}

void ANativeWadHUD::BeginPlay()
{
    Super::BeginPlay();
    if (!ClassicData)
    {
        // The editor can have loaded this class before regenerating the original art.
        ClassicData = LoadObject<UNativeWadHudData>(nullptr, UNativeWadHudData::ObjectPath);
    }
    if (ClassicData && GetOwningPlayerController())
    {
        EnableInput(GetOwningPlayerController());
        RefreshControlBindings();
    }
}

void ANativeWadHUD::RefreshControlBindings()
{
    if (!InputComponent) { return; }
    InputComponent->KeyBindings.Reset();
    const auto Bind=[this](FName Action,void(ANativeWadHUD::*Method)())
    {
        const FKey Key=NativeWadOptions::GetGameplayKey(Action);
        if (Key.IsValid()) { InputComponent->BindKey(FInputChord(Key,EModifierKey::Alt),IE_Pressed,this,Method); }
    };
    Bind(TEXT("CommunicationsAlt"),&ANativeWadHUD::ToggleCom);
    Bind(TEXT("NotesAlt"),&ANativeWadHUD::ToggleNotes);
    Bind(TEXT("JournalAlt"),&ANativeWadHUD::ToggleJournal);
    Bind(TEXT("OptionsAlt"),&ANativeWadHUD::ToggleOptions);
    Bind(TEXT("EquipmentAlt"),&ANativeWadHUD::ToggleEquipment);
    Bind(TEXT("StatisticsAlt"),&ANativeWadHUD::ToggleStatistics);
    Bind(TEXT("AmmoAlt"),&ANativeWadHUD::ToggleAmmo);
    InputComponent->BindKey(EKeys::F1,IE_Pressed,this,&ANativeWadHUD::ToggleControls);
}

void ANativeWadHUD::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if(EscapePage==EEscapePage::Controls&&!PendingControlAction.IsNone())
    {
        ++ControlCapturePolls;
        auto* Controller=GetOwningPlayerController();TArray<FKey> All;EKeys::GetAllKeys(All);TSet<FKey> Down;
        if(Controller){for(const FKey& Key:All){if(Controller->IsInputKeyDown(Key)){Down.Add(Key);}}}
        if(!bCaptureControlSnapshot)
        {
            for(const FKey& Key:Down)
            {
                if(ControlKeysDown.Contains(Key)||Key.IsMouseButton()||Key==EKeys::AnyKey){continue;}
                if(Key==EKeys::Escape){PendingControlAction=NAME_None;break;}
                UE_LOG(LogTemp,Display,TEXT("WAD control capture polls %d, action %s, rising key %s, paused %d."),ControlCapturePolls,*PendingControlAction.ToString(),*Key.ToString(),GetWorld()->IsPaused());
                if(NativeWadOptions::RebindGameplayKey(PendingControlAction,Key))
                {PendingControlAction=NAME_None;if(auto* Player=Cast<ANativeWadPlayer>(GetOwningPawn())){Player->RefreshWadKeyBindings();}break;}
            }
        }
        bCaptureControlSnapshot=false;ControlKeysDown=MoveTemp(Down);
    }
    SyncNotesInput();
    // The text-entry widget receives captured Slate movement directly. The
    // other banners and Town forms use the controller's viewport coordinates.
    if (TextScrollbars.Dragging() && !NotesInputWidget)
    {
        auto* PC = GetOwningPlayerController();
        if (!PC || !PC->IsInputKeyDown(EKeys::LeftMouseButton)) { TextScrollbars.Cancel(); }
        else
        {
            FVector2D Cursor;
            if (PC->GetMousePosition(Cursor.X, Cursor.Y)) { DragPointer(Cursor); }
        }
    }
    if (DraggedOptionSlider != INDEX_NONE)
    {
        auto* Controller = GetOwningPlayerController();
        if (!IsOptionsOpen() || !Controller || !Controller->IsInputKeyDown(EKeys::LeftMouseButton))
        { DraggedOptionSlider = INDEX_NONE; }
        else
        {
            FVector2D Cursor;
            if (Controller->GetMousePosition(Cursor.X, Cursor.Y)) { UpdateOptionsSlider(Cursor); }
        }
    }
}

void ANativeWadHUD::EndPlay(const EEndPlayReason::Type Reason)
{
    ReleaseNotesInput(false);
    if (auto* Controller = GetOwningPlayerController()) { Controller->CurrentMouseCursor = EMouseCursor::Default; }
    Super::EndPlay(Reason);
}

bool ANativeWadHUD::IsNotesOpen() const
{
    const auto* Player = Cast<ANativeWadPlayer>(GetOwningPawn());
    return Player && Player->IsInventoryOpen() && Form == EForm::Notes && AllowsBannerInput();
}

bool ANativeWadHUD::IsOptionsOpen() const
{
    const auto* Player = Cast<ANativeWadPlayer>(GetOwningPawn());
    return Player && Player->IsInventoryOpen() && Form == EForm::Options;
}

bool ANativeWadHUD::IsControlsOpen() const
{
    const auto* Player = Cast<ANativeWadPlayer>(GetOwningPawn());
    return Player && Player->IsInventoryOpen() && Form == EForm::Controls;
}

bool ANativeWadHUD::IsLookOpen() const
{
    const auto* Player = Cast<ANativeWadPlayer>(GetOwningPawn());
    return Player && Player->IsInventoryOpen() && Form == EForm::Look;
}

bool ANativeWadHUD::DrawButtonDown(FName Picture, FVector2D At, FVector2D Size, bool bOnPress)
{
    DrawnButtons.Add(FDrawnButton{Picture, FBox2D(At, At + Size), bOnPress});
    return PressedButton.IsSet() && PressedButton->Picture == Picture && PressedButton->Bounds.Min == At;
}

void ANativeWadHUD::DrawTextScrollbar(FIntPoint At, int32 TrackHeight, int32 Total, int32 Rows, int32 First,
    TFunction<void(int32)> SetFirst)
{
    if (!Canvas || !ClassicData || ClassicData->Palette.Num() != 256 || TrackHeight < 6 || Rows < 1) { return; }
    const FWadTextScrollbar Bar{At, TrackHeight, Total, Rows, FMath::Clamp(First, 0, FMath::Max(0, Total - Rows))};
    TextScrollbars.Add(Bar, MoveTemp(SetFirst));
    const FHudLayout Layout(Canvas->ClipX, Canvas->ClipY);
    const auto Fill = [&](int32 X, int32 Y, int32 W, int32 H, uint8 Ink)
    {
        FCanvasTileItem Tile(Layout.At(FVector2D(X,Y)), FVector2D(W,H) * Layout.Scale,
            FLinearColor::FromSRGBColor(ClassicData->Palette[Ink]));
        Canvas->DrawItem(Tile);
    };
    const int32 X = At.X + 1, Y = Bar.ThumbTop(), H = Bar.ThumbHeight();
    Fill(X, Y, 5, H, 66);
    Fill(X + 1, Y + 1, 3, H - 2, 68);
    Fill(X, Y, 5, 1, 70);
    Fill(X, Y, 1, H, 70);
}

void ANativeWadHUD::DragPointer(const FVector2D& Position)
{
    const FHudLayout Layout = InputLayout(GetOwningPlayerController());
    if (Layout.Scale > 0) { TextScrollbars.Drag((Position.Y - Layout.Origin.Y) / Layout.Scale); }
}

void ANativeWadHUD::PressPointer(const FVector2D& Position)
{
    PressedButton.Reset();
    CancelPointerDrag();
    const FHudLayout Layout = InputLayout(GetOwningPlayerController());
    if (Layout.Scale <= 0) { return; }
    const FVector2D Point = (Position - Layout.Origin) / Layout.Scale;
    if (!bPointerLookHeld && TextScrollbars.Press(Point)) { return; }
    // Later controls are in front (confirmation prompts, character dialogs).
    for (int32 I = DrawnButtons.Num() - 1; I >= 0; --I)
    {
        if (!DrawnButtons[I].Bounds.IsInside(Point)) { continue; }
        PressedButton = DrawnButtons[I];
        NativeWadInterface::PlayButton(*GetWorld());
        if (PressedButton->bOnPress) { ClickHUD(Position); }
        return;
    }
    ClickHUD(Position);
}

void ANativeWadHUD::ReleasePointer(const FVector2D& Position)
{
    if (TextScrollbars.Dragging() && Position != FVector2D(-1,-1)) { DragPointer(Position); }
    CancelPointerDrag();
    if (!PressedButton.IsSet()) { return; }
    const FDrawnButton Released = *PressedButton;
    PressedButton.Reset();
    const auto Layout = InputLayout(GetOwningPlayerController());
    if (Released.bOnPress || Layout.Scale <= 0) { return; }
    const FVector2D Point = (Position - Layout.Origin) / Layout.Scale;
    for (int32 I = DrawnButtons.Num() - 1; I >= 0; --I)
    {
        const auto& Current = DrawnButtons[I];
        if (!Current.Bounds.IsInside(Point)) { continue; }
        if (Current.Picture == Released.Picture && Current.Bounds.Min == Released.Bounds.Min) { ClickHUD(Position); }
        break;
    }
}

void ANativeWadHUD::BeginPointerLook()
{
    auto* Player=Cast<ANativeWadPlayer>(GetOwningPawn());
    bPointerLookHeld=AllowsBannerInput()&&Player&&!Player->IsDefeated()&&!Player->IsMouseLook()&&EscapePage==EEscapePage::Closed;
    bPointerLookUsed=false;
}
void ANativeWadHUD::EndPointerLook(const FVector2D& Point)
{
    const bool bExamine=bPointerLookHeld&&!bPointerLookUsed;
    bPointerLookHeld=false;bPointerLookUsed=false;
    if(bExamine){ExamineAt(Point);}
}

int32 ANativeWadHUD::InspectSlot(ANativeWadPlayer& OwnerPlayer, FVector2D Point) const
{
    int32 ItemSlot = Ready.IsInside(Point) ? OwnerPlayer.GetReadySlot() : INDEX_NONE;
    if (OwnerPlayer.IsInventoryOpen() && Form == EForm::Inventory && NativeWadInventoryView::InBag(Point))
    {
        const int32 Page = OwnerPlayer.GetBagPage();
        ItemSlot=OwnerPlayer.BagItemAt(Page,Point);
    }
    else if (OwnerPlayer.IsInventoryOpen() && Form == EForm::Equipment)
    {
        for (int32 Location = 0; Location < UE_ARRAY_COUNT(ArmorBoxes); ++Location)
        { if (ArmorBoxes[Location].IsInside(Point)) { ItemSlot = OwnerPlayer.WornSlots[Location]; break; } }
        for (int32 Location = 0; Location < UE_ARRAY_COUNT(JewelryBoxes); ++Location)
        { if (JewelryBoxes[Location].IsInside(Point)) { ItemSlot = OwnerPlayer.GetJewelryInventorySlot(Location); break; } }
    }
    return ItemSlot;
}

void ANativeWadHUD::DrawPointer()
{
    auto* Player = Cast<ANativeWadPlayer>(GetOwningPawn());
    auto* PC = GetOwningPlayerController();
    if (!Canvas || !ClassicData || !Player || !PC) { return; }
    const FHudLayout Layout(Canvas->ClipX, Canvas->ClipY);
    FVector2D Cursor;
    if (bPointerLookHeld && Layout.Scale > 0 && PC->GetMousePosition(Cursor.X, Cursor.Y))
    {
        const FVector2D Point = (Cursor - Layout.Origin) / Layout.Scale;
        bool bValid = InspectSlot(*Player, Point) != INDEX_NONE || InspectStock(Point) > 0;
        const FBox2D View(ViewOpening.Min, {Player->IsInventoryOpen() ? 205.0 : ViewOpening.Max.X, ViewOpening.Max.Y});
        if (!bValid && !Player->IsInWadTown() && View.IsInside(Point))
        {
            bValid = NativeWadPicking::FindAt(*Player, Cursor, Layout.Scale) != nullptr;
        }
        if (const auto* Eye = NativeWadInterface::Eye(bValid); Eye && Eye->GetResource())
        {
            PC->CurrentMouseCursor = EMouseCursor::None;
            FCanvasTileItem Tile(Cursor - FVector2D(6,3) * Layout.Scale, Eye->GetResource(),
                FVector2D(Eye->GetSizeX(), Eye->GetSizeY()) * Layout.Scale, FLinearColor::White);
            Tile.BlendMode = SE_BLEND_Translucent;
            Canvas->DrawItem(Tile);
            return;
        }
    }
    if (Player->GetMouseHandItem())
    {
        NativeWadInventoryView::DrawMouseHand(*Canvas, *Player, *PC, *ClassicData, Layout.Origin, Layout.Scale,
            NativeWadTextPalette::ForView(*this,ClassicData->Palette,GetWorld()->GetTimeSeconds()));
    }
    else { PC->CurrentMouseCursor = EMouseCursor::Default; }
}

bool ANativeWadHUD::ExamineAt(const FVector2D& ViewportPoint)
{
    auto* Player = Cast<ANativeWadPlayer>(GetOwningPawn());
    auto* Controller = GetOwningPlayerController();
    const auto Layout = InputLayout(Controller);
    if (!Player || !Controller || !ClassicData || Player->IsMouseLook() || Layout.Scale <= 0.0) { return false; }
    const FVector2D Point = (ViewportPoint - Layout.Origin) / Layout.Scale;
    const int32 ItemSlot = InspectSlot(*Player, Point);
    if (Player->GetCarriedItems().IsValidIndex(ItemSlot))
    {
        Player->ShowInteractionMessage(Player->GetInventoryItemDescription(Player->GetCarriedItems()[ItemSlot]));
        return true;
    }
    if (Player->IsInWadTown())
    {
        const int32 Type = InspectStock(Point);
        if (Type <= 0) { return false; }
        Player->ShowInteractionMessage(Player->GetInventoryItemDescription(Type, true));
        return true;
    }
    const FBox2D VisibleView(ViewOpening.Min, {Player->IsInventoryOpen() ? 205.0 : ViewOpening.Max.X, ViewOpening.Max.Y});
    if (!VisibleView.IsInside(Point)) { return false; }
    AActor* Found=NativeWadPicking::FindAt(*Player,ViewportPoint,Layout.Scale);
    const auto* Scenery=Cast<ANativeWadScenery>(Found);
    const auto* Item=Scenery?Scenery->GetPickup():Cast<ANativeWadPickup>(Found);
    if(Item&&Item->IsAvailable())
    {
        Player->ShowInteractionMessage(Player->GetInventoryItemDescription(Item->GetItemType()));
        return true;
    }
    const auto* Creature=Cast<ANativeWadGuardian>(Found);
    if (!Creature || Creature->IsHidden())
    {
        Player->ShowInteractionMessage(TEXT("I don't see anything special there."));
        return false;
    }
    LookSourceType = Creature->GetLookSourceType();
    const auto* Description = ClassicData->CreatureDescriptions.Find(LookSourceType);
    LookName = Description ? Description->Name : TEXT("Unknown Creature");
    LookDescription = Description ? Description->Description : TEXT("No other information available.");
    LookPortrait = Creature->GetPortraitMaterial();
    LookPortraitSize = Creature->GetPortraitSize();
    LookScroll = 0;
    if (!IsLookOpen()) { ToggleForm(EForm::Look); }
    return true;
}

void ANativeWadHUD::ShowJournalPage(int32 PageId)
{
    auto* Player = Cast<ANativeWadPlayer>(GetOwningPawn());
    auto* Instance = GetGameInstance();
    auto* Travel = Instance ? Instance->GetSubsystem<UNativeWadTravelState>() : nullptr;
    if (!Player || !Travel || !Travel->JournalPages.Contains(PageId)) { return; }
    if (!Player->IsInventoryOpen() || Form != EForm::Journal) { ToggleForm(EForm::Journal); }
    TArray<int32> Pages;
    Travel->JournalPages.GetKeys(Pages);
    Pages.Sort();
    JournalPage = Pages.IndexOfByKey(PageId);
    JournalImage = nullptr;
}

int32 ANativeWadHUD::GetJournalPageId() const
{
    const auto* Player = Cast<ANativeWadPlayer>(GetOwningPawn());
    auto* Instance = GetGameInstance();
    const auto* Travel = Instance ? Instance->GetSubsystem<UNativeWadTravelState>() : nullptr;
    if (!Player || !Player->IsInventoryOpen() || Form != EForm::Journal || !Travel) { return INDEX_NONE; }
    TArray<int32> Pages;
    Travel->JournalPages.GetKeys(Pages);
    Pages.Sort();
    return Pages.IsValidIndex(JournalPage) ? Pages[JournalPage] : INDEX_NONE;
}

int32 ANativeWadHUD::GetNotesCursor() const { return NotesEditor ? NotesEditor->GetCursor() : 0; }
int32 ANativeWadHUD::GetNotesScroll() const { return NotesEditor ? NotesEditor->GetScroll() : 0; }

void ANativeWadHUD::StoreNotes()
{
    if (NotesEditor && GetGameInstance())
    {
        if (auto* Travel = GetGameInstance()->GetSubsystem<UNativeWadTravelState>())
        {
            Travel->PlayerNotes = NotesEditor->GetText();
            if (auto* Hero=Cast<ANativeWadPlayer>(GetOwningPawn()); Hero && GetNetMode()==NM_Client)
            { Hero->SyncCoopNotes(Travel->PlayerNotes); }
        }
    }
}

void ANativeWadHUD::ReleaseNotesInput(bool bRestoreInput)
{
    CancelPointerDrag();
    StoreNotes();
    if (NotesInputWidget)
    {
        if (GetGameInstance())
        {
            if (auto* Viewport = GetGameInstance()->GetGameViewportClient())
            { Viewport->RemoveViewportWidgetContent(NotesInputWidget.ToSharedRef()); }
        }
        NotesInputWidget.Reset();
        if (bRestoreInput)
        {
            if (auto* Controller = GetOwningPlayerController())
            {
                Controller->FlushPressedKeys();
                const auto* Player = Cast<ANativeWadPlayer>(GetOwningPawn());
                if (Player && Player->IsMouseLook())
                {
                    FInputModeGameOnly Input;
                    Input.SetConsumeCaptureMouseDown(false);
                    Controller->SetInputMode(Input);
                }
                else
                {
                    FInputModeGameAndUI Input;
                    Input.SetHideCursorDuringCapture(false);
                    Input.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
                    Controller->SetInputMode(Input);
                }
            }
            if (FSlateApplication::IsInitialized()) { FSlateApplication::Get().SetAllUserFocusToGameViewport(); }
        }
    }
    NotesEditor.Reset();
}

void ANativeWadHUD::SyncNotesInput()
{
    if (!IsNotesOpen() && !IsComOpen())
    {
        if (NotesEditor || NotesInputWidget) { ReleaseNotesInput(true); }
        return;
    }
    if (IsNotesOpen() && !NotesEditor && ClassicData)
    {
        const auto* Travel = GetGameInstance()->GetSubsystem<UNativeWadTravelState>();
        NotesEditor = MakeShared<FNativeWadNotesEditor>(ClassicData->Tiny, Travel ? Travel->PlayerNotes : FString());
        StoreNotes();
    }
    if ((NotesEditor || IsComOpen()) && !NotesInputWidget && FSlateApplication::IsInitialized())
    {
        if (auto* Viewport = GetGameInstance()->GetGameViewportClient())
        {
            NotesInputWidget = MakeNativeWadNotesInput(*this);
            Viewport->AddViewportWidgetContent(NotesInputWidget.ToSharedRef(), 20);
            if (auto* Controller = GetOwningPlayerController())
            {
                Controller->FlushPressedKeys();
                FInputModeGameAndUI Input;
                Input.SetWidgetToFocus(NotesInputWidget);
                Input.SetHideCursorDuringCapture(false);
                Input.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
                Controller->SetInputMode(Input);
            }
            FSlateApplication::Get().SetKeyboardFocus(NotesInputWidget);
        }
    }
}

void ANativeWadHUD::HandleNotesCharacter(TCHAR Character)
{
    if (IsComOpen())
    {
        if (Character >= 32 && Character <= 126 && ComDraft.Len() < NativeWadCom::MaxLength) { ComDraft.AppendChar(Character); }
        return;
    }
    if (IsNotesOpen() && NotesEditor && NotesEditor->Insert(Character)) { StoreNotes(); }
}

void ANativeWadHUD::HandleNotesKey(const FKey& Key, bool bControl, bool bAlt)
{
    if (!IsComOpen() && (!IsNotesOpen() || !NotesEditor)) { return; }
    if (Key == EKeys::Escape) { ToggleForm(Form); return; }
    if (bAlt && Key == NativeWadOptions::GetGameplayKey(TEXT("CommunicationsAlt"))) { ToggleCom(); return; }
    if (bAlt && Key == EKeys::NumPadSix) { ToggleForm(EForm::Finances); return; }
    if (bAlt && Key == EKeys::NumPadSeven) { ToggleForm(EForm::Inventory); return; }
    if (Key == EKeys::F1) { ToggleControls(); return; }
    if (bAlt && Key == EKeys::NumPadTwo) { ToggleNotes(); return; }
    if (bAlt && Key == EKeys::NumPadThree) { ToggleJournal(); return; }
    if (bAlt && Key == EKeys::NumPadFour) { ToggleOptions(); return; }
    if (bAlt && Key == EKeys::NumPadEight) { ToggleEquipment(); return; }
    if (bAlt && Key == EKeys::NumPadNine) { ToggleStatistics(); return; }
    if (bAlt && Key == EKeys::NumPadOne) { ToggleAmmo(); return; }
    if (IsComOpen())
    {
        if (Key == EKeys::Enter) { SayComLine(); }
        else if (Key == EKeys::BackSpace && !ComDraft.IsEmpty()) { ComDraft.LeftChopInline(1); }
        else if (Key == EKeys::Up || Key == EKeys::Down) { SelectComLine(ComSelection + (Key == EKeys::Up ? -1 : 1)); }
        else if (Key == EKeys::Home || Key == EKeys::End) { SelectComLine(Key == EKeys::Home ? 0 : 40); }
        return;
    }
    if (NotesEditor->Key(Key, bControl)) { StoreNotes(); }
}

bool ANativeWadHUD::IsComOpen() const
{
    return Form == EForm::Communicate && GetOpenBanner() == TEXT("Communications") && AllowsBannerInput();
}

void ANativeWadHUD::ToggleCom() { ToggleForm(EForm::Communicate); }

void ANativeWadHUD::SelectComLine(int32 Line)
{
    const auto* Speaker = Cast<ANativeWadPlayer>(GetOwningPawn());
    if (!Speaker || !ClassicData) { return; }
    const int32 Count = NativeWadCom::ForClass(Speaker->GetCharacterClass()).Num();
    ComSelection = FMath::Clamp(Line, 0, Count - 1);
    const int32 Rows = NativeWadCom::VisibleRows(ClassicData->Tiny.Height);
    ComScroll = FMath::Clamp(ComScroll, FMath::Max(0, ComSelection - Rows + 1), ComSelection);
    ScrollCom(0);
}

void ANativeWadHUD::ScrollCom(int32 Delta)
{
    const auto* Speaker = Cast<ANativeWadPlayer>(GetOwningPawn());
    if (!Speaker || !ClassicData) { return; }
    const int32 Count = NativeWadCom::ForClass(Speaker->GetCharacterClass()).Num();
    const int32 Rows = NativeWadCom::VisibleRows(ClassicData->Tiny.Height);
    ComScroll = FMath::Clamp(ComScroll + Delta, 0, FMath::Max(0, Count - Rows));
}

void ANativeWadHUD::SayComLine()
{
    auto* Speaker = Cast<ANativeWadPlayer>(GetOwningPawn());
    if (!Speaker || !IsComOpen()) { return; }
    if (GetNetMode()!=NM_Standalone)
    {
        NativeWadCoop::Chat(*Speaker,ComDraft.TrimStartAndEnd(),ComSelection);
        ComDraft.Reset();
        return;
    }
    FString Message = ComDraft.TrimStartAndEnd();
    if (Message.IsEmpty())
    {
        SelectComLine(ComSelection);
        const auto& Saying = NativeWadCom::ForClass(Speaker->GetCharacterClass())[ComSelection];
        NativeWadInterface::PlaySaying(*GetWorld(), Saying.Sound);
        Message = Saying.Caption;
    }
    Speaker->ShowInteractionMessage(Message);
    ComDraft.Reset();
}

void ANativeWadHUD::ToggleNotes() { ToggleForm(EForm::Notes); }
void ANativeWadHUD::ToggleJournal() { ToggleForm(EForm::Journal); }
void ANativeWadHUD::ToggleOptions() { ToggleForm(EForm::Options); }
void ANativeWadHUD::ToggleControls() { ToggleForm(EForm::Controls); }
void ANativeWadHUD::ToggleEquipment() { ToggleForm(EForm::Equipment); }
void ANativeWadHUD::ToggleStatistics() { ToggleForm(EForm::Statistics); }
void ANativeWadHUD::ToggleAmmo() { ToggleForm(EForm::Ammo); }

FName ANativeWadHUD::GetOpenBanner() const
{
    const auto* Player=Cast<ANativeWadPlayer>(GetOwningPawn());
    if(!Player||!Player->IsInventoryOpen()){return NAME_None;}
    static const FName Names[]={TEXT("Inventory"),TEXT("Equipment"),TEXT("Statistics"),TEXT("Journal"),TEXT("Ammo"),
        TEXT("Finances"),TEXT("Notes"),TEXT("Options"),TEXT("Controls"),TEXT("Look"),TEXT("Communications")};
    const int32 Index=int32(Form);return Index<UE_ARRAY_COUNT(Names)?Names[Index]:NAME_None;
}

void ANativeWadHUD::ScrollClassicText(int32 Delta)
{
    if (!ClassicData || (!IsOptionsOpen() && !IsControlsOpen() && !IsLookOpen())) { return; }
    const bool bOptions = IsOptionsOpen();
    const bool bLook = IsLookOpen();
    const FString& Text = bLook ? LookDescription : bOptions ? NativeWadOptions::Credits() : NativeWadOptions::Controls();
    const int32 Rows = (bLook ? 45 : bOptions ? 75 : 132) / FMath::Max(1, ClassicData->Tiny.Height);
    int32& Scroll = bLook ? LookScroll : bOptions ? OptionsScroll : ControlsScroll;
    Scroll = FMath::Clamp(Scroll + Delta, 0, FMath::Max(0, NativeWadOptions::TextLineCount(Text, ClassicData->Tiny, 92) - Rows));
}

void ANativeWadHUD::UpdateOptionsSlider(FVector2D ViewportPoint)
{
    if (!IsOptionsOpen() || DraggedOptionSlider == INDEX_NONE) { return; }
    const auto Layout = InputLayout(GetOwningPlayerController());
    if (Layout.Scale <= 0.0) { return; }
    const double X = ((ViewportPoint - Layout.Origin) / Layout.Scale).X;
    // SLIDR.C positions the nine-pixel knob from x216 to300, with the mouse at its center.
    const float Volume = float(FMath::Clamp((X - 220.0) / 84.0, 0.0, 1.0));
    auto Preferences = NativeWadOptions::GetAudioPreferences();
    if (DraggedOptionSlider == 0) { Preferences.MusicVolume = Volume; }
    else { Preferences.EffectsVolume = Volume; }
    NativeWadOptions::SetAudioPreferences(Preferences);
}

void ANativeWadHUD::ScrollNotes(int32 Delta)
{
    if (IsComOpen()) { ScrollCom(Delta); return; }
    if (IsNotesOpen() && NotesEditor) { NotesEditor->ScrollLines(Delta); }
}

FVector2D ANativeWadHUD::InventorySlotCenter(int32 Slot) const
{
    const ANativeWadPlayer* Player = Cast<ANativeWadPlayer>(GetOwningPawn());
    if (!ClassicData || !Player)
    {
        return FallbackInventorySlotCenter(Slot);
    }
    if(Slot==INDEX_NONE){return InputLayout(GetOwningPlayerController()).At(Ready.GetCenter());}
    const FInventoryView View(*Player,*ClassicData,true,Player->GetMouseHandSlot());const int32 Cell=View.CellForSlot(Slot);
    if(!View.Cells.IsValidIndex(Cell)||View.Cells[Cell].Page!=Player->GetBagPage()){return FVector2D(-1,-1);}
    return InputLayout(GetOwningPlayerController()).At(View.Box(Cell).GetCenter());
}

void ANativeWadHUD::ChangeInventoryPage(int32 Offset)
{
    if (IsNotesOpen()) { ScrollNotes(Offset * (NotesEditor ? NotesEditor->GetVisibleRows() : 1)); return; }
    if (IsOptionsOpen() || IsControlsOpen() || IsLookOpen())
    {
        const int32 Rows = (IsLookOpen() ? 45 : IsOptionsOpen() ? 75 : 132) / FMath::Max(1, ClassicData->Tiny.Height);
        ScrollClassicText(Offset * Rows);
        return;
    }
    const ANativeWadPlayer* Player = Cast<ANativeWadPlayer>(GetOwningPawn());
    if (ClassicData && Player && Player->IsInventoryOpen() && Form == EForm::Inventory)
    {
        const_cast<ANativeWadPlayer*>(Player)->SetBagPage(Player->GetBagPage()+Offset);
        InventoryPage=Player->GetBagPage();
    }
}

void ANativeWadHUD::ToggleForm(EForm Requested)
{
    if (!AllowsBannerInput()) { return; }
    CancelPointerDrag();
    if (ANativeWadPlayer* Player = Cast<ANativeWadPlayer>(GetOwningPawn()))
    {
        if (!Player->IsInventoryOpen() || Form == Requested)
        {
            Player->ToggleInventory();
        }
        Form = Player->IsInventoryOpen() ? Requested : EForm::Inventory;
        ComDraft.Reset();
        ComScroll = ComSelection = 0;
        DraggedOptionSlider = INDEX_NONE;
        if (Form == EForm::Options) { OptionsScroll = 0; }
        if (Form == EForm::Controls) { ControlsScroll = 0; }
        SyncNotesInput();
    }
}

void ANativeWadPlayer::EscapePressed()
{
    if (auto* LocalPlayer = GetController<APlayerController>())
    {
        if (auto* HUD = LocalPlayer->GetHUD<ANativeWadHUD>()) { HUD->EscapePressed(); }
    }
}

void ANativeWadHUD::EscapePressed()
{
    auto* Player = Cast<ANativeWadPlayer>(GetOwningPawn());
    auto* Controller = GetOwningPlayerController();
    if (!Player || !Controller) { return; }
    if(!PendingControlAction.IsNone()){PendingControlAction=NAME_None;return;}
    if(EscapePage==EEscapePage::Controls||EscapePage==EEscapePage::Gameplay){EscapePage=EEscapePage::Options;return;}
    if (EscapePage == EEscapePage::ConfirmAbort)
    {
        EscapePage = EEscapePage::Options;
    }
    else if (EscapePage == EEscapePage::Options)
    {
        CloseEscapeMenu();
    }
    else if (Player->IsInventoryOpen())
    {
        ToggleForm(Form);
    }
    else if (GetNetMode()!=NM_Standalone || (!GetWorld()->IsPaused() && Controller->SetPause(true)))
    {
        EscapePage = EEscapePage::Options;
        bResumeMouseLook = Player->IsMouseLook();
        Player->SetMouseLook(false);
    }
}

void ANativeWadHUD::CloseEscapeMenu()
{
    auto* Controller = GetOwningPlayerController();
    if (!Controller || (GetNetMode()==NM_Standalone && !Controller->SetPause(false))) { return; }
    EscapePage = EEscapePage::Closed;PendingControlAction=NAME_None;bPointerLookHeld=false;bPointerLookUsed=false;
    if (auto* Player = Cast<ANativeWadPlayer>(GetOwningPawn()))
    {
        Player->SetMouseLook(bResumeMouseLook);
    }
}

void ANativeWadHUD::ClickEscapeMenu(const FVector2D& Point)
{
    if (EscapePage == EEscapePage::Options)
    {
        if (EscapeResume.IsInside(Point)) { CloseEscapeMenu(); }
        else if(FBox2D({14,36},{306,46}).IsInside(Point)){EscapePage=EEscapePage::Controls;ControlPage=0;}
        else if(FBox2D({14,47},{306,57}).IsInside(Point)){EscapePage=EEscapePage::Gameplay;}
        else if (EscapeAbort.IsInside(Point)) { EscapePage = EEscapePage::ConfirmAbort; }
    }
    else if(EscapePage==EEscapePage::Gameplay)
    {
        if(FBox2D({14,136},{52,144}).IsInside(Point)){EscapePage=EEscapePage::Options;return;}
        for(int32 Row=0;Row<5;++Row)
        {
            if(FBox2D({268,25.0+Row*9},{306,33.0+Row*9}).IsInside(Point))
            { NativeWadControls::CycleGameplayOption(Row); return; }
        }
    }
    else if(EscapePage==EEscapePage::Controls)
    {
        if(!PendingControlAction.IsNone())
        {
            if(FBox2D({14,136},{52,144}).IsInside(Point)){PendingControlAction=NAME_None;return;}
            if(FBox2D({53,136},{91,144}).IsInside(Point))
            {
                NativeWadOptions::UnbindGameplayKey(PendingControlAction);PendingControlAction=NAME_None;
                if(auto* Player=Cast<ANativeWadPlayer>(GetOwningPawn())){Player->RefreshWadKeyBindings();}
            }
            return;
        }
        if(FBox2D({14,136},{52,144}).IsInside(Point)){EscapePage=EEscapePage::Options;return;}
        if(ControlPage>0&&FBox2D({229,136},{267,144}).IsInside(Point)){--ControlPage;return;}
        if(ControlPage<4&&FBox2D({268,136},{306,144}).IsInside(Point)){++ControlPage;return;}
        for(const auto& Row:NativeWadControls::Rows())
        {
            if(Row.Page==ControlPage&&!Row.Action.IsNone()&&FBox2D({268,double(Row.Y)},{306,double(Row.Y+8)}).IsInside(Point))
            {
                PendingControlAction=Row.Action;bCaptureControlSnapshot=true;ControlKeysDown.Reset();
                UE_LOG(LogTemp,Display,TEXT("WAD original control pointer selected source index %d, action %s."),Row.SourceIndex,*Row.Action.ToString());
                return;
            }
        }
    }
    else if (EscapeCancel.IsInside(Point))
    {
        EscapePage = EEscapePage::Options;
    }
    else if (EscapeConfirm.IsInside(Point))
    {
        if (auto* Hero=Cast<ANativeWadPlayer>(GetOwningPawn()); Hero && GetNetMode()!=NM_Standalone)
        {
            CloseEscapeMenu();
            NativeWadCoop::Leave(*Hero);
        }
        else if (auto* Player = Cast<ANativeWadPlayer>(GetOwningPawn()); Player && Player->AbortWadQuest())
        {
            CloseEscapeMenu();
        }
        else
        {
            EscapePage = EEscapePage::Options;
        }
    }
}

void ANativeWadHUD::ClickHUD(const FVector2D& Position)
{
    const FHudLayout Layout = InputLayout(GetOwningPlayerController());
    if (EscapePage != EEscapePage::Closed && Layout.Scale > 0.0)
    {
        ClickEscapeMenu((Position - Layout.Origin) / Layout.Scale);
        return;
    }
    if (!ClassicData)
    {
        ClickFallbackInventory(Position);
        return;
    }
    ANativeWadPlayer* Player = Cast<ANativeWadPlayer>(GetOwningPawn());
    if (!Player || Layout.Scale <= 0.0)
    {
        return;
    }
    const FVector2D Point = (Position - Layout.Origin) / Layout.Scale;
    if(bPointerLookHeld)
    {
        if(bPointerLookUsed){return;}
        const FBox2D VisibleView(ViewOpening.Min,{Player->IsInventoryOpen()?205.0:ViewOpening.Max.X,ViewOpening.Max.Y});
        if(VisibleView.IsInside(Point))
        {bPointerLookUsed=true;Player->CastRejuvenate();}
        else if(Player->IsInventoryOpen()&&Form==EForm::Inventory&&NativeWadInventoryView::InBag(Point))
        {
            const int32 Slot=Player->BagItemAt(Player->GetBagPage(),Point);
            if(Slot!=INDEX_NONE){bPointerLookUsed=true;Player->QuickUseBagSlot(Slot);}
        }
        return;
    }
    if(Point.X>=0&&Point.X<212&&Point.Y>=0&&Point.Y<140&&Player->GetMouseHandItem()!=0)
    {Player->ThrowWadMouseHand(Point);return;}

    const FBox2D VisibleView(ViewOpening.Min,{Player->IsInventoryOpen()?205.0:ViewOpening.Max.X,ViewOpening.Max.Y});
    if(VisibleView.IsInside(Point))
    {NativeWadPicking::CollectAt(*Player,Position,Layout.Scale);return;}
    ClickBanner(*Player, Point, Position, false);
}

void ANativeWadHUD::ClickBanner(ANativeWadPlayer& OwnerPlayer, FVector2D Point, const FVector2D& Position, bool bTown)
{
    ANativeWadPlayer* Player = &OwnerPlayer;

    const auto* Travel = GetGameInstance()->GetSubsystem<UNativeWadTravelState>();
    const bool bHasJournal = Travel && !Travel->JournalPages.IsEmpty();
    if (InventoryButton.IsInside(Point) || EquipmentButton.IsInside(Point) || StatisticsButton.IsInside(Point)
        || OptionsButton.IsInside(Point) || ComButton.IsInside(Point) || FinancesButton.IsInside(Point) || AmmoButton.IsInside(Point) || NotesButton.IsInside(Point)
        || JournalButton.IsInside(Point))
    {
        const EForm Requested = InventoryButton.IsInside(Point) ? EForm::Inventory : EquipmentButton.IsInside(Point) ? EForm::Equipment
            : StatisticsButton.IsInside(Point) ? EForm::Statistics : OptionsButton.IsInside(Point) ? EForm::Options : ComButton.IsInside(Point) ? EForm::Communicate : FinancesButton.IsInside(Point) ? EForm::Finances
            : AmmoButton.IsInside(Point) ? EForm::Ammo : NotesButton.IsInside(Point) ? EForm::Notes : EForm::Journal;
        ToggleForm(Requested);
        return;
    }
    if (IsComOpen() && Point.Y >= 151) { return; }
    if (Ready.IsInside(Point)) { Player->SwapMouseAndReady(); return; }
    if (!Player->IsInventoryOpen() || (bTown && Point.Y >= 151))
    {
        if (Use.IsInside(Point))
        {
            Player->UseReadyHand();
        }
        else if (CastButton.IsInside(Point))
        {
            Player->CastRejuvenate();
        }
        else
        {
            for (int32 Index = 0; Index < RuneCount; ++Index)
            {
                if (RuneButton(Index).IsInside(Point))
                {
                    Player->EnterRune(Index + 1);
                    break;
                }
            }
        }
        return;
    }
    if (Close.IsInside(Point))
    {
        Player->ToggleInventory();
        SyncNotesInput();
        return;
    }
    if (IsComOpen() && ClassicData)
    {
        if (FBox2D({214,97},{315,106}).IsInside(Point)) { SayComLine(); }
        else if (FBox2D({308,16},{316,25}).IsInside(Point)) { ScrollCom(-1); }
        else if (FBox2D({308,87},{316,96}).IsInside(Point)) { ScrollCom(1); }
        else if (FBox2D({214,16},{307,96}).IsInside(Point))
        {
            const int32 Line = FMath::Max(0, int32(Point.Y)-17) / FMath::Max(1, ClassicData->Tiny.Height);
            if (Line < NativeWadCom::VisibleRows(ClassicData->Tiny.Height)
                && ComScroll+Line < NativeWadCom::ForClass(Player->GetCharacterClass()).Num()) { SelectComLine(ComScroll+Line); }
        }
        return;
    }
    if ((Form == EForm::Notes || Form == EForm::Journal) && BagEquipmentButton.IsInside(Point))
    {
        Form = Form == EForm::Notes ? EForm::Journal : EForm::Notes;
        SyncNotesInput();
        return;
    }
    if (Form == EForm::Notes)
    {
        if (NotesUp.IsInside(Point)) { ScrollNotes(-1); }
        else if (NotesDown.IsInside(Point)) { ScrollNotes(1); }
        else if (NotesField.IsInside(Point) && NotesEditor) { NotesEditor->PlaceCursor(Point - NotesField.Min); }
        return;
    }
    if (Form == EForm::Options)
    {
        auto Preferences = NativeWadOptions::GetAudioPreferences();
        if (FBox2D({217, 19}, {227, 27}).IsInside(Point))
        { Preferences.bMusic = !Preferences.bMusic; NativeWadOptions::SetAudioPreferences(Preferences); }
        else if (FBox2D({217, 44}, {227, 52}).IsInside(Point))
        { Preferences.bEffects = !Preferences.bEffects; NativeWadOptions::SetAudioPreferences(Preferences); }
        else if (FBox2D({216, 31}, {309, 42}).IsInside(Point))
        { DraggedOptionSlider = 0; UpdateOptionsSlider(Position); }
        else if (FBox2D({216, 56}, {309, 67}).IsInside(Point))
        { DraggedOptionSlider = 1; UpdateOptionsSlider(Position); }
        else if (FBox2D({308, 73}, {315, 82}).IsInside(Point)) { ScrollClassicText(-1); }
        else if (FBox2D({308, 140}, {315, 149}).IsInside(Point)) { ScrollClassicText(1); }
        return;
    }
    if (Form == EForm::Controls)
    {
        if (FBox2D({308, 16}, {315, 25}).IsInside(Point)) { ScrollClassicText(-1); }
        else if (FBox2D({308, 140}, {315, 149}).IsInside(Point)) { ScrollClassicText(1); }
        return;
    }
    if (Form == EForm::Look)
    {
        if (FBox2D({308, 102}, {315, 111}).IsInside(Point)) { ScrollClassicText(-1); }
        else if (FBox2D({308, 139}, {315, 148}).IsInside(Point)) { ScrollClassicText(1); }
        return;
    }
    if ((Form == EForm::Inventory || Form == EForm::Equipment) && BagEquipmentButton.IsInside(Point))
    {
        Form = Form == EForm::Inventory ? EForm::Equipment : EForm::Inventory;
        return;
    }
    if (Form == EForm::Equipment)
    {
        // INVENTOR.C infers an armor's body location anywhere in the equipment window;
        // the cursor chooses the side only for a pair of bracings.
        const auto* HeldRules = Player->GetItemRules(Player->GetMouseHandItem());
        if (FBox2D({213, 16}, {315, 128}).IsInside(Point) && HeldRules && HeldRules->ArmorSlot != INDEX_NONE)
        {
            const int32 Location = HeldRules->ArmorSlot == NativeWadRules::LeftArmSlot && Point.X > 248
                ? NativeWadRules::RightArmSlot : HeldRules->ArmorSlot;
            Player->ClickArmorSlot(Location);
            return;
        }
        for (int32 Location = 0; Location < UE_ARRAY_COUNT(ArmorBoxes); ++Location)
        {
            if (ArmorBoxes[Location].IsInside(Point)) { Player->ClickArmorSlot(Location); return; }
        }
        for (int32 Location = 0; Location < UE_ARRAY_COUNT(JewelryBoxes); ++Location)
        {
            if (!JewelryBoxes[Location].IsInside(Point)) { continue; }
            Player->ClickJewelrySlot(Location);
            break;
        }
        return;
    }
    if (Form == EForm::Journal)
    {
        // NOTES.C NotesJournalWindowIsAt uses strict interior coordinates.
        if(Point.X>215&&Point.X<313&&Point.Y>17&&Point.Y<126)
        {
            if(Player->TransferWadJournalPage(GetJournalPageId()))
            {
                JournalPage=FMath::Clamp(JournalPage,0,FMath::Max(0,Travel->JournalPages.Num()-1));
                JournalImage=nullptr;
            }
            return;
        }
        for (const FJournalButton& Button : JournalButtons)
        {
            if (bHasJournal && FBox2D({double(Button.X), 129}, {double(Button.X + 9), 137}).IsInside(Point))
            {
                JournalPage = FMath::Clamp(JournalPage + Button.Pages, 0, Travel->JournalPages.Num() - 1);
                break;
            }
        }
        return;
    }
    if (Form == EForm::Statistics)
    {
        return;
    }
    if (Form == EForm::Finances)
    {
        for (int32 Row = 0; Row < UE_ARRAY_COUNT(CoinButtons); ++Row)
        {
            for (int32 Column = 0; Column < UE_ARRAY_COUNT(CoinButtons[Row]); ++Column)
            {
                const FVector2D Start = CoinButtonPosition(Row, Column);
                if (FBox2D(Start, Start + FVector2D(11, 10)).IsInside(Point))
                {
                    Player->RetrieveCoin(106 - 2 * Row + Column);
                    return;
                }
            }
        }
        if (FinancesPanel.IsInside(Point))
        {
            Player->ReturnSelectedCoin();
        }
        return;
    }
    if (Form == EForm::Ammo)
    {
        for (int32 Index = 0; Index < UE_ARRAY_COUNT(NativeWadRules::CrossbowAmmo); ++Index)
        {
            const double Y = 18 + Index * 19;
            if (FBox2D({214, Y + 8}, {268, Y + 17}).IsInside(Point))
            {
                Player->RetrieveAmmo(Index);
                break;
            }
            if (FBox2D({296, Y}, {315, Y + 17}).IsInside(Point))
            {
                Player->SelectAmmo(Index);
                break;
            }
        }
        return;
    }
    InventoryPage=Player->GetBagPage();
    if (PreviousPage.IsInside(Point) || NextPage.IsInside(Point))
    {
        ChangeInventoryPage(PreviousPage.IsInside(Point) ? -1 : 1);
        return;
    }
    if(NativeWadInventoryView::InBag(Point))
    {
        if(Player->GetMouseHandItem()){Player->TryPlaceMouseHandInBag(InventoryPage,Point);}
        else if(const int32 Slot=Player->BagItemAt(InventoryPage,Point);Slot!=INDEX_NONE){Player->ClickInventorySlot(Slot);}
    }
}

void ANativeWadHUD::DrawHUD()
{
    Super::DrawHUD();
    DrawnButtons.Reset();
    TextScrollbars.BeginFrame();
    DrawClassicHUD(false);
}

void ANativeWadHUD::DrawClassicHUD(bool bTown)
{
    const ANativeWadPlayer* Player = Cast<ANativeWadPlayer>(GetOwningPawn());
    if (!Canvas || !Player)
    {
        return;
    }
    ON_SCOPE_EXIT
    {
        // Final owner composition includes classic art, early-return forms and
        // the source held cursor drawn by the later guard below.
        const auto Composite=FWadDamageView::ComposeFlash(Player->GetWadColorFlash(),Player->IsDefeated());
        if (!bTown) { DrawWadColorFlash(*Canvas,Composite); }
    };
    if (!ClassicData || ClassicData->Palette.Num() != 256)
    {
        if (!bTown) { DrawFallbackHUD(*Player); }
        return;
    }
    const FHudCanvas Screen{*Canvas, *ClassicData, FHudLayout(Canvas->ClipX, Canvas->ClipY),
        NativeWadTextPalette::ForView(*this,ClassicData->Palette,GetWorld()->GetTimeSeconds()), *this};
    ON_SCOPE_EXIT
    {
        if (EscapePage != EEscapePage::Closed)
        {
            DrawnButtons.Reset();
            TextScrollbars.BeginFrame();
            CancelPointerDrag();
            Screen.Rect(ViewOpening, FLinearColor(0.04f, 0.02f, 0.01f, 0.90f));
            const auto KeyButton = [&Screen](int32 X,int32 Y,const FString& Label)
            {
                const int32 Down = Screen.Button(TEXT("KEYBUT"),{double(X),double(Y)});
                Screen.Text(Label,X+Down,Y+1+Down,38,1,true);
            };
            const auto LineButton = [&Screen](int32 Y,const FString& Label)
            {
                const int32 Down = Screen.Button(TEXT("ESCMLINE"),{14,double(Y)});
                Screen.NormalText(Label,14+Down,Y+1+Down,292,1,true);
            };
            if (EscapePage == EEscapePage::Options)
            {
                Screen.NormalText(TEXT("Options"),14,11,292,1,true);
                LineButton(25,TEXT("Resume Game"));
                LineButton(36,TEXT("Configure Keyboard"));
                LineButton(47,TEXT("Game Play"));
                LineButton(58,GetNetMode()==NM_Standalone?TEXT("Abort This Level and Go Back to Town!"):TEXT("Leave cooperative game"));
            }
            else if(EscapePage==EEscapePage::Gameplay)
            {
                Screen.NormalText(TEXT("Game Play Options"),14,11,292,1,true);
                const auto& P=NativeWadOptions::GetGameplayPreferences();
                const TCHAR* Labels[]={TEXT("Head Bobbing"),TEXT("Invert Mouse Y Direction"),TEXT("Mouse Turn Speed"),TEXT("Keyboard Turn Speed"),TEXT("Dying Drops All Items")};
                const FString Values[]={P.bHeadBob?TEXT("ON"):TEXT("OFF"),P.bInvertMouse?TEXT("ON"):TEXT("OFF"),
                    FString::Printf(TEXT("%d%%"),FMath::RoundToInt(P.MouseSensitivity*100)),
                    FString::Printf(TEXT("%d%%"),FMath::RoundToInt(P.KeyboardTurnDegrees/1.2f)),P.bDyingDropsItems?TEXT("ON"):TEXT("OFF")};
                for(int32 Row=0;Row<5;++Row){Screen.Text(Labels[Row],14,25+Row*9,252);KeyButton(268,25+Row*9,Values[Row]);}
                KeyButton(14,136,TEXT("Done"));
            }
            else if(EscapePage==EEscapePage::Controls)
            {
                if(!PendingControlAction.IsNone())
                {
                    Screen.NormalText(TEXT("Configure Key"),14,11,292,1,true);
                    Screen.NormalText(TEXT("^007Press the key that you wish this action to be.\n\nNOTE: Some keys require ^009ALT^007, just press other key."),14,40,292,4);
                    KeyButton(14,136,TEXT("Cancel"));KeyButton(53,136,TEXT("No Key"));
                }
                else
                {
                    Screen.NormalText(FString::Printf(TEXT("Configure Keyboard (Page %d of 5)"),ControlPage+1),14,11,292,1,true);
                    for(const auto& Row:NativeWadControls::Rows())
                    {
                        if(Row.Page!=ControlPage){continue;}
                        Screen.Text(Row.Label,14,Row.Y,252);
                        if(Row.bAlt){Screen.Text(TEXT("^009ALT+"),236,Row.Y,30);}
                        KeyButton(268,Row.Y,Row.Action.IsNone()?TEXT("N/A"):NativeWadControls::KeyLabel(NativeWadOptions::GetGameplayKey(Row.Action)));
                    }
                    // The network/chat/gamma actions are retained in their source positions, visibly unavailable.
                    Screen.Text(TEXT("N/A: action not implemented in this port"),53,138,175);
                    KeyButton(14,136,TEXT("Done"));
                    if(ControlPage>0){KeyButton(229,136,TEXT("Prev"));}
                    if(ControlPage<4){KeyButton(268,136,TEXT("Next"));}
                }
            }
            else
            {
                Screen.NormalText(GetNetMode()==NM_Standalone?TEXT("^007Abort Level and ^005LOSE ALL PROGRESS^007?"):
                    GetNetMode()==NM_Client?TEXT("Leave the party?"):TEXT("Save and end the game for everyone?"),14,60,292,1,true);
                KeyButton(14,136,TEXT("Cancel"));KeyButton(268,136,GetNetMode()==NM_Standalone?TEXT("Abort"):TEXT("Leave"));
            }
        }
        else if (!bTown) { DrawPointer(); }
    };
    if (Screen.Layout.Origin.X > 0.0)
    {
        const float Side = Screen.Layout.Origin.X;
        DrawRect(FLinearColor::Black, 0, 0, Side, Canvas->ClipY);
        DrawRect(FLinearColor::Black, Canvas->ClipX - Side, 0, Side, Canvas->ClipY);
    }
    if (Screen.Layout.Origin.Y > 0.0)
    {
        const float Border = Screen.Layout.Origin.Y;
        DrawRect(FLinearColor::Black, 0, 0, Canvas->ClipX, Border);
        DrawRect(FLinearColor::Black, 0, Canvas->ClipY - Border, Canvas->ClipX, Border);
    }
    Screen.Frame();
    const FWadMagicMap& Map = Player->GetMagicMap();
    if (Map.bOn && !bTown)
    {
        const auto Markers = (Map.Features&FWadMagicMap::Objects)?Player->GetMagicMapMarkers():TArray<FWadMagicMap::FMarker>();
        const auto Page = Map.Rasterize(Player->GetMagicMapName(),Player->GetMagicMapLines(),Markers,
            FVector2D(Player->GetActorLocation() - (Player->NativeLevel.IsValid()?Player->NativeLevel->GetActorLocation():FVector::ZeroVector)),
            Player->GetControlRotation().Yaw,FWadMagicMap::PlayerRadius);
        const FIntPoint At=Map.Location(FIntRect(4,3,Player->IsInventoryOpen()?204:315,150));
        for(int32 Y=0;Y<FWadMagicMap::Size;++Y)
        {
            for(int32 X=0;X<FWadMagicMap::Size;)
            {
                const uint8 Index=Page[Y*FWadMagicMap::Size+X];const int32 Start=X++;
                while(X<FWadMagicMap::Size&&Page[Y*FWadMagicMap::Size+X]==Index){++X;}
                if(Index==0&&(Map.Features&FWadMagicMap::Transparent)){continue;}
                FLinearColor Ink=Screen.Color(Index);
                // Source uses an indexed MDAT lookup against the software framebuffer.
                // Native scene translucency approximates it; indexed foreground remains original.
                Ink.A=(Map.Features&FWadMagicMap::Translucent)?0.5f:1.0f;
                Screen.Rect(FBox2D(FVector2D(At.X+Start,At.Y+Y),FVector2D(At.X+X,At.Y+Y+1)),Ink);
            }
        }
    }
    if (!bTown && Player->IsMouseLook())
    {
        const float X = Canvas->ClipX * 0.5f;
        const float Y = Canvas->ClipY * 0.5f;
        DrawLine(X - 4.0f, Y, X + 4.0f, Y, FLinearColor::White);
        DrawLine(X, Y - 4.0f, X, Y + 4.0f, FLinearColor::White);
    }
    if (!bTown) { DrawWadEffectIcons(*Canvas,*Player,*ClassicData,Screen.Layout.Origin,Screen.Layout.Scale); }
    const double Time = GetWorld()->GetTimeSeconds();
    Screen.Gauges(*Player, Time);
    const auto MenuButton = [&](const FBox2D& Box, EForm Page)
    {
        Screen.BackgroundButton(Box, Player->IsInventoryOpen() && Form == Page);
    };
    MenuButton(InventoryButton, EForm::Inventory);
    MenuButton(EquipmentButton, EForm::Equipment);
    MenuButton(StatisticsButton, EForm::Statistics);
    MenuButton(OptionsButton, EForm::Options);
    MenuButton(ComButton, EForm::Communicate);
    MenuButton(FinancesButton, EForm::Finances);
    MenuButton(AmmoButton, EForm::Ammo);
    MenuButton(NotesButton, EForm::Notes);
    MenuButton(JournalButton, EForm::Journal);
    Screen.BackgroundButton(Use);
    Screen.BackgroundButton(CastButton);
    Screen.Item(Player->GetReadyItem(), Ready);
    const auto School = NativeWadRules::SchoolForClass(Player->GetCharacterClass());
    for (int32 Index = 0; Index < RuneCount; ++Index)
    {
        if (Player->HasRune(Index + 1)) { Screen.Button(RunePicture(Index, School, false), RuneButton(Index).Min, true); }
        else { Screen.Picture(TEXT("KEYBACK"), RuneButton(Index).Min); }
    }
    Screen.Picture(TEXT("SPSTRIP"), {176,181});
    const FString Runes = Player->GetRunes();
    for (int32 Index = 0; Index < Runes.Len(); ++Index)
    {
        const int32 Rune = Runes[Index] - '1';
        if (Rune >= 0 && Rune < RuneCount)
        {
            Screen.Picture(RunePicture(Rune, School, true), {177.0 + Index * 15.0, 182.0});
        }
    }

    int32 Weight = 0;
    bool bKnownWeight = true;
    for (const int32 Type : Player->GetCarriedItems())
    {
        if (const int32* ItemWeight = ClassicData->ItemWeights.Find(Type))
        {
            Weight += *ItemWeight;
        }
        else
        {
            bKnownWeight = false;
        }
    }
    const auto Status = [&](const FString& Text, int32 Y) { Screen.Text(Text, 140, Y, 28, 1, true); };
    Status(FString::Printf(TEXT("%d/%d"), (Player->GetHealth() + 99) / 100, (Player->GetMaxHealth() + 99) / 100), 156);
    Status(FString::Printf(TEXT("%d/%d"), (Player->GetMana() + 99) / 100, (Player->GetMaxMana() + 99) / 100), 164);
    Status(FString::Printf(TEXT("%d%%"), (Player->GetFood() + 19) / 20), 172);
    Status(FString::Printf(TEXT("%d%%"), (Player->GetWater() + 19) / 20), 180);
    const FString Load = bKnownWeight ? FString::Printf(TEXT("%.1f KG"), Weight / 10.0) : TEXT("--");
    Status(Load, 188);
    // Source MESSAGE.C retains four rows until scrolled or the adventure ends.
    // Draw separately so a long entry cannot wrap over the following entry.
    int32 MessageY = 5;
    if (!bTown)
    {
        for (const FString& Message : Player->GetMessageHistory())
        {
            DrawWadBitmapText(*Canvas, ClassicData->Tiny, Screen.TextPalette, Message,
                Screen.Layout.At({6.0, double(MessageY)}), Screen.Layout.Scale,
                Player->IsInventoryOpen() ? 198 : 306, 1, 0, false, 211, true);
            MessageY += 10;
        }
    }

    const auto* Travel = GetGameInstance()->GetSubsystem<UNativeWadTravelState>();
    const bool bHasJournal = Travel && !Travel->JournalPages.IsEmpty();
    if (!Player->IsInventoryOpen())
    {
        return;
    }
    if (Form == EForm::Look)
    {
        Screen.Picture(TEXT("VIEWBAR"), {209, 0});
        Screen.Picture(TEXT("VIEWSB"), {308, 112});
        Screen.Button(TEXT("CLOSEWIN"), Close.Min);
        Screen.Button(TEXT("UPARROW"), {308, 102});
        Screen.Button(TEXT("DNARROW"), {308, 139});
        if (LookPortrait)
        {
            const FBox2D Box = NativeWadLook::PortraitBox(LookPortraitSize);
            FCanvasTileItem Tile(Screen.Layout.At(Box.Min), LookPortrait->GetRenderProxy(), Box.GetSize() * Screen.Layout.Scale);
            Tile.BlendMode = SE_BLEND_Translucent;
            Canvas->DrawItem(Tile);
        }
        DrawWadBitmapText(*Canvas, ClassicData->Medium, Screen.TextPalette, LookName,
            Screen.Layout.At({214, 91}), Screen.Layout.Scale, 100, 1, 0, true, White);
        const int32 Rows = 45 / FMath::Max(1, ClassicData->Tiny.Height);
        DrawWadBitmapText(*Canvas, ClassicData->Tiny, Screen.TextPalette, LookDescription,
            Screen.Layout.At({214, 102}), Screen.Layout.Scale, 92, Rows, LookScroll, false, White);
        const int32 TotalRows = NativeWadOptions::TextLineCount(LookDescription, ClassicData->Tiny, 92);
        DrawTextScrollbar({308,112}, 26, TotalRows, Rows, LookScroll, [this](int32 First){ LookScroll = First; });
        return;
    }
    if (Form == EForm::Options || Form == EForm::Controls)
    {
        const bool bOptions = Form == EForm::Options;
        Screen.Picture(bOptions ? TEXT("OPTBAR") : TEXT("CNTRLBAR"), {209, 0});
        Screen.Picture(bOptions ? TEXT("OPTSB") : TEXT("CNTRLSB"), {308, bOptions ? 83.0 : 26.0});
        Screen.Button(TEXT("CLOSEWIN"), Close.Min);
        Screen.Button(TEXT("UPARROW"), {308, bOptions ? 73.0 : 16.0});
        Screen.Button(TEXT("DNARROW"), {308, 140});
        if (bOptions)
        {
            const auto& Preferences = NativeWadOptions::GetAudioPreferences();
            Screen.Button(Preferences.bMusic ? TEXT("CRC_TOG1") : TEXT("CRC_TOG2"), {217, 19});
            Screen.Button(Preferences.bEffects ? TEXT("CRC_TOG1") : TEXT("CRC_TOG2"), {217, 44});
            for (int32 Slider = 0; Slider < 2; ++Slider)
            {
                const double Y = Slider == 0 ? 35 : 60;
                const float Volume = Slider == 0 ? Preferences.MusicVolume : Preferences.EffectsVolume;
                Screen.Rect({{216, Y - 4}, {309, Y + 7}}, Screen.Color(76));
                Screen.Line({216, Y}, {308, Y}, Screen.Color(213));
                Screen.Line({216, Y + 1}, {308, Y + 1}, Screen.Color(218));
                Screen.Line({217, Y + 2}, {309, Y + 2}, Screen.Color(0));
                Screen.Picture(TEXT("SLIDER"), {216.0 + FMath::RoundToInt(Volume * 84), Y - 4});
            }
        }
        const FString& Text = bOptions ? NativeWadOptions::Credits() : NativeWadOptions::Controls();
        const int32 Scroll = bOptions ? OptionsScroll : ControlsScroll;
        const int32 Rows = (bOptions ? 75 : 132) / FMath::Max(1, ClassicData->Tiny.Height);
        DrawWadBitmapText(*Canvas, ClassicData->Tiny, Screen.TextPalette, Text,
            Screen.Layout.At({214, bOptions ? 73.0 : 16.0}), Screen.Layout.Scale, 92, Rows, Scroll, false, White);
        const int32 TotalRows = NativeWadOptions::TextLineCount(Text, ClassicData->Tiny, 92);
        DrawTextScrollbar({308, bOptions ? 83 : 26}, bOptions ? 56 : 113, TotalRows, Rows, Scroll,
            [this,bOptions](int32 First){ (bOptions ? OptionsScroll : ControlsScroll) = First; });
        return;
    }
    if (Form == EForm::Notes)
    {
        Screen.Picture(TEXT("NTSBAR"), {209, 0});
        Screen.Picture(TEXT("NOTESSB"), {308, 26});
        Screen.Button(TEXT("CLOSEWIN"), Close.Min);
        Screen.Button(TEXT("2JOURNBT"), BagEquipmentButton.Min);
        Screen.Button(TEXT("UPARROW"), NotesUp.Min);
        Screen.Button(TEXT("DNARROW"), NotesDown.Min);
        if (NotesEditor)
        {
            const auto& Lines = NotesEditor->GetLines();
            const FString& Text = NotesEditor->GetText();
            const int32 First = NotesEditor->GetScroll();
            const int32 End = FMath::Min(Lines.Num(), First + NotesEditor->GetVisibleRows());
            for (int32 Row = First; Row < End; ++Row)
            {
                int32 X = 0;
                const int32 Y = 16 + (Row - First) * NotesEditor->GetLineHeight();
                for (int32 Index = Lines[Row].Start; Index < Lines[Row].End; ++Index)
                {
                    const TCHAR Ch = Text[Index];
                    // Draw one literal glyph at a time, so player-entered ^123 is not interpreted as a color escape.
                    if (Ch != '\t') { Screen.Text(FString::Chr(Ch), 214 + X, Y, 8); }
                    X += NotesEditor->Advance(Ch, X);
                }
            }
            const int32 CursorRow = NotesEditor->GetCursorLine();
            if (CursorRow >= First && CursorRow < End && FMath::Fmod(GetWorld()->GetRealTimeSeconds(), 1.0) < 0.6)
            {
                const double X = 214 + NotesEditor->CursorX(CursorRow, NotesEditor->GetCursor());
                const double Y = 16 + (CursorRow - First) * NotesEditor->GetLineHeight();
                Screen.Rect({{X, Y}, {X + 1, Y + NotesEditor->GetLineHeight()}}, Screen.Color(White));
            }
            DrawTextScrollbar({308,26}, 101, Lines.Num(), NotesEditor->GetVisibleRows(), First, [this](int32 Row)
            {
                if (NotesEditor) { NotesEditor->ScrollLines(Row - NotesEditor->GetScroll()); }
            });
        }
        return;
    }
    if (Form == EForm::Equipment)
    {
        using namespace NativeWadRules;
        static_assert(UE_ARRAY_COUNT(ArmorBoxes) == EquipmentSlotCount);
        Screen.Picture(TEXT("EQPBAR"), {209, 0});
        Screen.Button(TEXT("CLOSEWIN"), Close.Min);
        Screen.Button(TEXT("2INVBUTN"), BagEquipmentButton.Min);
        if(const auto* Art=NativeWadEquipmentView::LoadArt())
        {
            NativeWadEquipmentView::Draw(*Canvas,*ClassicData,*Art,*Player,Screen.Layout.Origin,Screen.Layout.Scale,Screen.TextPalette);
        }
        return;
    }
    if (Form == EForm::Journal)
    {
        Screen.Picture(TEXT("JNLBAR"), {209, 0});
        Screen.Button(TEXT("CLOSEWIN"), Close.Min);
        Screen.Button(TEXT("2NOTESBT"), BagEquipmentButton.Min);
        if (!bHasJournal)
        {
            Screen.Text(TEXT("NO PAGES"), 234, 129, 60, 1, true);
            return;
        }
        TArray<int32, TInlineAllocator<8>> Pages;
        for (const auto& [Id, Image] : Travel->JournalPages)
        {
            Pages.Add(Id);
        }
        Pages.Sort();
        JournalPage = FMath::Clamp(JournalPage, 0, Pages.Num() - 1);
        const auto& Page = Travel->JournalPages.FindChecked(Pages[JournalPage]);
        if (Page.Get() != JournalImage || !JournalImage)
        {
            JournalImage = Page.LoadSynchronous();
        }
        if (JournalImage)
        {
            const FVector2D Start(214, 16);
            Screen.Texture(*JournalImage, {Start, Start + FVector2D(JournalImage->GetSizeX(), JournalImage->GetSizeY())});
        }
        for (const FJournalButton& Button : JournalButtons)
        {
            Screen.Button(Button.Picture, {double(Button.X), 129});
        }
        Screen.Text(FString::Printf(TEXT("PG %d/%d"), JournalPage + 1, Pages.Num()), 252, 129, 43, 1, true);
        return;
    }
    if (Form == EForm::Statistics)
    {
        using namespace NativeWadRules;
        constexpr EAttribute StatRows[] = {StrengthAttribute, ConstitutionAttribute, AccuracyAttribute,
            StealthAttribute, MagicAttribute, SpeedAttribute};
        Screen.Picture(TEXT("STABAR"), {209, 0});
        const FName Portrait(*FString::Printf(TEXT("SMPORT%02d"), Player->GetCharacterClass()));
        Screen.Picture(Portrait, {215, 27});
        Screen.Text(FString::FromInt(Player->GetCharacterLevel()), 299, 27, 14, 1, true);
        for (int32 Index = 0; Index < UE_ARRAY_COUNT(StatRows); ++Index)
        {
            Screen.Text(FString::FromInt(Player->GetEffectiveAttribute(StatRows[Index])), 299, 37 + Index * 10, 14, 1, true);
        }
        Screen.Text(CharacterClasses[Player->GetCharacterClass()].Name, 240, 103, 73, 1, true);
        Screen.Text(Player->GetCharacterName().IsEmpty()?TEXT("Adventurer"):Player->GetCharacterName(), 214, 17, 99, 1, true);
        Screen.Text(Player->GetCharacterTitle(), 240, 113, 73, 1, true);
        Screen.Text(FString::FromInt(Player->GetExperience()), 263, 129, 50, 1, true);
        Screen.Text(FString::FromInt(Player->GetExperienceNeeded()), 263, 139, 50, 1, true);
        return;
    }
    if (Form == EForm::Communicate)
    {
        // BAN00005.FRM, selection field 500 and text entry 501.
        Screen.Picture(TEXT("COMBAR"), {209,0});
        Screen.Button(TEXT("CLOSEWIN"), Close.Min);
        Screen.Picture(TEXT("SB1"), {308,26});
        Screen.Button(TEXT("UPARROW"), {308,16});
        Screen.Button(TEXT("DNARROW"), {308,87});
        Screen.Button(TEXT("SAYBUTN"), {214,97});
        const auto Lines = NativeWadCom::ForClass(Player->GetCharacterClass());
        const auto& Font = ClassicData->Tiny;
        const int32 Rows = NativeWadCom::VisibleRows(Font.Height);
        DrawTextScrollbar({308,26},60,Lines.Num(),Rows,ComScroll,[this](int32 First){ ComScroll = First; });
        FWadFormField{214,16,306,95}.Draw(*Canvas,Font,Screen.TextPalette,TEXT(""),Screen.Layout.Origin,Screen.Layout.Scale,Rows);
        for (int32 I=ComScroll; I<FMath::Min(Lines.Num(),ComScroll+Rows); ++I)
        {
            const double Y = 17 + (I-ComScroll)*Font.Height;
            if (I == ComSelection) { Screen.Rect({{215,Y},{306,Y+Font.Height}},Screen.Color(67)); }
            DrawWadBitmapText(*Canvas, Font, Screen.TextPalette, Lines[I].Caption,
                Screen.Layout.At({215,Y}), Screen.Layout.Scale, 91, 1, 0, false, I == ComSelection ? 31 : 210, true);
        }
        const bool bCursor = FMath::Fmod(GetWorld()->GetRealTimeSeconds(),1.0) < 0.6;
        FWadFormField{214,111,314,148}.Draw(*Canvas,Font,Screen.TextPalette,ComDraft + (bCursor ? TEXT("_") : TEXT("")),
            Screen.Layout.Origin,Screen.Layout.Scale,5);
        return;
    }
    if (Form == EForm::Finances && Travel)
    {
        Screen.Picture(TEXT("MONBAR2"), {209, 0});
        Screen.Button(TEXT("CLOSEWIN"), Close.Min);
        for (int32 Row = 0; Row < UE_ARRAY_COUNT(CoinButtons); ++Row)
        {
            const int32 Type = 106 - 2 * Row;
            for (bool bBank : {false, true})
            {
                const int64 Coins = bBank ? Travel->Quest.BankCopper : Travel->Quest.GetWalletCopper();
                NativeWadForm::Money(Row, bBank).Draw(*Canvas, ClassicData->Medium, Screen.TextPalette,
                    LexToString(NativeWadRules::CoinDenominationCount(Coins, Type)), Screen.Layout.Origin, Screen.Layout.Scale);
            }
            for (int32 Column = 0; Column < UE_ARRAY_COUNT(CoinButtons[Row]); ++Column)
            {
                Screen.Button(CoinButtons[Row][Column], CoinButtonPosition(Row, Column));
            }
        }
        return;
    }
    if (Form == EForm::Ammo)
    {
        Screen.Picture(TEXT("AMMBAR"), {209, 0});
        Screen.Button(TEXT("CLOSEWIN"), Close.Min);
        for (int32 Index = 0; Index < UE_ARRAY_COUNT(NativeWadRules::CrossbowAmmo); ++Index)
        {
            const int32 Y = 18 + Index * 19;
            const auto& Ammo = NativeWadRules::CrossbowAmmo[Index];
            NativeWadForm::Ammo(Index,false).Draw(*Canvas,ClassicData->Tiny,Screen.TextPalette,
                Ammo.Name, Screen.Layout.Origin, Screen.Layout.Scale);
            NativeWadForm::Ammo(Index,true).Draw(*Canvas,ClassicData->Tiny,Screen.TextPalette,
                FString::FromInt(Player->GetAmmoCount(Index)), Screen.Layout.Origin, Screen.Layout.Scale);
            if (Player->GetAmmoReserve(Index) > 0)
            {
                Screen.Button(TEXT("AMMGET"), {214, double(Y + 8)});
            }
            Screen.Button(Index == Player->GetSelectedAmmo() ? TEXT("AMMSELDN") : TEXT("AMMSELUP"), {296, double(Y)});
        }
        return;
    }

    Screen.Picture(TEXT("INVBAR3"), {209, 0});
    Screen.Button(TEXT("2EQBUTN"), BagEquipmentButton.Min);
    const FInventoryView View(*Player, *ClassicData, true, Player->GetMouseHandSlot());
    const int32 Pages = View.PageCount();
    InventoryPage=Player->GetBagPage();
    NativeWadInventoryView::DrawBagPage(*Canvas,*Player,*ClassicData,Screen.Layout.Origin,Screen.Layout.Scale,InventoryPage,Screen.TextPalette);
    FVector2D Cursor(-1, -1);
    if (const APlayerController* Controller = GetOwningPlayerController();
        Controller && Controller->GetMousePosition(Cursor.X, Cursor.Y))
    {
        Cursor = (Cursor - Screen.Layout.Origin) / Screen.Layout.Scale;
    }
    int32 InspectedSlot = Player->GetSelectedInventorySlot();
    for(const auto& Item:View.Cells)
    {
        if(Item.Page==InventoryPage&&Item.Box().IsInside(Cursor)){InspectedSlot=Item.FirstSlot;}
    }
    if (Ready.IsInside(Cursor))
    {
        InspectedSlot = Player->GetReadySlot();
    }
    if (!bTown && Player->GetCarriedItems().IsValidIndex(InspectedSlot))
    {
        Screen.Rect({{6, 129}, {205, 149}}, FLinearColor(0.01, 0.01, 0.01, 0.92));
        FString Description = Player->GetInventoryItemDescription(Player->GetCarriedItems()[InspectedSlot]);
        if (Player->IsWornInventorySlot(InspectedSlot))
        {
            Description += TEXT(" (WORN)");
        }
        Screen.Text(Description, 9, 132, 193, 2);
    }
    Screen.Button(TEXT("CLOSEWIN"), Close.Min);
    Screen.Button(TEXT("LTARROW"), PreviousPage.Min);
    Screen.Button(TEXT("RTARROW"), NextPage.Min);
    NativeWadForm::Load.Draw(*Canvas,ClassicData->Tiny,Screen.TextPalette,
        bKnownWeight ? FString::Printf(TEXT("LOAD:%3.1f kg"),Weight/10.0) : FString(TEXT("LOAD: --")),
        Screen.Layout.Origin,Screen.Layout.Scale);
    NativeWadForm::Page.Draw(*Canvas,ClassicData->Tiny,Screen.TextPalette,
        FString::Printf(TEXT("PG:%d/%d"), InventoryPage + 1, Pages), Screen.Layout.Origin, Screen.Layout.Scale);
}
