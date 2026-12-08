#pragma once

#include "Components/ActorComponent.h"
#include "Engine/DataTable.h"
#include "RainCombatMove.h"
#include "RainParty.generated.h"

class ACasualHeroine;
class ARainActionCharacter;

USTRUCT(BlueprintType)
struct BEFORETHERAINSCENE_API FCharacterStatRow : public FTableRowBase
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Party") FName CharacterId;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Party") FText DisplayName;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Party", meta=(ClampMin="1")) float MaxHP = 100.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Party", meta=(ClampMin="1")) float MaxStamina = 100.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Party", meta=(ClampMin="0")) float Attack = 10.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Party", meta=(ClampMin="0")) float Defense = 5.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Party", meta=(ClampMin="1", Units="cm/s")) float MoveSpeed = 500.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Party", meta=(ClampMin="0", Units="s")) float SkillCooldown = 6.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Party") ERainCombatPose SkillType = ERainCombatPose::ArcSlash;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Party") FText SkillName;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Party", meta=(ClampMin="1", Units="cm")) float MeleeReach = 195.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Party", meta=(ClampMin="0.05", Units="s")) float AttackInterval = .45f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Party") TSoftClassPtr<ACasualHeroine> PortraitClass;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Party") TSubclassOf<ARainActionCharacter> ActionClass;
};

USTRUCT()
struct FRainPartyMember
{
    GENERATED_BODY()

    UPROPERTY() FCharacterStatRow Stats;
    UPROPERTY() float HP = 0.f;
    UPROPERTY() float Stamina = 0.f;
    double SkillReadyTime = 0.;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FRainActiveMemberChanged, int32, Slot);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FRainPartyVitalsChanged, int32, Slot, float, HP, float, Stamina);

UCLASS(ClassGroup=(Rain), meta=(BlueprintSpawnableComponent))
class BEFORETHERAINSCENE_API UPartyManagerComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    // Existing members keep their vitals by ID when data or slot order is refreshed.
    UFUNCTION(BlueprintCallable, Category="Party") bool Initialize(UDataTable* StatsTable, const TArray<FName>& PartyOrder);
    UFUNCTION(BlueprintPure, Category="Party") int32 NumMembers() const { return Members.Num(); }
    const FCharacterStatRow* GetStats(int32 Slot) const;
    UFUNCTION(BlueprintPure, Category="Party") bool GetMemberStats(int32 Slot, FCharacterStatRow& OutStats) const;
    UFUNCTION(BlueprintPure, Category="Party") int32 GetActiveSlot() const { return ActiveSlot; }
    UFUNCTION(BlueprintCallable, Category="Party") bool SelectSlot(int32 Slot);
    UFUNCTION(BlueprintPure, Category="Party") float GetHP(int32 Slot) const;
    UFUNCTION(BlueprintPure, Category="Party") float GetStamina(int32 Slot) const;
    UFUNCTION(BlueprintCallable, Category="Party") bool TrySpendStamina(int32 Slot, float Amount);
    UFUNCTION(BlueprintCallable, Category="Party") float RestoreStamina(int32 Slot, float Amount);
    // Accepts final damage after modifiers and returns the amount actually lost.
    UFUNCTION(BlueprintCallable, Category="Party") float ApplyDamage(int32 Slot, float Amount);
    UFUNCTION(BlueprintCallable, Category="Party") float HealMember(int32 Slot, float Amount);
    UFUNCTION(BlueprintPure, Category="Party") float GetSkillRemaining(int32 Slot) const;
    UFUNCTION(BlueprintPure, Category="Party") int32 GetSoulStones() const { return SoulStones; }
    UFUNCTION(BlueprintCallable, Category="Party") void AddSoulStones(int32 Amount);
    bool TryBeginSkill(int32 Slot);
    UFUNCTION(BlueprintCallable, Category="Party") void RestAtHub();
    bool TryBeginBasicAttack(int32 Slot);

    UPROPERTY(BlueprintAssignable, Category="Party") FRainActiveMemberChanged OnActiveMemberChanged;
    UPROPERTY(BlueprintAssignable, Category="Party") FRainPartyVitalsChanged OnVitalsChanged;

private:
    UPROPERTY(Transient) TArray<FRainPartyMember> Members;
    UPROPERTY(Transient) int32 ActiveSlot = INDEX_NONE;
    UPROPERTY(Transient) int32 SoulStones = 0;
    double NextAttackTime = 0.;
};
