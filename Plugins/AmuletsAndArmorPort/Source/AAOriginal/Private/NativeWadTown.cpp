#include "NativeWadTown.h"
#include "NativeWadOptions.h"
#include "NativeWadGameplayRng.h"
#include "NativeWadTextPalette.h"
#include "NativeWadFormField.h"
#include "NativeWadTownLedger.h"
#include "NativeWadCoop.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"

#include "CanvasItem.h"
#include "Misc/ScopeExit.h"
#include "Engine/Canvas.h"
#include "Engine/GameInstance.h"
#include "Engine/Texture2D.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Misc/PackageName.h"
#include "NativeWadCheckpoint.h"
#include "NativeWadHudData.h"
#include "NativeWadInventoryView.h"
#include "NativeWadStockLayout.h"
#include "NativeWadIdentification.h"
#include "TextureResource.h"

namespace
{
    constexpr int32 ScreenWidth = 320;
    constexpr int32 ScreenHeight = 200;
    constexpr int32 AtlasColumns = 16;
    constexpr int32 GlyphWidth = 8;
    constexpr int32 TextBrown = 211;
    constexpr int32 NotesWidth = NativeWadForm::Notes.Width();
    constexpr int32 NotesRows = 9;
    constexpr int32 ResultWidth = NativeWadForm::Result.Width();
    constexpr int32 ResultRows = 9;
    constexpr int32 DialogueWidth = NativeWadForm::Dialogue.Width();
    constexpr int32 DialogueRows = 17;

    UNativeWadTravelState* TownTravel(const UWorld& World)
    {
        UGameInstance* Instance = World.GetGameInstance();
        return Instance ? Instance->GetSubsystem<UNativeWadTravelState>() : nullptr;
    }

    ANativeWadTownHUD* TownHUD(ANativeWadPlayer& Player)
    {
        APlayerController* Controller = Player.GetController<APlayerController>();
        return Controller ? Controller->GetHUD<ANativeWadTownHUD>() : nullptr;
    }

    int32 QuestDestination(const FWadTownQuest& Quest, const FWadQuestProgress& Progress)
    {
        const int32 Resume = Progress.ResumeMaps.FindRef(Progress.Selected);
        return Quest.Maps.Contains(Resume) ? Resume : Quest.Maps[0];
    }

    struct FTownButton
    {
        const TCHAR* Picture;
        int32 X;
        int32 Y;
    };

    constexpr FTownButton QuestButton{TEXT("QUEST"), 6, 17};
    constexpr FTownButton InnButton{TEXT("INN"), 57, 17};
    constexpr FTownButton RoomButtons[] = {
        {TEXT("ROOMBTN1"), 45, 24}, {TEXT("ROOMBTN2"), 45, 52},
        {TEXT("ROOMBTN3"), 45, 80}, {TEXT("ROOMBTN4"), 45, 108}
    };
    constexpr int32 RoomPrices[] = {0, 200, 1000, 2000};
    constexpr const TCHAR* RoomPriceLabels[] = {TEXT("Free"), TEXT("2 gold"), TEXT("1 platinum"), TEXT("2 platinum")};
    constexpr FTownButton StoreButton{TEXT("STORE"), 107, 17};
    constexpr FTownButton BankButton{TEXT("BANK"), 157, 17};
    constexpr FTownButton LastButton{TEXT("LAST"), 41, 35};
    constexpr FTownButton NextButton{TEXT("NEXT"), 188, 35};
    constexpr FTownButton UpButton{TEXT("UPARROW"), 200, 64};
    constexpr FTownButton DownButton{TEXT("DNARROW"), 200, 129};
    constexpr FTownButton AcceptButton{TEXT("ACCEPT"), 88, 162};
    constexpr FTownButton CancelButton{TEXT("CANCEL"), 172, 162};
    constexpr FTownButton OkButton{TEXT("OK"), 131, 129};
    constexpr FTownButton DialogueUp{TEXT("BULLUP"), 279, 21};
    constexpr FTownButton DialogueDown{TEXT("BULLDN"), 279, 149};
    constexpr FTownButton ResultUp{TEXT("BULLUP"), 280, 54};
    constexpr FTownButton ResultDown{TEXT("BULLDN"), 280, 116};
    constexpr FTownButton ServiceClose{TEXT("CLOSEWIN"), 196, 5};
    constexpr FTownButton StockPrevious{TEXT("LTARROW"), 64, 126};
    constexpr FTownButton StockNext{TEXT("RTARROW"), 74, 126};
    constexpr int32 Coins[] = {1000, 100, 10, 1};
    constexpr int32 ShopColumns = 6;
    constexpr int32 SlotWidth = 17;
    constexpr int32 SlotHeight = 14;

    int32 StockRows(bool bBank) { return bBank ? 3 : 7; }
    int32 StockTop(bool bBank) { return bBank ? 82 : 26; }

    FTownButton CoinButton(int32 Row, bool bWithdraw)
    {
        return {bWithdraw ? TEXT("RTARROW") : TEXT("LTARROW"), bWithdraw ? 131 : 119, 32 + Row * 11};
    }

    const TCHAR* StockCategory(int32 Category)
    {
        static const TCHAR* Names[]={TEXT("Weapons"),TEXT("Armor"),TEXT("Amulets"),TEXT("Rings"),TEXT("Potions"),TEXT("Wands"),
            TEXT("Scrolls"),TEXT("Food Items"),TEXT(""),TEXT("Assorted Items"),TEXT(""),TEXT("Bolts"),TEXT("Arrows")};
        return Category>=0&&Category<UE_ARRAY_COUNT(Names)?Names[Category]:TEXT("");
    }

    int64 CoinCount(int64 Total, int32 Row)
    {
        return NativeWadRules::CoinDenominationCount(Total, 106 - 2 * Row);
    }

    FString FormatMoney(int64 Amount)
    {
        FString Result;
        const TCHAR Currency[] = TEXT("pgsc");
        for (int32 Row = 0; Row < UE_ARRAY_COUNT(Coins); ++Row)
        {
            if (const int64 Count = CoinCount(Amount, Row); Count > 0)
            {
                Result += FString::Printf(TEXT("%lld%c "), Count, Currency[Row]);
            }
        }
        return Result.IsEmpty() ? FString(TEXT("0c")) : Result.TrimEnd();
    }

    TArray<int32> AvailableStock(const UNativeWadTownData& Content, int32 Tier, bool bBank)
    {
        TArray<int32> Types;
        for (const auto& [Type, RequiredTier] : bBank ? Content.BankStock : Content.StoreStock)
        {
            if (Tier >= RequiredTier)
            {
                Types.Add(Type);
            }
        }
        Types.Sort();
        return Types;
    }

    FWadStockLayout StockLayout(const UNativeWadTownData& Content,int32 Tier,bool bBank)
    {
        TArray<FWadStockItem> Items;const auto* Catalog=UNativeWadHudData::LoadCatalog();
        if(Catalog)
        {
            for(int32 Type:AvailableStock(Content,Tier,bBank))
            {
                const auto* Rules=Catalog->ItemDetails.Find(Type);
                Items.Add({Type,Rules?Rules->SourceCategory:13,Catalog->GetItemBitmapSize(Type)});
            }
        }
        FWadStockLayout Layout;
        if(!Layout.Build(Items,StockRows(bBank))){UE_LOG(LogTemp,Error,TEXT("Original merchant stock does not fit its source grid height."));}
        return Layout;
    }

    FString ShopItemName(const ANativeWadPlayer& Player, int32 Type)
    {
        // CONTROL.C's merchant preview reveals stock temporarily without teaching the type to the character.
        const FString Description = Player.GetInventoryItemDescription(Type, true);
        FString Name;
        return Description.Split(TEXT(" ["), &Name, nullptr) ? Name : Description;
    }

    int32 ResaleValue(const FWadInventoryDetails& Item, int32 Type, bool bBank)
    {
        if ((bBank && !Item.bBankBuys) || (!bBank && !Item.bStoreBuys) || (Type >= 300 && Type <= 317))
        {
            return 0;
        }
        if (Type == 60 || Type == 117) { return 1000; }
        const bool bTreasure = (Type >= 110 && Type <= 113) || Type == 56 || Type == 412 || Type == 413
            || Type == 414 || Type == 425 || Type == 433;
        return bTreasure ? Item.ValueCopper : Item.ValueCopper / 3;
    }

    struct FTownLayout
    {
        FTownLayout(double Width, double Height)
            : Scale(FMath::Min(Width / ScreenWidth, Height / ScreenHeight))
            , Origin((Width - ScreenWidth * Scale) * 0.5, (Height - ScreenHeight * Scale) * 0.5)
        {
        }

        FVector2D At(double X, double Y) const { return Origin + FVector2D(X, Y) * Scale; }

