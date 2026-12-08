#pragma once
#include "CoreMinimal.h"

class AActor;
class UWorld;

namespace RainFriendLooks
{
    // Uses nine credited human models and 15 authored wardrobe/prop assignments.
    float HeadHeight(int32 Index);
    bool Dress(UWorld& World, AActor& Anchor, int32 Index, float FaceYaw);
}
