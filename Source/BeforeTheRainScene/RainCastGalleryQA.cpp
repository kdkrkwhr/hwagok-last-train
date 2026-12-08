#include "RainDialogueGameMode.h"

#if WITH_EDITOR
#include "RainCastBrowser.h"
#include "RainCastGallery.h"
#include "RainParty.h"
#include "RainPlayController.h"
#include "AssetCompilingManager.h"
#include "CineCameraComponent.h"
#include "CollisionQueryParams.h"
#include "ContentStreaming.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/FileManager.h"
#include "HAL/ThreadSafeCounter.h"
#include "Misc/CommandLine.h"
#include "Misc/OutputDeviceRedirector.h"
#include "Misc/Parse.h"
#include "PipelineStateCache.h"
#include "RenderingThread.h"
#include "ShaderCompiler.h"
#include "ShaderPipelineCache.h"
#include "TimerManager.h"
#include "UnrealClient.h"
#include "Widgets/Input/SButton.h"

namespace
{
    void GalleryKey(const FKey Key)
    {
        auto& Slate = FSlateApplication::Get();
        const FKeyEvent Event(Key, FModifierKeysState(), uint32(Slate.GetUserIndexForKeyboard()), false, 0, 0);
        Slate.ProcessKeyDownEvent(Event);
        Slate.ProcessKeyUpEvent(Event);
    }

    void FinishGalleryStreaming()
    {
        FlushRenderingCommands();
        FAssetCompilingManager::Get().FinishAllCompilation();
        if (GShaderCompilingManager) GShaderCompilingManager->FinishAllCompilation();
        IStreamingManager::Get().StreamAllResources(0.f);
        FlushRenderingCommands();
    }

    class FGalleryMaterialLog : public FOutputDevice
    {
    public:
        FGalleryMaterialLog() { GLog->AddOutputDevice(this); }
        ~FGalleryMaterialLog() override { if (GLog) GLog->RemoveOutputDevice(this); }
        bool CanBeUsedOnAnyThread() const override { return true; }
        bool CanBeUsedOnMultipleThreads() const override { return true; }
        void Serialize(const TCHAR* Message, ELogVerbosity::Type, const FName&) override
        {
            if (FCString::Stristr(Message, TEXT("/Game/Characters/SketchCast/")) &&
                (FCString::Stristr(Message, TEXT("Default Material will be used")) ||
                 FCString::Stristr(Message, TEXT("Failed to compile Material")))) Failures.Increment();
        }
        FThreadSafeCounter Failures;
    };
}

