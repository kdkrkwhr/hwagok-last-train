#include "RainRpgCameraArm.h"

double URainRpgCameraArm::RecoverFraction(double Current, double Limit, float DeltaTime)
{
    if (Current >= Limit) return Limit;
    const double Fraction = FMath::Lerp(Current, Limit, 1. - FMath::Exp(-9. * FMath::Max(0.f, DeltaTime)));
    return Limit - Fraction < .001 ? Limit : Fraction;
}

FVector URainRpgCameraArm::BlendLocations(const FVector& Desired, const FVector& Hit, bool bHit, float DeltaTime)
{
    // Stay on the actual swept segment, never interpolate sideways through a wall.
    const FVector Origin = GetComponentLocation() + TargetOffset;
    const FVector Segment = Desired - Origin;
    const double ExtentSquared = Segment.SizeSquared();
    const double Limit = bHit && ExtentSquared > UE_SMALL_NUMBER
        ? FMath::Clamp(FVector::DotProduct(Hit - Origin, Segment) / ExtentSquared, 0., 1.) : 1.;
    SafeFraction = RecoverFraction(SafeFraction, Limit, DeltaTime);
    return Origin + SafeFraction * Segment;
}
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRainCameraRecoveryQA, "Rain.RPG.CameraCollisionRecovery",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRainCameraRecoveryQA::RunTest(const FString&)
{
    const double Retract = URainRpgCameraArm::RecoverFraction(1., .3, 1.f/60);
    TestEqual(TEXT("Camera retracts to the safe point immediately"), Retract, .3);
    const double After = URainRpgCameraArm::RecoverFraction(Retract, 1., 1.f/60);
    TestTrue(TEXT("Camera eases out when obstacle clears"), After > Retract && After < 1.);
    const double AsOne = URainRpgCameraArm::RecoverFraction(Retract, 1., 1.f/30);
    const double AsTwo = URainRpgCameraArm::RecoverFraction(After, 1., 1.f/60);
    TestTrue(TEXT("Recovery is frame-rate independent"), FMath::IsNearlyEqual(AsOne, AsTwo, .0001));
    TestEqual(TEXT("Party switch with zero delta does not step recovery"),
        URainRpgCameraArm::RecoverFraction(After, 1., 0.f), After);
    return true;
}
#endif
