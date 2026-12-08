#pragma once

#include "GameFramework/SpringArmComponent.h"
#include "RainRpgCameraArm.generated.h"

UCLASS()
class URainRpgCameraArm : public USpringArmComponent
{
    GENERATED_BODY()

public:
    void ResetRecovery() { SafeFraction = 1.; }
    void CopyRecovery(const URainRpgCameraArm* Previous) { SafeFraction = Previous ? Previous->SafeFraction : 1.; }
    static double RecoverFraction(double Current, double Limit, float DeltaTime);

protected:
    FVector BlendLocations(const FVector& Desired, const FVector& Hit, bool bHit, float DeltaTime) override;

private:
    double SafeFraction = 1.;
};
