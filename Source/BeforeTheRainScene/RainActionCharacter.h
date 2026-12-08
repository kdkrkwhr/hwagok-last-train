#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "GameFramework/Character.h"
#include "RainCombatMove.h"
#include "RainActionCharacter.generated.h"

class ACasualHeroine;
class UPoseableMeshComponent;
class ARainStationEncounter;
class UMaterialInterface;
class URainCombatRibbon;
class UCameraComponent;
class UPartyManagerComponent;
class UParticleSystem;
class USpringArmComponent;
struct FCharacterStatRow;

DECLARE_MULTICAST_DELEGATE_ThreeParams(FRainConfirmedHit, ARainStationEncounter*, int32, float);

UCLASS(Blueprintable)
class BEFORETHERAINSCENE_API ARainActionCharacter : public ACharacter
{
    GENERATED_BODY()

public:
    ARainActionCharacter();
    bool ConfigurePartyMember(UPartyManagerComponent* InParty, int32 InSlot, const FCharacterStatRow& Stats);
    void SetWorkshopCamera(bool bInWorkshop);
    virtual void Tick(float DeltaSeconds) override;
    virtual void UnPossessed() override;
    virtual float TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent,
        AController* EventInstigator, AActor* DamageCauser) override;

    UFUNCTION(BlueprintCallable, Category="Action") bool TryDodge();
    UFUNCTION(BlueprintCallable, Category="Action") bool RequestAttack();
    UFUNCTION(BlueprintCallable, Category="Action") bool RequestSkill();
    UFUNCTION(BlueprintCallable, Category="Action") void CancelCombat();
    UFUNCTION(BlueprintPure, Category="Action") int32 GetComboStep() const { return ComboStep; }
    UFUNCTION(BlueprintPure, Category="Action") bool IsComboInputOpen() const;
    UFUNCTION(BlueprintPure, Category="Action") bool IsComboQueued() const { return bComboQueued; }
    UFUNCTION(BlueprintPure, Category="Action") bool IsSkillActive() const { return MoveDuration > 0.f && ComboStep == 0; }
    UFUNCTION(BlueprintPure, Category="Action") int32 GetConfirmedHitCount() const { return ConfirmedHits; }
    UFUNCTION(BlueprintPure, Category="Action") int32 GetConfirmedSkillHitCount() const { return ConfirmedSkillHits; }
    UFUNCTION(BlueprintPure, Category="Action") bool HasActiveProjectile() const { return ProjectileRemaining > 0.f; }
    bool PrepareMaleLook();
    bool SelectMaleLook(bool bMale);
    bool IsMaleLook() const { return bMaleAvatar; }
    ERainCombatPose GetCombatPose() const { return Move.Pose; }
    FRainConfirmedHit OnConfirmedHit;
    float GetCombatActiveStart() const { return Move.ActiveStart; }
    float GetCombatActiveEnd() const { return Move.ActiveEnd; }
    UFUNCTION(BlueprintCallable, Category="Action") void PlayStrikeCue();
    UFUNCTION(BlueprintPure, Category="Action") float GetStrikePhase() const;
    UFUNCTION(BlueprintPure, Category="Action") bool IsInvulnerable() const;
    UFUNCTION(BlueprintPure, Category="Party") int32 GetPartySlot() const { return PartySlot; }
    UFUNCTION(BlueprintPure, Category="Party") UPartyManagerComponent* GetPartyManager() const { return Party; }
    UFUNCTION(BlueprintCallable, Category="Party") void PlayTagEffect();

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Camera") TObjectPtr<USpringArmComponent> CameraBoom;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Camera") TObjectPtr<UCameraComponent> FollowCamera;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Party") TObjectPtr<USceneComponent> TagEffectAnchor;
    UPROPERTY(EditDefaultsOnly, Category="Party") TObjectPtr<UParticleSystem> TagEffect;
    UPROPERTY(EditDefaultsOnly, Category="Animation") TSubclassOf<UAnimInstance> ActionAnimation;
    UPROPERTY(EditDefaultsOnly, Category="Animation") TSubclassOf<UAnimInstance> StrikeLayer;
    UPROPERTY(EditDefaultsOnly, Category="Combat") TArray<FRainCombatMove> CombatMoves;
    UPROPERTY(EditDefaultsOnly, Category="Combat") TObjectPtr<UMaterialInterface> CombatLight;
    UPROPERTY(EditDefaultsOnly, Category="Appearance") FName IrisMaterialSlot = TEXT("SK_CompleteSG5");

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Dodge", meta=(ClampMin="0.01")) float DodgeSeconds = .26f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Dodge", meta=(ClampMin="0")) float InvulnerabilitySeconds = .18f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Dodge", meta=(ClampMin="0.01")) float DodgeSpeed = 1050.f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Dodge", meta=(ClampMin="0")) float DodgeStaminaCost = 24.f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Dodge", meta=(ClampMin="0")) float DodgeCooldown = .65f;
    UPROPERTY(EditDefaultsOnly, Category="Stamina", meta=(ClampMin="0")) float StaminaRegenPerSecond = 16.f;
    UPROPERTY(EditDefaultsOnly, Category="Stamina", meta=(ClampMin="0")) float StaminaRegenDelay = 1.1f;

