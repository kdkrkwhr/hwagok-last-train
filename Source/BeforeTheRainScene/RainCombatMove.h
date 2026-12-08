#pragma once

#include "CoreMinimal.h"
#include "RainCombatMove.generated.h"

UENUM(BlueprintType)
enum class ERainCombatPose : uint8
{
    Forehand, Backhand, Overhead, ArcSlash, DashStrike, GroundImpact, Projectile
};

// Fractions share a single animation clock; low frame rates cannot skip the active interval.
USTRUCT(BlueprintType)
struct FRainCombatMove
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere) ERainCombatPose Pose = ERainCombatPose::Forehand;
    UPROPERTY(EditAnywhere) float DurationScale = 1.f;
    UPROPERTY(EditAnywhere) float DamageScale = 1.f;
    UPROPERTY(EditAnywhere) float ReachScale = 1.f;
    UPROPERTY(EditAnywhere) float Radius = 32.f;
    UPROPERTY(EditAnywhere) float SweepDegrees = 110.f;
    UPROPERTY(EditAnywhere) float Advance = 0.f;
    UPROPERTY(EditAnywhere) float ActiveStart = .22f;
    UPROPERTY(EditAnywhere) float ActiveEnd = .58f;
    UPROPERTY(EditAnywhere) float QueueStart = .40f;
    UPROPERTY(EditAnywhere) float QueueEnd = .92f;
};
