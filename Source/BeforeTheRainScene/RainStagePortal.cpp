#include "RainStagePortal.h"
#include "Components/BoxComponent.h"
#include "GameFramework/Pawn.h"

ARainStagePortal::ARainStagePortal()
{
    Reach=CreateDefaultSubobject<UBoxComponent>(TEXT("InteractionVolume"));
    SetRootComponent(Reach);
    Reach->InitBoxExtent(FVector(140,145,135));
    Reach->SetCollisionProfileName(TEXT("Trigger"));
    Reach->SetCollisionResponseToAllChannels(ECR_Ignore);
    Reach->SetCollisionResponseToChannel(ECC_Pawn,ECR_Overlap);
}

bool ARainStagePortal::CanInteract(const APawn* Pawn) const
{
    if (!Pawn || IsHidden() || !GetActorEnableCollision()) return false;
    return Reach->Bounds.GetBox().IsInsideOrOn(Pawn->GetActorLocation()) && Reach->IsOverlappingActor(Pawn);
}
