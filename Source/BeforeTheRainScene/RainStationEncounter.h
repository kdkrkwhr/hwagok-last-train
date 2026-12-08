#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "GameFramework/Pawn.h"
#include "RainStationEncounter.generated.h"

class ARainActionCharacter;
class UAnimSequence;
class UCapsuleComponent;
class UMaterialInterface;
class UPointLightComponent;
class URainEnemyHealthWidget;
class USkeletalMesh;
class USkeletalMeshComponent;
class UWidgetComponent;
struct FRainEncounterRecord;

UENUM(BlueprintType)
enum class ERainEnemyState : uint8
{
    Dormant,
    Patrol,
    Chase,
    Telegraph,
    Attack,
    HitReact,
    Dead
};

UCLASS()
class BEFORETHERAINSCENE_API ARainEnemyAIController : public AAIController
{
    GENERATED_BODY()
public:
    ARainEnemyAIController();
    void Tick(float DeltaSeconds) override;
};

UCLASS(Blueprintable)
class BEFORETHERAINSCENE_API ARainStationEncounter : public APawn
{
    GENERATED_BODY()

public:
    ARainStationEncounter();
    void OnConstruction(const FTransform& Transform) override;
    void BeginPlay() override;
    void Tick(float DeltaSeconds) override;

    static void StrikeFrom(ARainActionCharacter* Attacker);
    static FText ObjectiveText(UWorld* World);
    UFUNCTION(BlueprintCallable, Category="Encounter") float ApplyPlayerHit(ARainActionCharacter* Attacker, float Strength, const FVector& Point, int32 ComboStep);
    UFUNCTION(BlueprintPure, Category="Encounter") bool IsDefeated() const { return State == ERainEnemyState::Dead; }
    UFUNCTION(BlueprintPure, Category="Encounter") float GetRemainingHP() const { return RemainingHP; }
    UFUNCTION(BlueprintPure, Category="Encounter") bool IsAttackPending() const { return State == ERainEnemyState::Telegraph; }
    UFUNCTION(BlueprintPure, Category="Encounter") bool IsUnlocked() const { return bUnlocked; }
    UFUNCTION(BlueprintPure, Category="Encounter") bool IsHeavyAttack() const { return bHeavyAttack && (IsAttackPending() || State == ERainEnemyState::Attack); }
    UFUNCTION(BlueprintPure, Category="Encounter") ERainEnemyState GetEncounterState() const { return State; }
    UFUNCTION(BlueprintPure, Category="Encounter") bool IsDefeatAnimationFinished() const { return IsDefeated() && IsHidden(); }

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Encounter") TObjectPtr<USkeletalMeshComponent> Visual;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Encounter") TObjectPtr<UCapsuleComponent> Hurtbox;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Encounter") TObjectPtr<UWidgetComponent> HealthBar;
    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category="Encounter") FName EncounterId;
    UPROPERTY(EditAnywhere, Category="Encounter|Appearance") TObjectPtr<USkeletalMesh> EnemyMesh;
    UPROPERTY(EditAnywhere, Category="Encounter|Appearance") TObjectPtr<UMaterialInterface> BodyMaterial;
    UPROPERTY(EditAnywhere, Category="Encounter|Appearance") TObjectPtr<UAnimSequence> IdleClip;
    UPROPERTY(EditAnywhere, Category="Encounter|Appearance") TObjectPtr<UAnimSequence> MoveClip;
    UPROPERTY(EditAnywhere, Category="Encounter|Appearance") TObjectPtr<UAnimSequence> StrikeClip;
    UPROPERTY(EditAnywhere, Category="Encounter|Appearance") TObjectPtr<UAnimSequence> HitClip;
    UPROPERTY(EditAnywhere, Category="Encounter|Appearance") TObjectPtr<UAnimSequence> DefeatClip;
    UPROPERTY(EditAnywhere, Category="Encounter|Appearance") bool bReverseDefeatClip = false;
    UPROPERTY(EditAnywhere, Category="Encounter|Appearance") float MeshYaw = -90.f;
    UPROPERTY(EditAnywhere, Category="Encounter") FText NameText;
    UPROPERTY(EditAnywhere, Category="Encounter") bool bRival = false;
    UPROPERTY(EditAnywhere, Category="Encounter|Stats", meta=(ClampMin="1")) float MaxHP = 48.f;
    UPROPERTY(EditAnywhere, Category="Encounter|Stats", meta=(ClampMin="0")) float Damage = 19.f;
    UPROPERTY(EditAnywhere, Category="Encounter|Stats", meta=(ClampMin="0")) float Defense = 3.f;
    UPROPERTY(EditAnywhere, Category="Encounter|Movement", meta=(ClampMin="0", Units="cm/s")) float RunSpeed = 230.f;
    UPROPERTY(EditAnywhere, Category="Encounter|Movement", meta=(ClampMin="1", Units="cm")) float AggroRadius = 710.f;
    UPROPERTY(EditAnywhere, Category="Encounter|Movement") FVector PatrolOffset = FVector(160., 0., 0.);
    UPROPERTY(EditAnywhere, Category="Encounter|Movement", meta=(ClampMin="0.05", ClampMax="1")) float PatrolSpeedFraction = .36f;
    UPROPERTY(EditAnywhere, Category="Encounter|Combat", meta=(ClampMin="1", Units="cm")) float AttackRadius = 128.f;
    UPROPERTY(EditAnywhere, Category="Encounter|Combat", meta=(ClampMin="1", Units="cm")) float StrikeRange = 157.f;
    UPROPERTY(EditAnywhere, Category="Encounter|Combat", meta=(ClampMin="0.05", Units="s")) float WindupSeconds = .46f;
    UPROPERTY(EditAnywhere, Category="Encounter|Combat", meta=(ClampMin="0.05", Units="s")) float AttackCooldown = 1.5f;
    UPROPERTY(EditAnywhere, Category="Encounter|Boss") TObjectPtr<UAnimSequence> HeavyStrikeClip;
    UPROPERTY(EditAnywhere, Category="Encounter|Boss", meta=(ClampMin="1")) int32 HeavyAttackEvery = 3;
    UPROPERTY(EditAnywhere, Category="Encounter|Boss", meta=(ClampMin="0.1", Units="s")) float HeavyWindupSeconds = .90f;
    UPROPERTY(EditAnywhere, Category="Encounter|Boss", meta=(ClampMin="0")) float HeavyDamageMultiplier = 1.7f;
    UPROPERTY(EditAnywhere, Category="Encounter|Boss", meta=(ClampMin="0", Units="cm")) float HeavyLungeDistance = 115.f;
    UPROPERTY(EditAnywhere, Category="Encounter|Drops", meta=(ClampMin="0", ClampMax="1")) float HealDropChance = .55f;
    UPROPERTY(EditAnywhere, Category="Encounter|Drops", meta=(ClampMin="0", ClampMax="1")) float SoulDropChance = .8f;
    UPROPERTY(EditAnywhere, Category="Encounter|Drops", meta=(ClampMin="1")) int32 HealAmount = 26;
    UPROPERTY(EditAnywhere, Category="Encounter|Drops", meta=(ClampMin="1")) int32 SoulAmount = 3;

