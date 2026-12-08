#pragma once

#include "Blueprint/UserWidget.h"
#include "Camera/CameraShakeBase.h"
#include "Components/ActorComponent.h"
#include "Components/WidgetComponent.h"
#include "GameFramework/Actor.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "RainImpactFeedback.generated.h"

class ARainActionCharacter;
class ARainStationEncounter;
class UTextBlock;

UCLASS()
class BEFORETHERAINSCENE_API URainImpactFeedback : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()
public:
    static void Play(ARainActionCharacter* Attacker, ARainStationEncounter* Target,
        float ActualDamage, const FVector& Location, float Strength);
};

UCLASS()
class BEFORETHERAINSCENE_API URainImpactShake : public UCameraShakeBase
{
    GENERATED_BODY()
public:
    URainImpactShake(const FObjectInitializer& ObjectInitializer);
};

UCLASS(Transient)
class URainHitStopComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    void Hold(float Duration);
protected:
    virtual void EndPlay(EEndPlayReason::Type Reason) override;
private:
    void Restore();
    FTimerHandle RestoreTimer;
    bool bHeld = false;
    float OriginalRate = 1.f;
};

UCLASS()
class URainDamageNumberWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    void SetDamage(float Amount, float Strength);
protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
private:
    void ApplyText();
    UTextBlock* Number = nullptr;
    float DisplayAmount = 0.f;
    float Intensity = 0.f;
};

UCLASS()
class URainDamageDisplayComponent : public UWidgetComponent
{
    GENERATED_BODY()
public:
    void PaintNumber();
};

UCLASS(Transient, NotPlaceable)
class ARainDamageNumber : public AActor
{
    GENERATED_BODY()
public:
    ARainDamageNumber();
    void Show(float Amount, float Strength);
    virtual void Tick(float DeltaSeconds) override;
    UWidgetComponent* GetScreenProjection() const { return ScreenDisplay; }
private:
    UPROPERTY() TObjectPtr<URainDamageDisplayComponent> Display;
    UPROPERTY() TObjectPtr<UWidgetComponent> ScreenDisplay;
    FVector Origin;
    FVector Drift;
    float Age = 0.f;
    static constexpr float Duration = .80f;
};
