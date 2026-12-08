#include "RainCastBrowser.h"
#include "RainCastGallery.h"
#include "Framework/Application/SlateApplication.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "InputCoreTypes.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "RainCastBrowser"

void SRainCastBrowser::Construct(const FArguments& Args)
{
    Gallery = Args._Gallery;
    OnClose = Args._OnClose;
    OnVisit = Args._OnVisit;
    const FLinearColor Ivory(.99f,.95f,.87f);
    const FLinearColor Sand(.92f,.75f,.51f);
    static const FSlateRoundedBoxBrush Plaque(FLinearColor(.032f,.025f,.021f,.95f), 10.f);
    static const FButtonStyle Style = FButtonStyle()
        .SetNormal(FSlateRoundedBoxBrush(FLinearColor(.061f,.048f,.038f,.96f), 7.f, FLinearColor(.32f,.24f,.17f), 1.f))
        .SetHovered(FSlateRoundedBoxBrush(FLinearColor(.19f,.13f,.082f), 7.f, FLinearColor(.80f,.61f,.38f), 1.f))
        .SetPressed(FSlateRoundedBoxBrush(FLinearColor(.12f,.084f,.058f), 7.f))
        .SetNormalPadding(FMargin(0)).SetPressedPadding(FMargin(0));
    auto Button = [Ivory](TAttribute<FText> Label, FOnClicked Action)
    {
        return SNew(SButton).IsFocusable(false).ButtonStyle(&Style).ContentPadding(FMargin(15,9)).OnClicked(Action)
            [ SNew(STextBlock).Text(Label).Font(FCoreStyle::GetDefaultFontStyle("Regular",15)).ColorAndOpacity(Ivory) ];
    };
    NextButton = Button(LOCTEXT("Next","다음  →"), FOnClicked::CreateSP(this, &SRainCastBrowser::Step,1));
    VisitButton = Button(LOCTEXT("Visit","마당에서 만나기"), FOnClicked::CreateSP(this, &SRainCastBrowser::Visit));
    FramingButton = Button(TAttribute<FText>::CreateLambda([this] {
        return Gallery.IsValid() && Gallery->IsFullLength() ? LOCTEXT("Portrait","상반신 보기") : LOCTEXT("Full","전신 보기");
    }), FOnClicked::CreateSP(this, &SRainCastBrowser::ToggleFraming));
    ChildSlot
    [
        SNew(SOverlay)
        + SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(23)
        [
            SNew(SVerticalBox)
            + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
            [
                SNew(SHorizontalBox)
                + SHorizontalBox::Slot().AutoWidth().Padding(0,0,7,0)
                [ SNew(SBox).IsEnabled_Lambda([this] { return Gallery.IsValid() && Gallery->HasModel(); }) [ VisitButton.ToSharedRef() ] ]
                + SHorizontalBox::Slot().AutoWidth()
                [ Button(LOCTEXT("Back","카페로 돌아가기  ·  Esc"), FOnClicked::CreateSP(this, &SRainCastBrowser::Close)) ]
            ]
            + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right).Padding(0,4,0,0)
            [
                SNew(SBorder).BorderImage(&Plaque).Padding(FMargin(12,6))
                .Visibility_Lambda([this] { return bVisitFailed ? EVisibility::Visible : EVisibility::Collapsed; })
                [ SNew(STextBlock).Text(LOCTEXT("VisitUnavailable","지금은 마당으로 이동할 수 없습니다."))
                    .ColorAndOpacity(Ivory).Font(FCoreStyle::GetDefaultFontStyle("Regular",14)) ]
            ]
        ]
        + SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(25)
        [
            SNew(SBorder).BorderImage(&Plaque).Padding(FMargin(20,16))
            [
                SNew(SVerticalBox)
                + SVerticalBox::Slot().AutoHeight()
                [
                    SNew(STextBlock).Text_Lambda([this] {
                        if (!Gallery.IsValid()) return FText::GetEmpty();
                        return FText::Format(LOCTEXT("Count","인물 보기   {0} / {1}"),
                            FText::AsNumber(Gallery->GetIndex()+1), FText::AsNumber(ARainCastGallery::NumLooks));
                    }).ColorAndOpacity(Sand).Font(FCoreStyle::GetDefaultFontStyle("Bold",14))
                ]
                + SVerticalBox::Slot().AutoHeight().Padding(0,3,0,0)
                [
                    SNew(STextBlock).WrapTextAt(350.f).Text_Lambda([this] { return Gallery.IsValid() ? Gallery->Title : FText::GetEmpty(); })
                        .ColorAndOpacity(Ivory).Font(FCoreStyle::GetDefaultFontStyle("Bold",25))
                ]
                + SVerticalBox::Slot().AutoHeight().Padding(0,3,0,0)
                [
                    SNew(STextBlock).WrapTextAt(350.f).Text_Lambda([this] { return Gallery.IsValid() ? Gallery->Credit : FText::GetEmpty(); })
                        .Visibility_Lambda([this] { return Gallery.IsValid() && !Gallery->Credit.IsEmpty() ? EVisibility::Visible : EVisibility::Collapsed; })
                        .ColorAndOpacity(FLinearColor(.78f,.70f,.60f)).Font(FCoreStyle::GetDefaultFontStyle("Regular",12))
                ]
                + SVerticalBox::Slot().AutoHeight().Padding(0,12,0,0)
                [
                    SNew(SHorizontalBox)
                    + SHorizontalBox::Slot().AutoWidth().Padding(0,0,5,0)
                    [ Button(LOCTEXT("Previous","←  이전"), FOnClicked::CreateSP(this, &SRainCastBrowser::Step,-1)) ]
                    + SHorizontalBox::Slot().AutoWidth().Padding(0,0,5,0)
                    [ NextButton.ToSharedRef() ]
                    + SHorizontalBox::Slot().AutoWidth()
                    [ FramingButton.ToSharedRef() ]
                ]
            ]
        ]
        + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
        [
            SNew(SBorder).Visibility_Lambda([this] { return Gallery.IsValid() && !Gallery->HasModel() ? EVisibility::Visible : EVisibility::Collapsed; })
                .BorderImage(&Plaque).Padding(FMargin(18,12))
                [ SNew(STextBlock).Text(LOCTEXT("Unavailable","인물 모델을 불러올 수 없습니다."))
                    .ColorAndOpacity(Ivory).Font(FCoreStyle::GetDefaultFontStyle("Regular",16)) ]
        ]
    ];
    RegisterActiveTimer(0.f, FWidgetActiveTimerDelegate::CreateSP(this, &SRainCastBrowser::FocusAfterAttachment));
}

