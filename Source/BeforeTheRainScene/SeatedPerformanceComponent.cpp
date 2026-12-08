#include "SeatedPerformanceComponent.h"

USeatedPerformanceComponent::USeatedPerformanceComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
}

bool USeatedPerformanceComponent::BeginResponse(ERainChoice Choice)
{
    if (bResponding)
    {
        return false;
    }

    CurrentChoice = Choice;
    ResponseTime = 0.0f;
    bSpeechCued = false;
    bResponding = true;
    return true;
}

void USeatedPerformanceComponent::EndResponse()
{
    bResponding = false;
}

void USeatedPerformanceComponent::TickComponent(float DeltaTime, ELevelTick TickType,
    FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

    SceneTime += DeltaTime;
    if (bResponding)
    {
        ResponseTime += DeltaTime;
    }

    const float IdleFocus = 0.30f + 0.08f * FMath::Sin(SceneTime * 0.6f);
    const float EyeTarget = bResponding ? 1.0f : IdleFocus;
    const float HeadTarget = bResponding && ResponseTime >= 0.12f ? 1.0f : IdleFocus;
    const bool bIsSmiling = bResponding && ResponseTime >= 0.30f;
    const float SmileStrength = CurrentChoice == ERainChoice::Stay ? 0.60f : 0.28f;

    EyeFocus = FMath::FInterpTo(EyeFocus, EyeTarget, DeltaTime, 9.0f);
    HeadFocus = FMath::FInterpTo(HeadFocus, HeadTarget, DeltaTime, 5.0f);
    Smile = FMath::FInterpTo(Smile, bIsSmiling ? SmileStrength : 0.0f, DeltaTime, 4.0f);
    Breathing = 0.5f + 0.5f * FMath::Sin(SceneTime * 1.7f);

    if (bResponding && !bSpeechCued && ResponseTime >= 0.65f)
    {
        bSpeechCued = true;
        OnSpeechCue.Broadcast(CurrentChoice);
    }
}
