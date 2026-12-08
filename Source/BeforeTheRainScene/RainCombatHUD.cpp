#include "RainCombatHUD.h"
#include "RainParty.h"
#include "RainPlayController.h"
#include "RainStationEncounter.h"
#include "RainWidgetStyle.h"
#include "RainExplorationUi.h"
#include "Components/CanvasPanelSlot.h"
#if WITH_EDITOR
#include "Components/CanvasPanel.h"

#include "Kismet2/BlueprintEditorUtils.h"
#include "WidgetBlueprint.h"
#endif

#define LOCTEXT_NAMESPACE "RainCombatHUD"

namespace
{
    FName MemberKey(int32 Index, const TCHAR* Field)
    {
        return FName(FString::Printf(TEXT("Member%d%s"), Index + 1, Field));
    }

#if WITH_EDITOR
    using namespace RainWidgetStyle;

    void Place(UCanvasPanel* Canvas, UWidget* Widget, FVector2D Position, FVector2D Size,
        FVector2D Corner = FVector2D::ZeroVector)
    {
        auto* Slot = Canvas->AddChildToCanvas(Widget);
        Slot->SetAnchors(FAnchors(Corner.X, Corner.Y));
        Slot->SetAlignment(Corner);
        Slot->SetPosition(Position);
        Slot->SetSize(Size);
    }

    UCanvasPanel* Card(UWidgetTree* Tree, UCanvasPanel* Parent, FName Name,
        FVector2D Position, FVector2D Size, FVector2D Corner)
    {
        auto* Background = Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), Name);
        Background->SetBrush(Plate());
        Background->SetPadding(FMargin(0));
        Place(Parent, Background, Position, Size, Corner);
        auto* Contents = Tree->ConstructWidget<UCanvasPanel>();
        Background->SetContent(Contents);
        return Contents;
    }

    void BuildHUDTree(UWidgetTree* Tree)
    {
        auto* Root = Tree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("CombatScreen"));
        Tree->RootWidget = Root;
        const FVector2D LowerLeft(0, 1), LowerRight(1, 1), UpperRight(1, 0);
        auto* Active = Card(Tree, Root, TEXT("ActivePanel"), {28,-28}, {344,156}, LowerLeft);
        Place(Active, Label(Tree, TEXT("ActiveName"), LOCTEXT("MemberPreview", "윤서연"), 24, Paper, true), {18,8}, {230,42});
        Place(Active, Label(Tree, TEXT("HealthLabel"), LOCTEXT("Health", "체력"), 13, Paper), {18,55}, {75,23});
        auto* HP = Label(Tree, TEXT("HealthValue"), FText::FromString(TEXT("125 / 125")), 13, Paper, true);
        HP->SetJustification(ETextJustify::Right);
        Place(Active, HP, {158,54}, {168,25});
        Place(Active, Gauge(Tree, TEXT("ActiveHealthBar"), Jade), {18,80}, {308,9});
        Place(Active, Label(Tree, TEXT("StaminaLabel"), LOCTEXT("Stamina", "스태미나"), 13, Paper), {18,97}, {100,24});
        auto* SP = Label(Tree, TEXT("StaminaValue"), FText::FromString(TEXT("100 / 100")), 13, Paper, true);
        SP->SetJustification(ETextJustify::Right);
        Place(Active, SP, {158,96}, {168,25});
        Place(Active, Gauge(Tree, TEXT("ActiveStaminaBar"), Amber), {18,123}, {308,7});
        auto* Help = Card(Tree, Root, TEXT("ControlsPanel"), {28,-192}, {344,53}, LowerLeft);
        Place(Help, Label(Tree, TEXT("MovementHelp"), LOCTEXT("MovementHelp", "WASD 이동   ·   Space 점프   ·   Shift 회피"), 12, Muted),
            {14,5}, {318,22});
        Place(Help, Label(Tree, TEXT("CombatHelp"), LOCTEXT("CombatHelp", "좌클릭 연속 공격   ·   E 스킬   ·   1–4 교대"), 12, Paper),
            {14,26}, {318,22});

        auto* Goal = Card(Tree, Root, TEXT("ObjectivePanel"), {-28,28}, {390,86}, UpperRight);
        Place(Goal, Label(Tree, TEXT("ObjectiveLabel"), LOCTEXT("Goal", "현재 목표"), 13, Amber, true), {17,8}, {356,24});
        auto* GoalText = Label(Tree, TEXT("ObjectiveText"), LOCTEXT("GoalPreview", "폐역 승강장을 조사하세요"), 16, Paper, true);
        GoalText->SetAutoWrapText(true);
        Place(Goal, GoalText, {17,36}, {356,47});
        auto* Portal = Label(Tree, TEXT("PortalHint"), LOCTEXT("Return", "Tab  카페로 귀환"), 13, Paper);
        Portal->SetJustification(ETextJustify::Right);
        auto* Travel = Card(Tree, Root, TEXT("TravelPanel"), {-28,121}, {210,35}, UpperRight);
        Place(Travel, Portal, {9,5}, {190,26});

        for (int32 I = 0; I < 4; ++I)
        {
            auto* Member = Card(Tree, Root, MemberKey(I, TEXT("Panel")), {-28.,-28.-64.*(3-I)}, {276,58}, LowerRight);
            auto* Number = Label(Tree, MemberKey(I, TEXT("Key")), FText::AsNumber(I+1), 17, Amber, true);
            Place(Member, Number, {12,9}, {25,35});
            Place(Member, Label(Tree, MemberKey(I, TEXT("Name")), LOCTEXT("MemberPreview", "윤서연"), 15, Paper, true), {42,6}, {85,26});
            Place(Member, Label(Tree, MemberKey(I, TEXT("Skill")), LOCTEXT("SkillPreview", "개인 스킬"), 12, Muted), {42,29}, {121,22});
            auto* State = Label(Tree, MemberKey(I, TEXT("State")), LOCTEXT("Ready", "준비"), 12, Paper);
            State->SetJustification(ETextJustify::Right);
            Place(Member, State, {127,8}, {134,23});
            Place(Member, Gauge(Tree, MemberKey(I, TEXT("HP")), Jade), {171,34}, {91,5});
            Place(Member, Gauge(Tree, MemberKey(I, TEXT("Cooldown")), Amber), {171,44}, {91,3});
        }
    }
