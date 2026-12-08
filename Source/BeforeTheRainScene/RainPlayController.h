#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Actor.h"
#include "RainPlayController.generated.h"

class ARainActionCharacter;
class ACameraActor;
class SButton;
class SWidget;
class ARainLastTrainPrologue;
class ARainDialogueGameMode;
class UBoxComponent;
class UPartyManagerComponent;
class ULevelStreamingDynamic;
class ARainStagePortal;
class UStaticMeshComponent;
class USkeletalMeshComponent;

enum class ERainStage : uint8 { Cafe, Courtyard, Dungeon, Workshop };

UENUM(BlueprintType)
enum class EGamePlayMode : uint8
{
    HubDialogue,
    ActionCombat,
    UIMenu
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FRainPlayModeChanged, EGamePlayMode, Previous, EGamePlayMode, Current);

UCLASS()
class BEFORETHERAINSCENE_API ARainWorldGameState : public AGameStateBase
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintPure, Category="Rain|Mode")
    EGamePlayMode GetPlayMode() const { return PlayMode; }

    UPROPERTY(BlueprintAssignable, Category="Rain|Mode")
    FRainPlayModeChanged OnPlayModeChanged;

    void SetPlayMode(EGamePlayMode NewMode);
    void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
    UPROPERTY(ReplicatedUsing=OnRep_PlayMode)
    EGamePlayMode PlayMode = EGamePlayMode::HubDialogue;
    UFUNCTION() void OnRep_PlayMode(EGamePlayMode Previous);
};

UCLASS(Config=Input)
class BEFORETHERAINSCENE_API ARainPlayController : public APlayerController
{
    GENERATED_BODY()

public:
    ARainPlayController();
    bool IsRpgFlow() const { return bRpgFlow; }
    bool CanResumeCourtyardDialogue() const { return bRpgFlow && CourtyardDialogueReturn.IsSet(); }
    void ConnectHub(ARainDialogueGameMode* Mode, AActor* Camera);
    void FinishLastTrainOpening(ARainLastTrainPrologue& Opening);
    void RefreshInputMode() { ApplyInput(GetPlayMode()); }
    const AActor* GetCourtyardArrival() const { return CourtyardStart; }
    UFUNCTION(BlueprintCallable, Category="Rain|Travel") bool EnterCourtyard();
    UFUNCTION(BlueprintCallable, Category="Rain|Travel") bool EnterWorkshop();
    UFUNCTION(BlueprintPure, Category="Rain|Travel") bool IsWorkshopAvailable() const { return bWorkshopAvailable; }
    UFUNCTION(BlueprintPure, Category="Rain|Travel") bool IsInCourtyard() const { return ActiveStage==ERainStage::Courtyard; }
    UFUNCTION(BlueprintPure, Category="Rain|Travel") bool IsInWorkshop() const { return ActiveStage==ERainStage::Workshop; }
    UFUNCTION(BlueprintPure, Category="Rain|Travel") bool IsInDungeon() const { return ActiveStage==ERainStage::Dungeon && GetPlayMode()==EGamePlayMode::ActionCombat; }
    UFUNCTION(BlueprintPure, Category="Rain|Travel") bool CanUsePortal() const;
    UFUNCTION(BlueprintPure, Category="Rain|Travel") bool IsStageLoading() const { return PendingStream!=nullptr; }
    FText GetStageTravelHint() const;
    bool HasStageTravelError() const { return bStageTravelError; }
    bool IsAtWorkshopBook() const;

