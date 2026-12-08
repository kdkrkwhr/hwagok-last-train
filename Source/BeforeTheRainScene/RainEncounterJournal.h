#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RainEncounterJournal.generated.h"

class ARainEncounterPickup;
class ARainStationEncounter;

UENUM(BlueprintType)
enum class ERainRewardKind : uint8
{
    HealingVial,
    SoulStone
};

struct FRainDroppedReward
{
    ERainRewardKind Kind = ERainRewardKind::SoulStone;
    int32 Amount = 0;
    FVector Position = FVector::ZeroVector;
    bool bCollected = false;
    TWeakObjectPtr<ARainEncounterPickup> Pickup;
};

struct FRainEncounterRecord
{
    FText Name;
    bool bRival = false;
    FTransform Home = FTransform::Identity;
    float MaxHP = 0.f;
    float HP = 0.f;
    TArray<FRainDroppedReward> Rewards;
};

enum class ERainTicketState : uint8 { InWorkshop, Carried, Returned };

// Lives in the persistent world while streamed dungeon actors are removed and recreated.
UCLASS()
class BEFORETHERAINSCENE_API URainEncounterJournal : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    FRainEncounterRecord& RegisterEnemy(FName Id, const ARainStationEncounter& Enemy);
    FRainEncounterRecord* FindEnemy(FName Id) { return Enemies.Find(Id); }
    const TMap<FName, FRainEncounterRecord>& GetEnemies() const { return Enemies; }
    bool GuardsCleared() const;
    bool StationCleared() const;
    ERainTicketState GetTicketState() const { return TicketState; }
    bool TakeTicket();
    bool CanReturnTicket() const;
    bool ReturnTicket();
    FText TicketObjective() const;
    UFUNCTION(BlueprintPure, Category="Encounter") int32 GetUnclaimedRewardCount() const;
    UFUNCTION(BlueprintPure, Category="Encounter") int32 GetDefeatedCount() const;

private:
    TMap<FName, FRainEncounterRecord> Enemies;
    ERainTicketState TicketState = ERainTicketState::InWorkshop;
};
