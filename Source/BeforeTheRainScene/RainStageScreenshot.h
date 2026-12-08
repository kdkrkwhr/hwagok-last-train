#pragma once

#if !UE_BUILD_SHIPPING
#include "ContentStreaming.h"
#include "RainStageRendering.h"
#include "RainActionCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "HAL/FileManager.h"
#include "UnrealClient.h"
#if WITH_EDITOR
#include "AssetCompilingManager.h"
#include "PipelineStateCache.h"
#include "RenderingThread.h"
#include "ShaderCompiler.h"
#include "ShaderPipelineCache.h"
#endif

enum class ERainShotResult { Pending, Saved, Failed };

struct FRainStageScreenshot
{
    ERainShotResult Poll(const TCHAR* Name,APlayerController& PC,const AActor* Marker,bool bWorkshop)
    {
        if (!Marker || !Marker->GetRootComponent()) return ERainShotResult::Failed;
        auto& Files=IFileManager::Get();
        const double Now=FPlatformTime::Seconds();
        if (!File.IsEmpty())
        {
            if (!FScreenshotRequest::IsScreenshotRequested() && Files.FileSize(*File)>0 &&
                Files.GetTimeStamp(*File)!=PreviousStamp)
            {
                UE_LOG(LogTemp,Display,TEXT("RAIN_STAGE_SHOT saved=%s"),*File);
                *this=FRainStageScreenshot();
                return ERainShotResult::Saved;
            }
            if (Now-RequestedAt<30.) return ERainShotResult::Pending;
            UE_LOG(LogTemp,Error,TEXT("RAIN_STAGE_SHOT file was not updated: %s"),*File);
            return ERainShotResult::Failed;
        }

        if (!StartedAt)
        {
            StartedAt=Now;
            RenderedAfter=PC.GetWorld()->GetTimeSeconds();
            CollectRainStageSurfaces(*Marker->GetLevel(),Marker->GetActorLocation(),bWorkshop,Surfaces);
            UE_LOG(LogTemp,Display,TEXT("RAIN_STAGE_SHOT settling=%s"),Name);
            FinishResources();
            return ERainShotResult::Pending;
        }
        if (Now-StartedAt>420.)
        {
            UE_LOG(LogTemp,Error,TEXT("RAIN_STAGE_SHOT timed out waiting for %s to finish rendering"),Name);
            return ERainShotResult::Failed;
        }
#if WITH_EDITOR
        // The first rendered frames can queue more material permutations and PSOs.
        FlushRenderingCommands();
        if (FAssetCompilingManager::Get().GetNumRemainingAssets() ||
            (GShaderCompilingManager && GShaderCompilingManager->IsCompiling()))
        {
            FinishResources();
            QuietSince=0.;
            return ERainShotResult::Pending;
        }
#endif
        int32 Framed=0,Drawn=0;
        const auto* Pawn=Cast<ARainActionCharacter>(PC.GetPawn());
        if (!Pawn || PC.GetViewTarget()!=Pawn || Pawn->GetMesh()->GetLastRenderTimeOnScreen()<=RenderedAfter ||
            RainStagePSOsPending() || !RainStageSurfacesReady(PC,Surfaces,RenderedAfter,Framed,Drawn))
        {
            QuietSince=0.;
            return ERainShotResult::Pending;
        }
        if (IStreamingManager::Get().BlockTillAllRequestsFinished(.02f,false)>0)
        {
            QuietSince=0.;
            return ERainShotResult::Pending;
        }
        if (!QuietSince)
        {
            QuietSince=Now;
            QuietFrame=GFrameCounter;
        }
        if (Now-QuietSince<2.25 || GFrameCounter-QuietFrame<12 || FScreenshotRequest::IsScreenshotRequested())
            return ERainShotResult::Pending;

        FScreenshotRequest::RequestScreenshot(Name,true,false,false,FIntRect(),true);
        File=FScreenshotRequest::GetFilename();
        PreviousStamp=Files.GetTimeStamp(*File);
        RequestedAt=Now;
        return ERainShotResult::Pending;
    }

private:
    static void FinishResources()
    {
#if WITH_EDITOR
        FlushRenderingCommands();
        FAssetCompilingManager::Get().FinishAllCompilation();
        if (GShaderCompilingManager) GShaderCompilingManager->FinishAllCompilation();
#endif
        IStreamingManager::Get().StreamAllResources(0.f);
#if WITH_EDITOR
        FlushRenderingCommands();
#endif
    }
    FString File;
    FDateTime PreviousStamp;
    double StartedAt=0., QuietSince=0., RequestedAt=0.;
    uint64 QuietFrame=0;
    float RenderedAfter=0.f;
    TArray<TWeakObjectPtr<UStaticMeshComponent>> Surfaces;
};
#endif
