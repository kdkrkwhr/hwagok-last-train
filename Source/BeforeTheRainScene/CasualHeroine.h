#pragma once

#include "RainHeroine.h"
#include "CasualHeroine.generated.h"

USTRUCT(BlueprintType)
struct FRainClothingPart
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere) TObjectPtr<USkeletalMesh> Mesh;
    UPROPERTY(EditAnywhere) TObjectPtr<UMaterialInterface> FirstMaterial;
    UPROPERTY(EditAnywhere) TObjectPtr<UMaterialInterface> SecondMaterial;
};

UCLASS()
class BEFORETHERAINSCENE_API ACasualHeroine : public ARainHeroine
{
    GENERATED_BODY()
public:
    ACasualHeroine();
    void OnConstruction(const FTransform& Transform) override;
    void BeginPlay() override;
    void Tick(float DeltaSeconds) override;
    bool HasPortraitRig() const override;
    FName EyeBone(int32 Side) const override;
    FVector EvaluatedGaze(int32 Side) const override;
    bool UsesVrmExpressions() const override { return false; }
    UPROPERTY(EditDefaultsOnly, Category="Portrait") TArray<FRainClothingPart> Outfit;
    UPROPERTY(EditDefaultsOnly, Category="Portrait") TArray<float> EyeTravelDegrees;
    UPROPERTY(EditDefaultsOnly, Category="Portrait") TObjectPtr<UMaterialInterface> IrisMaterial;
    UPROPERTY(EditDefaultsOnly, Category="Portrait") TMap<FName,float> FaceAccents;
    UPROPERTY(EditDefaultsOnly, Category="Portrait") FText LookName;
    UPROPERTY(EditDefaultsOnly, Category="Portrait|Scene") TObjectPtr<UMaterialInterface> RoomMaterial;
    // Stored in key, fill, rim order, matching the three tagged studio fixtures.
    UPROPERTY(EditDefaultsOnly, Category="Portrait|Scene") FVector LightKelvin=FVector(5450,5600,4850);
    UPROPERTY(EditDefaultsOnly, Category="Portrait|Scene") FVector LightCandela=FVector(1080,840,185);
    UPROPERTY(EditDefaultsOnly, Category="Portrait|Performance") float TorsoYaw=5.f;
    UPROPERTY(EditDefaultsOnly, Category="Portrait|Performance") float HeadTilt=0.f;
    UPROPERTY(EditDefaultsOnly, Category="Portrait|Performance") float BreathSeconds=4.6f;
    UPROPERTY(EditInstanceOnly, Category="Portrait") TArray<TSubclassOf<ACasualHeroine>> PreviewAlternates;
    void SetPreviewIndex(int32 Index);
    void PreparePreview() const;
    FText CurrentLookName() const;
    const ACasualHeroine* LookDefaults() const;
    const ACasualHeroine* StagingDefaults() const;
#if WITH_EDITOR
    UFUNCTION(BlueprintCallable, Category="Portrait|Editor")
    static bool FitEyeSockets(USkeletalMesh* Mesh, int32 EyeMaterial);
    UFUNCTION(BlueprintCallable, Category="Portrait|Editor")
    static TArray<float> MeasureEyeTravel(USkeletalMesh* Mesh, int32 EyeMaterial);
    UFUNCTION(BlueprintCallable, Category="Portrait|Editor")
    static bool ShapeHairCut(USkeletalMesh* Source, USkeletalMesh* Target, bool bLong);
    UFUNCTION(BlueprintCallable, Category="Portrait|Editor")
    static bool AddPortraitMorphs(USkeletalMesh* Target);
    UFUNCTION(BlueprintCallable, Category="Portrait|Editor")
    static bool SculptFaceIdentity(USkeletalMesh* Source, USkeletalMesh* Target, int32 Style);
    UFUNCTION(BlueprintCallable, Category="Portrait|Editor")
    static bool PaintFaceAtlas(UTexture2D* Source, UTexture2D* Target, int32 Style, bool bPigment);
#endif
private:
    void Dress();
    void ApplySceneMood() const;
    UPROPERTY(Transient) TSubclassOf<ACasualHeroine> PreviewClass;
    UPROPERTY(VisibleAnywhere, Category="Portrait") TArray<TObjectPtr<USkeletalMeshComponent>> OutfitComponents;
};
