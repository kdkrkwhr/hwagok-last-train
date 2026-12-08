#pragma once

#include "GameFramework/GameModeBase.h"
#include "SeatedPerformanceComponent.h"
#include "RainDialogueGameMode.generated.h"

class SWidget;
class SButton;
class SRainCastBrowser;
class ARainCastGallery;
class ARainHeroine;
class UDataTable;
class UUserWidget;
struct FCharacterStatRow;
enum class EGamePlayMode : uint8;

UCLASS()
class BEFORETHERAINSCENE_API ARainDialogueGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    ARainDialogueGameMode();
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Rain|Party")
    TObjectPtr<UDataTable> PartyStats;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Rain|Party")
    TArray<FName> PartyOrder;
    UPROPERTY(EditDefaultsOnly, Category="Rain|Hub")
    FName DialogueLensTag=TEXT("DialogueLens");
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Rain|Interface")
    TSubclassOf<UUserWidget> CombatHUDClass;
    bool SetPartyPortrait(int32 Slot, const FCharacterStatRow* Member);
    void SetInterfaceMode(EGamePlayMode Mode);
    bool IsDialogueVisible() const;
    void SetTravelCover(bool bVisible);
    UFUNCTION(BlueprintPure, Category="Rain|Interface")
    bool IsCombatHUDVisible() const;
#if !UE_BUILD_SHIPPING
    void RunWorkshopQA();
    bool TestReturnTicketButton();
#endif

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
    void ConnectScene();
    void Choose(ERainChoice Choice);
    void ReturnToChoices();
    void BuildDialogue();
    void OpenCastGallery();
    void CloseCastGallery();
    bool VisitSelectedCast();
    void RemoveCourtyardGuest();
#if WITH_EDITOR
    void RunCastGalleryQA();
#endif

    UFUNCTION()
    void ShowResponse(ERainChoice Choice);

    UPROPERTY()
    TObjectPtr<USeatedPerformanceComponent> Performance;
    UPROPERTY()
    TObjectPtr<ARainHeroine> Heroine;
    UPROPERTY(Transient)
    TObjectPtr<ARainCastGallery> CastGallery;
    UPROPERTY(Transient)
    TObjectPtr<AActor> CourtyardGuest;
    TWeakObjectPtr<AActor> GalleryReturnCamera;
    TSharedPtr<SButton> GalleryButton;
    TSharedPtr<SButton> WorkshopButton;
    TSharedPtr<SButton> ReturnTicketButton;
    TSharedPtr<SRainCastBrowser> CastBrowser;

    TSharedPtr<SWidget> Dialogue;
    UPROPERTY(Transient)
    TObjectPtr<UUserWidget> CombatHUD;
    TSharedPtr<SWidget> TravelHint;
    TSharedPtr<SWidget> TravelCover;
    TSharedPtr<SWidget> Menu;
    FTimerHandle BlinkPreviewTimer;
    FText Line;
    bool bAwaitingResponse = false;
    bool bResponseShown = false;
    int32 ResponsesShown = 0;
};
