#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RainStagePortal.generated.h"

class UBoxComponent;
class APawn;

UENUM(BlueprintType)
enum class ERainPortalDestination : uint8 { Dungeon, Courtyard, Cafe };

UCLASS()
class BEFORETHERAINSCENE_API ARainStagePortal : public AActor
{
    GENERATED_BODY()
public:
    ARainStagePortal();
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Portal") TObjectPtr<UBoxComponent> Reach;
    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category="Portal") ERainPortalDestination Destination=ERainPortalDestination::Dungeon;
    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category="Portal") TSoftObjectPtr<UWorld> DungeonMap;
    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category="Portal", meta=(ClampMin="-70", ClampMax="35", Units="Degrees"))
    float DungeonArrivalViewPitch = -12.f;
    bool CanInteract(const APawn* Pawn) const;
};