    UFUNCTION(BlueprintCallable, Category="Rain|Mode")
    bool SwitchPlayMode(EGamePlayMode NewMode);
    UFUNCTION(BlueprintPure, Category="Rain|Mode")
    EGamePlayMode GetPlayMode() const;
    UFUNCTION(BlueprintCallable, Category="Rain|Party")
    bool SelectPartyMember(int32 Slot);
    UFUNCTION(BlueprintCallable, Category="Rain|Mode")
    void ToggleMenu();
    UFUNCTION(BlueprintCallable, Category="Rain|Party")
    void ResolveActiveKnockout();
    UFUNCTION(BlueprintCallable, Category="Rain|Party")
    void RestPartyAtHub();

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Rain|Party")
    TObjectPtr<UPartyManagerComponent> Party;
    UPROPERTY(EditDefaultsOnly, Category="Rain|Mode", meta=(ClampMin="0"))
    float ModeBlendTime = .6f;
    UPROPERTY(EditDefaultsOnly, Category="Rain|Mode", meta=(ClampMin="0", Units="cm"))
    float MaskTravelBeyond = 1400.f;
    UPROPERTY(EditDefaultsOnly, Category="Rain|Mode")
    FName ActionStartTag = TEXT("RainActionStart");
    UPROPERTY(EditDefaultsOnly, Category="Rain|Travel")
    FName WorkshopBookTag = TEXT("RainWorkshopBook");
    UPROPERTY(EditDefaultsOnly, Category="Rain|Travel")
    TSoftObjectPtr<UWorld> WorkshopMap = TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/Framework/Stages/ToyWorkshop.ToyWorkshop")));
    UPROPERTY(EditDefaultsOnly, Category="Rain|Travel")
    FVector DungeonStreamOffset = FVector(100000.,0.,0.);
    UPROPERTY(EditDefaultsOnly, Category="Rain|Travel")
    FVector WorkshopStreamOffset = FVector(0.,-30000.,0.);
    UPROPERTY(Config)
    TArray<FName> PartyInputActions;

protected:
    void SetupInputComponent() override;
    void PlayerTick(float DeltaSeconds) override;
    void EndPlay(const EEndPlayReason::Type Reason) override;

private:
    UPROPERTY(Transient) TObjectPtr<ARainDialogueGameMode> Hub;
    UPROPERTY(Transient) TObjectPtr<ARainLastTrainPrologue> LastTrainOpening;
    bool StartLastTrainOpening();
    bool ShowAvatarSelection();
    void CloseAvatarSelection();
    UPROPERTY(Transient) TObjectPtr<ACameraActor> AvatarPreviewCamera;
    TSharedPtr<SWidget> AvatarSelection;
    TSharedPtr<SButton> AvatarMaleButton, AvatarFemaleButton, AvatarStartButton;
    bool bAvatarMale=false;
#if WITH_EDITOR
    void RunAvatarSelectionQA(bool bMale);
#endif
    void StartCourtyardPlay();
    UPROPERTY(Transient) TObjectPtr<AActor> HubLens;
    UPROPERTY(Transient) TObjectPtr<AActor> CourtyardStart;
    UPROPERTY(Transient) TObjectPtr<ARainStagePortal> DungeonEntrance;
    UPROPERTY(Transient) TObjectPtr<ULevelStreamingDynamic> DungeonStream;
    UPROPERTY(Transient) TObjectPtr<ULevelStreamingDynamic> WorkshopStream;
    UPROPERTY(Transient) TObjectPtr<ULevelStreamingDynamic> PendingStream;
    TWeakObjectPtr<AActor> WorkshopBookArea;
    ERainStage ActiveStage = ERainStage::Cafe;
    struct FCourtyardPose
    {
        TWeakObjectPtr<AActor> Anchor, Look;
        TWeakObjectPtr<USkeletalMeshComponent> Idle;
        FRotator Neutral=FRotator::ZeroRotator;
        float Turn=0.f, Center=0.f, Duration=0.f, NextSample=0.f;
    };
    TArray<FCourtyardPose> CourtyardPoses;
    void BindFriendMotion();
    int32 ActiveFriend = INDEX_NONE;
    float FriendLineUntil = 0.f;
    bool bWorkshopAvailable = false;
    bool bRpgFlow = false;
    TOptional<FTransform> CourtyardDialogueReturn;
    FRotator CourtyardDialogueView = FRotator::ZeroRotator;
    bool bStageViewPrimed = false;
    bool bStageTravelError = false;
    double StageRequestTime=0., StageReadySince=0.;
    double LastStageRenderReport=0.;
    uint64 StageReadyFrame=0;
    float StageViewStartTime=0.f;
    TArray<TWeakObjectPtr<UStaticMeshComponent>> StageSurfaces;
    FTimerHandle StageLoadWatch;
    UPROPERTY(Transient) TArray<TObjectPtr<ARainActionCharacter>> PartyPawns;
    EGamePlayMode BeforeMenu = EGamePlayMode::HubDialogue;
    bool bChangingMode = false;
    bool bMenuOwnsPause = false;
    FTimerHandle DoorCutTimer;
    FTimerHandle DoorRevealTimer;
    TWeakObjectPtr<AActor> TravelDestination;
    TWeakObjectPtr<ARainActionCharacter> DepartingMember;

    ARainActionCharacter* AcquirePawn(int32 Slot, const FTransform& Transform);
    void BlendToModeCamera(AActor* Destination);
    void ConcealDepartingMember();
    bool EnterActionAt(AActor* Start, float ViewPitch, bool bWorkshopCamera=false,
        const FTransform* ReturnTransform=nullptr, const FRotator* ReturnView=nullptr);
    bool RequestDungeon();
    bool RequestStreamedStage(ERainStage Destination);
    void CompleteStageEntry();
    void FinishStageReveal();
    void HideStreamedStages(bool bAfterCameraBlend=false);
    void ActivateWalkableStage(ERainStage Stage);
    ARainStagePortal* NearbyPortal() const;
    void InteractPressed();
    void SkillPressed();
    void EnterHub();
    void SetPawnParked(ARainActionCharacter* Member, bool bParked);
    void ApplyInput(EGamePlayMode Mode);
    void TogglePlayMode();
    void MoveForward(float Axis);
    void MoveRight(float Axis);
    void Turn(float Axis);
    void LookUp(float Axis);
    void JumpPressed();
    void JumpReleased();
    void DodgePressed();
    void StrikePressed();
    void SelectInputSlot(int32 Slot);
    UFUNCTION() void PartyVitalsChanged(int32 Slot, float HP, float Stamina);
#if WITH_EDITOR
    void RunFrameworkQA();
    void RunRpgQA();
    bool bFrameworkQA = false;
    bool bTransfersExact = true;
    int32 MovingTransfers = 0;
#endif
};

UCLASS()
class BEFORETHERAINSCENE_API ARainModeGate : public AActor
{
    GENERATED_BODY()
public:
    ARainModeGate();

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Rain|Door")
    TObjectPtr<UBoxComponent> Trigger;
    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category="Rain|Door")
    EGamePlayMode FromMode = EGamePlayMode::ActionCombat;
    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category="Rain|Door")
    EGamePlayMode ToMode = EGamePlayMode::HubDialogue;

protected:
    void NotifyActorBeginOverlap(AActor* OtherActor) override;
};