#endif
}

#if WITH_EDITOR
bool URainCombatHUD::AuthorLayout(UBlueprint* Blueprint)
{
    auto* HUD = Cast<UWidgetBlueprint>(Blueprint);
    if (!HUD || !HUD->ParentClass || !HUD->ParentClass->IsChildOf(StaticClass()) || !HUD->WidgetTree) return false;
    HUD->Modify();
    // Keep the widget tree's normal serialized name and retain GUIDs for existing named controls.
    auto* Previous = HUD->WidgetTree.Get();
    const FName TreeName = Previous->GetFName();
    const FName PreviousName = MakeUniqueObjectName(GetTransientPackage(), Previous->GetClass(), TEXT("PreviousCombatWidgetTree"));
    if (!Previous->Rename(*PreviousName.ToString(), GetTransientPackage(), REN_DontCreateRedirectors | REN_NonTransactional)) return false;
    HUD->WidgetTree = NewObject<UWidgetTree>(HUD, TreeName, RF_Transactional | RF_ArchetypeObject);
    BuildHUDTree(HUD->WidgetTree);
    TSet<FName> Names;
    HUD->WidgetTree->ForEachWidget([&](UWidget* Widget) {
        Names.Add(Widget->GetFName());
        if (!HUD->WidgetVariableNameToGuidMap.Contains(Widget->GetFName())) HUD->OnVariableAdded(Widget->GetFName());
    });
    TArray<FName> OldNames;
    HUD->WidgetVariableNameToGuidMap.GetKeys(OldNames);
    for (FName Name : OldNames) if (!Names.Contains(Name)) HUD->OnVariableRemoved(Name);
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(HUD);
    return true;
}
#endif