        double Scale;
        FVector2D Origin;
    };

    struct FTownGlyph
    {
        uint8 Glyph;
        uint8 PaletteIndex;
    };

    struct FTownTextLine
    {
        TArray<FTownGlyph> Glyphs;
        int32 Width = 0;
    };

    TArray<FTownTextLine> WrapTownText(const FString& Text, const FWadTownFont& Font, int32 MaxWidth, uint8 Ink = TextBrown)
    {
        // MESSAGE.C maps the form's ^nnn markers to entries in GAME.PAL.
        constexpr uint8 Colors[] = {0,31,16,160,164,144,148,211,82,128,132,177,182,34,36,38,40,42,
            226,227,228,229,230,231,232,233,234,235,236,237,238,99,240,241,242,243,247,248,208,99};
        TArray<FTownTextLine> Lines;
        FTownTextLine* Line = &Lines.AddDefaulted_GetRef();
        TArray<FTownGlyph> Word;
        int32 WordWidth = 0;
        uint8 Color = Ink;
        const auto FinishWord = [&]
        {
            if (Line->Width && Line->Width + WordWidth > MaxWidth)
            {
                Line = &Lines.AddDefaulted_GetRef();
            }
            Line->Glyphs.Append(Word);
            Line->Width += WordWidth;
            Word.Reset();
            WordWidth = 0;
        };
        for (int32 Index = 0; Index < Text.Len(); ++Index)
        {
            const TCHAR Char = Text[Index];
            if (Char == '^' && Index + 3 < Text.Len() && FChar::IsDigit(Text[Index + 1])
                && FChar::IsDigit(Text[Index + 2]) && FChar::IsDigit(Text[Index + 3]))
            {
                const int32 Marker = (Text[Index + 1] - '0') * 100 + (Text[Index + 2] - '0') * 10 + Text[Index + 3] - '0';
                Color = Marker < UE_ARRAY_COUNT(Colors) ? Colors[Marker] : Ink;
                Index += 3;
            }
            else if (Char == '\n')
            {
                FinishWord();
                Line = &Lines.AddDefaulted_GetRef();
            }
            else if (Char == ' ' || Char == '\t')
            {
                FinishWord();
                const int32 Spaces = Char == '\t' ? 3 : 1;
                for (int32 Space = 0; Space < Spaces; ++Space)
                {
                    if (Line->Width + Font.Widths[' '] <= MaxWidth)
                    {
                        Line->Glyphs.Add({' ', Color});
                        Line->Width += Font.Widths[' '];
                    }
                }
            }
            else
            {
                const uint8 Glyph = Char <= 255 ? uint8(Char) : uint8('?');
                if (WordWidth + Font.Widths[Glyph] > MaxWidth)
                {
                    FinishWord();
                }
                Word.Add({Glyph, Color});
                WordWidth += Font.Widths[Glyph];
            }
        }
        FinishWord();
        return Lines;
    }

    struct FTownCanvas
    {
        UCanvas& Canvas;
        const UNativeWadTownData& Data;
        FTownLayout Layout;
        TArray<FColor> TextPalette;
        ANativeWadTownHUD& HUD;

        void Tile(const UTexture2D& Image, int32 X, int32 Y, FVector2D Size, const FLinearColor& Color,
            FVector2D UV = FVector2D::ZeroVector, FVector2D UVEnd = FVector2D(1, 1)) const
        {
            FCanvasTileItem Item(Layout.At(X, Y), Image.GetResource(), Size * Layout.Scale, UV, UVEnd, Color);
            Item.BlendMode = SE_BLEND_Translucent;
            Canvas.DrawItem(Item);
        }

        void Picture(FName Name, int32 X, int32 Y, bool bCentered = false) const
        {
            if (const UTexture2D* Image = Data.Pictures.FindRef(Name))
            {
                const FVector2D Size(Image->GetSizeX(), Image->GetSizeY());
                Tile(*Image, bCentered ? X - int32(Size.X) / 2 : X, bCentered ? Y - int32(Size.Y) / 2 : Y,
                    Size, FLinearColor::White);
            }
        }

        void Button(const FTownButton& Button) const
        {
            if (const auto* Image = Data.Pictures.FindRef(Button.Picture).Get())
            {
                const FVector2D Size(Image->GetSizeX(), Image->GetSizeY());
                const int32 Down = HUD.DrawButtonDown(Button.Picture, {double(Button.X),double(Button.Y)}, Size) ? 1 : 0;
                Tile(*Image, Button.X + Down, Button.Y + Down, Size, Down ? FLinearColor(0.6f,0.6f,0.6f) : FLinearColor::White);
            }
        }

        void Text(const FString& Value, const FWadTownFont& Font, int32 X, int32 Y,
            int32 Width, int32 Rows = 1, int32 Scroll = 0, bool bCenter = false) const
        {
            DrawWadBitmapText(Canvas, Font, TextPalette, Value, Layout.At(X, Y), Layout.Scale, Width, Rows, Scroll, bCenter, TextBrown);
        }

        void MessageBar(FString Value) const
        {
            // Only the most recent feedback goes in the original single-line field.
            int32 Break = INDEX_NONE;
            if (Value.FindLastChar(TEXT('\n'), Break)) { Value.RightChopInline(Break + 1); }
            const bool bLong = Data.Medium.Widths.Num() == 256 && WrapTownText(Value, Data.Medium, 201).Num() > 1;
            FormField(Value, bLong ? Data.Tiny : Data.Medium, 6, 139, 206, 148);
        }

        void FormField(const FString& Value, const FWadTownFont& Font, int32 X, int32 Y, int32 Right, int32 Bottom) const
        {
            FormField(Value, Font, {X, Y, Right, Bottom});
        }

        void FormField(const FString& Value, const FWadTownFont& Font, const FWadFormField& Box,
            int32 Rows = 1, int32 Scroll = 0) const
        {
            Box.Draw(Canvas, Font, TextPalette, Value, Layout.Origin, Layout.Scale, Rows, Scroll);
        }
    };

    bool ContainsButton(const UNativeWadTownData& Data, const FVector2D& Point, const FTownButton& Button)
    {
        const UTexture2D* Texture = Data.Pictures.FindRef(Button.Picture);
        const FVector2D Corner(Button.X, Button.Y);
        if (!Texture) { return false; }
        FIntPoint Size(Texture->GetSizeX(),Texture->GetSizeY());
#if WITH_EDITORONLY_DATA
        // Editor command-line reviews can have source art without initialized
        // render platform data. Preserve the original bitmap hit bounds there.
        if (Size.X<=0 || Size.Y<=0) { Size={int32(Texture->Source.GetSizeX()),int32(Texture->Source.GetSizeY())}; }
#endif
        return Size.X>0 && Size.Y>0 && FBox2D(Corner, Corner+FVector2D(Size)).IsInside(Point);
    }

    FString ResultText(const FWadTownQuest& Quest, bool bSucceeded, int32 Page)
    {
        if (!bSucceeded)
        {
            return Page == 0 ? Quest.Failure : TEXT("^005You have failed your quest.");
        }
        switch (Page)
        {
        case 0: return Quest.Success;
        case 1: return TEXT("^036Your quest has been completed!");
        case 2: return !Quest.bKeepItem ? Quest.TurnInMessage : FString();
        case 3: return Quest.Gold > 0 ? Quest.GoldMessage : FString();
        case 4: return Quest.Experience > 0 ? FString::Printf(TEXT("^009You have gained ^018%d ^009experience!"), Quest.Experience) : FString();
        default: return FString();
        }
    }

    FString QuestNotes(const FWadTownQuest& Quest, int32 Destination)
    {
        const int32 Completed = Quest.Maps.IndexOfByKey(Destination);
        FString Notes = Quest.Description + FString::Printf(TEXT("^007     Number of maps :\t^009%d\n"), Quest.Maps.Num());
        if (Completed <= 0)
        {
            Notes += TEXT("^007     Quest is currently :\t^009Available\n");
        }
        else
        {
            Notes += FString::Printf(TEXT("^007     Quest is currently :\t^005In progress\n^007     Maps Completed:\t^009%d of %d\n"),
                Completed, Quest.Maps.Num());
        }
        Notes += TEXT("\n") + Quest.NotesHeading;
        for (int32 Index = Completed - 1; Index >= 0; --Index)
        {
            Notes += FString::Printf(TEXT("^011Notes for map %d:\n%s\n\n~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~\n^007"),
                Index + 1, *Quest.MapNotes[Index]);
        }
        return Notes;
    }
}

int32 NativeWadTown::MapNumber(const FString& LevelPackage)
{
    const FString Name = FPackageName::GetShortName(LevelPackage);
    int32 Number = 0;
    return Name.StartsWith(TEXT("L")) && LexTryParseString(Number, *Name.Mid(1)) && Number > 0 ? Number : 0;
}

