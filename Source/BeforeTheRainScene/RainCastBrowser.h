#pragma once

#include "UObject/WeakObjectPtrTemplates.h"
#include "Widgets/SCompoundWidget.h"

class ARainCastGallery;
class SButton;
DECLARE_DELEGATE_RetVal(bool, FRainVisitCast);

class SRainCastBrowser : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SRainCastBrowser) {}
        SLATE_ARGUMENT(ARainCastGallery*, Gallery)
        SLATE_EVENT(FSimpleDelegate, OnClose)
        SLATE_EVENT(FRainVisitCast, OnVisit)
    SLATE_END_ARGS()

    void Construct(const FArguments& Args);
    bool SupportsKeyboardFocus() const override { return true; }
    FReply OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
    FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
#if WITH_EDITOR
    void ClickNextForQA();
    void ClickFramingForQA();
    void ClickVisitForQA();
#endif

private:
    TWeakObjectPtr<ARainCastGallery> Gallery;
    FSimpleDelegate OnClose;
    FRainVisitCast OnVisit;
    TSharedPtr<SButton> NextButton, FramingButton, VisitButton;
    bool bVisitFailed = false;
    FReply Step(int32 Direction);
    FReply ToggleFraming();
    FReply Close();
    FReply Visit();
    EActiveTimerReturnType FocusAfterAttachment(double CurrentTime, float DeltaTime);
};
