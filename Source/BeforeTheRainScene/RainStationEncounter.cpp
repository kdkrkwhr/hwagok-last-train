#include "RainStationEncounter.h"

#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInterface.h"
#include "RainActionCharacter.h"
#include "RainEncounterJournal.h"
#include "RainEncounterPickup.h"
#include "RainEnemyHealthWidget.h"
#include "RainParty.h"
#include "RainPlayController.h"

ARainStationEncounter::ARainStationEncounter()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickInterval = .035f;
    AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
    AIControllerClass = ARainEnemyAIController::StaticClass();
    bUseControllerRotationYaw = false;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Anchor")));
    Hurtbox = CreateDefaultSubobject<UCapsuleComponent>(TEXT("Hurtbox"));
    Hurtbox->SetupAttachment(RootComponent);
    Hurtbox->InitCapsuleSize(37.f, 52.f);
    Hurtbox->SetRelativeLocation(FVector(0., 0., 55.));
    Hurtbox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Hurtbox->SetCollisionObjectType(ECC_Pawn);
    Hurtbox->SetCollisionResponseToAllChannels(ECR_Ignore);
    Hurtbox->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
    Hurtbox->SetGenerateOverlapEvents(false);
    Hurtbox->SetCanEverAffectNavigation(false);
    Visual = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Visual"));
    Visual->SetupAttachment(RootComponent);
    Visual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Visual->SetGenerateOverlapEvents(false);
    HealthBar = CreateDefaultSubobject<UWidgetComponent>(TEXT("HealthBar"));
    HealthBar->SetupAttachment(RootComponent);
    HealthBar->SetWidgetSpace(EWidgetSpace::Screen);
    HealthBar->SetWidgetClass(URainEnemyHealthWidget::StaticClass());
    HealthBar->SetDrawSize(FVector2D(148., 32.));
    HealthBar->SetPivot(FVector2D(.5, 1.));
    HealthBar->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    HealthBar->SetVisibility(false);
    TellLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("AttackTell"));
    TellLight->SetupAttachment(RootComponent);
    TellLight->SetRelativeLocation(FVector(28., 0., 70.));
    TellLight->SetAttenuationRadius(235.f);
    TellLight->SetCastShadows(false);
    TellLight->SetIntensity(900.f);
    TellLight->SetLightColor(FLinearColor(1.f, .18f, .035f));
    TellLight->SetVisibility(false);
}

void ARainStationEncounter::ConfigureVisuals()
{
    if (Visual->GetSkeletalMeshAsset() != EnemyMesh) { Visual->SetSkeletalMesh(EnemyMesh); }
    if (EnemyMesh && BodyMaterial)
    {
        const int32 BodySlot = Visual->GetMaterialIndex(TEXT("M00_Body_skin00"));
        Visual->SetMaterial(BodySlot == INDEX_NONE ? 0 : BodySlot, BodyMaterial);
    }
    Visual->SetRelativeLocationAndRotation(FVector::ZeroVector, FRotator(0.f, MeshYaw, 0.f));
    Hurtbox->SetCapsuleSize(bRival ? 34.f : 37.f, bRival ? 82.f : 52.f);
    Hurtbox->SetRelativeLocation(FVector(0., 0., bRival ? 84. : 55.));
    HealthBar->SetRelativeLocation(FVector(0., 0., bRival ? 209. : 125.));
}

void ARainStationEncounter::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    ConfigureVisuals();
}

void ARainStationEncounter::BeginPlay()
{
    Super::BeginPlay();
    ConfigureVisuals();
    if (EncounterId.IsNone()) { EncounterId = GetFName(); }
    auto* Journal = GetWorld()->GetSubsystem<URainEncounterJournal>();
    FRainEncounterRecord& Record = Journal->RegisterEnemy(EncounterId, *this);
    HomeLocation = Record.Home.GetLocation();
    SetActorTransform(Record.Home);
    RemainingHP = Record.HP;
    bAware = false;
    bUnlocked = !bRival || Journal->GuardsCleared();
    CurrentClip = nullptr;
    SetActorHiddenInGame(false);
    SetActorEnableCollision(true);
    SetActorTickEnabled(true);
    SetEnemyState(ERainEnemyState::Dormant);
    if (RemainingHP <= 0.f)
    {
        SetEnemyState(ERainEnemyState::Dead);
        FinishDefeat();
        return;
    }
    Hurtbox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    PlaySequence(IdleClip, true);
    if (!GetController() && HasAuthority()) { SpawnDefaultController(); }
}

void ARainStationEncounter::SetEnemyState(ERainEnemyState NewState)
{
    State = NewState;
    StateStarted = GetWorld()->GetTimeSeconds();
    TellLight->SetVisibility(State == ERainEnemyState::Telegraph);
    if (State != ERainEnemyState::HitReact)
    {
        Visual->SetRelativeLocation(FVector::ZeroVector);
    }
}

