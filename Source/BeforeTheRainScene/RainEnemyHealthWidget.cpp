#include "RainEnemyHealthWidget.h"
#include "RainStationEncounter.h"
#include "RainWidgetStyle.h"
#include "Components/SizeBox.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"

TSharedRef<SWidget> URainEnemyHealthWidget::RebuildWidget()
{
    using namespace RainWidgetStyle;
    if (!WidgetTree->RootWidget)
    {
        auto* Back = WidgetTree->ConstructWidget<UBorder>();
        WidgetTree->RootWidget = Back;
        Back->SetBrush(Plate());
        Back->SetPadding(FMargin(6, 1, 6, 3));
        auto* Stack = WidgetTree->ConstructWidget<UVerticalBox>();
        Back->SetContent(Stack);
        Name = Label(WidgetTree, TEXT("EnemyName"), FText::GetEmpty(), 11, Paper, true);
        Name->SetJustification(ETextJustify::Center);
        Stack->AddChildToVerticalBox(Name)->SetHorizontalAlignment(HAlign_Fill);
        auto* Track = WidgetTree->ConstructWidget<USizeBox>();
        Track->SetHeightOverride(5);
        Health = Gauge(WidgetTree, TEXT("EnemyHealthBar"), Rose);
        Track->SetContent(Health);
        Stack->AddChildToVerticalBox(Track)->SetPadding(FMargin(0, 1, 0, 0));
    }
    Refresh();
    return Super::RebuildWidget();
}

void URainEnemyHealthWidget::SetEnemy(ARainStationEncounter* NewEnemy)
{
    Enemy = NewEnemy;
    Refresh();
}

void URainEnemyHealthWidget::NativeTick(const FGeometry& Geometry, float DeltaSeconds)
{
    Super::NativeTick(Geometry, DeltaSeconds);
    RefreshIn -= DeltaSeconds;
    if (RefreshIn <= 0.f) Refresh();
}

void URainEnemyHealthWidget::Refresh()
{
    using namespace RainWidgetStyle;
    RefreshIn = .1f;
    const auto* Target = Enemy.Get();
    if (!Target || !Health) return;
    UpdateText(Name, Target->NameText);
    const auto Tint = Target->IsAttackPending() ? Amber : Rose;
    if (Health->GetFillColorAndOpacity() != Tint) Health->SetFillColorAndOpacity(Tint);
    UpdateGauge(Health, Target->GetRemainingHP(), Target->MaxHP);
}
