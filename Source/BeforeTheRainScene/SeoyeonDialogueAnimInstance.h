#pragma once

#include "Animation/AnimSingleNodeInstance.h"
#include "SeoyeonDialogueAnimInstance.generated.h"

class USeatedPerformanceComponent;
class UAnimSequence;

UCLASS(Transient)
class USeoyeonDialogueAnimInstance : public UAnimSingleNodeInstance
{
    GENERATED_BODY()

public:
    TWeakObjectPtr<USeatedPerformanceComponent> Performance;

protected:
    virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
    virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* Proxy) override;
};

UCLASS(Transient)
class USeoyeonFaceAnimInstance : public UAnimInstance
{
    GENERATED_BODY()

public:
    USeoyeonFaceAnimInstance();
    TWeakObjectPtr<USeatedPerformanceComponent> Performance;
    UPROPERTY() TObjectPtr<UAnimSequence> ListeningTake;
    UPROPERTY() TObjectPtr<UAnimSequence> SmileTake;

protected:
    virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
    virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* Proxy) override;
};
