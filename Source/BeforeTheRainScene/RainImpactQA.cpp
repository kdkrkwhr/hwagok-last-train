#include "RainPlayController.h"

#if WITH_EDITOR
#include "AssetCompilingManager.h"
#include "ContentStreaming.h"
#include "RainActionCharacter.h"
#include "RainCombatHUD.h"
#include "RainDialogueGameMode.h"
#include "RainEnemyHealthWidget.h"
#include "RainImpactFeedback.h"
#include "RainStationEncounter.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Camera/CameraModifier_CameraShake.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "Components/WidgetComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/TextureRenderTarget2D.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "InputKeyEventArgs.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "TextureResource.h"
#include "TimerManager.h"
#include "UnrealClient.h"

namespace
{
    struct FRainImpactTrial
    {
        FTimerHandle Poll;
        FDelegateHandle SpawnListener;
        TWeakObjectPtr<ARainStationEncounter> Target;
        TWeakObjectPtr<ARainStationEncounter> Bystander;
        TWeakObjectPtr<ARainDamageNumber> Number;
        double Started = 0., AlignedAt = -1., HitAt = -1.;
        double FirstHeight = 0.;
        float BeforeHP = 0.f, PlayerRate = 1.f, TargetRate = 1.f, BystanderRate = 1.f, WorldRate = 1.f;
        bool bEntered = false, bStruck = false, bScreenshot = false;
        bool bHadScreenMessages = false;
        bool bStop = false, bShake = false, bLocal = false, bRose = false, bFaded = false;
        bool bDigits = false, bHUD = false, bHealthBar = false;
        bool bPaintedGlyphs = false;
    };
}