EActiveTimerReturnType SRainCastBrowser::FocusAfterAttachment(double, float)
{
    // Slate can defer attaching the viewport overlay until the click that opened it has finished.
    if (!Gallery.IsValid()) return EActiveTimerReturnType::Stop;
    auto& Slate = FSlateApplication::Get();
    if (HasKeyboardFocus() || Slate.SetUserFocus(Slate.GetUserIndexForKeyboard(), AsShared(), EFocusCause::SetDirectly))
        return EActiveTimerReturnType::Stop;
    return EActiveTimerReturnType::Continue;
}

FReply SRainCastBrowser::Step(int32 Direction)
{
    bVisitFailed = false;
    if (Gallery.IsValid()) Gallery->Select(Gallery->GetIndex() + Direction);
    return FReply::Handled();
}

FReply SRainCastBrowser::Visit()
{
    bVisitFailed = !OnVisit.IsBound() || !OnVisit.Execute();
    return FReply::Handled();
}

#if WITH_EDITOR
void SRainCastBrowser::ClickNextForQA() { NextButton->SimulateClick(); }
void SRainCastBrowser::ClickFramingForQA() { FramingButton->SimulateClick(); }
void SRainCastBrowser::ClickVisitForQA() { VisitButton->SimulateClick(); }
#endif

FReply SRainCastBrowser::ToggleFraming()
{
    if (Gallery.IsValid()) Gallery->ToggleFraming();
    return FReply::Handled();
}

FReply SRainCastBrowser::Close()
{
    OnClose.ExecuteIfBound();
    return FReply::Handled();
}

FReply SRainCastBrowser::OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
    if (Event.IsRepeat()) return FReply::Handled();
    if (Event.GetKey() == EKeys::Left || Event.GetKey() == EKeys::Gamepad_DPad_Left) return Step(-1);
    if (Event.GetKey() == EKeys::Right || Event.GetKey() == EKeys::Gamepad_DPad_Right) return Step(1);
    if (Event.GetKey() == EKeys::SpaceBar || Event.GetKey() == EKeys::Gamepad_FaceButton_Bottom) return ToggleFraming();
    if (Event.GetKey() == EKeys::Escape || Event.GetKey() == EKeys::Gamepad_FaceButton_Right) return Close();
    return SCompoundWidget::OnKeyDown(Geometry, Event);
}

FReply SRainCastBrowser::OnMouseButtonDown(const FGeometry&, const FPointerEvent&)
{
    return FReply::Handled().SetUserFocus(AsShared(), EFocusCause::Mouse);
}

#undef LOCTEXT_NAMESPACE
