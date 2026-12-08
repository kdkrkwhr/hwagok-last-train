#pragma once

#include "Components/InstancedStaticMeshComponent.h"
#include "RainCombatRibbon.generated.h"

class UMaterialInstanceDynamic;

// Reuses a small pool of tapered, emissive strokes for the combat silhouettes.
UCLASS()
class URainCombatRibbon : public UInstancedStaticMeshComponent
{
    GENERATED_BODY()
public:
    URainCombatRibbon();
    void InitializeMaterial(UMaterialInterface* Base);
    void SetTint(FLinearColor Color);
    void BeginStroke();
    void Segment(const FVector& Start, const FVector& End, float Width, float Height);
    void EndStroke();
    void Hide();
protected:
    // A short strike can end before the default-material proxy is replaced.
    virtual bool UsePSOPrecacheRenderProxyDelay() const override { return false; }
private:
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Ink;
    int32 Used = 0;
    int32 VisibleCount = 0;
};
