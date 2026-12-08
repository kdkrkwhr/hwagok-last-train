#pragma once

#include "Components/StaticMeshComponent.h"
#include "Engine/Level.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "PipelineStateCache.h"
#include "ShaderPipelineCache.h"

inline bool RainStagePSOsPending()
{
    return PipelineStateCache::GetNumActivePipelinePrecompileTasks()>0 || FShaderPipelineCache::NumPrecompilesRemaining()>0;
}

inline void CollectRainStageSurfaces(const ULevel& Level,FVector Viewpoint,bool bWorkshop,TArray<TWeakObjectPtr<UStaticMeshComponent>>& Out)
{
    Out.Reset();
    const TCHAR* Path=bWorkshop ? TEXT("/Game/ToyWorkshop/") : TEXT("/Game/ModularSubwayTunnels/");
    for (AActor* Actor : Level.Actors)
    {
        if (!IsValid(Actor) || Actor->IsHidden()) continue;
        TInlineComponentArray<UStaticMeshComponent*> Components(Actor);
        for (UStaticMeshComponent* C : Components)
        {
            if (!C->IsRegistered() || !C->ShouldRender() || C->Bounds.SphereRadius<12. ||
                FVector::DistSquared(C->Bounds.Origin,Viewpoint)>FMath::Square(bWorkshop ? 740. : 3200.)) continue;
            const UStaticMesh* Mesh=C->GetStaticMesh();
            if (Mesh && Mesh->GetOutermost()->GetName().StartsWith(Path)) Out.Add(C);
        }
    }
}

inline bool RainStageSurfacesReady(const APlayerController& PC,const TArray<TWeakObjectPtr<UStaticMeshComponent>>& Surfaces,float RenderedAfter,int32& Framed,int32& Drawn,int32* DistinctDrawn=nullptr,int32* Resident=nullptr)
{
    Framed=Drawn=0;
    int32 W=0,H=0;
    PC.GetViewportSize(W,H);
    const float Recent=FMath::Max(RenderedAfter,PC.GetWorld()->GetTimeSeconds()-.6f);
    TArray<const UStaticMesh*,TInlineAllocator<6>> Examples;
    int32 Ready=0;
    for (const auto& Weak : Surfaces)
    {
        const auto* C=Weak.Get();
        FVector2D P;
        if (!C || !PC.ProjectWorldLocationToScreen(C->Bounds.Origin,P) || P.X<0. || P.Y<0. || P.X>=W || P.Y>=H) continue;
        ++Framed;
        if (!C->GetSceneProxy() || C->IsPSOPrecaching() || !C->GetStaticMesh() || C->GetStaticMesh()->HasPendingInitOrStreaming()) continue;
        ++Ready;
        if (C->GetLastRenderTimeOnScreen()>Recent)
        {
            ++Drawn;
            if (DistinctDrawn && Examples.Num()<6) Examples.AddUnique(C->GetStaticMesh().Get());
        }
    }
    if (DistinctDrawn) *DistinctDrawn=Examples.Num();
    if (Resident) *Resident=Ready;
    return Framed>=6 && Drawn>=FMath::Clamp(Framed/4,6,32);
}