void ARainDialogueGameMode::RunCastGalleryQA()
{
    struct FTrial
    {
        enum class EPhase { Open, FramingButton, FramingKey, StartCapture, Gallery, GuestSelection, GuestArrival, GuestCaptured, Returned };
        EPhase Phase = EPhase::Open;
        FTimerHandle Timer;
        int32 Captured = 0;
        int32 Errors = 0;
        uint64 LastFrame = MAX_uint64;
        double OpenedAt = 0.;
        FString PendingShot;
        FDateTime PreviousStamp;
        double RequestedAt = 0.;
        TWeakObjectPtr<UClass> GuestClass;
        FString GuestId;
        FGalleryMaterialLog Materials;
        double SettleStarted = 0., QuietSince = 0.;
        uint64 QuietFrame = 0;
    };
    if (!GalleryButton || !FSlateApplication::IsInitialized())
    {
        UE_LOG(LogTemp, Error, TEXT("RAIN_GALLERY_QA result=FAIL reason=missing_button_or_viewport"));
        return;
    }
    auto* PC = CastChecked<ARainPlayController>(GetWorld()->GetFirstPlayerController());
    const int32 Slot = PC->Party->GetActiveSlot();
    const int32 Members = PC->Party->NumMembers();
    const FText OriginalLine = Line;
    AActor* Camera = PC->GetViewTarget();
    const bool bBoth = FParse::Param(FCommandLine::Get(), TEXT("RainCastGalleryBoth"));
    const bool bFullOnly = !bBoth && FParse::Param(FCommandLine::Get(), TEXT("RainCastGalleryFull"));
    const auto Trial = MakeShared<FTrial>();
    GetWorldTimerManager().SetTimer(Trial->Timer, FTimerDelegate::CreateWeakLambda(this,
        [this,PC,Slot,Members,OriginalLine,Camera,bBoth,bFullOnly,Trial]
    {
        if (Trial->LastFrame == GFrameCounter) return;
        Trial->LastFrame = GFrameCounter;
        auto Check = [&Trial](bool bPassed, const TCHAR* Detail)
        {
            if (!bPassed)
            {
                ++Trial->Errors;
                UE_LOG(LogTemp, Error, TEXT("RAIN_GALLERY_CHECK FAIL %s"), Detail);
            }
        };
        auto Done = [this,Trial]
        {
            const int32 Fallbacks = Trial->Materials.Failures.GetValue();
            if (Fallbacks) ++Trial->Errors;
            UE_LOG(LogTemp, Display, TEXT("RAIN_GALLERY_QA result=%s captures=%d failures=%d guest=%s materialFallbacks=%d"),
                Trial->Errors ? TEXT("FAIL") : TEXT("PASS"), Trial->Captured, Trial->Errors, *Trial->GuestId, Fallbacks);
            GetWorldTimerManager().ClearTimer(Trial->Timer);
        };
        auto BeginSettling = [&Trial]
        {
            FinishGalleryStreaming();
            Trial->SettleStarted = FPlatformTime::Seconds();
            Trial->QuietSince = 0.;
        };
        auto ReadyForCapture = [&Trial,&Check,&Done]
        {
            const double Now = FPlatformTime::Seconds();
            if (Now - Trial->SettleStarted > 150.)
            {
                Check(false, TEXT("timed out waiting for the visible shot's shaders and PSOs"));
                Done();
                return false;
            }
            // Permutations for skeletal morph targets and Nanite can be requested on
            // the render thread after the first visible frame of the new model.
            FlushRenderingCommands();
            if (FAssetCompilingManager::Get().GetNumRemainingAssets() ||
                (GShaderCompilingManager && GShaderCompilingManager->IsCompiling()))
            {
                FinishGalleryStreaming();
                Trial->QuietSince = 0.;
                return false;
            }
            if (PipelineStateCache::GetNumActivePipelinePrecompileTasks() || FShaderPipelineCache::NumPrecompilesRemaining())
            {
                Trial->QuietSince = 0.;
                return false;
            }
            if (Trial->QuietSince == 0.)
            {
                Trial->QuietSince = Now;
                Trial->QuietFrame = GFrameCounter;
            }
            return Now - Trial->QuietSince >= 2.25 && GFrameCounter - Trial->QuietFrame >= 12;
        };
        auto Capture = [&Trial](const FString& Name)
        {
            FScreenshotRequest::RequestScreenshot(Name, true, false, false, FIntRect(), true);
            Trial->PendingShot = FScreenshotRequest::GetFilename();
            Trial->PreviousStamp = IFileManager::Get().GetTimeStamp(*Trial->PendingShot);
            Trial->RequestedAt = FPlatformTime::Seconds();
        };
        auto CheckShot = [&Trial,&Check]
        {
            const FDateTime Stamp = IFileManager::Get().GetTimeStamp(*Trial->PendingShot);
            Check(IFileManager::Get().FileSize(*Trial->PendingShot) > 0 && Stamp != Trial->PreviousStamp,
                *FString::Printf(TEXT("screenshot saved: %s"), *Trial->PendingShot));
            Trial->PendingShot.Reset();
        };
        auto CheckFraming = [this,PC,&Check](bool bFull, const TCHAR* Action)
        {
            const auto* Lens = CastGallery ? CastGallery->FindComponentByClass<UCineCameraComponent>() : nullptr;
            const bool bCorrect = Lens && PC->GetViewTarget() == CastGallery &&
                CastGallery->IsFullLength() == bFull && FMath::IsNearlyEqual(Lens->CurrentFocalLength, bFull ? 52.f : 70.f);
            Check(bCorrect, Action);
            return bCorrect;
        };
        auto WaitForFocus = [this,Trial,&Check,&Done]
        {
            if (CastBrowser && CastBrowser->HasKeyboardFocus()) return true;
            if (FPlatformTime::Seconds() - Trial->OpenedAt > 10.)
            {
                Check(false, TEXT("newly mounted gallery did not receive keyboard focus"));
                Done();
            }
            return false;
        };
        if (Trial->Phase == FTrial::EPhase::Open)
        {
            Check(Members == 4, TEXT("four original party members"));
            GalleryButton->SimulateClick();
            Check(CastBrowser && CastGallery && !IsDialogueVisible() && PC->GetViewTarget() == CastGallery, TEXT("café button opens portrait camera"));
            if (!CastBrowser || !CheckFraming(false, TEXT("gallery opens with portrait lens"))) { Done(); return; }
            Trial->OpenedAt = FPlatformTime::Seconds();
            Trial->Phase = FTrial::EPhase::FramingButton;
            return;
        }
        if (Trial->Phase == FTrial::EPhase::FramingButton)
        {
            if (!WaitForFocus()) return;
            CastBrowser->ClickFramingForQA();
            if (!CheckFraming(true, TEXT("visible full-length button selects 52mm camera"))) { Done(); return; }
            Trial->Phase = FTrial::EPhase::FramingKey;
            return;
        }
        if (Trial->Phase == FTrial::EPhase::FramingKey)
        {
            if (!WaitForFocus()) return;
            GalleryKey(EKeys::SpaceBar);
            if (!CheckFraming(false, TEXT("Space returns to the 70mm portrait camera"))) { Done(); return; }
            Trial->Phase = FTrial::EPhase::StartCapture;
            return;
        }
        if (Trial->Phase == FTrial::EPhase::StartCapture)
        {
            if (!WaitForFocus()) return;
            if (bFullOnly) GalleryKey(EKeys::SpaceBar);
            if (!CheckFraming(bFullOnly, TEXT("capture pass has requested lens"))) { Done(); return; }
            Trial->Phase = FTrial::EPhase::Gallery;
            BeginSettling();
            return;
        }
        if (FScreenshotRequest::IsScreenshotRequested())
        {
            if (!Trial->PendingShot.IsEmpty() && FPlatformTime::Seconds() - Trial->RequestedAt > 60.)
            {
                Check(false, TEXT("screenshot renderer timed out"));
                Done();
            }
            return;
        }
        if (Trial->Phase == FTrial::EPhase::GuestSelection)
        {
            if (!WaitForFocus()) return;
            auto Browser = CastBrowser;
            Browser->ClickNextForQA();
            Trial->GuestId = CastGallery->GetId();
            Trial->GuestClass = CastGallery->GetModelClass();
            Check(Trial->GuestId == TEXT("F02"), TEXT("selected next guest using visible button"));
            Browser->ClickVisitForQA();
            Trial->Phase = FTrial::EPhase::GuestArrival;
            BeginSettling();
            return;
        }
        if (Trial->Phase == FTrial::EPhase::GuestArrival)
        {
            if (!ReadyForCapture()) return;
            Check(PC->IsInCourtyard() && !CastGallery && CourtyardGuest &&
                CourtyardGuest->GetClass() == Trial->GuestClass.Get() && CourtyardGuest->ActorHasTag(FName(*Trial->GuestId)),
                TEXT("selected Blueprint is a courtyard guest"));
            int32 Guests = 0;
            for (TActorIterator<AActor> It(GetWorld()); It; ++It)
                if (It->ActorHasTag(TEXT("RainCourtyardGuest"))) ++Guests;
            Check(Guests == 1, TEXT("one guest in courtyard"));
            if (!CourtyardGuest) { Done(); return; }
            const FVector Feet = CourtyardGuest->GetActorLocation();
            FVector2D Screen;
            int32 Width=0, Height=0;
            PC->GetViewportSize(Width,Height);
            Check(PC->ProjectWorldLocationToScreen(Feet + FVector(0,0,105), Screen) &&
                Screen.X > 0 && Screen.X < Width && Screen.Y > 0 && Screen.Y < Height,
                TEXT("guest in player view on arrival"));
            FHitResult Ground;
            Check(GetWorld()->LineTraceSingleByObjectType(Ground, Feet + FVector(0,0,30), Feet - FVector(0,0,30),
                FCollisionObjectQueryParams(ECC_WorldStatic)) && FMath::Abs(Feet.Z - Ground.ImpactPoint.Z) <= 1.,
                TEXT("guest stands on courtyard floor"));
            Capture(FString::Printf(TEXT("RainCast_Courtyard_%s"), *Trial->GuestId));
            Trial->Phase = FTrial::EPhase::GuestCaptured;
            return;
        }
        if (Trial->Phase == FTrial::EPhase::GuestCaptured)
        {
            CheckShot();
            Check(PC->SwitchPlayMode(EGamePlayMode::HubDialogue), TEXT("return to café from courtyard"));
            Trial->Phase = FTrial::EPhase::Returned;
            return;
        }
        if (Trial->Phase == FTrial::EPhase::Returned)
        {
            Check(!CourtyardGuest && !PC->IsInCourtyard() && IsDialogueVisible() && PC->GetViewTarget() == Camera &&
                PC->Party->GetActiveSlot() == Slot && PC->Party->NumMembers() == Members, TEXT("guest cleaned up and original party in café"));
            Done();
            return;
        }
        if (!Trial->PendingShot.IsEmpty())
        {
            CheckShot();
            ++Trial->Captured;
            GalleryKey(EKeys::Right);
            if (bBoth && Trial->Captured == ARainCastGallery::NumLooks)
            {
                GalleryKey(EKeys::SpaceBar);
                if (!CheckFraming(true, TEXT("Space selects full-length lens for second pass"))) { Done(); return; }
            }
            const int32 TargetCount = ARainCastGallery::NumLooks * (bBoth ? 2 : 1);
            if (Trial->Captured < TargetCount)
            {
                BeginSettling();
                return;
            }
            Check(CastGallery && CastGallery->GetIndex() == 0, TEXT("next wraps to first model"));
            GalleryKey(EKeys::Left);
            Check(CastGallery && CastGallery->GetIndex() == ARainCastGallery::NumLooks-1, TEXT("previous wraps to final model"));
            GalleryKey(EKeys::Escape);
            Check(!CastGallery && IsDialogueVisible() && PC->GetViewTarget() == Camera && PC->bShowMouseCursor, TEXT("Escape restores café"));
            Check(PC->Party->NumMembers() == Members && PC->Party->GetActiveSlot() == Slot && OriginalLine.EqualTo(Line), TEXT("party and dialogue preserved"));
            GalleryButton->SimulateClick();
            if (!CastBrowser || !CastGallery) { Check(false, TEXT("reopen cast gallery")); Done(); return; }
            Trial->OpenedAt = FPlatformTime::Seconds();
            Trial->Phase = FTrial::EPhase::GuestSelection;
            return;
        }
        if (!CastGallery) { Check(false, TEXT("gallery closed before capture")); Done(); return; }
        if (!ReadyForCapture()) return;
        const bool bFull = bFullOnly || (bBoth && Trial->Captured >= ARainCastGallery::NumLooks);
        if (!CheckFraming(bFull, TEXT("refusing mislabeled capture: selected lens differs from requested pass"))) { Done(); return; }
        if (CastGallery->GetIndex() != Trial->Captured % ARainCastGallery::NumLooks || !CastGallery->HasModel())
        {
            Check(false, TEXT("selected cast member was not ready for capture"));
            Done();
            return;
        }
        UE_LOG(LogTemp,Display,TEXT("RAIN_GALLERY_CAPTURE id=%s framing=%s focalMm=%.0f"),
            *CastGallery->GetId(), bFull ? TEXT("full") : TEXT("portrait"),
            CastGallery->FindComponentByClass<UCineCameraComponent>()->CurrentFocalLength);
        const FString Shot = FString::Printf(TEXT("RainCast_%s%s"), *CastGallery->GetId(), bFull ? TEXT("_Full") : TEXT(""));
        Capture(Shot);
    }), 1.15f, true, 1.f);
}
#endif