FString NativeWadTown::MapPackage(int32 Number)
{
    return FString::Printf(TEXT("/Game/Maps/L%d"), Number);
}

const UNativeWadTownData* NativeWadTown::FindContent(const UWorld& World)
{
    const TActorIterator<ANativeWadTownContent> Content(&World);
    return Content ? Content->Data.Get() : nullptr;
}

ANativeWadTownGameMode::ANativeWadTownGameMode()
{
    HUDClass = ANativeWadTownHUD::StaticClass();
}

bool ANativeWadPlayer::IsInWadTown() const
{
    if (GetNetMode()==NM_Client) { return GetWorld()->RemovePIEPrefix(GetWorld()->GetMapName())==TEXT("WadTown"); }
    return GetWorld()->GetAuthGameMode<ANativeWadTownGameMode>() != nullptr;
}

void ANativeWadPlayer::CompleteTownArrival()
{
    UNativeWadTravelState* Travel = TownTravel(*GetWorld());
    if (!Travel || Travel->ArrivingFromMap == 0)
    {
        return;
    }
    const UNativeWadTownData* Content = NativeWadTown::FindContent(*GetWorld());
    if (!Content)
    {
        return;
    }
    const int32 From = Travel->ArrivingFromMap;
    Travel->ArrivingFromMap = 0;
    Travel->QuestStartCheckpoint.Reset();
    FWadQuestProgress& Progress = Travel->Quest;
    int32 Index = Progress.Active;
    Progress.Active = INDEX_NONE;
    if (Index == INDEX_NONE)
    {
        // Older checkpoints and standalone map starts do not have a selected adventure.
        Index = Content->Quests.IndexOfByPredicate([From](const FWadTownQuest& Quest) { return Quest.Maps.Last() == From; });
    }
    if (!Content->Quests.IsValidIndex(Index) || !Content->Quests[Index].Maps.Contains(From))
    {
        return;
    }
    const FWadTownQuest& Quest = Content->Quests[Index];
    Progress.Selected = Index;
    Progress.ResumeMaps.Remove(Index);
    Progress.ResultQuest = Index;
    Progress.bSucceeded = GetNetMode()==NM_Standalone ? (Quest.QuestItem == 0 || GetItemCount(Quest.QuestItem) > 0)
        : NativeWadCoop::CompleteQuest(*this,Quest.QuestItem,Quest.bKeepItem);
    Progress.bShowResult = true;
    if (Progress.bSucceeded)
    {
        if (GetNetMode()!=NM_Standalone) { NativeWadCoop::AwardParty(*this,Quest.Gold,Quest.Experience); }
        else if (!Quest.bKeepItem && Quest.QuestItem != 0)
        {
            ConsumeItem(Quest.QuestItem);
        }
        Progress.Gold = int32(FMath::Min(int64(Progress.Gold) + Quest.Gold, int64(MAX_int32)));
        Progress.ShopTier = FMath::Max(Progress.ShopTier, Index + 1);
        if (Quest.Experience > 0)
        {
            AwardExperience(Quest.Experience);
        }
    }
    UE_LOG(LogTemp, Display, TEXT("WAD quest %d concluded at L%d. Success=%d, gold=%d."),
        Index, From, Progress.bSucceeded, Progress.Gold);
}

void ANativeWadPlayer::TownSelectPrevious() { if (auto* HUD = TownHUD(*this)) { HUD->SelectQuest(-1); } }
void ANativeWadPlayer::TownSelectNext() { if (auto* HUD = TownHUD(*this)) { HUD->SelectQuest(1); } }
void ANativeWadPlayer::TownQuest() { if (auto* HUD = TownHUD(*this)) { HUD->OpenQuest(); } }
void ANativeWadPlayer::TownCharacter() { if (auto* HUD = TownHUD(*this)) { HUD->OpenCharacterRoster(); } }
void ANativeWadPlayer::TownConfirm()
{
    if (auto* HUD = TownHUD(*this))
    {
        if (!HUD->AllowsBannerInput()) { HUD->ConfirmAction(); }
        else if (NativeWadOptions::GetGameplayKey(TEXT("CastSpell")) == EKeys::Enter) { CastRejuvenate(); }
    }
}
void ANativeWadPlayer::TownCancel() { if (auto* HUD = TownHUD(*this)) { HUD->CancelAction(); } }
void ANativeWadPlayer::TownScrollUp() { if (auto* HUD = TownHUD(*this)) { HUD->Scroll(-1); } }
void ANativeWadPlayer::TownScrollDown() { if (auto* HUD = TownHUD(*this)) { HUD->Scroll(1); } }
void ANativeWadPlayer::TownInn() { if (auto* HUD = TownHUD(*this)) { HUD->OpenService(TEXT("Inn")); } }
void ANativeWadPlayer::TownInnCommons() { if (auto* HUD = TownHUD(*this)) { HUD->RentRoom(0); } }
void ANativeWadPlayer::TownInnLarge() { if (auto* HUD = TownHUD(*this)) { HUD->RentRoom(2); } }
void ANativeWadPlayer::TownInnSuite() { if (auto* HUD = TownHUD(*this)) { HUD->RentRoom(3); } }
void ANativeWadPlayer::TownStore()
{
    if (auto* HUD = TownHUD(*this); HUD && !HUD->RentRoom(1))
    {
        HUD->OpenService(TEXT("Store"));
    }
}
void ANativeWadPlayer::TownBank() { if (auto* HUD = TownHUD(*this)) { HUD->OpenService(TEXT("Bank")); } }

bool ANativeWadPlayer::RentWadRoom(int32 Room)
{
    if (!HasAuthority()) { return RequestInventoryAction(EInventoryAction::RentRoom, Room); }
    NativeWadTownLedger::FTransaction Transaction(*this,TEXT("inn_room"),false,Room,
        Room >= 0 && Room < UE_ARRAY_COUNT(RoomPrices) ? RoomPrices[Room] : 0);
    UNativeWadTravelState* Travel = NativeWadCoop::State(*this);
    if (IsDefeated() || !IsInWadTown() || !Travel || Travel->Quest.bShowResult || Room < 0 || Room >= UE_ARRAY_COUNT(RoomPrices))
    {
        return false;
    }
    const int64 Wallet = Travel->Quest.GetWalletCopper();
    if (Wallet < RoomPrices[Room])
    {
        ShowInteractionMessage(TEXT("You cannot afford that room."));
        return false;
    }
    Travel->Quest.SetWalletCopper(Wallet - RoomPrices[Room]);
    if (Room > 0)
    {
        constexpr int32 RecoveryDivisors[] = {1, 4, 3, 1};
        Health = FMath::Min(MaxHealth, Health + MaxHealth / RecoveryDivisors[Room]);
        Mana = FMath::Min(MaxMana, Mana + MaxMana / RecoveryDivisors[Room]);
        Food = FMath::Min(NativeWadRules::MaxFood, Food + (Room == 1 ? 1000 : 2000));
        Water = FMath::Min(NativeWadRules::MaxFood, Water + (Room == 1 ? 1000 : 2000));
        PoisonLevel = Room == 3 ? 0 : Room == 2 ? PoisonLevel / 2 : PoisonLevel;
    }
    // Only the leader can checkpoint a cooperative rest. A guest cannot
    // trigger a party-wide save or overwrite a single-player character.
    const bool bSaved = GetNetMode() == NM_Standalone ? SaveWadCheckpoint()
        : IsLocallyControlled() && SaveCoopCampaign();
    ShowInteractionMessage(bSaved ? TEXT("Rested at the inn. Checkpoint saved.") : TEXT("Rested at the inn."));
    Transaction.Accept();
    return true;
}

bool ANativeWadPlayer::CanChooseWadClass() const
{
    if (GetNetMode()!=NM_Standalone) { return bCreatingCoopCharacter; }
    const UNativeWadTravelState* Travel = TownTravel(*GetWorld());
    return !IsDefeated() && IsInWadTown() && !bWadCharacterCreated && Experience == 0 && CharacterLevel == 1 && Travel
        && Travel->Quest.Active == INDEX_NONE && Travel->VisitedLevels.IsEmpty();
}

