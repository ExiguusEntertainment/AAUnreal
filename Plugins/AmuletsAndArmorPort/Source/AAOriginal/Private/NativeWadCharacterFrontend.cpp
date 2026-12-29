#include "NativeWadTown.h"

#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "NativeWadCharacters.h"
#include "NativeWadCharacterMiniature.h"
#include "NativeWadCoop.h"
#include "NativeWadOnline.h"
#include "NativeWadInterface.h"
#include "NativeWadRules.h"
#include "UObject/StrongObjectPtr.h"
#include "Widgets/SLeafWidget.h"
#include "TextureResource.h"

namespace WadCharacterFrontend
{
    enum class EPage : uint8
    {
        Closed, Roster, Create, Preview, DeletePassword, DeleteConfirm, OldPassword, NewPassword, Message,
        Host, Join, Connecting, Leave, ConnectionError
    };
    constexpr bool IsCoopSetup(EPage Page) { return Page == EPage::Host || Page == EPage::Join; }
    FVector2D PictureSize(const UTexture2D& Image)
    {
#if WITH_EDITORONLY_DATA
        // NullRHI and asynchronous Editor compiles can expose a placeholder
        // resource before the authored interface art has finished loading.
        if (Image.Source.GetSizeX()>0 && Image.Source.GetSizeY()>0)
        { return FVector2D(Image.Source.GetSizeX(),Image.Source.GetSizeY()); }
#endif
        return FVector2D(Image.GetSizeX(),Image.GetSizeY());
    }
    struct FButton { const TCHAR* Picture; int32 X; int32 Y; };
    constexpr FButton Load{TEXT("LOGON_B3"),162,49}, Create{TEXT("LOGON_B4"),200,49},
        Delete{TEXT("LOGON_B5"),238,49}, Exit{TEXT("LOGON_B6"),276,49};
    constexpr FButton Last{TEXT("CRC_LST"),12,122}, Next{TEXT("CRC_NXT"),110,122},
        Accept{TEXT("CRC_ACC"),133,182}, CreationCancel{TEXT("CRC_CNC"),252,182};
    constexpr FButton Begin{TEXT("LOADC_B1"),45,167}, PasswordButton{TEXT("LOADC_B2"),122,167}, Back{TEXT("LOADC_B3"),199,167};
    constexpr FButton StringAccept{TEXT("ACCEPT"),89,108}, StringCancel{TEXT("CANCEL"),173,108},
        Yes{TEXT("YES"),89,98}, No{TEXT("NO"),173,98}, Ok{TEXT("OK"),131,98};

    // The narrow strip below the original roster buttons is clear with or
    // without a selected portrait. Use the same bounds for input and drawing.
    struct FCaption
    {
        const TCHAR* Id;
        const TCHAR* Label;
        int32 X, Y, Width;
        static constexpr int32 Height = 11;
        bool Contains(FVector2D P) const
        {
            return P.X >= X && P.Y >= Y && P.X < X + Width && P.Y < Y + Height;
        }
    };
    constexpr FCaption HostButton{TEXT("CoopHost"), TEXT("Host  Alt+H"), 162, 64, 75};
    constexpr FCaption JoinButton{TEXT("CoopJoin"), TEXT("Join  Alt+J"), 239, 64, 76};
    constexpr FCaption StartHost{TEXT("CoopStart"), TEXT("Host game"), 133, 182, 114};
    constexpr FCaption StartJoin{TEXT("CoopConnect"), TEXT("Join game"), 133, 182, 114};
    const FCaption& CoopSubmit(EPage Page) { return Page == EPage::Join ? StartJoin : StartHost; }
    constexpr FCaption FindOnline{TEXT("FindOnline"),TEXT("Find games"),133,182,114};
    constexpr FCaption PublicHost{TEXT("PublicHost"),TEXT("Host online"),133,182,114};
    constexpr FCaption RefreshGames{TEXT("RefreshGames"),TEXT("Refresh"),46,158,70};
    constexpr FCaption JoinOnline{TEXT("JoinOnline"),TEXT("Join"),125,158,70};
    constexpr FCaption BackOnline{TEXT("BackOnline"),TEXT("Back"),204,158,70};
    constexpr FCaption Earlier{TEXT("EarlierGames"),TEXT("<"),48,33,18};
    constexpr FCaption Later{TEXT("LaterGames"),TEXT(">"),254,33,18};
    constexpr int32 GamesPerPage=8;
    constexpr FCaption AbortConnect{TEXT("CoopAbort"), TEXT("Cancel"), 130, 108, 60};
    constexpr FCaption DismissError{TEXT("CoopDismiss"), TEXT("OK"), 130, 114, 60};

    struct FScreen
    {
        UCanvas& Canvas;
        const UNativeWadTownData& Data;
        double Scale;
        FVector2D Origin;
        ANativeWadTownHUD& HUD;
        FScreen(UCanvas& C, const UNativeWadTownData& D, ANativeWadTownHUD& H):Canvas(C),Data(D),HUD(H)
        {
            Scale=FMath::Min(C.ClipX/320.0,C.ClipY/200.0);
            Origin=(FVector2D(C.ClipX,C.ClipY)-FVector2D(320,200)*Scale)*0.5;
        }
        void Picture(FName Name,int32 X,int32 Y) const
        {
            if(const auto* T=Data.Pictures.FindRef(Name).Get())
            {
                FCanvasTileItem Item(Origin+FVector2D(X,Y)*Scale,T->GetResource(),PictureSize(*T)*Scale,FLinearColor::White);
                Item.BlendMode=SE_BLEND_Translucent;Canvas.DrawItem(Item);
            }
        }
        void Button(FButton B) const
        {
            if (const auto* Image = Data.Pictures.FindRef(B.Picture).Get())
            {
                const FVector2D At(B.X,B.Y), Size=PictureSize(*Image);
                const int32 Down = HUD.DrawButtonDown(B.Picture, At, Size) ? 1 : 0;
                Picture(B.Picture,B.X+Down,B.Y+Down);
                if (Down) { Rect(At+FVector2D(1,1), Size, FLinearColor(0,0,0,0.35f)); }
            }
        }
        void Text(const FString& S,const FWadTownFont& Font,int32 X,int32 Y,int32 Width,int32 Rows=1,bool Center=false,uint8 Ink=210) const
        {DrawWadBitmapText(Canvas,Font,Data.Palette,S,Origin+FVector2D(X,Y)*Scale,Scale,Width,Rows,0,Center,Ink);}
        void Rect(FVector2D At,FVector2D Size,FLinearColor Color) const
        {FCanvasTileItem I(Origin+At*Scale,Size*Scale,Color);I.BlendMode=SE_BLEND_Translucent;Canvas.DrawItem(I);}
        void Box(int32 X,int32 Y,int32 R,int32 B,bool Highlight=false)const
        {
            if(Data.Palette.Num()!=256){return;}
            const auto Fill=[&](int32 L,int32 T,int32 W,int32 H,uint8 Ink){Rect(FVector2D(L,T),FVector2D(W,H),FLinearColor::FromSRGBColor(Data.Palette[Ink]));};
            Fill(X,Y,R-X+1,B-Y+1,Highlight?67:68);
            Fill(X,Y,R-X,1,Highlight?65:66);Fill(X,Y,1,B-Y,Highlight?65:66);
            Fill(X+1,B,R-X,1,Highlight?69:70);Fill(R,Y+1,1,B-Y,Highlight?69:70);
        }
        void Field(const FString& Value,const FWadTownFont& Font,int32 X,int32 Y,int32 R,int32 B,bool Center=true)const
        {Box(X,Y,R,B);Text(Value,Font,X+1,Y+1,R-X,FMath::Max(1,(B-Y)/FMath::Max(1,Font.Height)),Center);}
        void Caption(const FCaption& B) const
        {
            const FVector2D At(B.X, B.Y), Size(B.Width, B.Height);
            const int32 Down = HUD.DrawButtonDown(B.Id, At, Size) ? 1 : 0;
            const int32 X = B.X + Down, Y = B.Y + Down;
            Box(X, Y, X + B.Width - 1, Y + B.Height - 1, !Down);
            Text(B.Label, Data.Medium, X + 1, Y + 1, B.Width - 2, 1, true, Down ? 209 : 210);
        }

    };

