#pragma once

#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Border.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"

namespace RainWidgetStyle
{
    inline const FLinearColor Paper(.94f, .96f, .95f);
    inline const FLinearColor Muted(.62f, .72f, .72f);
    inline const FLinearColor Jade(.22f, .85f, .66f);
    inline const FLinearColor Amber(.98f, .66f, .30f);
    inline const FLinearColor Rose(.97f, .27f, .28f);
    inline const FLinearColor Ink(.012f, .025f, .030f, .95f);
    inline const FLinearColor Edge(.10f, .17f, .18f);

    inline FSlateBrush Plate(const FLinearColor& Fill = Ink, const FLinearColor& Outline = Edge)
    {
        return FSlateRoundedBoxBrush(Fill, 7.f, Outline, 1.f);
    }

    inline UTextBlock* Label(UWidgetTree* Tree, FName Name, const FText& Value, int32 Size,
        const FLinearColor& Color, bool bBold = false)
    {
        auto* Text = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
        auto Font = Text->GetFont();
        Font.Size = Size;
        Font.TypefaceFontName = bBold ? TEXT("Bold") : TEXT("Regular");
        Text->SetFont(Font);
        Text->SetText(Value);
        Text->SetColorAndOpacity(FSlateColor(Color));
        return Text;
    }

    inline UProgressBar* Gauge(UWidgetTree* Tree, FName Name, const FLinearColor& Tint)
    {
        auto* Bar = Tree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), Name);
        FProgressBarStyle Style;
        Style.SetBackgroundImage(FSlateRoundedBoxBrush(FLinearColor(.08f, .12f, .13f), 2.f));
        Style.SetFillImage(FSlateRoundedBoxBrush(FLinearColor::White, 2.f));
        Bar->SetWidgetStyle(Style);
        Bar->SetBarFillStyle(EProgressBarFillStyle::Scale);
        Bar->SetBorderPadding(FVector2D::ZeroVector);
        Bar->SetFillColorAndOpacity(Tint);
        Bar->SetPercent(1.f);
        return Bar;
    }

    inline void UpdateText(UTextBlock* Control, const FText& Value)
    {
        if (Control && !Control->GetText().EqualTo(Value)) Control->SetText(Value);
    }

    inline void UpdateGauge(UProgressBar* Control, float Value, float Max)
    {
        if (Control)
        {
            const float Ratio = Max > 0.f ? FMath::Clamp(Value / Max, 0.f, 1.f) : 0.f;
            if (!FMath::IsNearlyEqual(Control->GetPercent(), Ratio)) Control->SetPercent(Ratio);
        }
    }
}