bool ANativeWadPlayer::ChooseWadClass(int32 Index)
{
    if(!NativeWadGameplayRng::HasAuthority(this)||NativeWadGameplayRng::IsRestorePending(this)){return false;}
    using namespace NativeWadRules;
    if (Index < 0 || Index >= UE_ARRAY_COUNT(CharacterClasses) || !CanChooseWadClass())
    {
        return false;
    }
    const UNativeWadHudData* Catalog = UNativeWadHudData::LoadCatalog();
    if (!Catalog || !Catalog->StartingEquipment.IsValidIndex(Index))
    {
        ShowInteractionMessage(TEXT("Starting equipment is unavailable."));
        return false;
    }
    if(!EnsureCarriedObjectData()){return false;}
    TArray<int32> StarterItems=Catalog->StartingEquipment[Index].Items;
    StarterItems.Add(StartingWaterGourd);
    for(int32 FoodIndex=0;FoodIndex<5;++FoodIndex)
    {StarterItems.Add(StartingFoods[NativeWadGameplayRng::Range(this,EWadGameplayRng::Character,0,UE_ARRAY_COUNT(StartingFoods)-1)]);}
    StarterItems.Add(NativeWadIdentification::AllScroll);
    FWadCarriedObjectState StarterData=CarriedObjectData;
    for(int32 Type:StarterItems){if(!StarterData.Append(Type)){return false;}}
    const FWadCharacterClass& Class = CharacterClasses[Index];
    bDefeated = false;
    CharacterClass = Index;
    FMemory::Memcpy(Attributes, Class.Base, sizeof(Attributes));
    MaxMana = Mana = Class.Base[MagicAttribute] * 100;
    MaxHealth = Health = (10 + Class.Base[ConstitutionAttribute] / 2) * 100;
    const FWadStartingEquipment& Equipment = Catalog->StartingEquipment[Index];
    CarriedItems.Append(StarterItems);
    CarriedObjectData=MoveTemp(StarterData);
    if (auto* Travel = GetCoopState())
    {
        Travel->Quest.SetWalletCopper(FMath::Min(FWadQuestProgress::WalletLimit,
            Travel->Quest.GetWalletCopper() + NativeWadIdentification::CommonStarterCopper));
    }
    ReadySlot = SelectedInventorySlot = INDEX_NONE;
    for (int32& Slot : WornSlots)
    {
        Slot = INDEX_NONE;
    }
    for (int32& Slot : JewelrySlots) { Slot = INDEX_NONE; }
    SuppressedFlightEquipment.Reset();
    for (int32 Ammo = 0; Ammo < UE_ARRAY_COUNT(AmmoReserve); ++Ammo)
    {
        AmmoReserve[Ammo] = Equipment.Ammo.IsValidIndex(Ammo) ? Equipment.Ammo[Ammo] : 0;
    }
    InitializeCreationBagLayout();
    for (int32 Slot = 0; Slot < CarriedItems.Num(); ++Slot)
    {
        const FWadInventoryDetails* Item = GetItemRules(CarriedItems[Slot]);
        if (!Item || !CanUseWadItem(CarriedItems[Slot]))
        {
            continue;
        }
        if (Item->ArmorSlot >= 0 && Item->ArmorSlot < EquipmentSlotCount)
        {
            EquipArmor(Slot, *Item);
        }
        else if (Item->JewelrySlot != INDEX_NONE) { EquipJewelry(Slot, *Item); }
        else if (ReadySlot == INDEX_NONE && (Item->WeaponDamage > 0 || CarriedItems[Slot] == Crossbow))
        {
            ReadySlot = Slot;
        }
    }
    // INVENTOR.C gives every new character the introduction, spell index
    // and their school's starter pages. Do this before the first slot save.
    auto& Pages = GetCoopState()->JournalPages;
    const auto GrantPage = [&](int32 Id)
    {
        if (UTexture2D* Page = Catalog->JournalPageCatalog.FindRef(Id)) { Pages.Add(Id, Page); }
    };
    for (int32 Id = 0; Id < 23; ++Id) { GrantPage(Id); }
    GrantPage(99);
    switch (SchoolForClass(Index))
    {
    case ESpellSchool::Mage:
        for (int32 Id : {100,101,102,104,105,106,109,110,111}) { GrantPage(Id); }
        break;
    case ESpellSchool::Cleric:
        for (int32 Id : {300,305,306,307,308,309}) { GrantPage(Id); }
        break;
    case ESpellSchool::Arcane:
        for (int32 Id : {202,204,206,208}) { GrantPage(Id); }
        break;
    default: break;
    }
    bWadCharacterCreated = true;
    InitializeItemIdentification(true);
    ShowInteractionMessage(FString::Printf(TEXT("Starting as a %s."), Class.Name));
    return true;
}

bool ANativeWadPlayer::TradeWadTownItem(int32 Selection, bool bSelling, bool bBank)
{
    if (!HasAuthority())
    {
        using E = EInventoryAction;
        return RequestInventoryAction(bBank ? (bSelling ? E::BankSell : E::BankBuy)
            : (bSelling ? E::StoreSell : E::StoreBuy), Selection);
    }
    NativeWadTownLedger::FTransaction Transaction(*this,bSelling?TEXT("sale"):TEXT("purchase"),bBank,Selection);
    UNativeWadTravelState* Travel = NativeWadCoop::State(*this);
    const UNativeWadTownData* Content = NativeWadTown::FindContent(*GetWorld());
    if (IsDefeated() || !IsInWadTown() || !Travel || !Content || Travel->Quest.bShowResult || Selection == INDEX_NONE
        || (bSelling && !CarriedItems.IsValidIndex(Selection)))
    {
        return false;
    }
    FWadQuestProgress& Progress = Travel->Quest;
    const int32 Type = bSelling ? CarriedItems[Selection] : Selection;
    const FWadInventoryDetails* Rules = GetItemRules(Type);
    if (!Rules)
    {
        return false;
    }
    if (bSelling)
    {
        const int32 Price = ResaleValue(*Rules, Type, bBank);
        if (Price <= 0 || Progress.GetWalletCopper() > FWadQuestProgress::WalletLimit - Price || !RemoveInventorySlot(Selection))
        {
            ShowInteractionMessage(TEXT("The shop cannot buy that item."));
            return false;
        }
        Progress.SetWalletCopper(Progress.GetWalletCopper() + Price);
        ShowInteractionMessage(FString::Printf(TEXT("Sold for %s"), *FormatMoney(Price)));
        Transaction.Accept();
        return true;
    }
    if (GetMouseHandItem() != 0) { return false; }
    const int32* Tier = (bBank ? Content->BankStock : Content->StoreStock).Find(Type);
    if (!Tier || Progress.ShopTier < *Tier || Rules->ValueCopper < 0)
    {
        return false;
    }
    if (Progress.GetWalletCopper() < Rules->ValueCopper)
    {
        ShowInteractionMessage(TEXT("You need more coins in your purse."));
        return false;
    }
    EnsureBagLayout();
    if(!EnsureCarriedObjectData()||!BagLayout.AddSlot()){return false;}
    const int32 Slot=CarriedItems.Num();
    if(!AppendCarriedObject(Type)){BagLayout.RemoveAt(Slot);return false;}
    SelectedInventorySlot = Slot;
    Progress.SetWalletCopper(Progress.GetWalletCopper() - Rules->ValueCopper);
    // STORE.C identifies the exact purchased type after the transaction succeeds.
    IdentifyItemType(Type);
    ShowInteractionMessage(FString::Printf(TEXT("Bought for %s"), *FormatMoney(Rules->ValueCopper)));
    Transaction.Accept();
    return true;
}

bool ANativeWadPlayer::TransferWadBankCoin(int32 Row, bool bWithdraw)
{
    if (!HasAuthority())
    {
        return RequestInventoryAction(bWithdraw ? EInventoryAction::Withdraw : EInventoryAction::Deposit, Row);
    }
    auto* Travel = NativeWadCoop::State(*this);
    if (!Travel || !IsInWadTown() || IsDefeated() || Travel->Quest.bShowResult || Row < 0 || Row >= UE_ARRAY_COUNT(Coins))
    { return false; }
    auto& Progress = Travel->Quest;
    const int64 Wallet = Progress.GetWalletCopper();
    NativeWadTownLedger::FTransaction Transaction(*this, bWithdraw ? TEXT("withdraw") : TEXT("deposit"), true, Row, Coins[Row]);
    if (bWithdraw)
    {
        if (Progress.BankCopper < Coins[Row] || Wallet > FWadQuestProgress::WalletLimit - Coins[Row])
        {
            ShowInteractionMessage(Progress.BankCopper < Coins[Row]
                ? TEXT("Not enough money in the bank.") : TEXT("Your purse is full."));
            return false;
        }
        Progress.BankCopper -= Coins[Row];
        Progress.SetWalletCopper(Wallet + Coins[Row]);
        ShowInteractionMessage(FString::Printf(TEXT("Withdrew %s."), *FormatMoney(Coins[Row])));
    }
    else
    {
        const int64 Deposit = CoinCount(Wallet, Row) * Coins[Row];
        if (!Deposit) { ShowInteractionMessage(TEXT("No coins of that kind in your purse.")); return false; }
        if (Progress.BankCopper > FWadQuestProgress::WalletLimit - Deposit)
        { ShowInteractionMessage(TEXT("Your bank account is full.")); return false; }
        Progress.BankCopper += Deposit;
        Progress.SetWalletCopper(Wallet - Deposit);
        ShowInteractionMessage(FString::Printf(TEXT("Deposited %s."), *FormatMoney(Deposit)));
    }
    Transaction.Accept();
    return true;
}