    class SCharacterInput : public SLeafWidget
    {
    public:
        SLATE_BEGIN_ARGS(SCharacterInput){} SLATE_END_ARGS()
        void Construct(const FArguments&,ANativeWadTownHUD* InHUD){HUD=InHUD;}
        virtual bool SupportsKeyboardFocus() const override{return true;}
        virtual FReply OnKeyChar(const FGeometry&,const FCharacterEvent& Event) override
        {if(HUD.IsValid()&&!Event.IsAltDown()&&!Event.IsControlDown()){HUD->CharacterChar(Event.GetCharacter());}return FReply::Handled();}
        virtual FReply OnKeyDown(const FGeometry&,const FKeyEvent& Event) override
        {
            if(HUD.IsValid())
            {
                if(HUD->GetCharacterFrontendPage()==TEXT("Title"))
                {
                    SkipKey=Event.GetKey();
                    HUD->CharacterKey(SkipKey);
                    return FReply::Handled();
                }
                // Holding Enter to skip must never activate the first character.
                if(Event.IsRepeat()&&Event.GetKey()==SkipKey){return FReply::Handled();}
                if(Event.IsAltDown()&&Event.GetKey()==EKeys::N){HUD->OpenCharacterRoster();}
                else{HUD->CharacterKey(Event.GetKey(),Event.IsAltDown());}
            }
            return FReply::Handled();
        }
        virtual FReply OnKeyUp(const FGeometry&,const FKeyEvent& Event) override
        {
            if(Event.GetKey()==SkipKey){SkipKey=FKey();}
            return FReply::Handled();
        }
        virtual FReply OnMouseButtonDown(const FGeometry& Geometry,const FPointerEvent& Event) override
        {
            if(HUD.IsValid()&&Event.GetEffectingButton()==EKeys::LeftMouseButton)
            {
                bSkipMouseUp=false;
                if(HUD->GetCharacterFrontendPage()==TEXT("Title"))
                {
                    bSkipMouseUp=true;
                    HUD->CharacterKey(EKeys::LeftMouseButton);
                    return FReply::Handled().SetUserFocus(SharedThis(this));
                }
                FVector2D Point=Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition());
                if(auto* PC=HUD->GetOwningPlayerController())
                {
                    int32 W=0,H=0;PC->GetViewportSize(W,H);const auto Size=Geometry.GetLocalSize();
                    if(Size.X>0&&Size.Y>0){Point*=FVector2D(W,H)/Size;}
                }
                HUD->PressPointer(Point);
                if(HUD.IsValid()&&HUD->IsCharacterFrontendOpen()){return FReply::Handled().SetUserFocus(SharedThis(this));}
            }
            return FReply::Handled();
        }
        virtual FReply OnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event) override
        {
            if(bSkipMouseUp&&Event.GetEffectingButton()==EKeys::LeftMouseButton)
            {
                bSkipMouseUp=false;
                return FReply::Handled();
            }
            if (HUD.IsValid() && Event.GetEffectingButton() == EKeys::LeftMouseButton)
            {
                if (auto* PC = HUD->GetOwningPlayerController())
                {
                    int32 W = 0, H = 0;
                    PC->GetViewportSize(W, H);
                    const FVector2D Size = Geometry.GetLocalSize();
                    if (Size.X > 0 && Size.Y > 0)
                    {
                        HUD->ReleasePointer(Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition()) * (FVector2D(W,H) / Size));
                    }
                }
            }
            return FReply::Handled();
        }
    private:
        virtual int32 OnPaint(const FPaintArgs&,const FGeometry&,const FSlateRect&,FSlateWindowElementList&,int32 Layer,const FWidgetStyle&,bool)const override{return Layer;}
        virtual FVector2D ComputeDesiredSize(float)const override{return FVector2D::ZeroVector;}
        TWeakObjectPtr<ANativeWadTownHUD> HUD;
        FKey SkipKey;
        bool bSkipMouseUp=false;
    };
}

class FNativeWadCharacterFrontend
{
public:
    using EPage=WadCharacterFrontend::EPage;
    EPage Page=EPage::Closed,ReturnPage=EPage::Roster;
    TStrongObjectPtr<UNativeWadCharacterRoster> Roster;
    TArray<FNativeWadCharacterPreview> Previews;
    TArray<bool> ValidPreview;
    TArray<FString> PreviewErrors;
    int32 Slot=0,Class=0,Caret=0;
    FString Name,Password,OldPassword,Value,Message;
    FString Address;
    bool bEditAddress = false;
    int32 SelectedGame=0;
    TOptional<NativeWadInterface::FTitle> Title;

    bool DismissTitle()
    {
        if(!Title){return false;}
        Title->Finish();
        Title.Reset();
        return true;
    }