void ARainStationEncounter::PlaySequence(UAnimSequence* Clip, bool bLoop, bool bRestart)
{
    if (Clip && (CurrentClip != Clip || bCurrentLoop != bLoop || bRestart))
    {
        Visual->PlayAnimation(Clip, bLoop);
        Visual->SetPlayRate(1.f);
        CurrentClip = Clip;
        bCurrentLoop = bLoop;
    }
}

void ARainStationEncounter::RefreshHealthBar(ARainActionCharacter* Player)
{
    const bool bShow = Player && bUnlocked && !IsDefeated() &&
        FVector::DistSquared2D(Player->GetActorLocation(), GetActorLocation()) < FMath::Square(1150.);
    if (HealthBar->IsVisible() != bShow) { HealthBar->SetVisibility(bShow); }
    if (bShow)
    {
        HealthBar->InitWidget();
        auto* Widget = Cast<URainEnemyHealthWidget>(HealthBar->GetUserWidgetObject());
        if (Widget && BoundWidget.Get() != Widget)
        {
            Widget->SetEnemy(this);
            BoundWidget = Widget;
        }
    }
}

void ARainStationEncounter::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    const double Elapsed = GetWorld()->GetTimeSeconds() - StateStarted;
    if (IsDefeated())
    {
        if (Elapsed >= StateDuration) { FinishDefeat(); }
        return;
    }
    if (State == ERainEnemyState::HitReact)
    {
        const float Alpha = FMath::Clamp(float(Elapsed / StateDuration), 0.f, 1.f);
        Visual->SetRelativeLocation(HitOffset * FMath::Sin(Alpha * PI));
    }
    const ARainPlayController* PC = Cast<ARainPlayController>(GetWorld()->GetFirstPlayerController());
    RefreshHealthBar(PC && PC->IsInDungeon() && PC->GetPlayMode() == EGamePlayMode::ActionCombat ?
        Cast<ARainActionCharacter>(PC->GetPawn()) : nullptr);
}

void ARainStationEncounter::StrikeFrom(ARainActionCharacter* Attacker)
{
    if (Attacker) { Attacker->RequestAttack(); }
}

float ARainStationEncounter::ApplyPlayerHit(ARainActionCharacter* Attacker, float Strength, const FVector& Point, int32 ComboStep)
{
    const auto* PC = Attacker ? Cast<ARainPlayController>(Attacker->GetController()) : nullptr;
    if (!PC || !PC->IsInDungeon() || PC->GetPlayMode() != EGamePlayMode::ActionCombat ||
        !bUnlocked || IsDefeated() || Strength <= 0.f || !FMath::IsFinite(Strength))
    {
        return 0.f;
    }
    const float Lost = FMath::Min(RemainingHP, FMath::Max(1.f, Strength - Defense));
    RemainingHP -= Lost;
    auto& Record = GetWorld()->GetSubsystem<URainEncounterJournal>()->RegisterEnemy(EncounterId, *this);
    Record.HP = RemainingHP;
    UE_LOG(LogTemp, Display, TEXT("RAIN_STATION_HIT %s hp=%.1f lost=%.1f defeated=%d step=%d"),
        *EncounterId.ToString(), RemainingHP, Lost, RemainingHP <= 0.f, ComboStep);
    if (RemainingHP <= 0.f)
    {
        SetEnemyState(ERainEnemyState::Dead);
        Hurtbox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        HealthBar->SetVisibility(false);
        RollRewards(Record);
        PlaySequence(DefeatClip, false, true);
        StateDuration = DefeatClip ? FMath::Max(.12f, DefeatClip->GetPlayLength()) : .55f;
        if (DefeatClip && bReverseDefeatClip)
        {
            Visual->SetPosition(DefeatClip->GetPlayLength(), false);
            Visual->SetPlayRate(-1.f);
        }
    }
    else
    {
        bAware = true;
        LastSightTime = GetWorld()->GetTimeSeconds();
        // Shinbi commits to her charged lunge. A finisher or skill can break the guard.
        if (!IsHeavyAttack() || ComboStep == 3 || ComboStep == 0)
        {
            SetEnemyState(ERainEnemyState::HitReact);
            StateDuration = ComboStep == 3 || ComboStep == 0 ? .38 : .21;
            NextAttackTime = FMath::Max(NextAttackTime, StateStarted + StateDuration + .10);
            const FVector Recoil = (GetActorLocation() - Attacker->GetActorLocation()).GetSafeNormal2D();
            HitOffset = GetActorTransform().InverseTransformVectorNoScale(Recoil) * 13.;
            HitOffset.Z = Point.Z >= Hurtbox->GetComponentLocation().Z ? -4. : 3.;
            // Single-node playback requires a complete pose. Retain the existing visible
            // recoil for additive-only hit clips instead of feeding an unsupported pose to a packaged build.
            if (HitClip && !HitClip->IsValidAdditive()) PlaySequence(HitClip,false,true);
            else if (IdleClip && !IdleClip->IsValidAdditive()) PlaySequence(IdleClip,true);
        }
    }
    return Lost;
}

