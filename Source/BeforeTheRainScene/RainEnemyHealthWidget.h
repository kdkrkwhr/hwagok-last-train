#pragma once

#include "Blueprint/UserWidget.h"
#include "RainEnemyHealthWidget.generated.h"

class ARainStationEncounter;
class UProgressBar;
class UTextBlock;

UCLASS()
class BEFORETHERAINSCENE_API URainEnemyHealthWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    void SetEnemy(ARainStationEncounter* NewEnemy);

protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual void NativeTick(const FGeometry& Geometry, float DeltaSeconds) override;

private:
    void Refresh();
    TWeakObjectPtr<ARainStationEncounter> Enemy;
    UProgressBar* Health = nullptr;
    UTextBlock* Name = nullptr;
    float RefreshIn = 0.f;
};
