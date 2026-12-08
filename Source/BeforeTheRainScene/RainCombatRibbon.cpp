#include "RainCombatRibbon.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

URainCombatRibbon::URainCombatRibbon()
{
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    SetStaticMesh(Sphere.Object);
    SetCollisionEnabled(ECollisionEnabled::NoCollision);
    SetCanEverAffectNavigation(false);
    SetGenerateOverlapEvents(false);
    SetCastShadow(false);
    bAffectDistanceFieldLighting = false;
    SetVisibility(false);
}

void URainCombatRibbon::InitializeMaterial(UMaterialInterface* Base)
{
    if (!ensureMsgf(Base, TEXT("Combat ribbon requires an emissive combat material."))) return;
    // The editor can defer unused shader permutations until the first visible instance.
    // Resolve this one material during party setup, before the first cast can present a frame.
    Base->CheckMaterialUsage(MATUSAGE_InstancedStaticMeshes);
    Base->EnsureIsComplete();
    Ink = CreateDynamicMaterialInstance(0, Base);
    PrecachePSOs();
}

void URainCombatRibbon::SetTint(FLinearColor Color)
{
    if (Ink) Ink->SetVectorParameterValue(TEXT("Tint"), Color);
}

void URainCombatRibbon::BeginStroke()
{
    Used = 0;
}

void URainCombatRibbon::Segment(const FVector& Start, const FVector& End, float Width, float Height)
{
    const FVector Delta = End - Start;
    const double Length = Delta.Size();
    if (Length < .1 || Width < .1f || Height < .1f) return;
    const FTransform WorldTransform(Delta.Rotation(), (Start + End)*.5,
        FVector(Length + Width*.55f, Width, Height)*.01);
    if (Used < GetInstanceCount()) UpdateInstanceTransform(Used, WorldTransform, true, false, true);
    else AddInstance(WorldTransform, true);
    ++Used;
}

void URainCombatRibbon::EndStroke()
{
    const FTransform Folded(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector);
    for (int32 Index = Used; Index < VisibleCount; ++Index)
        UpdateInstanceTransform(Index, Folded, false, false, true);
    VisibleCount = Used;
    SetVisibility(Used > 0);
    MarkRenderInstancesDirty();
}

void URainCombatRibbon::Hide()
{
    SetVisibility(false);
}
