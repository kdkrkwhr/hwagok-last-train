#include "RainImpactFeedback.h"
#include "RainActionCharacter.h"
#include "RainStationEncounter.h"
#include "RainWidgetStyle.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Framework/Application/SlateApplication.h"
#include "Components/WidgetComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Misc/App.h"
#include "Shakes/WaveOscillatorCameraShakePattern.h"
#include "TimerManager.h"

namespace
{
    constexpr float HitStopRate = .05f;

    void HoldActor(AActor* Actor, float Seconds)
    {
        if (!IsValid(Actor)) return;
        auto* Hold = Actor->FindComponentByClass<URainHitStopComponent>();
        if (!Hold)
        {
            Hold = NewObject<URainHitStopComponent>(Actor);
            Actor->AddInstanceComponent(Hold);
            Hold->RegisterComponent();
        }
        Hold->Hold(Seconds);
    }
}

void URainImpactFeedback::Play(ARainActionCharacter* Attacker, ARainStationEncounter* Target,
    float ActualDamage, const FVector& Location, float Strength)
{
    if (!IsValid(Attacker) || !Target || ActualDamage <= 0.f || !Attacker->GetWorld()) return;
    const float Amount = FMath::Clamp(Strength, 0.f, 1.f);
    const float Hold = FMath::Lerp(.04f, .06f, Amount);
    HoldActor(Attacker, Hold);
    HoldActor(Target, Hold);

    auto* World = Attacker->GetWorld();
    if (World->GetNetMode() == NM_DedicatedServer) return;
    auto* PC = World->GetFirstPlayerController();
    if (!PC || !PC->IsLocalController()) return;
    if (PC->PlayerCameraManager)
        PC->PlayerCameraManager->StartCameraShake(URainImpactShake::StaticClass(), FMath::Lerp(.35f, 1.f, Amount));
    FActorSpawnParameters Spawn;
    Spawn.Owner = Attacker;
    Spawn.OverrideLevel = Target->GetLevel();
    Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    const FVector Contact = Target->Hurtbox ? Target->Hurtbox->Bounds.GetBox().GetClosestPointTo(Location) : Location;
    const FVector Start = Contact + FVector(0, 0, 28);
    if (auto* Number = World->SpawnActor<ARainDamageNumber>(ARainDamageNumber::StaticClass(), Start, FRotator::ZeroRotator, Spawn))
        Number->Show(ActualDamage, Amount);
}

void URainHitStopComponent::Hold(float Duration)
{
    auto* Owner = GetOwner();
    auto& Timers = GetWorld()->GetTimerManager();
    if (!bHeld)
    {
        OriginalRate = Owner->CustomTimeDilation;
        bHeld = true;
    }
    Owner->CustomTimeDilation = HitStopRate;
    // Timers use world time and keep running when this actor is tagged out, hidden or defeated.
    const float HoldFor = FMath::Max(Duration, Timers.GetTimerRemaining(RestoreTimer));
    Timers.SetTimer(RestoreTimer, this, &URainHitStopComponent::Restore, HoldFor);
}

void URainHitStopComponent::Restore()
{
    if (bHeld && GetOwner() && FMath::IsNearlyEqual(GetOwner()->CustomTimeDilation, HitStopRate))
        GetOwner()->CustomTimeDilation = OriginalRate;
    bHeld = false;
}

void URainHitStopComponent::EndPlay(EEndPlayReason::Type Reason)
{
    if (GetWorld()) GetWorld()->GetTimerManager().ClearTimer(RestoreTimer);
    Restore();
    Super::EndPlay(Reason);
}

URainImpactShake::URainImpactShake(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
    bSingleInstance = true;
    auto* Pattern = CreateDefaultSubobject<UWaveOscillatorCameraShakePattern>(TEXT("StrikeRecoil"));
    Pattern->Duration = .17f;
    Pattern->BlendInTime = .008f;
    Pattern->BlendOutTime = .13f;
    Pattern->X.Amplitude = .3f;
    Pattern->Y.Amplitude = 1.6f;
    Pattern->Z.Amplitude = 1.1f;
    Pattern->Pitch.Amplitude = .9f;
    Pattern->Yaw.Amplitude = .55f;
    Pattern->Roll.Amplitude = .25f;
    Pattern->FOV.Amplitude = 0.f;
    Pattern->LocationFrequencyMultiplier = 68.f;
    Pattern->RotationFrequencyMultiplier = 77.f;
    SetRootShakePattern(Pattern);
}

TSharedRef<SWidget> URainDamageNumberWidget::RebuildWidget()
{
    if (!WidgetTree->RootWidget)
    {
        auto* Plate = WidgetTree->ConstructWidget<UBorder>();
        Plate->SetBrush(RainWidgetStyle::Plate(FLinearColor(.025f,.015f,.009f,.93f), FLinearColor(.68f,.40f,.16f)));
        Plate->SetPadding(FMargin(0));
        Plate->SetHorizontalAlignment(HAlign_Center);
        Plate->SetVerticalAlignment(VAlign_Center);
        Number = RainWidgetStyle::Label(WidgetTree, TEXT("ActualDamage"), FText::GetEmpty(), 33,
            RainWidgetStyle::Paper, true);
        Number->SetJustification(ETextJustify::Center);
        auto Font = Number->GetFont();
        Font.OutlineSettings.OutlineSize = 3;
        Font.OutlineSettings.OutlineColor = FLinearColor(.018f, .013f, .018f, 1.f);
        Number->SetFont(Font);
        Number->SetShadowOffset({1, 2});
        Number->SetShadowColorAndOpacity(FLinearColor::Black);
        Plate->SetContent(Number);
        WidgetTree->RootWidget = Plate;
    }
    ApplyText();
    return Super::RebuildWidget();
}

