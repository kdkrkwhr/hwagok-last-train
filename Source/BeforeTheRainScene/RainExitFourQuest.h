#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RainExitFourQuest.generated.h"

class APawn;
class UStaticMesh;
class UStaticMeshComponent;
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
    FText Hint(const APawn& Pawn) const;
    bool Interact(APawn& Pawn);
    bool IsOpen() const {return bOpen;}
    bool HasMap() const {return bHasMap;}
    bool IsInside(const APawn& Pawn) const;
    FVector WindowSpot(bool bFalseWindow=false) const;
    FVector ChamberSpot(float X) const;

private:
    UPROPERTY() TObjectPtr<UStaticMesh> Cube;
    UPROPERTY() TObjectPtr<UMaterialInterface> Material;
    UPROPERTY() TObjectPtr<USceneComponent> SlidingPanel;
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
