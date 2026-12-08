#pragma once

#include "GameFramework/Actor.h"
#include "RainCastGallery.generated.h"

class UCineCameraComponent;
class USkinnedMeshComponent;

/** A temporary portrait set. Only the selected cast member is instantiated. */
UCLASS(NotBlueprintable, Transient)
class BEFORETHERAINSCENE_API ARainCastGallery : public AActor
{
    GENERATED_BODY()
public:
    ARainCastGallery();
    void Select(int32 NewIndex);
    void ToggleFraming();
    static constexpr int32 NumLooks = 9;
    int32 GetIndex() const { return Index; }
    FString GetId() const;
    bool HasModel() const { return MeshCount > 0; }
    UClass* GetModelClass() const { return IsValid(Subject) ? Subject->GetClass() : nullptr; }
    float GetModelYaw() const { return IsValid(Subject) ? Subject->GetActorRotation().Yaw : 0.f; }
    bool IsFullLength() const { return bFullLength; }
    FText Title, Credit;

protected:
    void EndPlay(const EEndPlayReason::Type Reason) override;
    void Tick(float DeltaSeconds) override;

private:
    UPROPERTY() TObjectPtr<UCineCameraComponent> Lens;
    UPROPERTY(Transient) TObjectPtr<AActor> Subject;
    int32 Index = 0;
    int32 MeshCount = 0;
    bool bFullLength = false;
    FBox SubjectBounds = FBox(ForceInit);
    TWeakObjectPtr<USkinnedMeshComponent> PortraitRig;
    int32 HeadBone = INDEX_NONE;
    float AuthoredHeight = 167.f;
    float CrownAboveHead = 15.f;
    void FrameSubject(float DeltaSeconds = 0.f);
};