void URainDamageNumberWidget::SetDamage(float Amount, float Strength)
{
    DisplayAmount = Amount;
    Intensity = Strength;
    ApplyText();
}

void URainDamageNumberWidget::ApplyText()
{
    if (!Number) return;
    FNumberFormattingOptions Format;
    Format.SetMaximumFractionalDigits(1);
    Number->SetText(FText::AsNumber(DisplayAmount, &Format));
    Number->SetColorAndOpacity(FSlateColor(Intensity >= .85f ? RainWidgetStyle::Amber : RainWidgetStyle::Paper));
}

void URainDamageDisplayComponent::PaintNumber()
{
    if (!FSlateApplication::IsInitialized() || !FApp::CanEverRender()) return;
    // A short-lived hit label needs a populated render target on its first visible frame.
    UpdateWidget();
    if (GetSlateWindow().IsValid())
    {
        DrawWidgetToRenderTarget(0.f);
        MarkRenderStateDirty();
    }
}

ARainDamageNumber::ARainDamageNumber()
{
    PrimaryActorTick.bCanEverTick = true;
    SetActorEnableCollision(false);
    Display = CreateDefaultSubobject<URainDamageDisplayComponent>(TEXT("DamageDisplay"));
    SetRootComponent(Display);
    Display->SetWidgetSpace(EWidgetSpace::World);
    Display->SetWidgetClass(URainDamageNumberWidget::StaticClass());
    Display->SetDrawSize({116, 60});
    Display->SetTickWhenOffscreen(true);
    Display->SetTickMode(ETickMode::Enabled);
    Display->SetPivot({.5, .5});
    Display->SetBlendMode(EWidgetBlendMode::Transparent);
    Display->SetOpacityFromTexture(1.f);
    Display->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Display->SetGenerateOverlapEvents(false);
    Display->SetCastShadow(false);
    Display->SetTranslucentSortPriority(4);
    Display->SetTwoSided(true);
    Display->SetOwnerNoSee(true);
    Display->SetRelativeScale3D(FVector(.67));
    // Composite the owner's number in the same screen layer as the health bars. The native
    // world surface remains available for other viewpoints and still paints the in-world label.
    ScreenDisplay = CreateDefaultSubobject<UWidgetComponent>(TEXT("PlayerDamageProjection"));
    ScreenDisplay->SetupAttachment(Display);
    ScreenDisplay->SetWidgetSpace(EWidgetSpace::Screen);
    ScreenDisplay->SetWidgetClass(URainDamageNumberWidget::StaticClass());
    ScreenDisplay->SetDrawSize({116, 60});
    ScreenDisplay->SetPivot({.5,.5});
    ScreenDisplay->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    ScreenDisplay->SetGenerateOverlapEvents(false);
}

void ARainDamageNumber::Show(float Amount, float Strength)
{
    Display->InitWidget();
    if (auto* Widget = Cast<URainDamageNumberWidget>(Display->GetUserWidgetObject()))
    {
        Widget->SetDamage(Amount, Strength);
        Display->PaintNumber();
    }
    Origin = GetActorLocation();
    const auto* PC = GetWorld()->GetFirstPlayerController();
    if (PC) ScreenDisplay->SetOwnerPlayer(PC->GetLocalPlayer());
    ScreenDisplay->InitWidget();
    if (auto* Projection = Cast<URainDamageNumberWidget>(ScreenDisplay->GetUserWidgetObject()))
        Projection->SetDamage(Amount, Strength);
    if (PC && PC->PlayerCameraManager)
    {
        const FVector ToCamera = PC->PlayerCameraManager->GetCameraLocation() - Origin;
        SetActorRotation(ToCamera.Rotation());
        const FVector Right = FRotationMatrix(PC->PlayerCameraManager->GetCameraRotation()).GetUnitAxis(EAxis::Y);
        // Keep the digits beside the contact even when the player's silhouette and the target line up.
        Origin += ToCamera.GetSafeNormal() * 45.f + Right * 56.f + FVector(0, 0, 18);
        Drift = FMath::RandRange(6.f, 20.f) * Right;
        SetActorLocation(Origin);
    }
    SetActorScale3D(FVector(FMath::Lerp(.55f, .78f, Strength)));
    SetLifeSpan(Duration);
}

void ARainDamageNumber::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    Age += DeltaSeconds;
    const float T = FMath::Clamp(Age / Duration, 0.f, 1.f);
    const FVector Point = Origin + FVector(0,0,82.f * (1.f-FMath::Square(1.f-T))) + Drift*T;
    if (const auto* PC = GetWorld()->GetFirstPlayerController(); PC && PC->PlayerCameraManager)
    {
        const FVector ToCamera = PC->PlayerCameraManager->GetCameraLocation() - Point;
        SetActorLocationAndRotation(Point, ToCamera.Rotation());
        if (auto* Projection = ScreenDisplay->GetUserWidgetObject())
        {
            const float Scale = FMath::Clamp(450.f / FMath::Max(1.f, float(ToCamera.Size())), .7f, 1.2f);
            Projection->SetRenderScale(FVector2D(Scale));
        }
    }
    // The component tint operates on its translucent world material without a widget-tree redraw.
    const float Opacity = 1.f - FMath::SmoothStep(.35f, 1.f, T);
    Display->SetTintColorAndOpacity(FLinearColor(1,1,1, Opacity));
    if (auto* Projection = ScreenDisplay->GetUserWidgetObject()) Projection->SetRenderOpacity(Opacity);
}
