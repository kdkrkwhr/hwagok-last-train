#pragma once

#include "Blueprint/UserWidget.h"
#include "RainCombatHUD.generated.h"

class UBorder;
class UBlueprint;
class UProgressBar;
class UTextBlock;

UCLASS(Blueprintable)
class BEFORETHERAINSCENE_API URainCombatHUD : public UUserWidget
{
    GENERATED_BODY()
public:
#if WITH_EDITOR
    UFUNCTION(BlueprintCallable, Category="Rain|Authoring")
    static bool AuthorLayout(UBlueprint* Blueprint);
#endif
    void Refresh();

protected:
    virtual void NativeConstruct() override;
    virtual void NativeTick(const FGeometry& Geometry, float DeltaSeconds) override;

private:
    // WidgetTree owns these controls. Rebuild the view references in NativeConstruct.
    struct FMemberControls
    {
        UBorder* Plate = nullptr;
        UTextBlock* Name = nullptr;
        UTextBlock* Skill = nullptr;
        UTextBlock* State = nullptr;
        UProgressBar* Health = nullptr;
        UProgressBar* Cooldown = nullptr;
        int32 LastStyle = INDEX_NONE;
    };
    FMemberControls Members[4];
    UTextBlock* ActiveName = nullptr;
    UTextBlock* HealthValue = nullptr;
    UTextBlock* StaminaValue = nullptr;
    UTextBlock* Objective = nullptr;
    UTextBlock* PortalHint = nullptr;
    UProgressBar* Health = nullptr;
    UProgressBar* Stamina = nullptr;
    bool bRpgLayoutApplied = false;
    float RefreshIn = 0.f;
};