void StartRainImpactQA(ARainPlayController* PC)
{
    UWorld* World = PC->GetWorld();
    auto Trial = MakeShared<FRainImpactTrial>();
    Trial->Started = World->GetTimeSeconds();
    auto Key = [PC](FKey Input, EInputEvent Event) {
        PC->InputKey(FInputKeyEventArgs(GEngine->GameViewport->Viewport,
            FInputDeviceId::CreateFromInternalId(0), Input, Event, FPlatformTime::Cycles64()));
    };
    // Sample at the world spawn notification, before a slow rendered frame can consume the hit stop.
    Trial->SpawnListener = World->AddOnActorSpawnedHandler(FOnActorSpawned::FDelegate::CreateWeakLambda(PC,
        [PC, Trial, World](AActor* Actor) {
            auto* Number = Cast<ARainDamageNumber>(Actor);
            auto* Target = Trial->Target.Get();
            APawn* Player = PC->GetPawn();
            if (!Number || !Target || !Player || Trial->HitAt >= 0.) return;
            Trial->Number = Number;
            Trial->HitAt = World->GetTimeSeconds();
            Trial->FirstHeight = Number->GetActorLocation().Z;
            Trial->bStop = FMath::IsNearlyEqual(Player->CustomTimeDilation, .05f)
                && FMath::IsNearlyEqual(Target->CustomTimeDilation, .05f);
            Trial->bLocal = Trial->Bystander.IsValid() && FMath::IsNearlyEqual(Trial->Bystander->CustomTimeDilation, Trial->BystanderRate)
                && FMath::IsNearlyEqual(World->GetWorldSettings()->GetEffectiveTimeDilation(), Trial->WorldRate)
                && FMath::IsNearlyEqual(PC->CustomTimeDilation, 1.f);
            if (PC->PlayerCameraManager)
            {
                auto* Mod = Cast<UCameraModifier_CameraShake>(PC->PlayerCameraManager->FindCameraModifierByClass(UCameraModifier_CameraShake::StaticClass()));
                TArray<FActiveCameraShakeInfo> Shakes;
                if (Mod) Mod->GetActiveCameraShakes(Shakes);
                Trial->bShake = Shakes.ContainsByPredicate([](const FActiveCameraShakeInfo& Info) {
                    return Info.ShakeInstance && Info.ShakeInstance->IsA<URainImpactShake>();
                });
            }
        }));
    World->GetTimerManager().SetTimer(Trial->Poll, FTimerDelegate::CreateWeakLambda(PC, [PC, World, Trial, Key] {
        const double Now = World->GetTimeSeconds();
        auto End = [&](bool Success, const TCHAR* Detail) {
            if (Trial->bStruck) GAreScreenMessagesEnabled = Trial->bHadScreenMessages;
            UE_LOG(LogTemp, Display, TEXT("RAIN_IMPACT_QA result=%s detail=%s stop=%d camera=%d isolated=%d rise=%d fade=%d digits=%d painted=%d hud=%d enemyBar=%d"),
                Success ? TEXT("PASS") : TEXT("FAIL"), Detail, Trial->bStop, Trial->bShake, Trial->bLocal,
                Trial->bRose, Trial->bFaded, Trial->bDigits, Trial->bPaintedGlyphs, Trial->bHUD, Trial->bHealthBar);
            World->RemoveOnActorSpawnedHandler(Trial->SpawnListener);
            World->GetTimerManager().ClearTimer(Trial->Poll);
        };
        if (Now - Trial->Started > 50.) { End(false, TEXT("timed out waiting for dungeon, input or confirmed hit")); return; }
        if (!Trial->bEntered)
        {
            if (Now - Trial->Started < 1.5) return;
            Key(EKeys::Tab, IE_Pressed);
            Key(EKeys::Tab, IE_Released);
            Trial->bEntered = true;
            return;
        }
        auto* Player = Cast<ARainActionCharacter>(PC->GetPawn());
        if (!Player || !PC->IsInDungeon()) return;
        if (!Trial->Target.IsValid() || !Trial->Bystander.IsValid())
        {
            for (TActorIterator<ARainStationEncounter> It(World); It; ++It)
            {
                if (It->bRival) Trial->Bystander = *It;
                else if (It->IsUnlocked() && !It->IsDefeated() && (!Trial->Target.IsValid()
                    || FVector::DistSquared(It->GetActorLocation(), Player->GetActorLocation()) <
                        FVector::DistSquared(Trial->Target->GetActorLocation(), Player->GetActorLocation()))) Trial->Target = *It;
            }
            if (!Trial->Target.IsValid() || !Trial->Bystander.IsValid()) return;
            Trial->AlignedAt = Now;
            Trial->PlayerRate = Player->CustomTimeDilation;
            Trial->TargetRate = Trial->Target->CustomTimeDilation;
            Trial->BystanderRate = Trial->Bystander->CustomTimeDilation;
            Trial->WorldRate = World->GetWorldSettings()->GetEffectiveTimeDilation();
        }
        auto* Target = Trial->Target.Get();
        if (!Trial->bStruck)
        {
            const FRotator Heading(0, 16, 0);
            const FVector Spot = Target->GetActorLocation() - Heading.Vector()*140.f + FVector(0, 0, 90);
            Player->SetActorLocationAndRotation(Spot, Heading, false, nullptr, ETeleportType::TeleportPhysics);
            PC->SetControlRotation(FRotator(-9, Heading.Yaw - 27.f, 0));
            if (Now - Trial->AlignedAt < 1.6) return;
            Trial->BeforeHP = Target->GetRemainingHP();
            Trial->bStruck = true;
            FAssetCompilingManager::Get().FinishAllCompilation();
            IStreamingManager::Get().StreamAllResources(0.f);
            Trial->bHadScreenMessages = GAreScreenMessagesEnabled;
            GAreScreenMessagesEnabled = false;
            Key(EKeys::E, IE_Pressed);
            Key(EKeys::E, IE_Released);
            return;
        }
        if (Trial->HitAt < 0.) return;
        const double Since = Now - Trial->HitAt;
        if (auto* Number = Trial->Number.Get())
        {
            auto* Display = Number->FindComponentByClass<URainDamageDisplayComponent>();
            if (Display && Display->GetWidgetSpace() == EWidgetSpace::World)
            {
                auto* Widget = Cast<URainDamageNumberWidget>(Display->GetUserWidgetObject());
                auto* Digits = Widget ? Cast<UTextBlock>(Widget->GetWidgetFromName(TEXT("ActualDamage"))) : nullptr;
                const float Actual = Trial->BeforeHP - Target->GetRemainingHP();
                auto* Projection = Number->GetScreenProjection()->GetUserWidgetObject();
                auto* ProjectedDigits = Projection ? Cast<UTextBlock>(Projection->GetWidgetFromName(TEXT("ActualDamage"))) : nullptr;
                FNumberFormattingOptions Format;
                Format.SetMaximumFractionalDigits(1);
                Trial->bDigits |= Actual > 0.f && Digits && ProjectedDigits && Digits->GetText().EqualTo(FText::AsNumber(Actual, &Format))
                    && ProjectedDigits->GetText().EqualTo(Digits->GetText());
                Trial->bRose |= Number->GetActorLocation().Z > Trial->FirstHeight + 10.f;
                if (auto* Material = Display->GetMaterialInstance())
                {
                    const float Opacity = Material->K2_GetVectorParameterValue(TEXT("TintColorAndOpacity")).A;
                    Trial->bFaded |= Opacity > .01f && Opacity < .93f && Projection
                        && FMath::IsNearlyEqual(Projection->GetRenderOpacity(), Opacity);
                }
            }
        }
        if (!Trial->bHUD || !Trial->bHealthBar)
        {
            const auto* Mode = World->GetAuthGameMode<ARainDialogueGameMode>();
            TArray<UUserWidget*> Widgets;
            UWidgetBlueprintLibrary::GetAllWidgetsOfClass(PC, Widgets, URainCombatHUD::StaticClass(), true);
            if (Mode && Mode->IsCombatHUDVisible() && Widgets.Num() == 1)
            {
                const auto* Cooldown = Cast<UProgressBar>(Widgets[0]->GetWidgetFromName(TEXT("Member1Cooldown")));
                Trial->bHUD |= Cooldown && Cooldown->GetPercent() < .95f
                    && Cast<UProgressBar>(Widgets[0]->GetWidgetFromName(TEXT("ActiveHealthBar")))
                    && Cast<UProgressBar>(Widgets[0]->GetWidgetFromName(TEXT("ActiveStaminaBar")));
            }
            auto* HealthWidget = Cast<URainEnemyHealthWidget>(Target->HealthBar->GetUserWidgetObject());
            auto* Bar = HealthWidget ? Cast<UProgressBar>(HealthWidget->GetWidgetFromName(TEXT("EnemyHealthBar"))) : nullptr;
            Trial->bHealthBar |= Bar && FMath::IsNearlyEqual(Bar->GetPercent(), Target->GetRemainingHP() / Target->MaxHP, .01f);
        }
        if (!Trial->bScreenshot && Since >= .16 && Trial->Number.IsValid())
        {
            auto* Number = Trial->Number.Get();
            auto* Display = Number->FindComponentByClass<URainDamageDisplayComponent>();
            auto* Texture = Display ? Display->GetRenderTarget() : nullptr;
            TArray<FColor> Pixels;
            if (Texture && Texture->GameThread_GetRenderTargetResource())
                Texture->GameThread_GetRenderTargetResource()->ReadPixels(Pixels);
            int32 Bright = 0;
            for (const FColor& Pixel : Pixels) if (Pixel.R > 165 && Pixel.G > 120 && Pixel.A > 90) ++Bright;
            FVector2D Screen = FVector2D::ZeroVector;
            const bool bInFront = PC->ProjectWorldLocationToScreen(Number->GetActorLocation(), Screen);
            int32 Width = 0, Height = 0;
            PC->GetViewportSize(Width, Height);
            Trial->bPaintedGlyphs = Bright > 25 && bInFront && Screen.X > 0 && Screen.X < Width
                && Screen.Y > 0 && Screen.Y < Height;
            UE_LOG(LogTemp, Display, TEXT("RAIN_DAMAGE_RENDER world=%s pixel=%s drawn=%d glyphPixels=%d texturePixels=%d material=%s"),
                *Number->GetActorLocation().ToCompactString(), *Screen.ToString(), Display && Display->WasRecentlyRendered(.2f),
                Bright, Pixels.Num(), *GetNameSafe(Display ? Display->GetMaterial(0) : nullptr));
            FScreenshotRequest::RequestScreenshot(TEXT("Phase2CombatImpact"), true, false, false, FIntRect(), true);
            Trial->bScreenshot = true;
        }
        if (Since < 1.15) return;
        const bool Restored = FMath::IsNearlyEqual(Player->CustomTimeDilation, Trial->PlayerRate)
            && FMath::IsNearlyEqual(Target->CustomTimeDilation, Trial->TargetRate);
        const bool Passed = Restored && !Trial->Number.IsValid() && Trial->bStop && Trial->bShake && Trial->bLocal
            && Trial->bRose && Trial->bFaded && Trial->bDigits && Trial->bPaintedGlyphs && Trial->bHUD && Trial->bHealthBar;
        End(Passed, Restored && !Trial->Number.IsValid() ? TEXT("rates restored and number expired") : TEXT("rate restoration or expiry failed"));
    }), .025f, true);
}
#endif
