#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RainLastTrainPrologue.generated.h"

class ACineCameraActor;
class ARainPlayController;
class UStaticMesh;
class UStaticMeshComponent;
class UMaterialInterface;
class SWidget;

UCLASS()
class BEFORETHERAINSCENE_API ARainLastTrainPrologue : public AActor
{
    GENERATED_BODY()

public:
    ARainLastTrainPrologue();
    bool Play(ARainPlayController& Controller, AActor& Protagonist);
    void Skip();
    void Tick(float DeltaSeconds) override;
    void EndPlay(const EEndPlayReason::Type Reason) override;
    bool IsOpening() const { return !bHandedOff; }

private:
    UPROPERTY() TObjectPtr<ARainPlayController> PC;
    UPROPERTY() TObjectPtr<ACineCameraActor> Camera;
    UPROPERTY() TObjectPtr<USceneComponent> Train;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> LeftDoor;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> RightDoor;
    UPROPERTY() TObjectPtr<UStaticMesh> Cube;
    UPROPERTY() TObjectPtr<UMaterialInterface> BasicMaterial;
    UPROPERTY() TArray<TObjectPtr<AActor>> SceneryActors;
    TSharedPtr<SWidget> Overlay;
    float Time=0.f, Roll=0.f;
    int32 Frame=0, CastCount=0;
    bool bHandedOff=false, bSawDoors=false, bSawRewind=false;
#if WITH_EDITOR
    bool bQA=false, bRecord=false, bSkipQA=false;
    FVector HandoffLocation=FVector::ZeroVector;
    FString RecordDirectory;
    void RecordFrame();
    void VerifyFinish();
#endif
    UStaticMeshComponent* Box(USceneComponent* Parent, FVector Center, FVector Size, FColor Color);
    void Light(FVector Center, FColor Color, float Lumens, float Radius);
    void TextAt(FVector Center, float Yaw, const TCHAR* Value, float Size);
    bool BuildPlatform(AActor& Protagonist);
    void BuildOverlay();
    void RemoveOverlay();
    void HandOff();
};