void ANativeWadPlayer::TownClick()
{
    const APlayerController* LocalPlayer = GetController<APlayerController>();
    float X, Y;
    if (auto* HUD = TownHUD(*this); HUD && LocalPlayer->GetMousePosition(X, Y))
    {
        HUD->PressPointer(FVector2D(X, Y));
    }
}

void ANativeWadTownHUD::SelectQuest(int32 Direction)
{
    if (IsCharacterFrontendOpen())
    {
        CharacterKey(GetCharacterFrontendPage() == TEXT("Create")
            ? (Direction < 0 ? EKeys::Left : EKeys::Right) : (Direction < 0 ? EKeys::Up : EKeys::Down));
        return;
    }
    if (bCharacterPicker)
    {
        constexpr int32 Count = UE_ARRAY_COUNT(NativeWadRules::CharacterClasses);
        ChosenClass = (ChosenClass + Direction + Count) % Count;
        return;
    }
    const UNativeWadTownData* Content = NativeWadTown::FindContent(*GetWorld());
    UNativeWadTravelState* Travel = TownTravel(*GetWorld());
    if (Content && !Content->Quests.IsEmpty() && Travel && !Travel->Quest.bShowResult && !bDialogue && Service.IsNone())
    {
        const int32 Count = Content->Quests.Num();
        const int32 Selected = FMath::Clamp(Travel->Quest.Selected, 0, Count - 1);
        Travel->Quest.Selected = (Selected + Direction + Count) % Count;
        ScrollLine = 0;
    }
}

void ANativeWadTownHUD::OpenQuest()
{
    if (IsCharacterFrontendOpen()) { return; }
    const UNativeWadTownData* Content = NativeWadTown::FindContent(*GetWorld());
    const UNativeWadTravelState* Travel = TownTravel(*GetWorld());
    if (!Content || !Travel || !Content->Quests.IsValidIndex(Travel->Quest.Selected) || Travel->Quest.bShowResult || bDialogue || !Service.IsNone())
    {
        return;
    }
    const FWadTownQuest& Quest = Content->Quests[Travel->Quest.Selected];
    if (QuestDestination(Quest, Travel->Quest) == Quest.Maps[0])
    {
        bDialogue = true;
        ScrollLine = 0;
    }
    else
    {
        StartQuest();
    }
}

void ANativeWadTownHUD::StartQuest()
{
    if (GetNetMode()==NM_Client)
    {
        if (auto* Hero=Cast<ANativeWadPlayer>(GetOwningPawn())) { Hero->ShowInteractionMessage(TEXT("The host starts the quest.")); }
        bDialogue=false;
        return;
    }
    ANativeWadPlayer* Player = Cast<ANativeWadPlayer>(GetOwningPawn());
    UNativeWadTravelState* Travel = TownTravel(*GetWorld());
    const UNativeWadTownData* Content = NativeWadTown::FindContent(*GetWorld());
    if (!Player || !Travel || !Content || !Content->Quests.IsValidIndex(Travel->Quest.Selected))
    {
        return;
    }
    const FWadTownQuest& Quest = Content->Quests[Travel->Quest.Selected];
    const int32 Map = QuestDestination(Quest, Travel->Quest);
    const FString Package = NativeWadTown::MapPackage(Map);
    if (!FPackageName::DoesPackageExist(Package))
    {
        bDialogue = false;
        ScrollLine = 0;
        Player->ShowInteractionMessage(FString::Printf(TEXT("L%d still needs a native map."), Map));
        return;
    }
    if (Player->CanChooseWadClass() && !Player->ChooseWadClass(Player->GetCharacterClass()))
    {
        return;
    }
    if (!Player->RememberQuestStart())
    {
        Player->ShowInteractionMessage(TEXT("Could not record your pre-quest character."));
        return;
    }
    if (Map == Quest.Maps[0])
    {
        for (const int32 QuestMap : Quest.Maps)
        {
            Travel->VisitedLevels.Remove(NativeWadTown::MapPackage(QuestMap));
        }
    }
    Travel->Quest.Active = Travel->Quest.Selected;
    bDialogue = false;
    UE_LOG(LogTemp, Display, TEXT("Starting WAD quest %d at L%d from town."), Travel->Quest.Active, Map);
    Player->TravelToWadLevel(TSoftObjectPtr<UWorld>(FSoftObjectPath(Package + TEXT(".") + FPackageName::GetShortName(Package))));
}

void ANativeWadTownHUD::ConfirmAction()
{
    if (IsCharacterFrontendOpen()) { CharacterKey(EKeys::Enter); return; }
    if (bCharacterPicker)
    {
        if (auto* Player = Cast<ANativeWadPlayer>(GetOwningPawn()); Player && Player->ChooseWadClass(ChosenClass))
        {
            bCharacterPicker = false;
        }
        return;
    }
    const UNativeWadTownData* Content = NativeWadTown::FindContent(*GetWorld());
    UNativeWadTravelState* Travel = TownTravel(*GetWorld());
    if (!Content || !Travel)
    {
        return;
    }
    FWadQuestProgress& Quest = Travel->Quest;
    if (Quest.bShowResult && Content->Quests.IsValidIndex(Quest.ResultQuest))
    {
        const int32 LastPage = Quest.bSucceeded ? 4 : 1;
        do
        {
            ++ResultPage;
        }
        while (ResultPage <= LastPage && ResultText(Content->Quests[Quest.ResultQuest], Quest.bSucceeded, ResultPage).IsEmpty());
        if (ResultPage > LastPage)
        {
            Quest.bShowResult = false;
            ResultPage = 0;
        }
        ScrollLine = 0;
    }
    else if (bDialogue)
    {
        StartQuest();
    }
}

void ANativeWadTownHUD::CancelAction()
{
    if (IsCharacterFrontendOpen()) { CharacterKey(EKeys::Escape); return; }
    if (bCharacterPicker)
    {
        bCharacterPicker = false;
        return;
    }
    Service = NAME_None;
    if (bDialogue)
    {
        bDialogue = false;
        ScrollLine = 0;
    }
}

void ANativeWadTownHUD::Scroll(int32 Direction)
{
    const UNativeWadTownData* Content = NativeWadTown::FindContent(*GetWorld());
    const UNativeWadTravelState* Travel = TownTravel(*GetWorld());
    if (!Content || !Travel || !Content->Quests.IsValidIndex(Travel->Quest.Selected) || Content->Medium.Widths.Num() != 256)
    {
        return;
    }
    const FWadQuestProgress& Progress = Travel->Quest;
    if (!Service.IsNone())
    {
        const auto Layout=StockLayout(*Content,Progress.ShopTier,IsBankOpen());
        StockPage=FMath::Clamp(StockPage+Direction,0,Layout.PageCount()-1);
        return;
    }
    const FWadTownQuest& Quest = Content->Quests[Progress.Selected];
    const bool bResult = Progress.bShowResult && Content->Quests.IsValidIndex(Progress.ResultQuest);
    const FString Text = bResult ? ResultText(Content->Quests[Progress.ResultQuest], Progress.bSucceeded, ResultPage)
        : bDialogue ? Quest.Dialogue : QuestNotes(Quest, QuestDestination(Quest, Progress));
    const int32 Width = bResult ? ResultWidth : bDialogue ? DialogueWidth : NotesWidth;
    const int32 Rows = bResult ? ResultRows : bDialogue ? DialogueRows : NotesRows;
    const int32 Lines = WrapTownText(Text, Content->Medium, Width).Num();
    ScrollLine = FMath::Clamp(ScrollLine + Direction, 0, FMath::Max(0, Lines - Rows));
}

