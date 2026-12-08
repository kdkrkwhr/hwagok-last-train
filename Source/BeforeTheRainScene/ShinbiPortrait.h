#pragma once

#include "Animation/AnimInstance.h"
#include "ShinbiPortrait.generated.h"

class UAnimBlueprint;

// Runs after the original Shinbi locomotion graph on the same skeletal mesh.
UCLASS(Transient, Blueprintable)
class BEFORETHERAINSCENE_API UShinbiPortrait : public UAnimInstance
{
    GENERATED_BODY()
public:
#if WITH_EDITOR
    UFUNCTION(BlueprintCallable, Category="Portrait|Editor")
    static bool ConnectSourcePose(UAnimBlueprint* Blueprint);
#endif
protected:
    virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
    virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* Proxy) override;
};
