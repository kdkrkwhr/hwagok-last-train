#include "RainEncounterPickup.h"

#include "Components/PointLightComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "RainActionCharacter.h"
#include "RainParty.h"
#include "RainPlayController.h"
#include "UObject/ConstructorHelpers.h"

ARainEncounterPickup::ARainEncounterPickup()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickInterval = .035f;
    Trigger = CreateDefaultSubobject<USphereComponent>(TEXT("PickupRadius"));
    SetRootComponent(Trigger);
    Trigger->InitSphereRadius(45.f);
    Trigger->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Trigger->SetCollisionResponseToAllChannels(ECR_Ignore);
    Trigger->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
    Trigger->SetGenerateOverlapEvents(true);

    Display = CreateDefaultSubobject<USceneComponent>(TEXT("Display"));
    Display->SetupAttachment(Trigger);
    Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
    Detail = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Detail"));
    for (UStaticMeshComponent* Part : {Body.Get(), Detail.Get()})
    {
        Part->SetupAttachment(Display);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetGenerateOverlapEvents(false);
        Part->SetCastShadow(false);
    }
    Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
    Glow->SetupAttachment(Display);
    Glow->SetCastShadows(false);
    Glow->SetAttenuationRadius(105.f);
    Glow->SetIntensity(125.f);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeAsset(TEXT("/Engine/BasicShapes/Cube.Cube"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereAsset(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderAsset(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> AmberAsset(TEXT("/Game/Framework/Station/M_MarkerAmber.M_MarkerAmber"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> FrostAsset(TEXT("/Game/Framework/Station/M_FrostedTube.M_FrostedTube"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> MetalAsset(TEXT("/Game/Framework/Station/M_Rail.M_Rail"));
    Cube = CubeAsset.Object;
    Sphere = SphereAsset.Object;
    Cylinder = CylinderAsset.Object;
    Amber = AmberAsset.Object;
    Frost = FrostAsset.Object;
    Metal = MetalAsset.Object;
}

void ARainEncounterPickup::Initialize(FName InSource, int32 InIndex, const FRainDroppedReward& Reward)
{
    SourceId = InSource;
    RewardIndex = InIndex;
    Kind = Reward.Kind;
    Amount = Reward.Amount;
    const bool bVial = Kind == ERainRewardKind::HealingVial;
    Body->SetStaticMesh(bVial ? Sphere : Cube);
    Body->SetMaterial(0, bVial ? Frost : Amber);
    Body->SetRelativeScale3D(bVial ? FVector(.17, .17, .24) : FVector(.15, .15, .22));
    Body->SetRelativeRotation(bVial ? FRotator::ZeroRotator : FRotator(40., 0., 45.));
    Detail->SetStaticMesh(bVial ? Cylinder : Cube);
    Detail->SetMaterial(0, bVial ? Metal : Amber);
    Detail->SetRelativeScale3D(bVial ? FVector(.093, .093, .08) : FVector(.065, .065, .10));
    Detail->SetRelativeRotation(bVial ? FRotator::ZeroRotator : FRotator(28., 18., 42.));
    Detail->SetRelativeLocation(bVial ? FVector(0, 0, 12) : FVector(8, 5, -6));
    Glow->SetLightColor(bVial ? FLinearColor(.48f, .88f, 1.f) : FLinearColor(1.f, .34f, .08f));
}

void ARainEncounterPickup::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    Age += DeltaSeconds;
    Display->SetRelativeLocationAndRotation(FVector(0., 0., 4. * FMath::Sin(Age * 3.)),
        FRotator(0.f, Age * 67.f, 0.f));
    if (Age >= .45f)
    {
        const APlayerController* PC = GetWorld()->GetFirstPlayerController();
        TryCollect(PC ? Cast<ARainActionCharacter>(PC->GetPawn()) : nullptr);
    }
}

bool ARainEncounterPickup::TryCollect(ARainActionCharacter* Member)
{
    if (!Member || !Trigger->IsOverlappingActor(Member) || IsActorBeingDestroyed()) { return false; }
    ARainPlayController* PC = Cast<ARainPlayController>(Member->GetController());
    if (!PC || !PC->IsInDungeon() || PC->GetPlayMode() != EGamePlayMode::ActionCombat || !PC->Party)
    {
        return false;
    }
    FRainEncounterRecord* Record = GetWorld()->GetSubsystem<URainEncounterJournal>()->FindEnemy(SourceId);
    if (!Record || !Record->Rewards.IsValidIndex(RewardIndex) || Record->Rewards[RewardIndex].bCollected)
    {
        return false;
    }
    const int32 Slot = Member->GetPartySlot();
    if (PC->Party->GetHP(Slot) <= 0.f) { return false; }
    // Healing broadcasts vitals synchronously. Reserve the reward before that callback.
    Record->Rewards[RewardIndex].bCollected = true;
    if (Kind == ERainRewardKind::HealingVial && PC->Party->HealMember(Slot, Amount) <= 0.f)
    {
        Record->Rewards[RewardIndex].bCollected = false;
        return false;
    }
    if (Kind == ERainRewardKind::SoulStone) { PC->Party->AddSoulStones(Amount); }
    SetActorEnableCollision(false);
    UE_LOG(LogTemp, Display, TEXT("RAIN_REWARD_COLLECT source=%s kind=%d amount=%d slot=%d"),
        *SourceId.ToString(), int32(Kind), Amount, Slot);
    Destroy();
    return true;
}
