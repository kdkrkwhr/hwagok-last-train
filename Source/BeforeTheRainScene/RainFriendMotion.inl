#include "Animation/AnimSingleNodeInstance.h"
#include "Components/SkeletalMeshComponent.h"

void ARainPlayController::BindFriendMotion()
{
    CourtyardPoses.Reset();
    CourtyardPoses.SetNum(RainFriends::Count);
    for(int32 I=0;I<RainFriends::Count;++I)
    {
        auto& Entry=CourtyardPoses[I];
        AActor* Anchor=RainFriends::Find(*GetWorld(),I);
        if (!Anchor) continue;
        TArray<AActor*> Attached;
        Anchor->GetAttachedActors(Attached);
        if (Attached.Num()!=1) continue;
        AActor* Look=Attached[0];
        Entry.Anchor=Anchor;
        Entry.Look=Look;
        Entry.Neutral=Look->GetActorRotation();
        if (Look->ActorHasTag(TEXT("RainAuthoredStance")))
        {
            auto* Body=Look->FindComponentByClass<USkeletalMeshComponent>();
            if (auto* IdleNode=Body ? Body->GetSingleNodeInstance() : nullptr)
            {
                if (const auto* Sequence=IdleNode->GetAnimationAsset())
                {
                    Entry.Idle=Body;
                    Entry.Center=Body->GetPosition();
                    Entry.Duration=Sequence->GetPlayLength();
                }
            }
        }
    }
}

void ARainPlayController::PlayerTick(float DeltaSeconds)
{
    Super::PlayerTick(DeltaSeconds);
    const APawn* Listener=GetPawn();
    if (!Listener || !bRpgFlow || !IsInCourtyard() || GetPlayMode()!=EGamePlayMode::ActionCombat ||
        IsStageLoading() || CourtyardPoses.IsEmpty()) return;
    const float Now=GetWorld()->GetTimeSeconds();
    for(int32 I=0;I<CourtyardPoses.Num();++I)
    {
        auto& Entry=CourtyardPoses[I];
        auto* Model=Entry.Look.Get();
        const auto* Anchor=Entry.Anchor.Get();
        if (!Model || !Anchor) continue;
        const FVector ToPlayer=Listener->GetActorLocation()-Anchor->GetActorLocation();
        const bool bListening=I==ActiveFriend && Now<FriendLineUntil &&
            FMath::Abs(ToPlayer.Z)<150. && ToPlayer.SizeSquared2D()<FMath::Square(180.);
        const float Look=FMath::FindDeltaAngleDegrees(Anchor->GetActorRotation().Yaw,ToPlayer.Rotation().Yaw);
        const float Wanted=bListening ? FMath::Clamp(Look,-52.f,52.f) : 0.f;
        const float Turn=FMath::FInterpTo(Entry.Turn,Wanted,FMath::Min(DeltaSeconds,.05f),bListening?7.f:5.f);
        if (!FMath::IsNearlyEqual(Turn,Entry.Turn,.014f))
        {
            Entry.Turn=Turn;
            FRotator Aim=Entry.Neutral;
            Aim.Yaw+=Turn;
            Model->SetActorRotation(Aim);
        }
        // Each imported rig follows a small pulse around its authored neutral sample.
        // Fixed scans only turn as a whole; neither interaction anchors nor floor props move.
        if (auto* Mesh=Entry.Idle.Get(); Mesh && Now>=Entry.NextSample && ToPlayer.SizeSquared()<FMath::Square(1200.))
        {
            Entry.NextSample=Now+.04f;
            const float Amplitude=FMath::Min(.14f,Entry.Duration*.034f);
            const float Phase=Now*(1.19f+.071f*I)+2.34f*I;
            Mesh->SetPosition(FMath::Clamp(Entry.Center+Amplitude*FMath::Sin(Phase),0.f,Entry.Duration),false);
        }
    }
}
