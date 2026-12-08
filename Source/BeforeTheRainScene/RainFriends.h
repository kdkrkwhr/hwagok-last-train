#pragma once
#include "CoreMinimal.h"

class AActor;
class ARainPlayController;
class SWidget;
class APawn;
class UWorld;

namespace RainFriends
{
    constexpr int32 Count = 15;
    void Spawn(UWorld& World, const AActor& CourtyardStart);
    AActor* Find(UWorld& World, int32 Index);
    int32 Nearby(const APawn& Player);
    FText Name(int32 Index);
    FText Line(int32 Index);
    FText Role(int32 Index);
    TSharedRef<SWidget> MakeNameOverlay(ARainPlayController* Controller);
}