private:
    friend class ARainEnemyAIController;
    void AdvanceAI(ARainActionCharacter* Player, float DeltaSeconds);
    void SetEnemyState(ERainEnemyState NewState);
    void ConfigureVisuals();
    void Patrol(float DeltaSeconds);
    void Telegraph(ARainActionCharacter& Player);
    void ResolveAttack(ARainActionCharacter& Player);
    void PlaySequence(UAnimSequence* Clip, bool bLoop, bool bRestart = false);
    bool Travel(const FVector& Destination, float Speed, float DeltaSeconds, bool bAllowDetour = true);
    void RollRewards(FRainEncounterRecord& Record);
    void RestorePickups(FRainEncounterRecord& Record);
    void FinishDefeat();
    void RefreshHealthBar(ARainActionCharacter* Player);

    UPROPERTY() TObjectPtr<UPointLightComponent> TellLight;
    UPROPERTY(Transient) TObjectPtr<UAnimSequence> CurrentClip;
    TWeakObjectPtr<URainEnemyHealthWidget> BoundWidget;
    FVector HomeLocation = FVector::ZeroVector;
    FVector AttackHeading = FVector::ForwardVector;
    FVector HitOffset = FVector::ZeroVector;
    ERainEnemyState State = ERainEnemyState::Dormant;
    float RemainingHP = 0.f;
    float PatrolSign = 1.f;
    float DetourSign = 1.f;
    int32 AttackCount = 0;
    bool bUnlocked = false;
    bool bAware = false;
    bool bCurrentLoop = false;
    bool bHeavyAttack = false;
    bool bStrikeResolved = false;
    double StateStarted = 0.;
    double StateDuration = 0.;
    double NextAttackTime = 0.;
    double LastSightTime = 0.;
    double PatrolWaitUntil = 0.;
};
