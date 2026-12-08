#include "RainStationEncounter.h"

#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/World.h"
#include "RainActionCharacter.h"
#include "RainEncounterJournal.h"
#include "RainParty.h"
#include "RainPlayController.h"

namespace
{
bool HasSight(const ARainStationEncounter& Enemy, const ARainActionCharacter& Player)
{
    FCollisionQueryParams Query(SCENE_QUERY_STAT(RainEnemySight), false, &Enemy);
    Query.AddIgnoredActor(&Player);
    return !Enemy.GetWorld()->LineTraceTestByChannel(Enemy.Hurtbox->GetComponentLocation(),
        Player.GetActorLocation(), ECC_Visibility, Query);
}
}

ARainEnemyAIController::ARainEnemyAIController()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickInterval = .04f;
}

void ARainEnemyAIController::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    ARainStationEncounter* Enemy = Cast<ARainStationEncounter>(GetPawn());
    if (!Enemy || !Enemy->HasActorBegunPlay() || Enemy->IsDefeated()) { return; }
    const auto* PC = Cast<ARainPlayController>(GetWorld()->GetFirstPlayerController());
    auto* Member = PC && PC->IsInDungeon() && PC->GetPlayMode() == EGamePlayMode::ActionCombat ?
        Cast<ARainActionCharacter>(PC->GetPawn()) : nullptr;
    const bool bHasTarget = Member && PC->Party && PC->Party->GetHP(Member->GetPartySlot()) > 0.f;
    Enemy->AdvanceAI(bHasTarget ? Member : nullptr, DeltaSeconds);
}

bool ARainStationEncounter::Travel(const FVector& Destination, float Speed, float DeltaSeconds, bool bAllowDetour)
{
    const FVector Here = GetActorLocation();
    const FVector ToGoal = (Destination - Here).GetSafeNormal2D();
    const double Step = FMath::Min<double>(Speed * DeltaSeconds, FVector::Dist2D(Here, Destination));
    if (Step < .1 || ToGoal.IsNearlyZero()) { return false; }
    const FVector Center = Hurtbox->GetComponentLocation();
    const FCollisionShape Body = FCollisionShape::MakeCapsule(Hurtbox->GetScaledCapsuleRadius(),
        Hurtbox->GetScaledCapsuleHalfHeight() - 1.f);
    FCollisionQueryParams Query(SCENE_QUERY_STAT(RainEnemyTravel), false, this);

    // Haewon's footway is flat. Sweep the whole body around equipment, benches and tunnel
    // brackets, and require a walkable floor under every step so patrols cannot cross the rail.
    const double ProbeDistance = bAllowDetour ? FMath::Max(Step, 50.) : Step;
    const float Angles[] = {0.f, 35.f, -35.f, 65.f, -65.f, 88.f, -88.f};
    for (int32 I = 0; I < (bAllowDetour ? UE_ARRAY_COUNT(Angles) : 1); ++I)
    {
        const FVector Direction = ToGoal.RotateAngleAxis(Angles[I] * DetourSign, FVector::UpVector);
        if (GetWorld()->SweepTestByChannel(Center, Center + Direction * ProbeDistance, FQuat::Identity,
            ECC_Pawn, Body, Query)) { continue; }
        FVector Next = Here + Direction * Step;
        FHitResult Floor;
        if (!GetWorld()->LineTraceSingleByChannel(Floor, Next + FVector(0., 0., 19.),
            Next - FVector(0., 0., 28.), ECC_Visibility, Query) || Floor.ImpactNormal.Z < .7)
        {
            continue;
        }
        Next.Z = Floor.ImpactPoint.Z + 2.;
        SetActorLocation(Next);
        SetActorRotation(FMath::RInterpTo(GetActorRotation(), Direction.Rotation(), DeltaSeconds, 12.f));
        if (Angles[I] < 0.f) { DetourSign *= -1.f; }
        return true;
    }
    return false;
}

void ARainStationEncounter::Patrol(float DeltaSeconds)
{
    if (State != ERainEnemyState::Patrol) { SetEnemyState(ERainEnemyState::Patrol); }
    if (GetWorld()->GetTimeSeconds() < PatrolWaitUntil || PatrolOffset.IsNearlyZero())
    {
        PlaySequence(IdleClip, true);
        return;
    }
    const FVector Goal = HomeLocation + PatrolOffset * PatrolSign;
    if (FVector::DistSquared2D(GetActorLocation(), Goal) < FMath::Square(10.) ||
        !Travel(Goal, RunSpeed * PatrolSpeedFraction, DeltaSeconds))
    {
        PatrolSign *= -1.f;
        PatrolWaitUntil = GetWorld()->GetTimeSeconds() + .8;
        PlaySequence(IdleClip, true);
        return;
    }
    PlaySequence(MoveClip, true);
    Visual->SetPlayRate(.65f);
}