protected:
    UFUNCTION(BlueprintImplementableEvent, Category="Action") void OnStrike();
    UFUNCTION(BlueprintImplementableEvent, Category="Party")
    void OnTaggedIn(USceneComponent* EffectAnchor);

private:
    TOptional<float> OutdoorArmLength;
    float OutdoorShoulderOffset = 0.f;
    void AssembleOutfit(const ACasualHeroine& Appearance);
    bool CanFight() const;
    void BeginMove(const FRainCombatMove& NewMove, int32 Step);
    void FinishMove();
    void AdvanceCombat(float Seconds);
    void TraceMove(float From, float To);
    void SweepTargets(const FVector& Start, const FVector& End, float Radius);
    bool ConfirmHit(ARainStationEncounter* Enemy, const FHitResult& Hit, float Power, int32 Step, const FVector& Source);
    void AdvanceProjectile(float Seconds);
    void DrawMove(float Phase);
    UFUNCTION() void VitalsChanged(int32 Slot, float HP, float Stamina);
    UPROPERTY(VisibleAnywhere, Category="Combat") TObjectPtr<URainCombatRibbon> StrikeRibbon;
    UPROPERTY(VisibleAnywhere, Category="Combat") TObjectPtr<URainCombatRibbon> ProjectileRibbon;
    FRainCombatMove Move;
    TSet<TWeakObjectPtr<ARainStationEncounter>> HitThisMove;
    FVector MoveDirection = FVector::ForwardVector;
    FVector ProjectilePosition = FVector::ZeroVector;
    FVector ProjectileDirection = FVector::ForwardVector;
    float ProjectileRemaining = 0.f;
    float ProjectilePower = 0.f;
    float ProjectileRadius = 0.f;
    float MoveDuration = 0.f;
    float MoveElapsed = 0.f;
    float MovePower = 0.f;
    float MoveReach = 0.f;
    int32 ComboStep = 0;
    int32 ConfirmedHits = 0;
    int32 ConfirmedSkillHits = 0;
    bool bComboQueued = false;
    bool bReleased = false;
    bool bPreviousOrientToMovement = true;
    UPROPERTY(Transient) TObjectPtr<UPartyManagerComponent> Party;
    UPROPERTY(Transient) TArray<TObjectPtr<USkeletalMeshComponent>> OutfitMeshes;
    UPROPERTY(Transient) TObjectPtr<UPoseableMeshComponent> MaleLook;
    TArray<FTransform> SourceRest, MaleRest;
    TArray<int32> MaleSourceBone;
    TArray<FQuat> MaleRestArms;
    TBitArray<> MaleIdleMask;
    float MaleIdleBlend=1.f;
    FDelegateHandle PoseDelegate;
    EVisibilityBasedAnimTickOption SavedLookTick=EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
    bool bMaleAvatar=false;
    void RefreshMalePose();
    int32 PartySlot = INDEX_NONE;
    double DodgeStarted = -TNumericLimits<double>::Max();
};

UCLASS(Transient, Blueprintable)
class BEFORETHERAINSCENE_API URainStrikeLayer : public UAnimInstance
{
    GENERATED_BODY()
protected:
    FAnimInstanceProxy* CreateAnimInstanceProxy() override;
    void DestroyAnimInstanceProxy(FAnimInstanceProxy* Proxy) override;
};
