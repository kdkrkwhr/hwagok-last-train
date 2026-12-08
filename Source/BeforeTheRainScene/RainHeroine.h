#pragma once

#include "Animation/AnimInstance.h"
#include "Animation/SkeletalMeshActor.h"
#include "RainHeroine.generated.h"

class UAnimSequence;
class UAudioComponent;
class UCineCameraComponent;
class USoundWave;

USTRUCT(BlueprintType)
struct FRainViseme
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere) float Seconds = 0;
    UPROPERTY(EditAnywhere) float Duration = 0;
    UPROPERTY(EditAnywhere) FName Shape;
    UPROPERTY(EditAnywhere) float Weight = 0;
};

USTRUCT(BlueprintType)
struct FRainVoicedLine
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere) TObjectPtr<USoundWave> Wave;
    UPROPERTY(EditAnywhere) TArray<FRainViseme> Cues;
};

UCLASS()
class BEFORETHERAINSCENE_API ARainHeroine : public ASkeletalMeshActor
{
    GENERATED_BODY()
public:
    ARainHeroine();
    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void Tick(float DeltaSeconds) override;
    void SetLens(UCineCameraComponent* Lens);
    void Speak(int32 Line);
    void SetSpeechPaused(bool bPause);
    virtual bool HasPortraitRig() const;
    FVector EyeMidpoint() const;
    virtual FName EyeBone(int32 Side) const;
    virtual bool UsesVrmExpressions() const { return !PortraitPostProcess; }
    float SmileWeight() const { return Expression; }
    float BlinkWeight = 0;
    float VisemeWeights[5]{};
    UPROPERTY(EditDefaultsOnly, Category="Portrait") TSubclassOf<UAnimInstance> PortraitPostProcess;
    UPROPERTY(EditDefaultsOnly, Category="Portrait") TArray<FName> HiddenBones;
    virtual void BeginPlay() override;
    FVector ReferenceGaze(FName Eye) const;
    virtual FVector EvaluatedGaze(int32 Side) const;
    TWeakObjectPtr<UCineCameraComponent> PortraitLens;

    UPROPERTY(EditDefaultsOnly, Category="Portrait") TObjectPtr<USkeletalMesh> CharacterMesh;
    UPROPERTY(EditDefaultsOnly, Category="Portrait") TObjectPtr<UAnimSequence> Idle;
    UPROPERTY(EditDefaultsOnly, Category="Portrait") TSubclassOf<UAnimInstance> DialogueAnimation;
    UPROPERTY(EditDefaultsOnly, Category="Portrait") TArray<FRainVoicedLine> Lines;
private:
    UPROPERTY() TObjectPtr<UAudioComponent> Speech;
    int32 ActiveLine = INDEX_NONE;
    double LineStarted = 0;
    double SpeechPausedAt = -1;
    bool bResumeVoice = false;
    float SceneTime = 0;
    float Expression = 0;
};

UCLASS(Transient, Blueprintable)
class BEFORETHERAINSCENE_API URainHeroineAnimInstance : public UAnimInstance
{
    GENERATED_BODY()
protected:
    virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
    virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* Proxy) override;
};