void ARainStationEncounter::Telegraph(ARainActionCharacter& Player)
{
    const bool bEnraged = bRival && RemainingHP <= MaxHP * .5f;
    const int32 Cadence = FMath::Max(1, HeavyAttackEvery - int32(bEnraged));
    bHeavyAttack = bRival && (++AttackCount % Cadence == 0);
    AttackHeading = (Player.GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
    if (AttackHeading.IsNearlyZero()) { AttackHeading = GetActorForwardVector(); }
    SetActorRotation(AttackHeading.Rotation());
    SetEnemyState(ERainEnemyState::Telegraph);
    StateDuration = FMath::Max(.05f, bHeavyAttack ? HeavyWindupSeconds : WindupSeconds);
    TellLight->SetIntensity(bHeavyAttack ? 2400.f : 900.f);
    PlaySequence(bHeavyAttack && HeavyStrikeClip ? HeavyStrikeClip : StrikeClip, false, true);
    if (CurrentClip)
    {
        Visual->SetPosition(FMath::Min(.13f, CurrentClip->GetPlayLength() * .20f), false);
        Visual->SetPlayRate(0.f);
    }
    bStrikeResolved = false;
}

void ARainStationEncounter::ResolveAttack(ARainActionCharacter& Player)
{
    const FVector ToTarget = Player.GetActorLocation() - GetActorLocation();
    const float Reach = StrikeRange + (bHeavyAttack ? 38.f : 0.f);
    UPartyManagerComponent* Party = Player.GetPartyManager();
    const auto* Stats = Party ? Party->GetStats(Player.GetPartySlot()) : nullptr;
    if (!Stats || ToTarget.SizeSquared2D() > FMath::Square(Reach) ||
        FMath::Abs(ToTarget.Z) > Reach || !HasSight(*this, Player) ||
        (!ToTarget.IsNearlyZero(1.f) && FVector::DotProduct(AttackHeading, ToTarget.GetSafeNormal2D()) < (bHeavyAttack ? .05f : .25f)))
    {
        return;
    }
    const float Power = Damage * (bHeavyAttack ? HeavyDamageMultiplier : 1.f);
    Player.TakeDamage(FMath::Max(1.f, Power - .5f * Stats->Defense), FDamageEvent(), GetController(), this);
}

void ARainStationEncounter::AdvanceAI(ARainActionCharacter* Player, float DeltaSeconds)
{
    if (!bUnlocked && bRival) { bUnlocked = GetWorld()->GetSubsystem<URainEncounterJournal>()->GuardsCleared(); }
    if (!Player || !bUnlocked)
    {
        if (State != ERainEnemyState::Dormant)
        {
            bAware = false;
            SetEnemyState(ERainEnemyState::Dormant);
            PlaySequence(IdleClip, true, true);
        }
        return;
    }
    const double Now = GetWorld()->GetTimeSeconds();
    const double Elapsed = Now - StateStarted;
    if (State == ERainEnemyState::HitReact && Elapsed < StateDuration) { return; }
    if (State == ERainEnemyState::Telegraph)
    {
        if (Elapsed >= StateDuration)
        {
            SetEnemyState(ERainEnemyState::Attack);
            Visual->SetPlayRate(1.f);
        }
        return;
    }
    if (State == ERainEnemyState::Attack)
    {
        const double Contact = bHeavyAttack ? .21 : .10;
        if (bHeavyAttack && !bStrikeResolved && HeavyLungeDistance > 0.f)
        {
            const float Slice = float(FMath::Min(Elapsed, Contact) - FMath::Max(0., Elapsed - DeltaSeconds));
            if (Slice > 0.f)
            {
                Travel(GetActorLocation() + AttackHeading * HeavyLungeDistance,
                    HeavyLungeDistance / float(Contact), Slice, false);
            }
        }
        if (!bStrikeResolved && Elapsed >= Contact)
        {
            bStrikeResolved = true;
            ResolveAttack(*Player);
        }
        if (Elapsed < Contact + (bHeavyAttack ? .40 : .23)) { return; }
        SetEnemyState(ERainEnemyState::Chase);
        NextAttackTime = Now + AttackCooldown * (bRival && RemainingHP <= MaxHP * .5f ? .68f : 1.f);
    }

    const FVector Position = Player->GetActorLocation();
    const double Distance = FVector::Dist2D(Position, GetActorLocation());
    const bool bWithinLeash = FVector::DistSquared2D(Position, HomeLocation) < FMath::Square(AggroRadius * 1.65f);
    const bool bSeen = bWithinLeash && Distance <= AggroRadius * (bAware ? 1.32f : 1.f) &&
        FMath::Abs(Position.Z - Hurtbox->GetComponentLocation().Z) < 170. && HasSight(*this, *Player);
    if (bSeen)
    {
        bAware = true;
        LastSightTime = Now;
    }
    if (!bWithinLeash || Now - LastSightTime > 1.45) { bAware = false; }
    if (!bAware)
    {
        Patrol(DeltaSeconds);
        return;
    }

    if (State != ERainEnemyState::Chase) { SetEnemyState(ERainEnemyState::Chase); }
    if (Distance > AttackRadius || !bSeen)
    {
        const bool bMoved = Travel(Position, RunSpeed, DeltaSeconds);
        PlaySequence(bMoved ? MoveClip : IdleClip, true);
        Visual->SetPlayRate(1.f);
    }
    else if (Now >= NextAttackTime)
    {
        Telegraph(*Player);
    }
    else
    {
        const FVector TargetDirection = (Position - GetActorLocation()).GetSafeNormal2D();
        SetActorRotation(FMath::RInterpTo(GetActorRotation(), TargetDirection.Rotation(), DeltaSeconds, 8.f));
        PlaySequence(IdleClip, true);
    }
}