void URainCombatHUD::NativeConstruct()
{
    Super::NativeConstruct();
    ActiveName = WidgetTree->FindWidget<UTextBlock>(TEXT("ActiveName"));
    HealthValue = WidgetTree->FindWidget<UTextBlock>(TEXT("HealthValue"));
    StaminaValue = WidgetTree->FindWidget<UTextBlock>(TEXT("StaminaValue"));
    Objective = WidgetTree->FindWidget<UTextBlock>(TEXT("ObjectiveText"));
    PortalHint = WidgetTree->FindWidget<UTextBlock>(TEXT("PortalHint"));
    Health = WidgetTree->FindWidget<UProgressBar>(TEXT("ActiveHealthBar"));
    Stamina = WidgetTree->FindWidget<UProgressBar>(TEXT("ActiveStaminaBar"));
    for (int32 I = 0; I < UE_ARRAY_COUNT(Members); ++I)
    {
        auto& Member = Members[I];
        Member.Plate = WidgetTree->FindWidget<UBorder>(MemberKey(I, TEXT("Panel")));
        Member.Name = WidgetTree->FindWidget<UTextBlock>(MemberKey(I, TEXT("Name")));
        Member.Skill = WidgetTree->FindWidget<UTextBlock>(MemberKey(I, TEXT("Skill")));
        Member.State = WidgetTree->FindWidget<UTextBlock>(MemberKey(I, TEXT("State")));
        Member.Health = WidgetTree->FindWidget<UProgressBar>(MemberKey(I, TEXT("HP")));
        Member.Cooldown = WidgetTree->FindWidget<UProgressBar>(MemberKey(I, TEXT("Cooldown")));
        Member.LastStyle = INDEX_NONE;
    }
    bRpgLayoutApplied=false;
    Refresh();
}

void URainCombatHUD::NativeTick(const FGeometry& Geometry, float DeltaSeconds)
{
    Super::NativeTick(Geometry, DeltaSeconds);
    RefreshIn -= DeltaSeconds;
    if (RefreshIn <= 0.f) Refresh();
}

