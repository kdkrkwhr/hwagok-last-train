#pragma once

#include "Components/ActorComponent.h"
#include "SeatedPerformanceComponent.generated.h"

UENUM(BlueprintType)
enum class ERainChoice : uint8
{
    Stay,
    AskAboutBook
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FRainSpeechCue, ERainChoice, Choice);

UCLASS(ClassGroup=(Dialogue), meta=(BlueprintSpawnableComponent))
class BEFORETHERAINSCENE_API USeatedPerformanceComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    USeatedPerformanceComponent();

    UFUNCTION(BlueprintCallable, Category="Performance")
    bool BeginResponse(ERainChoice Choice);

    UFUNCTION(BlueprintCallable, Category="Performance")
    void EndResponse();

    UPROPERTY(BlueprintReadOnly, Category="Performance")
    float EyeFocus = 0.0f;

    UPROPERTY(BlueprintReadOnly, Category="Performance")
    float HeadFocus = 0.0f;

    UPROPERTY(BlueprintReadOnly, Category="Performance")
    float Smile = 0.0f;

    UPROPERTY(BlueprintReadOnly, Category="Performance")
    float Breathing = 0.0f;

    UPROPERTY(BlueprintAssignable, Category="Performance")
    FRainSpeechCue OnSpeechCue;

protected:
    virtual void TickComponent(float DeltaTime, ELevelTick TickType,
        FActorComponentTickFunction* ThisTickFunction) override;

private:
    ERainChoice CurrentChoice = ERainChoice::Stay;
    float SceneTime = 0.0f;
    float ResponseTime = 0.0f;
    bool bResponding = false;
    bool bSpeechCued = false;
};