void ANativeWadTownHUD::OpenService(FName Name)
{
    if (IsCharacterFrontendOpen()) { return; }
    const UNativeWadTravelState* Travel = TownTravel(*GetWorld());
    if (ANativeWadPlayer* Player = Cast<ANativeWadPlayer>(GetOwningPawn());
        Player && Travel && !Travel->Quest.bShowResult && !bDialogue && !bCharacterPicker)
    {
        const UNativeWadTownData* Content = NativeWadTown::FindContent(*GetWorld());
        const TCHAR* Backdrop = Name == TEXT("Bank") ? TEXT("BANKBACK") : Name == TEXT("Store") ? TEXT("STORBACK")
            : Name == TEXT("Inn") ? TEXT("INNBACK") : nullptr;
        if (Content && Backdrop && Content->Pictures.Contains(Backdrop))
        {
            Service = Name;
            StockPage = 0;
            if (Name != TEXT("Inn") && GetOpenBanner() != TEXT("Inventory"))
            {
                ToggleForm(EForm::Inventory);
            }
            Player->ShowInteractionMessage(Name == TEXT("Bank") ? TEXT("Welcome to the bank!")
                : Name == TEXT("Inn") ? TEXT("Welcome to the inn!") : TEXT("Welcome to the store!"));
            return;
        }
        Player->ShowInteractionMessage(FString::Printf(TEXT("The %s form is pending."), *Name.ToString()));
    }
}

void ANativeWadTownHUD::OpenCharacterPicker()
{
    // Legacy review entry point; normal Alt+N opens the original five-slot roster.
    OpenCharacterCreation();
}

bool ANativeWadTownHUD::RentRoom(int32 Room)
{
    if (Service != TEXT("Inn"))
    {
        return false;
    }
    if (auto* Player = Cast<ANativeWadPlayer>(GetOwningPawn()))
    {
        return Player->RentWadRoom(Room);
    }
    return false;
}

void ANativeWadTownHUD::ClickAction(const FVector2D& Position)
{
    if (ClickCharacterFrontend(Position)) { return; }
    const UNativeWadTownData* Content = NativeWadTown::FindContent(*GetWorld());
    UNativeWadTravelState* Travel = TownTravel(*GetWorld());
    if (!Content || !Travel)
    {
        return;
    }
    int32 Width = 0, Height = 0;
    GetOwningPlayerController()->GetViewportSize(Width, Height);
    if(Width<=0||Height<=0)
    {
        FString ReviewDirectory;FParse::Value(FCommandLine::Get(),TEXT("UserDir="),ReviewDirectory);
        FPaths::NormalizeDirectoryName(ReviewDirectory);
        if(FParse::Param(FCommandLine::Get(),TEXT("nullrhi"))
            &&FParse::Param(FCommandLine::Get(),TEXT("WadReviewLogicalTownViewport"))
            &&FPaths::GetCleanFilename(ReviewDirectory).StartsWith(TEXT("Loop13")))
        {Width=640;Height=400;}
    }
    const FTownLayout Layout(Width, Height);
    if (Layout.Scale <= 0)
    {
        return;
    }
    const FVector2D Point = (Position - Layout.Origin) / Layout.Scale;
    const auto* PC = GetOwningPlayerController();
    ClickTownPoint(Point, PC && (PC->IsInputKeyDown(EKeys::LeftShift) || PC->IsInputKeyDown(EKeys::RightShift)));
}

bool ANativeWadTownHUD::AllowsBannerInput() const
{
    const auto* Travel = TownTravel(*GetWorld());
    return Travel && !bCharacterPicker && !IsCharacterFrontendOpen() && !Travel->Quest.bShowResult && !bDialogue;
}

void ANativeWadTownHUD::OpenNewCharacterHelp()
{
    const auto* Player = Cast<ANativeWadPlayer>(GetOwningPawn());
    if (!bCheckedIntro && Player && Player->bWadCharacterCreated && AllowsBannerInput())
    {
        bCheckedIntro = true;
        if (Player->GetExperience() == 0 && Service.IsNone()) { ShowJournalPage(0); }
    }
}

int32 ANativeWadTownHUD::InspectStock(FVector2D Point) const
{
    if ((!IsBankOpen() && Service != TEXT("Store")) || !AllowsBannerInput()) { return INDEX_NONE; }
    const auto* Content = NativeWadTown::FindContent(*GetWorld());
    const int32 Top = StockTop(IsBankOpen());
    if (!Content || Point.X < 10 || Point.X >= 10 + ShopColumns * 17 ||
        Point.Y < Top || Point.Y >= Top + StockRows(IsBankOpen()) * 14) { return INDEX_NONE; }
    const auto Stock = StockLayout(*Content, TownTravel(*GetWorld())->Quest.ShopTier, IsBankOpen());
    return Stock.At(StockPage, {int32(Point.X-10)/17, int32(Point.Y-Top)/14});
}

void ANativeWadTownHUD::ClickTownPoint(FVector2D Point, bool bShift)
{
    const auto* Content = NativeWadTown::FindContent(*GetWorld());
    auto* Travel = TownTravel(*GetWorld());
    auto* Player = Cast<ANativeWadPlayer>(GetOwningPawn());
    if (!Content || !Travel || !Player || IsCharacterFrontendOpen() || IsPointerLookHeld()) { return; }
    if (AllowsBannerInput() && (Point.X >= 209 || Point.Y >= 151))
    {
        if (bShift && (IsBankOpen() || Service == TEXT("Store")) && GetOpenBanner() == TEXT("Inventory")
            && NativeWadInventoryView::InBag(Point))
        {
            if (!Player->GetMouseHandItem())
            {
                const int32 Slot = Player->BagItemAt(Player->GetBagPage(), Point);
                if (Slot != INDEX_NONE) { Player->TradeWadTownItem(Slot, true, IsBankOpen()); }
            }
            return;
        }
        int32 W = 0, H = 0;
        if (auto* PC = GetOwningPlayerController()) { PC->GetViewportSize(W, H); }
        const FTownLayout Layout(W, H);
        const bool bQuoting = (IsBankOpen() || Service == TEXT("Store"))
            && GetOpenBanner() == TEXT("Inventory") && NativeWadInventoryView::InBag(Point);
        const int32 Previous = Player->GetMouseHandSlot();
        ClickBanner(*Player, Point, Layout.At(Point.X, Point.Y), true);
        if (bQuoting && Player->GetMouseHandSlot() != Previous && Player->GetMouseHandItem())
        {
            const int32 Type = Player->GetMouseHandItem();
            const auto* Rules = Player->GetItemRules(Type);
            const int32 Price = Rules ? ResaleValue(*Rules, Type, IsBankOpen()) : 0;
            Player->ShowInteractionMessage(Price > 0
                ? FString::Printf(TEXT("I'll buy that for %s"), *FormatMoney(Price))
                : FString(TEXT("I don't want to buy that.")));
        }
        return;
    }
    const auto Clicked = [&](const FTownButton& Button) { return ContainsButton(*Content, Point, Button); };
    if (bCharacterPicker)
    {
        if (Clicked(AcceptButton)) { ConfirmAction(); }
        else if (Clicked(CancelButton)) { CancelAction(); }
        else if (Clicked(LastButton)) { SelectQuest(-1); }
        else if (Clicked(NextButton)) { SelectQuest(1); }
        return;
    }
    if (!Service.IsNone())
    {
        ClickService(*Content, Travel->Quest, Point);
        return;
    }
    if (Travel->Quest.bShowResult)
    {
        if (Clicked(OkButton)) { ConfirmAction(); }
        else if (Clicked(ResultUp)) { Scroll(-1); }
        else if (Clicked(ResultDown)) { Scroll(1); }
        return;
    }
    if (bDialogue)
    {
        if (Clicked(AcceptButton)) { ConfirmAction(); }
        else if (Clicked(CancelButton)) { CancelAction(); }
        else if (Clicked(DialogueUp)) { Scroll(-1); }
        else if (Clicked(DialogueDown)) { Scroll(1); }
        return;
    }
    // HARDFORM.C HardFormExit saves the active character when leaving
    // Town itself. The roster already checkpoints before building previews.
    if (Clicked(ServiceClose))
    {
        ReleaseNotesInput(true);
        if (GetNetMode()!=NM_Standalone) { NativeWadCoop::Leave(*Player); return; }
        OpenCharacterRoster();
        return;
    }
    if (Clicked(QuestButton)) { OpenQuest(); }
    else if (Clicked(LastButton)) { SelectQuest(-1); }
    else if (Clicked(NextButton)) { SelectQuest(1); }
    else if (Clicked(UpButton)) { Scroll(-1); }
    else if (Clicked(DownButton)) { Scroll(1); }
    else if (Clicked(InnButton)) { OpenService(TEXT("Inn")); }
    else if (Clicked(StoreButton)) { OpenService(TEXT("Store")); }
    else if (Clicked(BankButton)) { OpenService(TEXT("Bank")); }
}

FVector2D ANativeWadTownHUD::ServiceBagItemCenter(int32 Slot) const
{
    using namespace NativeWadInventoryView;
    const auto* Player = Cast<ANativeWadPlayer>(GetOwningPawn());
    const UNativeWadHudData* Catalog = UNativeWadHudData::LoadCatalog();
    if (!Player || !Catalog || GetOpenBanner() != TEXT("Inventory"))
    {
        return FVector2D(-1, -1);
    }
    const FView View(*Player, *Catalog, true, Player->GetMouseHandSlot());
    const int32 Cell = View.CellForSlot(Slot);
    return View.Cells.IsValidIndex(Cell)&&View.Cells[Cell].Page==Player->GetBagPage()?View.Box(Cell).GetCenter():FVector2D(-1,-1);
}