void ARainStationEncounter::RollRewards(FRainEncounterRecord& Record)
{
    auto Roll = [&](ERainRewardKind Kind, float Chance, int32 Amount, float Side)
    {
        if (Amount <= 0 || Chance <= 0.f || (Chance < 1.f && FMath::FRand() >= Chance)) { return; }
        FRainDroppedReward& Reward = Record.Rewards.AddDefaulted_GetRef();
        Reward.Kind = Kind;
        Reward.Amount = Amount;
        // Keep both pieces reachable on the same ground as the defeated enemy.
        Reward.Position = GetActorLocation() + GetActorRightVector() * Side + FVector(0., 0., 35.);
    };
    Roll(ERainRewardKind::HealingVial, HealDropChance, HealAmount, -18.f);
    Roll(ERainRewardKind::SoulStone, SoulDropChance, SoulAmount, 18.f);
}

void ARainStationEncounter::RestorePickups(FRainEncounterRecord& Record)
{
    for (int32 Index = 0; Index < Record.Rewards.Num(); ++Index)
    {
        FRainDroppedReward& Reward = Record.Rewards[Index];
        auto* Existing = Reward.Pickup.Get();
        if (Reward.bCollected || (Existing && !Existing->IsActorBeingDestroyed() && Existing->GetLevel() == GetLevel()))
        {
            continue;
        }
        FActorSpawnParameters Params;
        Params.OverrideLevel = GetLevel();
        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        auto* Pickup = GetWorld()->SpawnActor<ARainEncounterPickup>(ARainEncounterPickup::StaticClass(),
            Reward.Position, FRotator::ZeroRotator, Params);
        if (Pickup)
        {
            Pickup->Initialize(EncounterId, Index, Reward);
            Reward.Pickup = Pickup;
            UE_LOG(LogTemp, Display, TEXT("RAIN_REWARD_SPAWN source=%s kind=%d amount=%d"),
                *EncounterId.ToString(), int32(Reward.Kind), Reward.Amount);
        }
    }
}

void ARainStationEncounter::FinishDefeat()
{
    auto* Record = GetWorld()->GetSubsystem<URainEncounterJournal>()->FindEnemy(EncounterId);
    if (Record) { RestorePickups(*Record); }
    SetActorHiddenInGame(true);
    SetActorEnableCollision(false);
    SetActorTickEnabled(false);
}

FText ARainStationEncounter::ObjectiveText(UWorld* World)
{
    const ARainPlayController* PC = World ? Cast<ARainPlayController>(World->GetFirstPlayerController()) : nullptr;
    if (PC && PC->IsInDungeon())
    {
        for (TActorIterator<ARainStationEncounter> It(World); It; ++It)
        {
            if (It->IsAttackPending())
            {
                return FText::Format(It->IsHeavyAttack() ?
                    NSLOCTEXT("RainStation", "HeavyWarning", "{0} 돌진 준비 · 옆으로 회피") :
                    NSLOCTEXT("RainStation", "Warning", "{0} 공격 준비 중 · Shift 회피"), It->NameText);
            }
        }
    }
    int32 Total = 0;
    int32 Cleared = 0;
    const FRainEncounterRecord* Rival = nullptr;
    const URainEncounterJournal* Journal = World ? World->GetSubsystem<URainEncounterJournal>() : nullptr;
    if (Journal)
    {
        for (const auto& Pair : Journal->GetEnemies())
        {
            const FRainEncounterRecord& Record = Pair.Value;
            if (Record.bRival) { Rival = &Record; }
            else
            {
                ++Total;
                if (Record.HP <= 0.f) { ++Cleared; }
            }
        }
    }
    if (Cleared < Total)
    {
        return FText::Format(NSLOCTEXT("RainStation", "Guards", "폐역의 그림자를 정리하세요  {0} / {1}"), Cleared, Total);
    }
    if (Rival && Rival->HP > 0.f)
    {
        return FText::Format(NSLOCTEXT("RainStation", "Rival", "{0}와 대결하세요  HP {1} / {2}"),
            Rival->Name, FMath::CeilToInt(Rival->HP), FMath::CeilToInt(Rival->MaxHP));
    }
    if (Total || Rival) { return NSLOCTEXT("RainStation", "Clear", "폐역 조사 완료 · 카페로 귀환"); }
    return NSLOCTEXT("RainStation", "Explore", "폐역 승강장을 조사하세요");
}