    bool Refresh()
    {
        FString Error;Roster.Reset(NativeWadCharacters::LoadRoster(Error));
        Previews.SetNum(5);ValidPreview.Init(false,5);PreviewErrors.Init(FString(),5);
        if(!Roster.IsValid()){Show(Error.IsEmpty()?TEXT("Character not available."):Error,EPage::Roster);return false;}
        for(int32 I=0;I<5;++I)
        {if(Roster->Slots.IsValidIndex(I)&&Roster->Slots[I].bOccupied){ValidPreview[I]=NativeWadCharacters::ReadPreview(I,Previews[I],PreviewErrors[I]);}}
        return true;
    }
    bool Occupied()const{return Roster.IsValid()&&Roster->Slots.IsValidIndex(Slot)&&Roster->Slots[Slot].bOccupied;}
    void Show(FString Text,EPage Return){Message=MoveTemp(Text);ReturnPage=Return;Page=EPage::Message;}
    void Preview()
    {
        if(!Occupied()||!ValidPreview.IsValidIndex(Slot)||!ValidPreview[Slot])
        {
            Show(PreviewErrors.IsValidIndex(Slot)&&!PreviewErrors[Slot].IsEmpty()
                ?PreviewErrors[Slot]:TEXT("Character not available."),EPage::Roster);
            return;
        }
        Password.Reset();Caret=0;Page=EPage::Preview;
    }
    void Creation()
    {
        if(Occupied()){Show(TEXT("^001Character slot filled - ^003Delete^001 character first."),EPage::Roster);return;}
        Class=NativeWadRules::CitizenClass;Name.Reset();Caret=0;Page=EPage::Create;
    }
    void OpenCoop(EPage Setup)
    {
        // Co-op never loads gear, credentials, a save slot or stats from the
        // solo roster. The server resolves an existing profile from the name.
        Class=NativeWadRules::CitizenClass;
        Name.Reset();
        Address.Reset();
        bEditAddress=false;
        Caret=0;
        Page=Setup;
    }
    void SetAddressFocus(bool bAddress)
    {
        bEditAddress=bAddress;
        Caret=bAddress?Address.Len():Name.Len();
    }
    void ConnectionError(FString Error, EPage Retry)
    {
        // Network messages are plain text. A remote error must not be able to
        // insert palette controls or arbitrary line breaks into a form.
        Error.ReplaceInline(TEXT("^"),TEXT(" "));
        Error.ReplaceInline(TEXT("\r"),TEXT(" "));
        Error.ReplaceInline(TEXT("\n"),TEXT(" "));
        Message=Error.IsEmpty()?TEXT("Could not connect."):Error.Left(180);
        Page=EPage::ConnectionError;
        ReturnPage=Retry;
    }
    void Connect(ANativeWadPlayer& Player)
    {
        const bool bJoin=Page==EPage::Join;
        const FString Hero=Name.TrimStartAndEnd();
        const FString Server=Address.TrimStartAndEnd();
        if(!NativeWadCoop::ValidateName(Hero))
        {
            SetAddressFocus(false);
            ConnectionError(Hero.IsEmpty()?TEXT("Enter a character name first."):
                TEXT("Use up to 29 letters, digits, spaces, hyphens, underscores or apostrophes for your name."),Page);
            return;
        }
        const bool bOnline=NativeWadOnline::Enabled();
        if(bJoin&&!bOnline&&!NativeWadCoop::ValidateAddress(Server))
        {
            SetAddressFocus(true);
            ConnectionError(TEXT("Enter the host's IPv4 address or localhost. Add a port if needed, as in 192.168.1.8:7777."),Page);
            return;
        }
        FString Error;
        SelectedGame=0;
        const bool bStarted=bOnline ? NativeWadOnline::Begin(Player,!bJoin,Hero,Class,Error) : bJoin
            ?NativeWadCoop::Join(Player,Server,Hero,Class,Error)
            :NativeWadCoop::Host(Player,Hero,Class,Error);
        if(!bStarted){ConnectionError(MoveTemp(Error),Page);return;}
        // Retain focus until travel changes worlds or the connection fails.
        // Repeated Enter and stray clicks cannot launch another attempt.
        ReturnPage=Page;
        Page=EPage::Connecting;
    }
    FString* Editable()
    {
        if(WadCharacterFrontend::IsCoopSetup(Page)){return bEditAddress?&Address:&Name;}
        if(Page==EPage::Create){return &Name;}
        if(Page==EPage::Preview){return &Password;}
        if(Page==EPage::DeletePassword||Page==EPage::OldPassword||Page==EPage::NewPassword){return &Value;}
        return nullptr;
    }
    void Type(TCHAR C)
    {
        FString* Text=Editable();
        const int32 Max=WadCharacterFrontend::IsCoopSetup(Page)?(bEditAddress?64:29):(Page==EPage::Create?24:12);
        if(!Text||C<32||C>126||Text->Len()>=Max){return;}
        // Preserve literal input; ^nnn is not interpreted as markup while editing.
        Text->InsertAt(FMath::Clamp(Caret,0,Text->Len()),C);++Caret;
    }
    void Confirm(ANativeWadTownHUD& HUD)
    {
        auto* Player=Cast<ANativeWadPlayer>(HUD.GetOwningPawn());if(!Player){return;}
        FString Error;
        switch(Page)
        {
        case EPage::Host:
        case EPage::Join:Connect(*Player);break;
        case EPage::ConnectionError:Page=ReturnPage;break;
        case EPage::Leave:
            Page=EPage::Closed;
            NativeWadCoop::Leave(*Player);
            break;
        case EPage::Roster:Preview();break;
        case EPage::Create:
            if(!NativeWadCharacters::ValidateName(Name,Error)){Show(Name.IsEmpty()?TEXT("Please enter a character name"):Error,EPage::Create);break;}
            if(!Player->CreateNamedWadCharacter(Slot,Class,Name)){Show(Player->GetInteractionMessage(),EPage::Create);break;}
            if(Refresh()){Preview();}break;
        case EPage::Preview:
            if(!NativeWadCharacters::BeginSlot(*Player,Slot,Password,Error)){Show(Error,EPage::Preview);}
            else{Page=EPage::Closed;}break;
        case EPage::DeletePassword:
            if(!NativeWadCharacters::CheckPassword(Slot,Value,Error))
            {Show(TEXT("Improper password. Delete command canceled."),EPage::Roster);Value.Reset();break;}
            Password=Value;Value.Reset();Page=EPage::DeleteConfirm;break;
        case EPage::DeleteConfirm:
            if(!NativeWadCharacters::Delete(Slot,Password,true,Error)){Show(Error,EPage::Roster);}
            else{Player->ForgetDeletedWadCharacter(Slot);Refresh();Show(TEXT("Character deleted."),EPage::Roster);}
            Password.Reset();break;
        case EPage::OldPassword:
            if(!NativeWadCharacters::CheckPassword(Slot,Value,Error)){Show(TEXT("Incorrect password."),EPage::Preview);Value.Reset();break;}
            OldPassword=Value;Value.Reset();Caret=0;Page=EPage::NewPassword;break;
        case EPage::NewPassword:
            if(!NativeWadCharacters::ChangePassword(Slot,OldPassword,Value,Error)){Show(Error,EPage::Preview);}
            else{Refresh();Show(TEXT("Password changed."),EPage::Preview);}
            OldPassword.Reset();Value.Reset();Password.Reset();break;
        case EPage::Message:Page=ReturnPage;Caret=Editable()?Editable()->Len():0;break;
        default:break;
        }
    }
    void Cancel(ANativeWadTownHUD& HUD)
    {
        if(Page==EPage::Closed){return;}
        if(Page==EPage::ConnectionError){Page=ReturnPage;return;}
        if(Page==EPage::Leave){Page=EPage::Closed;return;}
        if(Page==EPage::Connecting)
        {
            if (NativeWadOnline::Games(HUD) || !NativeWadOnline::Status(HUD).IsEmpty())
            {
                NativeWadOnline::Cancel(HUD);
                Page=ReturnPage;
                return;
            }
            Page=EPage::Closed;
            if(auto* Player=Cast<ANativeWadPlayer>(HUD.GetOwningPawn())){NativeWadCoop::Leave(*Player);}
            return;
        }
        if(Page==EPage::Roster)
        {
            const auto* Player=Cast<ANativeWadPlayer>(HUD.GetOwningPawn());
            const int32 Active=Player?Player->GetCharacterSlot():INDEX_NONE;
            const bool ActiveValid=Roster.IsValid()&&Roster->Slots.IsValidIndex(Active)&&Roster->Slots[Active].bOccupied;
            // Do not resume a deleted active character and resurrect its file.
            if(Player&&((Active>=0&&ActiveValid)||(Active<0&&!Player->CanChooseWadClass()))){Page=EPage::Closed;}
            return;
        }
        if(Page==EPage::Message){Page=ReturnPage;return;}
        if(Page==EPage::DeleteConfirm){Show(TEXT("Character NOT deleted."),EPage::Roster);return;}
        if(Page==EPage::OldPassword||Page==EPage::NewPassword){Value.Reset();OldPassword.Reset();Page=EPage::Preview;return;}
        Password.Reset();Value.Reset();Page=EPage::Roster;
    }
    void RequestDelete()
    {
        if(!Occupied()){Show(TEXT("^001Character slot not filled."),EPage::Roster);return;}
        Value.Reset();Password.Reset();Caret=0;
        Page=Roster->Slots[Slot].HasPassword()?EPage::DeletePassword:EPage::DeleteConfirm;
    }
    void RequestPassword()
    {
        Value.Reset();OldPassword.Reset();Caret=0;
        Page=Occupied()&&Roster->Slots[Slot].HasPassword()?EPage::OldPassword:EPage::NewPassword;
    }
    void Key(ANativeWadTownHUD& HUD,FKey K,bool bAlt)
    {
        if(Page==EPage::Leave)
        {
            if(K==EKeys::Y||K==EKeys::Enter){Confirm(HUD);}
            else if(K==EKeys::N||K==EKeys::Escape){Cancel(HUD);}
            return;
        }
        if (Page==EPage::Connecting)
        {
            if (K==EKeys::Escape) { Cancel(HUD);return; }
            if (const auto* Games=NativeWadOnline::Games(HUD))
            {
                if (K==EKeys::F5 || K==EKeys::R)
                {
                    Cancel(HUD);
                    Confirm(HUD);
                }
                else if (Games->Num()>0)
                {
                    if (K==EKeys::Enter) { NativeWadOnline::Choose(HUD,SelectedGame);return; }
                    const int32 Delta=K==EKeys::Up?-1:K==EKeys::Down?1:K==EKeys::PageUp?
                        -WadCharacterFrontend::GamesPerPage:K==EKeys::PageDown?WadCharacterFrontend::GamesPerPage:0;
                    SelectedGame=FMath::Clamp(SelectedGame+Delta,0,Games->Num()-1);
                }
            }
            return;
        }
        if(WadCharacterFrontend::IsCoopSetup(Page))
        {
            if(Page==EPage::Join&&!NativeWadOnline::Enabled()&&(K==EKeys::Tab||(K==EKeys::Enter&&!bEditAddress&&Address.IsEmpty()&&!Name.IsEmpty())))
            {
                SetAddressFocus(!bEditAddress);
                return;
            }
            if(K==EKeys::Up||K==EKeys::Down)
            {
                constexpr int32 Count=NativeWadRules::CharacterClassCount;
                Class=(Class+(K==EKeys::Up?Count-1:1))%Count;
                return;
            }
        }
        // Original MAINUI/STATLCUI form scancodes: Alt+L/C/D/E, Alt+B/S/E.
        if(bAlt&&Page==EPage::Roster)
        {
            if(K==EKeys::L){Preview();}else if(K==EKeys::C){Creation();}else if(K==EKeys::D){RequestDelete();}
            else if(K==EKeys::H){OpenCoop(EPage::Host);}else if(K==EKeys::J){OpenCoop(EPage::Join);}
            else if(K==EKeys::E){UKismetSystemLibrary::QuitGame(&HUD,HUD.GetOwningPlayerController(),EQuitPreference::Quit,false);}
            return;
        }
        if(bAlt&&Page==EPage::Preview)
        {if(K==EKeys::B){Confirm(HUD);}else if(K==EKeys::S){RequestPassword();}else if(K==EKeys::E){Cancel(HUD);}return;}
        if(K==EKeys::Enter){Confirm(HUD);return;}
        if(K==EKeys::Escape){Cancel(HUD);return;}
        if(Page==EPage::Roster)
        {
            if(K==EKeys::Up){Slot=(Slot+4)%5;}
            else if(K==EKeys::Down){Slot=(Slot+1)%5;}
            else if(K==EKeys::Delete){RequestDelete();}
            return;
        }
        if(Page==EPage::Create&&(K==EKeys::Left||K==EKeys::Right))
        {Class=(Class+(K==EKeys::Left?10:1))%11;return;}
        if(auto* Text=Editable())
        {
            Caret=FMath::Clamp(Caret,0,Text->Len());
            if(K==EKeys::BackSpace&&Caret>0){Text->RemoveAt(--Caret,1);}
            else if(K==EKeys::Delete&&Caret<Text->Len()){Text->RemoveAt(Caret,1);}
            else if(K==EKeys::Home){Caret=0;}else if(K==EKeys::End){Caret=Text->Len();}
            else if(K==EKeys::Left){Caret=FMath::Max(0,Caret-1);}else if(K==EKeys::Right){Caret=FMath::Min(Text->Len(),Caret+1);}
        }
    }
    bool Click(ANativeWadTownHUD& HUD,FVector2D P,const UNativeWadTownData& Data)
    {
        using namespace WadCharacterFrontend;
        const auto Hit=[&](FButton B)
        {const auto* T=Data.Pictures.FindRef(B.Picture).Get();return T&&FBox2D(FVector2D(B.X,B.Y),FVector2D(B.X,B.Y)+PictureSize(*T)).IsInside(P);};
        if (Page==EPage::Connecting)
        {
            if (const auto* Games=NativeWadOnline::Games(HUD))
            {
                if (BackOnline.Contains(P)) { Cancel(HUD); }
                else if (RefreshGames.Contains(P)) { Key(HUD,EKeys::R,false); }
                else if (JoinOnline.Contains(P)) { Key(HUD,EKeys::Enter,false); }
                else if (Earlier.Contains(P)) { Key(HUD,EKeys::PageUp,false); }
                else if (Later.Contains(P)) { Key(HUD,EKeys::PageDown,false); }
                else if (P.X>=47 && P.X<273 && P.Y>=50 && P.Y<50+GamesPerPage*12)
                {
                    const int32 Index=SelectedGame/GamesPerPage*GamesPerPage+int32((P.Y-50)/12);
                    if (Games->IsValidIndex(Index)) { SelectedGame=Index; }
                }
                return true;
            }
        }
        if(Page==EPage::Roster)
        {
            if(FBox2D({162,4},{315,48}).IsInside(P)){Slot=FMath::Clamp(int32((P.Y-4)/FMath::Max(1,Data.Medium.Height)),0,4);}
            else if(HostButton.Contains(P)){OpenCoop(EPage::Host);}
            else if(JoinButton.Contains(P)){OpenCoop(EPage::Join);}
            else if(Hit(Load)){Preview();}else if(Hit(Create)){Creation();}else if(Hit(Delete)){RequestDelete();}
            else if(Hit(Exit)){UKismetSystemLibrary::QuitGame(&HUD,HUD.GetOwningPlayerController(),EQuitPreference::Quit,false);}
        }
        else if(Page==EPage::Create||IsCoopSetup(Page))
        {
            constexpr int32 Count=NativeWadRules::CharacterClassCount;
            if(Hit(Last)){Class=(Class+Count-1)%Count;}else if(Hit(Next)){Class=(Class+1)%Count;}
            else if(IsCoopSetup(Page)?CoopSubmit(Page).Contains(P):Hit(Accept)){Confirm(HUD);}
            else if(Hit(CreationCancel)){this->Cancel(HUD);}
            else if(FBox2D({138,19},{306,29}).IsInside(P)){SetAddressFocus(false);}
            else if(Page==EPage::Join&&!NativeWadOnline::Enabled()&&FBox2D({142,60},{302,71}).IsInside(P)){SetAddressFocus(true);}
        }
        else if(Page==EPage::Connecting){if(AbortConnect.Contains(P)){this->Cancel(HUD);}}
        else if(Page==EPage::ConnectionError){if(DismissError.Contains(P)){Confirm(HUD);}}
        else if(Page==EPage::Preview)
        {
            if(Hit(Begin)){Confirm(HUD);}else if(Hit(PasswordButton)){RequestPassword();}else if(Hit(Back)){this->Cancel(HUD);}
            else if(FBox2D({104,153},{271,163}).IsInside(P)){Caret=this->Password.Len();}
        }
        else if(Page==EPage::DeleteConfirm||Page==EPage::Leave){if(Hit(Yes)){Confirm(HUD);}else if(Hit(No)){this->Cancel(HUD);}}
        else if(Page==EPage::Message){if(Hit(Ok)){Confirm(HUD);}}
        else{if(Hit(StringAccept)){Confirm(HUD);}else if(Hit(StringCancel)){this->Cancel(HUD);}}
        return true;
    }
    void Draw(UCanvas& Canvas,const UNativeWadTownData& Data,ANativeWadTownHUD& HUD)const
    {
        using namespace WadCharacterFrontend;
        const FScreen S(Canvas,Data,HUD);
        const auto Portrait=[&](int32 Type,int32 X,int32 Y){S.Picture(FName(*FString::Printf(TEXT("CHAR%02d"),Type)),X,Y);};
        const auto Edit=[&](const FString& Text,int32 X,int32 Y,int32 W,bool bFocused=true)
        {
            // Escape source markup in user-entered text with per-glyph drawing.
            S.Box(X,Y,X+W,Y+Data.Medium.Height+1,bFocused);
            const auto WidthOf=[&](TCHAR C){return Data.Medium.Widths.IsValidIndex(C)?int32(Data.Medium.Widths[C]):8;};
            const int32 CursorWidth=WidthOf('W');
            int32 First=0;
            if(bFocused)
            {
                // Keep the insertion point on screen even for a wide name or an address and port.
                int32 Used=CursorWidth+1;
                First=FMath::Clamp(Caret,0,Text.Len());
                while(First>0&&Used+WidthOf(Text[First-1])<=W){Used+=WidthOf(Text[--First]);}
            }
            int32 At=X+1;
            for(int32 I=First;I<=Text.Len();++I)
            {
                if(bFocused&&I==Caret&&Data.Palette.Num()==256)
                {
                    for(int32 K=0;K<Data.Medium.Height&&226+K<256;++K)
                    {S.Rect(FVector2D(At+1,Y+K+1),FVector2D(CursorWidth,1),FLinearColor::FromSRGBColor(Data.Palette[226+K]));}
                }
                if(I==Text.Len()){break;}
                const int32 Width=WidthOf(Text[I]);
                if(At+Width>X+W){break;}S.Text(FString::Chr(Text[I]),Data.Medium,At,Y+1,Width+1,1,false,209);At+=Width;
            }
        };
        if(Page==EPage::Leave)
        {
            S.Picture(TEXT("LOGON_BK"),0,0);
            S.Rect({0,0},{320,200},FLinearColor(0,0,0,0.6f));
            S.Picture(TEXT("PMPTBOOL"),27,79);
            S.Field(HUD.GetNetMode()==NM_ListenServer?TEXT("End the game for all players?"):TEXT("Leave this co-op game?"),
                Data.Medium,32,84,286,93);
            S.Button(Yes);
            S.Button(No);
            return;
        }
        if(Page==EPage::Connecting||Page==EPage::ConnectionError)
        {
            S.Picture(TEXT("LOGON_BK"),0,0);
            S.Rect({0,0},{320,200},FLinearColor(0,0,0,0.6f));
            if(Page==EPage::Connecting)
            {
                if (const auto* Games=NativeWadOnline::Games(HUD))
                {
                    S.Box(40,25,279,175);
                    const int32 First=SelectedGame/GamesPerPage*GamesPerPage;
                    const int32 Pages=FMath::Max(1,FMath::DivideAndRoundUp(Games->Num(),GamesPerPage));
                    S.Text(FString::Printf(TEXT("Online games   %d/%d"),First/GamesPerPage+1,Pages),Data.Medium,68,34,184,1,true,209);
                    if (First>0) { S.Caption(Earlier); }
                    if (First+GamesPerPage<Games->Num()) { S.Caption(Later); }
                    if (Games->IsEmpty()) { S.Text(TEXT("No open games found.\nTry Refresh when a host is ready."),Data.Medium,48,80,224,3,true); }
                    for (int32 I=First;I<Games->Num()&&I<First+GamesPerPage;++I)
                    {
                        const int32 Y=50+(I-First)*12;
                        S.Box(47,Y,272,Y+10,I==SelectedGame);
                        S.Text((I==SelectedGame?FString(TEXT("> ")):FString(TEXT("  ")))+(*Games)[I],Data.Medium,49,Y+1,222,1,false,I==SelectedGame?209:210);
                    }
                    S.Caption(RefreshGames);
                    if (!Games->IsEmpty()) { S.Caption(JoinOnline); }
                    S.Caption(BackOnline);
                    return;
                }
                S.Box(38,79,281,122);
                const FString Info=NativeWadOnline::Status(HUD);
                S.Text(!Info.IsEmpty()?Info:ReturnPage==EPage::Host?TEXT("Starting co-op game..."):TEXT("Connecting to host..."),
                    Data.Medium,44,90,232,1,true);
                S.Caption(AbortConnect);
            }
            else
            {
                S.Box(23,58,296,128);
                S.Text(Message,Data.Medium,30,63,260,6,true);
                S.Caption(DismissError);
            }
            return;
        }
        const EPage Base=Page==EPage::Message?ReturnPage:Page;
        if(Base!=EPage::Create&&!IsCoopSetup(Base))
        {
            S.Picture(TEXT("LOGON_BK"),0,0);
            for(FButton B:{Load,Create,Delete,Exit}){S.Button(B);}
            S.Caption(HostButton);
            S.Caption(JoinButton);
            S.Box(162,4,314,47,true);
            for(int32 I=0;I<5;++I)
            {
                const int32 Y=4+I*Data.Medium.Height;
                if(I==Slot&&Data.Palette.Num()==256){S.Rect({163.0,double(Y+1)},{151.0,double(Data.Medium.Height)},FLinearColor::FromSRGBColor(Data.Palette[215]));}
                const FString Text=Roster.IsValid()&&Roster->Slots.IsValidIndex(I)&&Roster->Slots[I].bOccupied?Roster->Slots[I].Name:TEXT("<empty>");
                S.Text(Text,Data.Medium,163,Y+1,151,1,false,I==Slot?209:210);
            }
            if(Occupied()){Portrait(Roster->Slots[Slot].Class,180,79);}
        }
        const bool bPreview=Base==EPage::Preview||Base==EPage::OldPassword||Base==EPage::NewPassword;
        if(Base==EPage::Create||IsCoopSetup(Base))
        {
            S.Picture(TEXT("CRC_BACK"),0,0);Portrait(Class,10,9);
            for(FButton B:{Last,Next,CreationCancel}){S.Button(B);}
            if(IsCoopSetup(Base))
            {
                const bool bJoin=Base==EPage::Join;
                const bool bOnline=NativeWadOnline::Enabled();
                S.Caption(bOnline?(bJoin?FindOnline:PublicHost):CoopSubmit(Base));
                Edit(Name,138,19,167,!bEditAddress);
                S.Box(138,34,305,116);
                S.Text(bJoin?TEXT("Join a co-op game"):TEXT("Host a co-op game"),Data.Medium,141,38,162,1,true,209);
                if (bOnline)
                {
                    S.Text(TEXT("Epic Online Services"),Data.Medium,141,52,162,1,true,209);
                    S.Text(bJoin?TEXT("Sign in to see open games.\nNo IP address needed."):
                        TEXT("Your hero name will be\nvisible in the game list.\nReuse it to resume."),Data.Medium,141,67,162,4,true);
                }
                else if(bJoin)
                {
                    S.Text(TEXT("Host address"),Data.Medium,142,50,160,1,true);
                    Edit(Address,142,60,159,bEditAddress);
                    S.Text(TEXT("Example 192.168.1.8:7777"),Data.Tiny,141,74,162,1,true);
                    S.Text(TEXT("Tab switches fields."),Data.Medium,141,86,162,1,true);
                }
                else
                {
                    S.Text(TEXT("Use the same name to\nresume your campaign."),Data.Medium,141,53,162,2,true);
                    S.Text(TEXT("A new name starts\na new campaign."),Data.Medium,141,77,162,2,true);
                }
                S.Text(TEXT("Up/Down changes class."),Data.Medium,141,102,162,1,true);
            }
            else
            {
                S.Button(Accept);
                if(Page==EPage::Create){Edit(Name,138,19,167);}else{S.Field(Name,Data.Medium,138,19,305,28,false);}
            }
            const auto& C=NativeWadRules::CharacterClasses[Class];
            S.Field(C.Name,Data.Medium,29,122,106,131);
            if(Data.CharacterDescriptions.IsValidIndex(Class)){S.Field(Data.CharacterDescriptions[Class],Data.Tiny,11,134,124,189);}
            const int32 Attributes[]={NativeWadRules::StrengthAttribute,NativeWadRules::ConstitutionAttribute,NativeWadRules::AccuracyAttribute,
                NativeWadRules::SpeedAttribute,NativeWadRules::MagicAttribute,NativeWadRules::StealthAttribute};
            for(int32 I=0;I<6;++I){const int32 X=I<3?202:275,Y=135+(I%3)*13;S.Field(FString::FromInt(C.Base[Attributes[I]]),Data.Medium,X,Y,X+27,Y+9);}
        }
        if(bPreview&&Previews.IsValidIndex(Slot)&&ValidPreview.IsValidIndex(Slot)&&ValidPreview[Slot])
        {
            const auto& P=Previews[Slot];S.Picture(TEXT("LOADC_BK"),36,16);Portrait(P.Class,48,42);
            DrawWadCharacterMiniature(Canvas,Data,P,S.Origin+FVector2D(171,40)*S.Scale,S.Scale);
            for(FButton B:{Begin,PasswordButton,Back}){S.Button(B);}
            S.Field(P.Name,Data.Medium,45,24,270,33);S.Field(FString::FromInt(P.Level),Data.Tiny,255,39,270,46);
            const int32 Attributes[]={0,5,3,4,2,1};
            for(int32 I=0;I<6;++I){if(P.Attributes.IsValidIndex(Attributes[I])){S.Field(FString::FromInt(P.Attributes[Attributes[I]]),Data.Tiny,255,49+I*10,270,56+I*10);}}
            S.Field(NativeWadRules::CharacterClasses[FMath::Clamp(P.Class,0,10)].Name,Data.Tiny,196,109,270,116);
            const int32 TitleIndex=P.Class*20+FMath::Clamp(P.Level,1,20)-1;
            if(Data.CharacterTitles.IsValidIndex(TitleIndex)){S.Field(Data.CharacterTitles[TitleIndex],Data.Tiny,196,119,270,126);}
            S.Field(FString::FromInt(P.Experience),Data.Tiny,219,129,270,136);
            S.Field(FString::FromInt(P.NextExperience),Data.Tiny,219,139,270,146);
            if(Page==EPage::Preview){Edit(Password,104,153,166);}
        }
        if(Page==EPage::DeleteConfirm)
        {S.Picture(TEXT("PMPTBOOL"),27,79);S.Field(TEXT("Are you sure you want to delete?"),Data.Medium,32,84,286,93);S.Button(Yes);S.Button(No);}
        else if(Page==EPage::Message)
        {S.Picture(TEXT("PMPTMESG"),27,79);S.Field(Message,Data.Medium,32,84,286,93);S.Button(Ok);}
        else if(Page==EPage::DeletePassword||Page==EPage::OldPassword||Page==EPage::NewPassword)
        {
            S.Picture(TEXT("PMPTSTRN"),27,71);
            const FString Prompt=Page==EPage::DeletePassword?TEXT("^001Enter password to confirm ^021delete")
                :Page==EPage::OldPassword?TEXT("Enter password"):TEXT("Enter new password");
            S.Field(Prompt,Data.Medium,32,76,286,85);Edit(Value,65,91,191);S.Button(StringAccept);S.Button(StringCancel);
        }
    }
};

