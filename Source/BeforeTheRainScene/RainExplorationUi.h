#pragma once

#include "CoreMinimal.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Brushes/SlateColorBrush.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Text/STextBlock.h"

// The exploration HUD and menu share a single, high-contrast palette.
namespace RainExplorationUi
{
    inline const FLinearColor Paper(.94f,.96f,.98f);
    inline const FLinearColor Muted(.59f,.69f,.73f);
    inline const FLinearColor Accent(.47f,.91f,.80f);
    inline const FSlateRoundedBoxBrush Panel(FLinearColor(.013f,.027f,.041f,.96f),12.f,
        FLinearColor(.091f,.17f,.20f),1.f);
    inline const FSlateRoundedBoxBrush Key(FLinearColor(.035f,.078f,.094f),5.f,
        FLinearColor(.15f,.31f,.33f),1.f);
    inline const FSlateRoundedBoxBrush Nameplate(FLinearColor(.013f,.027f,.041f,.90f),6.f,
        FLinearColor(.091f,.17f,.20f),1.f);
    inline const FSlateRoundedBoxBrush FocusedNameplate(FLinearColor(.021f,.091f,.093f,.96f),6.f,
        FLinearColor(.17f,.40f,.39f),1.f);
    inline const FSlateRoundedBoxBrush Resume(FLinearColor(.03f,.15f,.14f),8.f,
        FLinearColor(.18f,.44f,.40f),1.f);
    inline const FSlateColorBrush Scrim(FLinearColor(.004f,.010f,.018f,.69f));

    struct FPrompt
    {
        FString KeyLabel;
        FString Body;
    };

    // Only recognize an actionable prefix, not instructional prose that happens to mention F.
    inline FPrompt Prompt(const FText& Hint)
    {
        FString Body=Hint.ToString().TrimStartAndEnd();
        if (Body.StartsWith(TEXT("F "),ESearchCase::CaseSensitive))
        {
            const FString Rest=Body.Mid(1).TrimStart();
            if (Rest.StartsWith(TEXT("\u00b7")) && !Rest.Mid(1).TrimStart().IsEmpty())
                return {TEXT("F"), Rest.Mid(1).TrimStart()};
        }
        return {FString(),MoveTemp(Body)};
    }

    inline TSharedRef<SWidget> Keycap(const FText& KeyLabel)
    {
        return SNew(SBorder).BorderImage(&Key).Padding(FMargin(8,3)).HAlign(HAlign_Center)
        [
            SNew(STextBlock).Text(KeyLabel).ColorAndOpacity(Accent)
            .Font(FCoreStyle::GetDefaultFontStyle("Bold",13))
        ];
    }
}