int32 ANativeWadTownHUD::ServiceStockItemPage(int32 Type) const
{
    const auto* Content=NativeWadTown::FindContent(*GetWorld());const auto* Travel=TownTravel(*GetWorld());
    if(!Content||!Travel){return INDEX_NONE;}const auto Layout=StockLayout(*Content,Travel->Quest.ShopTier,IsBankOpen());
    for(const auto& Cell:Layout.GetCells()){if(Cell.Item.Type==Type){return Cell.Page;}}return INDEX_NONE;
}
FVector2D ANativeWadTownHUD::ServiceStockItemCenter(int32 Type) const
{
    const auto* Content=NativeWadTown::FindContent(*GetWorld());const auto* Travel=TownTravel(*GetWorld());
    if(!Content||!Travel){return FVector2D(-1,-1);}const auto Layout=StockLayout(*Content,Travel->Quest.ShopTier,IsBankOpen());
    for(const auto& Cell:Layout.GetCells())
    {if(Cell.Item.Type==Type&&Cell.Page==StockPage){return {10+(Cell.X+Cell.Footprint.X*0.5)*17,StockTop(IsBankOpen())+(Cell.Y+Cell.Footprint.Y*0.5)*14};}}
    return FVector2D(-1,-1);
}

void ANativeWadTownHUD::ClickService(const UNativeWadTownData& Content, FWadQuestProgress& Progress, const FVector2D& Point)
{
    using namespace NativeWadInventoryView;
    auto* Player = Cast<ANativeWadPlayer>(GetOwningPawn());
    if (!Player) { return; }
    int32& HeldSlot = Player->SelectedInventorySlot;

    const auto Clicked = [&](const FTownButton& Button) { return ContainsButton(Content, Point, Button); };
    if (Clicked(ServiceClose)) { CancelAction(); return; }
    if (Service == TEXT("Inn"))
    {
        for (int32 Room = 0; Room < UE_ARRAY_COUNT(RoomButtons); ++Room)
        {
            if (Clicked(RoomButtons[Room]))
            {
                RentRoom(Room);
                break;
            }
        }
        return;
    }
    if (Clicked(StockPrevious)) { Scroll(-1); return; }
    if (Clicked(StockNext)) { Scroll(1); return; }
    const bool bBank = IsBankOpen();
    if (bBank)
    {
        for (int32 Row = 0; Row < UE_ARRAY_COUNT(Coins); ++Row)
        {
            if (Clicked(CoinButton(Row, false))) { Player->TransferWadBankCoin(Row, false); return; }
            if (Clicked(CoinButton(Row, true))) { Player->TransferWadBankCoin(Row, true); return; }
        }
    }

    const int32 Top = StockTop(bBank);
    const int32 Rows = StockRows(bBank);
    if (Point.X >= 10 && Point.X < 10 + ShopColumns * SlotWidth && Point.Y >= Top && Point.Y < Top + Rows * SlotHeight)
    {
        if (Player->GetCarriedItems().IsValidIndex(HeldSlot))
        {
            Player->TradeWadTownItem(HeldSlot, true, bBank);
            return;
        }
        const auto Layout=StockLayout(Content,Progress.ShopTier,bBank);
        const int32 Type=Layout.At(StockPage,{int32(Point.X-10)/17,int32(Point.Y-Top)/14});
        if(Type>0&&Player->TradeWadTownItem(Type,false,bBank))
        {
            // The successful transaction places its newly owned object in the shared mouse hand.
        }
        return;
    }

}

void ANativeWadTownHUD::DrawService(const UNativeWadTownData& Content, const FWadQuestProgress& Progress, const ANativeWadPlayer& Player)
{
    using namespace NativeWadInventoryView;
    const int32 HeldSlot = Player.GetMouseHandSlot();
    const FTownCanvas Screen{*Canvas, Content, FTownLayout(Canvas->ClipX, Canvas->ClipY),
        NativeWadTextPalette::ForView(*this,Content.Palette,GetWorld()->GetTimeSeconds()), *this};
    if (Service == TEXT("Inn"))
    {
        Screen.Picture(TEXT("INNBACK"), 4, 3);
        Screen.Button(ServiceClose);
        for (int32 Index = 0; Index < UE_ARRAY_COUNT(RoomButtons); ++Index)
        {
            const FTownButton& Button = RoomButtons[Index];
            Screen.Button(Button);
            Screen.FormField(RoomPriceLabels[Index], Content.Medium, 45, Button.Y + 13, 110, Button.Y + 22);
            const int32 Y = 32 + Index * 11;
            Screen.FormField(LexToString(CoinCount(Progress.GetWalletCopper(), Index)), Content.Medium, 164, Y, 204, Y + 9);
        }
        Screen.MessageBar(Player.GetInteractionMessage());
        return;
    }
    const bool bBank = IsBankOpen();
    Screen.Picture(bBank ? TEXT("BANKBACK") : TEXT("STORBACK"), 4, 3);
    Screen.Button(ServiceClose);
    const int64 Wallet = Progress.GetWalletCopper();
    for (int32 Row = 0; Row < UE_ARRAY_COUNT(Coins); ++Row)
    {
        const int32 Y = (bBank ? 31 : 32) + Row * 11;
        Screen.FormField(LexToString(CoinCount(Wallet, Row)), Content.Medium, bBank ? 148 : 164, Y, bBank ? 200 : 204, Y + 9);
        if (bBank)
        {
            Screen.FormField(LexToString(CoinCount(Progress.BankCopper, Row)), Content.Medium, 57, Y, 109, Y + 9);
            Screen.Button(CoinButton(Row, false));
            Screen.Button(CoinButton(Row, true));
        }
    }

    const int32 Top=StockTop(bBank);const auto Stock=StockLayout(Content,Progress.ShopTier,bBank);
    const UNativeWadHudData* Catalog=UNativeWadHudData::LoadCatalog();if(!Catalog){return;}
    StockPage=FMath::Clamp(StockPage,0,Stock.PageCount()-1);
    Screen.Button(StockPrevious);Screen.Button(StockNext);
    Screen.FormField(StockCategory(Stock.CategoryAt(StockPage)),Content.Tiny,10,126,62,133);
    Screen.FormField(FString::Printf(TEXT("pg:%d/%d"),StockPage+1,Stock.PageCount()),Content.Tiny,84,126,112,133);
    FVector2D Cursor(-1,-1);
    if(GetOwningPlayerController()->GetMousePosition(Cursor.X,Cursor.Y)){Cursor=(Cursor-Screen.Layout.Origin)/Screen.Layout.Scale;}
    int32 InspectedType=INDEX_NONE;
    NativeWadInventoryView::DrawGrid(*Canvas,*Catalog,Screen.Layout.Origin,Screen.Layout.Scale,{10.0,double(Top)},6,StockRows(bBank));
    for(const auto& Cell:Stock.GetCells())
    {
        if(Cell.Page!=StockPage){continue;}
        const FVector2D Corner(10+Cell.X*17,Top+Cell.Y*14);
        NativeWadInventoryView::DrawFootprintItem(*Canvas,*Catalog,Screen.Layout.Origin,Screen.Layout.Scale,
            Cell.Item.Type,Corner,Cell.Footprint,Cell.Item.Bitmap,1,Screen.TextPalette);
        if(FBox2D(Corner,Corner+FVector2D(Cell.Footprint.X*17,Cell.Footprint.Y*14)).IsInside(Cursor)){InspectedType=Cell.Item.Type;}
    }

    const TArray<int32>& Items = Player.GetCarriedItems();
    FString Message = Player.GetInteractionMessage();
    if (Items.IsValidIndex(HeldSlot))
    {
        const int32 Type = Items[HeldSlot];
        if (const FWadInventoryDetails* Rules = Catalog->ItemDetails.Find(Type))
        {
            const int32 Price = ResaleValue(*Rules, Type, bBank);
            if (Message.IsEmpty())
            {
                Message = ShopItemName(Player, Type);
                if (Price > 0) { Message += TEXT("  ") + FormatMoney(Price); }
            }
        }
    }
    else if (Message.IsEmpty())
    {
        if (const FWadInventoryDetails* Rules = Catalog->ItemDetails.Find(InspectedType))
        {
            Message = ShopItemName(Player, InspectedType) + TEXT("  ") + FormatMoney(Rules->ValueCopper);
        }
    }
    Screen.MessageBar(Message);
}

