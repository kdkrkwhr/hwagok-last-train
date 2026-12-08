#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RainExitFourQuest.generated.h"

class APawn;
class UStaticMesh;
class UStaticMeshComponent;
class UTextRenderComponent;
class UMaterialInterface;
class USceneComponent;

UCLASS()
class BEFORETHERAINSCENE_API ARainExitFourQuest : public AActor
{
    GENERATED_BODY()
public:
    ARainExitFourQuest();
    static ARainExitFourQuest* Find(const UWorld& World);
    bool Build();
    void Tick(float DeltaSeconds) override;
    void HeardFriend(int32 Index);
    int32 ClueCount() const;
    FText Objective() const;
    FText Title() const;
    FText Hint(const APawn& Pawn) const;
    bool Interact(APawn& Pawn);
    bool IsOpen() const {return bOpen;}
    bool HasMap() const {return bHasMap;}
    bool IsInside(const APawn& Pawn) const;
    FVector WindowSpot(bool bFalseWindow=false) const;
    FVector ChamberSpot(float X) const;
    FVector LoopEntrance() const;
    FVector LoopSign(int32 Index) const;
    FVector LoopExit() const;
    FVector LoopReturn() const;
    bool IsInLoop(const APawn& Pawn) const;
    bool HasRewound() const;
    int32 SolvedLoops() const { return LoopRound; }
    bool HasMidnightTicket() const { return bLoopReward; }

    FVector SearchEntrance() const;
    FVector SearchSpot(int32 Index) const;
    bool IsInSearch(const APawn& Pawn) const;
    bool HasRunLog() const { return bHasRunLog; }
    bool IsSearchDone() const { return bSearchReturned; }
    int32 SearchClueCount() const;
    FText SearchFriendLine(int32 Index) const;
private:
    bool bReadSearchRegister=false;
    bool bReadSearchSeal=false;
    bool bHasRunLog=false;
    bool bSearchReturned=false;
    void BuildLastTrainSearch();
    FText SearchObjective() const;
    FText SearchHint(const APawn&) const;
    bool InteractSearch(APawn&);
    UPROPERTY() TObjectPtr<UStaticMesh> Cube;
    UPROPERTY() TObjectPtr<UMaterialInterface> Material;
    UPROPERTY() TObjectPtr<USceneComponent> SlidingPanel;
    UPROPERTY() TObjectPtr<UTextRenderComponent> LoopClock;
    UPROPERTY() TArray<TObjectPtr<UTextRenderComponent>> LoopArrows;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> LoopGate;
    TWeakObjectPtr<APawn> LoopVisitor;
    bool bLoopRunning=false;
    bool bLoopReward=false;
    float LoopElapsed=0.f;
    int32 LoopRound=0;
    FVector LoopAt(float X,float Y) const;
    void BuildClockLoop();
    void RewindLoop(APawn&,FText Message);
    void TickClockLoop(float DeltaSeconds);
    void SetClockVisual();
    FText ClockObjective() const;
    FText ClockHint(const APawn&) const;
    bool InteractClock(APawn&);
    uint8 Clues=0;
    bool bOpen=false;
    bool bHasMap=false;
    float Slide=0.f;
    FText Feedback;
    double FeedbackUntil=0.;
    UStaticMeshComponent* Box(USceneComponent* Parent,FVector Position,FVector Size,FColor Color,bool bSolid=false);
    void Window(FVector Position,bool bRight);
    void Show(FText Text);
    void Move(APawn& Pawn,const FVector& Destination,float Yaw);
};