void URainCombatHUD::Refresh()
{
    using namespace RainWidgetStyle;
    auto* PC = GetOwningPlayer<ARainPlayController>();
    if (!PC || !PC->Party || !Objective) return;
    if (PC->IsRpgFlow() && !bRpgLayoutApplied)
    {
        bRpgLayoutApplied=true;
        for (const auto* Id : {TEXT("ActivePanel"),TEXT("ControlsPanel"),TEXT("ObjectivePanel"),TEXT("TravelPanel")})
            if (auto* Border=Cast<UBorder>(GetWidgetFromName(FName(Id))))
                Border->SetBrush(RainExplorationUi::Panel);
        if (auto* Goal=GetWidgetFromName(TEXT("ObjectivePanel")))
            if (auto* LayoutSlot=Cast<UCanvasPanelSlot>(Goal->Slot))
            {
                LayoutSlot->SetAnchors(FAnchors(0,0));
                LayoutSlot->SetAlignment(FVector2D::ZeroVector);
                LayoutSlot->SetPosition(FVector2D(24,24));
                LayoutSlot->SetSize(FVector2D(360,86));
            }
        if (auto* GoalLabel=Cast<UTextBlock>(GetWidgetFromName(TEXT("ObjectiveLabel"))))
            GoalLabel->SetColorAndOpacity(FSlateColor(RainExplorationUi::Accent));
        if (Objective)
            if (auto* LayoutSlot=Cast<UCanvasPanelSlot>(Objective->Slot))
                LayoutSlot->SetSize(FVector2D(326,47));
        if (auto* HelpPanel=GetWidgetFromName(TEXT("ControlsPanel")))
            if (auto* LayoutSlot=Cast<UCanvasPanelSlot>(HelpPanel->Slot))
                LayoutSlot->SetSize(FVector2D(344,38));
        if (auto* Movement=GetWidgetFromName(TEXT("MovementHelp")))
            Movement->SetVisibility(ESlateVisibility::Collapsed);
        if (auto* Help=Cast<UTextBlock>(GetWidgetFromName(TEXT("CombatHelp"))))
        {
            if (auto* LayoutSlot=Cast<UCanvasPanelSlot>(Help->Slot)) LayoutSlot->SetPosition(FVector2D(14,8));
            auto Font=Help->GetFont();
            Font.Size=14;
            Help->SetFont(Font);
        }
    }
    RefreshIn = .1f;
    UpdateText(Objective, ARainStationEncounter::ObjectiveText(GetWorld()));
    UpdateText(PortalHint, PC->CanUsePortal() ? LOCTEXT("ExitPortal", "F  마당으로   ·   Tab  카페") : LOCTEXT("Return", "Tab  카페로 귀환"));
    if (PC->IsRpgFlow())
    {
        if (auto* Hint=Cast<UTextBlock>(GetWidgetFromName(TEXT("CombatHelp"))))
            UpdateText(Hint, LOCTEXT("SoloHelp", "좌클릭 공격   ·   E 스킬   ·   Shift 회피"));
        UpdateText(PortalHint, PC->CanUsePortal() ? LOCTEXT("SoloExit", "F   마당으로") : FText::GetEmpty());
        if (auto* Panel=GetWidgetFromName(TEXT("TravelPanel")))
            Panel->SetVisibility(PC->CanUsePortal() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    }
    const int32 Active = PC->Party->GetActiveSlot();
    for (int32 I = 0; I < UE_ARRAY_COUNT(Members); ++I)
    {
        auto& View = Members[I];
        if (!View.Plate) continue;
        const auto* Row = PC->Party->GetStats(I);
        View.Plate->SetVisibility(Row && !PC->IsRpgFlow() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
        if (!Row) continue;
        const float HP = PC->Party->GetHP(I);
        const float Remaining = PC->Party->GetSkillRemaining(I);
        const bool bKO = HP <= 0;
        const int32 Style = bKO ? 2 : I == Active ? 1 : 0;
        if (View.LastStyle != Style)
        {
            View.Plate->SetBrush(Style == 1 ? Plate(FLinearColor(.025f,.095f,.084f,.98f), Jade) : Plate());
            View.Plate->SetRenderOpacity(bKO ? .68f : 1.f);
            View.LastStyle = Style;
        }
        UpdateText(View.Name, Row->DisplayName);
        UpdateText(View.Skill, Row->SkillName);
        FText Status = LOCTEXT("Ready", "준비");
        if (bKO) Status = LOCTEXT("KO", "전투 불능");
        else if (Remaining > 0.f) Status = FText::Format(LOCTEXT("Timer", "{0}초"), FMath::CeilToInt(Remaining));
        if (I == Active && !bKO) Status = FText::Format(LOCTEXT("Active", "출전  ·  {0}"), Status);
        UpdateText(View.State, Status);
        UpdateGauge(View.Health, HP, Row->MaxHP);
        const float ReadyFraction = Row->SkillCooldown > 0.f ? 1.f - Remaining / Row->SkillCooldown : 1.f;
        UpdateGauge(View.Cooldown, bKO ? 0.f : ReadyFraction, 1.f);
        if (I == Active)
        {
            const float SP = PC->Party->GetStamina(I);
            UpdateText(ActiveName, Row->DisplayName);
            UpdateText(HealthValue, FText::Format(LOCTEXT("Ratio", "{0} / {1}"), FMath::CeilToInt(HP), FMath::CeilToInt(Row->MaxHP)));
            UpdateText(StaminaValue, FText::Format(LOCTEXT("Ratio", "{0} / {1}"), FMath::CeilToInt(SP), FMath::CeilToInt(Row->MaxStamina)));
            UpdateGauge(Health, HP, Row->MaxHP);
            UpdateGauge(Stamina, SP, Row->MaxStamina);
        }
    }
}

#undef LOCTEXT_NAMESPACE