void ANativeWadTownHUD::OpenCharacterRoster(bool bStartup)
{
    if(!GetOwningPawn()){return;}
    using WadCharacterFrontend::EPage;
    if(CharacterFrontend&&CharacterFrontend->Page==EPage::Connecting){return;}
    if(GetNetMode()!=NM_Standalone)
    {
        // Alt+N is a leave prompt in a session. Do not migrate, read, save or
        // modify local single-player slots while the host owns this character.
        if(bStartup){return;}
        CharacterFrontend=MakeShared<FNativeWadCharacterFrontend>();
        CharacterFrontend->Page=EPage::Leave;
        SyncCharacterFrontendInput();
        return;
    }
    bCheckedCharacterFrontend=true;Service=NAME_None;bDialogue=bCharacterPicker=false;
    if(!CharacterFrontend){CharacterFrontend=MakeShared<FNativeWadCharacterFrontend>();}
    CharacterFrontend->Page=WadCharacterFrontend::EPage::Roster;
    const auto* Player=Cast<ANativeWadPlayer>(GetOwningPawn());
    if(Player){CharacterFrontend->Slot=FMath::Clamp(Player->GetCharacterSlot(),0,4);}
    FString LegacyError;
    // A detached roster preview must reflect the current named hero's earned
    // state. Save once on this explicit opening, never per frame, and never
    // rewrite the unnumbered historical checkpoint while merely browsing it.
    bool bInitialized=true;
    if(Player&&NativeWadCharacters::IsValidSlot(Player->GetCharacterSlot())&&!Player->SaveWadCheckpoint())
    {
        bInitialized=false;
        LegacyError=TEXT("Could not save the current character before switching.");
    }
    if(bInitialized){bInitialized=NativeWadCharacters::InitializeRosterFromLegacy(LegacyError);}
    CharacterFrontend->Refresh();
    if(!bInitialized)
    {
        CharacterFrontend->Show(LegacyError.IsEmpty()?TEXT("Character not available."):LegacyError,WadCharacterFrontend::EPage::Roster);
    }
    const FString NetworkError=bStartup?NativeWadCoop::LastError(this):FString();
    if(!NetworkError.IsEmpty())
    {
        CharacterFrontend->ConnectionError(NetworkError,EPage::Roster);
    }
    else if(bStartup)
    {
        FString Rehearsal;
        const bool bInteractive=GetWorld()->WorldType==EWorldType::Game && !FApp::IsUnattended()
            && !FParse::Param(FCommandLine::Get(),TEXT("unattended"))
            && !FParse::Value(FCommandLine::Get(),TEXT("WadShippingRehearsal="),Rehearsal);
        if(NativeWadInterface::ShouldShowTitle(GetWorld()->URL,bInteractive))
        {
            if(!CharacterFrontend->Title.Emplace().Start(*GetWorld())){CharacterFrontend->Title.Reset();}
        }
    }
    SyncCharacterFrontendInput();
}
void ANativeWadTownHUD::OpenCharacterCreation()
{
    if(GetNetMode()!=NM_Standalone){return;}
    OpenCharacterRoster();if(!CharacterFrontend||CharacterFrontend->Page!=WadCharacterFrontend::EPage::Roster){return;}
    for(int32 I=0;I<5;++I){if(CharacterFrontend->Roster.IsValid()&&!CharacterFrontend->Roster->Slots[I].bOccupied){CharacterFrontend->Slot=I;break;}}
    CharacterFrontend->Creation();
}
bool ANativeWadTownHUD::IsCharacterFrontendOpen()const{return CharacterFrontend&&CharacterFrontend->Page!=WadCharacterFrontend::EPage::Closed;}
FString ANativeWadTownHUD::GetCharacterFrontendPage()const
{
    if(!CharacterFrontend){return TEXT("Closed");}
    if(CharacterFrontend->Title){return TEXT("Title");}
    using WadCharacterFrontend::EPage;
    switch(CharacterFrontend->Page)
    {case EPage::Roster:return TEXT("Roster");case EPage::Create:return TEXT("Create");case EPage::Preview:return TEXT("Preview");
    case EPage::Host:return TEXT("Host");case EPage::Join:return TEXT("Join");case EPage::Connecting:return TEXT("Connecting");
    case EPage::Leave:return TEXT("Leave");case EPage::ConnectionError:return TEXT("ConnectionError");
    case EPage::DeletePassword:return TEXT("DeletePassword");case EPage::DeleteConfirm:return TEXT("DeleteConfirm");
    case EPage::OldPassword:return TEXT("OldPassword");case EPage::NewPassword:return TEXT("NewPassword");case EPage::Message:return TEXT("Message");default:return TEXT("Closed");}
}
int32 ANativeWadTownHUD::GetSelectedCharacterSlot()const{return CharacterFrontend?CharacterFrontend->Slot:INDEX_NONE;}
FString ANativeWadTownHUD::GetCharacterDraftName()const{return CharacterFrontend?CharacterFrontend->Name:FString();}
int32 ANativeWadTownHUD::GetCharacterDraftClass()const{return CharacterFrontend?CharacterFrontend->Class:INDEX_NONE;}
FString ANativeWadTownHUD::GetCoopDraftAddress()const{return CharacterFrontend?CharacterFrontend->Address:FString();}
void ANativeWadTownHUD::CharacterChar(TCHAR C){if(IsCharacterFrontendOpen()){CharacterFrontend->Type(C);}}
void ANativeWadTownHUD::CharacterKey(FKey K,bool Alt)
{
    if(!IsCharacterFrontendOpen()||CharacterFrontend->DismissTitle()){return;}
    if(GetNetMode()!=NM_Standalone&&CharacterFrontend->Page!=WadCharacterFrontend::EPage::Leave){return;}
    CharacterFrontend->Key(*this,K,Alt);
    if(!IsCharacterFrontendOpen()){ReleaseCharacterFrontend(true);}
}
bool ANativeWadTownHUD::ClickCharacterFrontend(FVector2D Point)
{
    if(!IsCharacterFrontendOpen()){return false;}
    if(CharacterFrontend->DismissTitle()){return true;}
    int32 W=0,H=0;auto* PC=GetOwningPlayerController();if(!PC){return true;}PC->GetViewportSize(W,H);
    const double Scale=FMath::Min(W/320.0,H/200.0);if(Scale<=0){return true;}
    ClickCharacterPoint((Point-(FVector2D(W,H)-FVector2D(320,200)*Scale)*0.5)/Scale);
    return true;
}
void ANativeWadTownHUD::ClickCharacterPoint(FVector2D Point)
{
    if(!IsCharacterFrontendOpen()||CharacterFrontend->DismissTitle()){return;}
    if(GetNetMode()!=NM_Standalone&&CharacterFrontend->Page!=WadCharacterFrontend::EPage::Leave){return;}
    if(const auto* Data=NativeWadTown::FindContent(*GetWorld())){CharacterFrontend->Click(*this,Point,*Data);}
    if(!IsCharacterFrontendOpen()){ReleaseCharacterFrontend(true);}
}
bool ANativeWadTownHUD::DrawCharacterFrontend(const UNativeWadTownData& Content)
{
    if(!bCheckedCharacterFrontend&&GetOwningPawn())
    {
        bCheckedCharacterFrontend=true;
        const auto& URL=GetWorld()->URL;
        const auto* Player=Cast<ANativeWadPlayer>(GetOwningPawn());
        if(GetNetMode()==NM_Standalone&&Player&&Player->CanChooseWadClass()&&!URL.HasOption(TEXT("WadLoad"))
            &&!URL.HasOption(TEXT("WadReview"))&&!URL.HasOption(TEXT("WadSkipCharacterFrontend")))
        {OpenCharacterRoster(true);}
    }
    if(!IsCharacterFrontendOpen()){return false;}
    using WadCharacterFrontend::EPage;
    if((GetNetMode()!=NM_Standalone)!=(CharacterFrontend->Page==EPage::Leave))
    {
        CharacterFrontend->Page=EPage::Closed;
        ReleaseCharacterFrontend(true);
        return false;
    }
    if(CharacterFrontend->Page==EPage::Connecting)
    {
        const FString Error=NativeWadCoop::LastError(this);
        if(!Error.IsEmpty()){CharacterFrontend->ConnectionError(Error,CharacterFrontend->ReturnPage);}
    }
    SyncCharacterFrontendInput();
    if(CharacterFrontend->Title)
    {
        if(CharacterFrontend->Title->Draw(*GetWorld(),*Canvas,Content)){return true;}
        CharacterFrontend->DismissTitle();
    }
    CharacterFrontend->Draw(*Canvas,Content,*this);return true;
}
void ANativeWadTownHUD::SyncCharacterFrontendInput()
{
    if(!IsCharacterFrontendOpen()||CharacterFrontendInput||!FSlateApplication::IsInitialized()||!GetGameInstance()){return;}
    if(auto* Viewport=GetGameInstance()->GetGameViewportClient())
    {
        CharacterFrontendInput=SNew(WadCharacterFrontend::SCharacterInput,this);
        Viewport->AddViewportWidgetContent(CharacterFrontendInput.ToSharedRef(),30);
        if(auto* PC=GetOwningPlayerController())
        {PC->FlushPressedKeys();PC->bShowMouseCursor=true;PC->CurrentMouseCursor=EMouseCursor::Default;
        FInputModeGameAndUI Mode;Mode.SetWidgetToFocus(CharacterFrontendInput);Mode.SetHideCursorDuringCapture(false);
        Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);PC->SetInputMode(Mode);}
        FSlateApplication::Get().SetKeyboardFocus(CharacterFrontendInput);
    }
}
void ANativeWadTownHUD::ReleaseCharacterFrontend(bool Restore)
{
    if(CharacterFrontend){CharacterFrontend->DismissTitle();}
    if(CharacterFrontendInput&&GetGameInstance())
    {if(auto* V=GetGameInstance()->GetGameViewportClient()){V->RemoveViewportWidgetContent(CharacterFrontendInput.ToSharedRef());}}
    CharacterFrontendInput.Reset();
    if(Restore){if(auto* PC=GetOwningPlayerController()){PC->FlushPressedKeys();FInputModeGameOnly Mode;PC->SetInputMode(Mode);PC->bShowMouseCursor=true;}}
}
