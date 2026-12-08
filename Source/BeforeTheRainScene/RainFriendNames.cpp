#include "RainFriends.h"
#include "RainFriendLooks.h"
#include "RainExplorationUi.h"
#include "RainPlayController.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SConstraintCanvas.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
class SRainFriendNames final : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SRainFriendNames) {}
        SLATE_ARGUMENT(TWeakObjectPtr<ARainPlayController>, Controller)
    SLATE_END_ARGS()

    void Construct(const FArguments& Args)
    {
        Controller=Args._Controller;
        TSharedRef<SConstraintCanvas> Canvas = SNew(SConstraintCanvas);
        ChildSlot [ Canvas ];
        for (int32 Index=0; Index<RainFriends::Count; ++Index)
        {
            Canvas->AddSlot()
                .Alignment(FVector2D(.5,1.))
                .AutoSize(true)
                .Offset_Lambda([this,Index] { return FMargin(Points[Index].X, Points[Index].Y, 0., 0.); })
                [
                    SNew(SBorder)
                    .Visibility_Lambda([this,Index] { return bShown[Index]? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
                    .BorderImage_Lambda([this,Index]() -> const FSlateBrush* {
                        return Focus==Index ? &RainExplorationUi::FocusedNameplate : &RainExplorationUi::Nameplate;
                    })
                    .Padding(FMargin(9,4))
                    [
                        SNew(STextBlock)
                        .Text(RainFriends::Name(Index))
                        .Font(FCoreStyle::GetDefaultFontStyle("Bold",16))
                        .ColorAndOpacity(FLinearColor(.98f,.96f,.91f))
                    ]
                ];
        }
    }

    void Tick(const FGeometry& Geometry, const double Time, const float Delta) override
    {
        SCompoundWidget::Tick(Geometry,Time,Delta);
        for (bool& Show : bShown) Show=false;
        auto* PC=Controller.Get();
        if (!PC || !PC->IsRpgFlow() || !PC->IsInCourtyard() || PC->IsStageLoading() ||
            PC->GetPlayMode()!=EGamePlayMode::ActionCombat || !PC->GetPawn()) return;
        const APawn* Player=PC->GetPawn();
        const FVector2D Size=Geometry.GetLocalSize();
        int32 Width=0, Height=0;
        PC->GetViewportSize(Width,Height);
        if (Width<=0 || Height<=0 || Size.X<=0 || Size.Y<=0) return;
        FVector ViewLoc;
        FRotator ViewRot;
        PC->GetPlayerViewPoint(ViewLoc,ViewRot);
        Focus=RainFriends::Nearby(*Player);
        const bool bTalking=Focus!=INDEX_NONE && PC->GetStageTravelHint().ToString().Contains(TEXT("\n"));
        struct FCandidate { int32 Index; FVector2D Point; double Distance; };
        TArray<FCandidate,TInlineAllocator<RainFriends::Count>> Candidates;
        for (int32 Index=0; Index<RainFriends::Count; ++Index)
        {
            if (bTalking && Index!=Focus) continue;
            if (!Actors[Index].IsValid()) Actors[Index]=RainFriends::Find(*PC->GetWorld(),Index);
            const AActor* NPC=Actors[Index].Get();
            if (!NPC) continue;
            const double Distance=FVector::DistSquared2D(NPC->GetActorLocation(),Player->GetActorLocation());
            // Distant labels compete with the goal card and can expose people around a corner.
            if (Distance>FMath::Square(345.)) continue;
            const float CrownHeight=NPC->ActorHasTag(TEXT("RainDressedFriend")) ? RainFriendLooks::HeadHeight(Index) : 198.f;
            const double HeightAboveFloor=CrownHeight*NPC->GetActorScale3D().Z;
            const FVector Head=NPC->GetActorLocation()+FVector(0,0,HeightAboveFloor);
            FVector2D Pixel;
            if (!PC->ProjectWorldLocationToScreen(Head,Pixel,false)) continue;
            const FVector2D Point(Pixel.X*Size.X/Width,Pixel.Y*Size.Y/Height);
            if (Point.X<50. || Point.X>Size.X-50. || Point.Y<42. || Point.Y>Size.Y-64.) continue;
            FCollisionQueryParams Query(SCENE_QUERY_STAT(RainNpcNameOcclusion),false,Player);
            Query.AddIgnoredActor(NPC);
            const FVector Torso=NPC->GetActorLocation()+FVector(0,0,HeightAboveFloor*.73);
            if (PC->GetWorld()->LineTraceTestByChannel(ViewLoc,Head,ECC_Visibility,Query) ||
                PC->GetWorld()->LineTraceTestByChannel(ViewLoc,Torso,ECC_Visibility,Query)) continue;
            Candidates.Add({Index,Point,Index==Focus?-1.:Distance});
        }
        Candidates.Sort([](const FCandidate& A,const FCandidate& B) { return A.Distance<B.Distance; });
        TArray<FVector2D,TInlineAllocator<8>> Kept;
        for (const FCandidate& Row : Candidates)
        {
            if (Kept.Num()>=3) break;
            if (Kept.ContainsByPredicate([&Row](const FVector2D& Other)
                { return FMath::Abs(Row.Point.X-Other.X)<91. && FMath::Abs(Row.Point.Y-Other.Y)<32.; })) continue;
            Points[Row.Index]=Row.Point;
            bShown[Row.Index]=true;
            Kept.Add(Row.Point);
        }
    }

private:
    TWeakObjectPtr<ARainPlayController> Controller;
    TWeakObjectPtr<AActor> Actors[RainFriends::Count];
    FVector2D Points[RainFriends::Count]{};
    bool bShown[RainFriends::Count]{};
    int32 Focus=INDEX_NONE;
};
}

TSharedRef<SWidget> RainFriends::MakeNameOverlay(ARainPlayController* Controller)
{
    return SNew(SRainFriendNames).Controller(Controller).Visibility(EVisibility::HitTestInvisible);
}
