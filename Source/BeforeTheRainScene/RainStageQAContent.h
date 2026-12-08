#pragma once

#if !UE_BUILD_SHIPPING
#include "RainActionCharacter.h"
#include "RainPlayController.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Level.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Sound/SoundBase.h"

struct FRainStageQAContent
{
    int32 VisibleVendorMeshes=0;
    bool bHasRoomTone=false;

    FRainStageQAContent(const ULevel& Level, const TCHAR* VendorPath, FName RoomTone)
    {
        for (AActor* Actor : Level.Actors)
        {
            if (!IsValid(Actor)) continue;
            TInlineComponentArray<UStaticMeshComponent*> Meshes(Actor);
            for (const auto* Component : Meshes)
            {
                const UStaticMesh* Mesh=Component->GetStaticMesh();
                if (Mesh && !Actor->IsHidden() && Component->IsRegistered() && Component->ShouldRender() &&
                    Mesh->GetOutermost()->GetName().StartsWith(VendorPath)) ++VisibleVendorMeshes;
            }
            if (auto* Audio=Actor->FindComponentByClass<UAudioComponent>(); Audio && Audio->IsRegistered())
            {
                const USoundBase* Sound=Audio->GetSound();
                if (Sound && Sound->GetFName()==RoomTone && Sound->IsLooping()) bHasRoomTone=true;
            }
        }
        UE_LOG(LogTemp,Display,TEXT("RAIN_STAGE_CONTENT level=%s vendorMeshes=%d tone=%s loop=%d"),
            *Level.GetOutermost()->GetName(),VisibleVendorMeshes,*RoomTone.ToString(),bHasRoomTone);
    }
};

inline bool CheckRainStageShot(ARainPlayController& PC, const AActor* Marker, const TCHAR* Name, bool bWorkshop)
{
    const auto* Pawn=Cast<ARainActionCharacter>(PC.GetPawn());
    const auto* Camera=PC.PlayerCameraManager.Get();
    if (!Pawn || !Camera || !Marker || !Marker->GetRootComponent() || !Marker->GetLevel()->bIsVisible)
    {
        UE_LOG(LogTemp,Error,TEXT("RAIN_STAGE_VIEW %s missing live pawn/camera/cooked marker: pawn=%s camera=%s marker=%s"),
            Name,*GetNameSafe(Pawn),*GetNameSafe(Camera),*GetNameSafe(Marker));
        return false;
    }
    const FVector Body=Pawn->GetActorLocation(), Eye=Camera->GetCameraLocation();
    const FVector Lens=Pawn->FollowCamera->GetComponentLocation();
    const FVector Anchor=Marker->GetActorLocation();
    const double Boom=FVector::Dist(Eye,Body+FVector(0,0,48));
    const double EndpointError=FVector::Dist(Lens,Eye);
    int32 W=0,H=0;
    PC.GetViewportSize(W,H);
    auto Projects=[&](const FVector& WorldPoint) {
        FVector2D P;
        return PC.ProjectWorldLocationToScreen(WorldPoint,P) && P.X>=0 && P.X<W && P.Y>=0 && P.Y<H;
    };
    const UWorld* World=PC.GetWorld();
    const float Time=World->GetTimeSeconds();
    const bool bPlayerRendered=Pawn->GetMesh()->GetLastRenderTimeOnScreen()>0.f &&
        Time-Pawn->GetMesh()->GetLastRenderTimeOnScreen()<1.f;
    const bool bPlayerFramed=PC.GetViewTarget()==Pawn && EndpointError<10. && Boom>45. && bPlayerRendered &&
        FVector::Dist2D(Body,Anchor)<65. && FMath::Abs(Body.Z-Anchor.Z)<45. &&
        Projects(Body+FVector(0,0,30));

    const TCHAR* VendorPath=bWorkshop ? TEXT("/Game/ToyWorkshop/") : TEXT("/Game/ModularSubwayTunnels/");
    int32 Nearby=0, Framed=0, Recent=0;
    double NearestDoorDistance=DBL_MAX;
    const UStaticMeshComponent* Door=nullptr;
    for (AActor* Actor : Marker->GetLevel()->Actors)
    {
        if (!IsValid(Actor) || Actor->IsHidden()) continue;
        TInlineComponentArray<UStaticMeshComponent*> Components(Actor);
        for (const UStaticMeshComponent* Component : Components)
        {
            const UStaticMesh* Mesh=Component->GetStaticMesh();
            if (!Mesh || !Component->IsRegistered() || !Mesh->GetOutermost()->GetName().StartsWith(VendorPath)) continue;
            const FVector Center=Component->Bounds.Origin;
            const double Distance=FVector::Dist(Body,Center);
            if (bWorkshop && Mesh->GetFName()==TEXT("SM_Door") && Distance<NearestDoorDistance)
            {
                NearestDoorDistance=Distance;
                Door=Component;
            }
            if (!Component->ShouldRender() || Distance>(bWorkshop ? 740. : 3200.)) continue;
            ++Nearby;
            if (!Projects(Center)) continue;
            ++Framed;
            if (Component->GetLastRenderTimeOnScreen()>0.f && Time-Component->GetLastRenderTimeOnScreen()<1.)
                ++Recent;
        }
    }
    const auto& Floor=Pawn->GetCharacterMovement()->CurrentFloor.HitResult;
    const auto* FloorMesh=Cast<UStaticMeshComponent>(Floor.GetComponent());
    const auto* Surface=FloorMesh ? FloorMesh->GetStaticMesh().Get() : nullptr;
    const bool bBookRug=Marker->ActorHasTag(PC.WorkshopBookTag) && Surface && Surface->GetFName()==TEXT("SM_Carpet_02");
    const bool bOnInteriorFloor=!bWorkshop || (Floor.GetActor() && Floor.GetActor()->GetLevel()==Marker->GetLevel() &&
        (Floor.GetActor()->ActorHasTag(TEXT("RainWorkshopSubfloor")) ||
         (Surface && Surface->GetName().StartsWith(TEXT("SM_Floor"))) || bBookRug));
    UE_LOG(LogTemp,Display,TEXT("RAIN_STAGE_VIEW %s target=%s pawn=%s body=%s marker=%s:%s camera=%s follow=%s boom=%.0f endpointError=%.1f playerRendered=%d floor=%s:%s floorHit=%s nearby=%d projected=%d rendered=%d door=%s loc=%s bounds=%s"),
        Name,*GetNameSafe(PC.GetViewTarget()),*GetNameSafe(Pawn),*Body.ToCompactString(),*GetNameSafe(Marker),
        *Anchor.ToCompactString(),*Eye.ToCompactString(),*Lens.ToCompactString(),Boom,EndpointError,
        bPlayerRendered,*GetNameSafe(Floor.GetActor()),*GetNameSafe(FloorMesh ? FloorMesh->GetStaticMesh().Get() : nullptr),
        *Floor.ImpactPoint.ToCompactString(),Nearby,Framed,Recent,*GetNameSafe(Door ? Door->GetOwner() : nullptr),
        Door ? *Door->GetComponentLocation().ToCompactString() : TEXT("-"),Door ? *Door->Bounds.Origin.ToCompactString() : TEXT("-"));
    return bPlayerFramed && bOnInteriorFloor && Nearby>=10 && Framed>=4 && Recent>0;
}
#endif
