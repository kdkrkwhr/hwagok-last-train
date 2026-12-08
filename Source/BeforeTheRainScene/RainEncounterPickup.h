#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RainEncounterJournal.h"
#include "RainEncounterPickup.generated.h"

class ARainActionCharacter;
class USphereComponent;
class UStaticMeshComponent;
class UMaterialInterface;
class UPointLightComponent;

UCLASS()
class BEFORETHERAINSCENE_API ARainEncounterPickup : public AActor
{
    GENERATED_BODY()

public:
    ARainEncounterPickup();
    void Initialize(FName InSource, int32 InIndex, const FRainDroppedReward& Reward);

    virtual void Tick(float DeltaSeconds) override;
    UFUNCTION(BlueprintCallable, Category="Reward") bool TryCollect(ARainActionCharacter* Member);
    UPROPERTY(BlueprintReadOnly, VisibleInstanceOnly, Category="Reward") ERainRewardKind Kind = ERainRewardKind::SoulStone;
    UPROPERTY(BlueprintReadOnly, VisibleInstanceOnly, Category="Reward") int32 Amount = 0;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Reward") TObjectPtr<USphereComponent> Trigger;

private:
    UPROPERTY() TObjectPtr<USceneComponent> Display;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Body;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Detail;
    UPROPERTY() TObjectPtr<UPointLightComponent> Glow;
    UPROPERTY() TObjectPtr<UStaticMesh> Cube;
    UPROPERTY() TObjectPtr<UStaticMesh> Sphere;
    UPROPERTY() TObjectPtr<UStaticMesh> Cylinder;
    UPROPERTY() TObjectPtr<UMaterialInterface> Amber;
    UPROPERTY() TObjectPtr<UMaterialInterface> Frost;
    UPROPERTY() TObjectPtr<UMaterialInterface> Metal;
    FName SourceId;
    int32 RewardIndex = INDEX_NONE;
    float Age = 0.f;
};