void DrawWadBitmapText(UCanvas& Canvas, const FWadTownFont& Font, TConstArrayView<FColor> Palette,
    const FString& Text, FVector2D Origin, double Scale, int32 Width, int32 Rows, int32 Scroll,
    bool bCenter, uint8 Ink, bool bShadow)
{
    if (!Font.Atlas || !Font.Atlas->GetResource() || Font.Widths.Num() != 256 || Font.Height <= 0 || Palette.Num() != 256)
    {
        return;
    }
    const TArray<FTownTextLine> Lines = WrapTownText(Text, Font, Width, Ink);
    const int32 First = FMath::Clamp(Scroll, 0, FMath::Max(0, Lines.Num() - Rows));
    for (int32 LineIndex = First; LineIndex < FMath::Min(Lines.Num(), First + Rows); ++LineIndex)
    {
        const FTownTextLine& Line = Lines[LineIndex];
        int32 PenX = bCenter ? (Width - Line.Width) / 2 : 0;
        for (const FTownGlyph& Ch : Line.Glyphs)
        {
            const int32 DrawWidth = FMath::Min(int32(Font.Widths[Ch.Glyph]), GlyphWidth);
            if (Ch.Glyph != ' ' && DrawWidth > 0)
            {
                const FVector2D UV(double(Ch.Glyph % AtlasColumns) / AtlasColumns, double(Ch.Glyph / AtlasColumns) / AtlasColumns);
                const FVector2D UVEnd = UV + FVector2D(double(DrawWidth) / (AtlasColumns * GlyphWidth), 1.0 / AtlasColumns);
                FCanvasTileItem Item(Origin + FVector2D(PenX, (LineIndex - First) * Font.Height) * Scale,
                    Font.Atlas->GetResource(), FVector2D(DrawWidth, Font.Height) * Scale, UV, UVEnd,
                    FLinearColor::FromSRGBColor(Palette[Ch.PaletteIndex]));
                Item.BlendMode = SE_BLEND_Translucent;
                if (bShadow)
                {
                    FCanvasTileItem Shadow = Item;
                    Shadow.Position += FVector2D(Scale, Scale);
                    Shadow.SetColor(FLinearColor::Black);
                    Canvas.DrawItem(Shadow);
                }
                Canvas.DrawItem(Item);
            }
            PenX += Font.Widths[Ch.Glyph];
        }
    }
}

void ANativeWadTownHUD::EndPlay(const EEndPlayReason::Type Reason)
{
    ReleaseCharacterFrontend(false);
    if (auto* Controller = GetOwningPlayerController()) { Controller->CurrentMouseCursor = EMouseCursor::Default; }
    Super::EndPlay(Reason);
}

void ANativeWadTownHUD::DrawHUD()
{
    AHUD::DrawHUD();
    DrawnButtons.Reset();
    TextScrollbars.BeginFrame();
    if (!Canvas)
    {
        return;
    }
    const auto* FlashOwner=Cast<ANativeWadPlayer>(GetOwningPawn());
    ON_SCOPE_EXIT { if (FlashOwner) { DrawWadColorFlash(*Canvas,FlashOwner->GetWadColorFlash()); } };
    DrawRect(FLinearColor::Black, 0, 0, Canvas->ClipX, Canvas->ClipY);
    const UNativeWadTownData* Content = NativeWadTown::FindContent(*GetWorld());
    const UNativeWadTravelState* Travel = TownTravel(*GetWorld());
    if (!Content || !Travel || !Content->Quests.IsValidIndex(Travel->Quest.Selected))
    {
        return;
    }
    if (DrawCharacterFrontend(*Content)) { return; }
    const FTownCanvas Screen{*Canvas, *Content, FTownLayout(Canvas->ClipX, Canvas->ClipY),
        NativeWadTextPalette::ForView(*this,Content->Palette,GetWorld()->GetTimeSeconds()), *this};
    const FWadQuestProgress& Progress = Travel->Quest;
    const FWadTownQuest& Quest = Content->Quests[Progress.Selected];
    OpenNewCharacterHelp();
    Screen.Picture(TEXT("MAINBACK"), 0, 0);
    Screen.Picture(TEXT("CLOSEDBA"), 209, 0);
    DrawClassicHUD(true);
    if (!AllowsBannerInput()) { DrawnButtons.Reset(); TextScrollbars.BeginFrame(); }
    ON_SCOPE_EXIT { DrawPointer(); };
    if (!Service.IsNone())
    {
        if (const auto* Player = Cast<ANativeWadPlayer>(GetOwningPawn())) { DrawService(*Content, Progress, *Player); }
        return;
    }
    Screen.Picture(TEXT("TWNBACK2"), 4, 3);
    if (bCharacterPicker)
    {
        const auto& Class = NativeWadRules::CharacterClasses[ChosenClass];
        Screen.Picture(TEXT("DLGBACK"), 26, 16);
        Screen.Text(Class.Name, Content->Medium, 72, 35, 110, 1, 0, true);
        const TCHAR* Names[] = {TEXT("Strength"), TEXT("Speed"), TEXT("Magic"), TEXT("Accuracy"), TEXT("Stealth"), TEXT("Constitution")};
        for (int32 Index = 0; Index < UE_ARRAY_COUNT(Names); ++Index)
        {
            const int32 Y = 55 + Index * 12;
            Screen.Text(Names[Index], Content->Tiny, 80, Y, 80, 1);
            Screen.Text(FString::FromInt(Class.Base[Index]), Content->Tiny, 170, Y, 32, 1);
        }
        for (const FTownButton& Button : {LastButton, NextButton, AcceptButton, CancelButton})
        {
            Screen.Button(Button);
        }
        return;
    }
    if (AllowsBannerInput()) { Screen.Button(ServiceClose); }
    for (const FTownButton& Button : {QuestButton, InnButton, StoreButton, BankButton, LastButton, NextButton, UpButton, DownButton})
    {
        Screen.Button(Button);
    }
    Screen.Picture(TEXT("SB2"), 200, 74);
    Screen.Picture(TEXT("BLOCK"), 6, 35);
    Screen.Picture(FName(*FString::Printf(TEXT("QuestItem%d"), Quest.QuestItem)), 22, 48, true);
    Screen.FormField(Quest.Title, Content->Medium, NativeWadForm::Title);
    Screen.FormField(Quest.Goal, Content->Tiny, NativeWadForm::Goal);
    Screen.FormField(FString::FromInt(Quest.Gold), Content->Tiny, NativeWadForm::Gold);
    Screen.FormField(FString::FromInt(Quest.Experience), Content->Tiny, NativeWadForm::Experience);
    const FString Notes = QuestNotes(Quest, QuestDestination(Quest, Progress));
    Screen.FormField(Notes, Content->Medium, NativeWadForm::Notes, NotesRows, bDialogue || Progress.bShowResult ? 0 : ScrollLine);
    const auto SetScroll = [this](int32 First){ ScrollLine = First; };
    if (!bDialogue && !Progress.bShowResult)
    {
        DrawTextScrollbar({200,74}, 54, WrapTownText(Notes, Content->Medium, NotesWidth).Num(), NotesRows, ScrollLine, SetScroll);
    }

    if (Progress.bShowResult && Content->Quests.IsValidIndex(Progress.ResultQuest))
    {
        Screen.Picture(TEXT("PMPTBULL"), 27, 49);
        Screen.Picture(TEXT("BULLSB"), 280, 63);
        Screen.Button(OkButton);
        Screen.Button(ResultUp);
        Screen.Button(ResultDown);
        const FString Result = ResultText(Content->Quests[Progress.ResultQuest], Progress.bSucceeded, ResultPage);
        Screen.FormField(Result, Content->Medium, NativeWadForm::Result, ResultRows, ScrollLine);
        DrawTextScrollbar({280,63}, 52, WrapTownText(Result, Content->Medium, ResultWidth).Num(), ResultRows, ScrollLine, SetScroll);
    }
    else if (bDialogue)
    {
        Screen.Picture(TEXT("DLGBACK"), 26, 16);
        Screen.Picture(TEXT("DLGSB"), 279, 30);
        Screen.Button(AcceptButton);
        Screen.Button(CancelButton);
        Screen.Button(DialogueUp);
        Screen.Button(DialogueDown);
        Screen.FormField(Quest.Dialogue, Content->Medium, NativeWadForm::Dialogue, DialogueRows, ScrollLine);
        DrawTextScrollbar({279,30}, 118, WrapTownText(Quest.Dialogue, Content->Medium, DialogueWidth).Num(), DialogueRows, ScrollLine, SetScroll);
    }
    else if (const ANativeWadPlayer* Player = Cast<ANativeWadPlayer>(GetOwningPawn()))
    {
        Screen.MessageBar(Player->GetInteractionMessage());
    }
}
