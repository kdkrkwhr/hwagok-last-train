#include "RainActionCharacter.h"
#include "RainCombatRibbon.h"
#include "RainImpactFeedback.h"
#include "RainParty.h"
#include "RainPlayController.h"
#include "RainStationEncounter.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace
{
constexpr float BoltSpeed = 1150.f;

FCollisionResponseParams WallResponses()
{
    FCollisionResponseParams Walls;
    Walls.CollisionResponse.SetResponse(ECC_Pawn, ECR_Ignore);
    return Walls;
}

FLinearColor StrokeColor(ERainCombatPose Pose)
{
    switch (Pose)
    {
        case ERainCombatPose::ArcSlash:     return {5.f, 1.9f, .36f};
        case ERainCombatPose::DashStrike:   return {.30f, 2.5f, 5.f};
        case ERainCombatPose::GroundImpact: return {5.f, .58f, .28f};
        case ERainCombatPose::Projectile:   return {2.1f, .72f, 5.f};
        default:                            return {.70f, 1.4f, 2.15f};
    }
}
}

bool ARainActionCharacter::CanFight() const
{
    const auto* PC = Cast<ARainPlayController>(Controller);
    return PC && PC->GetPawn() == this && PC->IsInDungeon() && Party &&
        Party->GetActiveSlot() == PartySlot && Party->GetHP(PartySlot) > 0.f;
}

float ARainActionCharacter::GetStrikePhase() const
{
    return MoveDuration > 0.f ? FMath::Clamp(MoveElapsed / MoveDuration, 0.f, 1.f) : 1.f;
}

bool ARainActionCharacter::IsComboInputOpen() const
{
    const float Phase = GetStrikePhase();
    return ComboStep > 0 && ComboStep < 3 && !bComboQueued && Phase >= Move.QueueStart && Phase <= Move.QueueEnd;
}

bool ARainActionCharacter::RequestAttack()
{
    if (!CanFight() || GetWorld()->GetTimeSeconds() - DodgeStarted < DodgeSeconds) return false;
    if (MoveDuration > 0.f)
    {
        if (!IsComboInputOpen()) return false;
        bComboQueued = true;
        return true;
    }
    if (CombatMoves.Num() < 3 || !Party->TryBeginBasicAttack(PartySlot)) return false;
    BeginMove(CombatMoves[0], 1);
    return true;
}

bool ARainActionCharacter::RequestSkill()
{
    if (!CanFight() || MoveDuration > 0.f || GetWorld()->GetTimeSeconds() - DodgeStarted < DodgeSeconds) return false;
    const auto Type = Party->GetStats(PartySlot)->SkillType;
    const auto* Skill = CombatMoves.FindByPredicate([Type](const FRainCombatMove& Entry) { return Entry.Pose == Type; });
    if (!Skill || !Party->TryBeginSkill(PartySlot)) return false;
    BeginMove(*Skill, 0);
    return true;
}

void ARainActionCharacter::BeginMove(const FRainCombatMove& NewMove, int32 Step)
{
    const auto* Stats = Party->GetStats(PartySlot);
    Move = NewMove;
    MoveDuration = FMath::Max(.06f, Stats->AttackInterval * Move.DurationScale);
    MovePower = Stats->Attack * Move.DamageScale;
    MoveReach = FMath::Max(1.f, Stats->MeleeReach * Move.ReachScale);
    ComboStep = Step;
    MoveElapsed = 0.f;
    bComboQueued = false;
    bReleased = false;
    HitThisMove.Reset();
    MoveDirection = FRotator(0.f, Controller->GetControlRotation().Yaw, 0.f).Vector();
    bPreviousOrientToMovement = GetCharacterMovement()->bOrientRotationToMovement;
    GetCharacterMovement()->bOrientRotationToMovement = false;
    SetActorRotation(MoveDirection.Rotation());
    StrikeRibbon->SetTint(StrokeColor(Move.Pose));
    OnStrike();
    UE_LOG(LogTemp, Verbose, TEXT("RAIN_COMBAT_MOVE slot=%d step=%d pose=%s power=%.1f"), PartySlot+1, Step,
        *UEnum::GetValueAsString(Move.Pose), MovePower);
}

void ARainActionCharacter::FinishMove()
{
    if (MoveDuration > 0.f)
        GetCharacterMovement()->bOrientRotationToMovement = bPreviousOrientToMovement;
    MoveDuration = 0.f;
    MoveElapsed = 0.f;
    ComboStep = 0;
    bComboQueued = false;
    bReleased = false;
    HitThisMove.Reset();
    StrikeRibbon->Hide();
}

void ARainActionCharacter::CancelCombat()
{
    FinishMove();
    ProjectileRemaining = 0.f;
    ProjectileRibbon->Hide();
}

void ARainActionCharacter::VitalsChanged(int32 Slot, float HP, float Stamina)
{
    if (Slot == PartySlot && HP <= 0.f) CancelCombat();
}

void ARainActionCharacter::AdvanceCombat(float Seconds)
{
    if (MoveDuration <= 0.f && !HasActiveProjectile()) return;
    if (!CanFight()) { CancelCombat(); return; }
    if (HasActiveProjectile()) AdvanceProjectile(Seconds);
    while (Seconds > 0.f && MoveDuration > 0.f)
    {
        const float Before = GetStrikePhase();
        const float Consumed = FMath::Min(Seconds, MoveDuration - MoveElapsed);
        Seconds -= Consumed;
        MoveElapsed += Consumed;
        const float After = GetStrikePhase();
        if (After >= Move.ActiveStart && Before < Move.ActiveEnd)
        {
            const float Window = FMath::Max(.001f, Move.ActiveEnd - Move.ActiveStart);
            TraceMove(FMath::Clamp((Before - Move.ActiveStart)/Window, 0.f, 1.f),
                FMath::Clamp((After - Move.ActiveStart)/Window, 0.f, 1.f));
        }
        if (MoveDuration <= 0.f) return;
        DrawMove(After);
        if (MoveElapsed < MoveDuration - SMALL_NUMBER) break;
        const int32 NextStep = bComboQueued ? ComboStep+1 : 0;
        FinishMove();
        if (NextStep >= 2 && NextStep <= 3 && CanFight())
            BeginMove(CombatMoves[NextStep-1], NextStep);
    }
}

void ARainActionCharacter::TraceMove(float From, float To)
{
    const FVector Previous = GetActorLocation() - FVector(0, 0, 10);
    if (Move.Advance > 0.f)
        AddActorWorldOffset(MoveDirection * (Move.Advance * (To - From)), true);
    const FVector Center = GetActorLocation() - FVector(0, 0, 10);
    if (Move.Pose == ERainCombatPose::DashStrike)
    {
        SweepTargets(Previous, Center + MoveDirection * MoveReach, Move.Radius);
        return;
    }
    if (Move.Pose == ERainCombatPose::GroundImpact)
    {
        const float WaveRadius = FMath::Lerp(Move.Radius, MoveReach, FMath::Sqrt(To));
        SweepTargets(Center, Center + FVector(0, 0, 1), WaveRadius);
        return;
    }
    if (Move.Pose == ERainCombatPose::Projectile)
    {
        if (!bReleased)
        {
            bReleased = true;
            ProjectileDirection = MoveDirection;
            ProjectilePosition = Center;
            ProjectilePower = MovePower;
            ProjectileRadius = Move.Radius;
            ProjectileRemaining = MoveReach;
            ProjectileRibbon->SetTint(StrokeColor(Move.Pose));
            // Sweep from the chest to the casting hand so a nearby wall can intercept the release.
            AdvanceProjectile(34.f / BoltSpeed);
        }
        return;
    }
    // Sweep along the entire blade at angular subdivisions, including both ends of the frame.
    // Short targets next to the attacker and targets at the tip receive the same active window.
    const int32 Slices = FMath::Max(1, FMath::CeilToInt(FMath::Abs(Move.SweepDegrees) * (To-From) / 9.f));
    for (int32 Slice = 0; Slice <= Slices; ++Slice)
    {
        const float Alpha = float(Slice) / Slices;
        const float Angle = (FMath::Lerp(From, To, Alpha) - .5f) * Move.SweepDegrees;
        const FVector Origin = FMath::Lerp(Previous, Center, Alpha);
        SweepTargets(Origin, Origin + MoveDirection.RotateAngleAxis(Angle, FVector::UpVector)*MoveReach, Move.Radius);
    }
}

void ARainActionCharacter::SweepTargets(const FVector& Start, const FVector& End, float Radius)
{
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(RainCombatSwing), false, this);
    TArray<FHitResult> Hits;
    GetWorld()->SweepMultiByObjectType(Hits, Start, End, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn),
        FCollisionShape::MakeSphere(Radius), Query);
    for (const FHitResult& Hit : Hits)
    {
        auto* Enemy = Cast<ARainStationEncounter>(Hit.GetActor());
        if (!Enemy || HitThisMove.Contains(Enemy)) continue;
        if (ConfirmHit(Enemy, Hit, MovePower, ComboStep, Start)) HitThisMove.Add(Enemy);
    }
}

bool ARainActionCharacter::ConfirmHit(ARainStationEncounter* Enemy, const FHitResult& Hit, float Power, int32 Step, const FVector& Source)
{
    if (!CanFight() || !Hit.GetComponent() || !Enemy->IsUnlocked() || Enemy->IsDefeated()) return false;
    FCollisionQueryParams Sight(SCENE_QUERY_STAT(RainCombatCover), false, this);
    Sight.AddIgnoredActor(Enemy);
    const FVector Target = Hit.GetComponent()->Bounds.Origin;
    if (GetWorld()->LineTraceTestByChannel(Source, Target, ECC_Visibility, Sight, WallResponses())) return false;
    const FVector Contact = Hit.bStartPenetrating ? Target : Hit.ImpactPoint;
    const float Actual = Enemy->ApplyPlayerHit(this, Power, Contact, Step);
    if (Actual <= 0.f) return false;
    ++ConfirmedHits;
    if (Step == 0) ++ConfirmedSkillHits;
    OnConfirmedHit.Broadcast(Enemy, Step, Actual);
    const float Weight = Step == 0 ? 1.f : .32f + Step*.18f;
    URainImpactFeedback::Play(this, Enemy, Actual, Contact, Weight);
    return true;
}

void ARainActionCharacter::AdvanceProjectile(float Seconds)
{
    const float Travel = FMath::Min(BoltSpeed * Seconds, ProjectileRemaining);
    const FVector End = ProjectilePosition + ProjectileDirection * Travel;
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(RainCombatBolt), false, this);
    const FCollisionShape Shape = FCollisionShape::MakeSphere(ProjectileRadius);
    FHitResult Wall;
    const bool Blocked = GetWorld()->SweepSingleByChannel(Wall, ProjectilePosition, End, FQuat::Identity,
        ECC_Visibility, Shape, Query, WallResponses());
    const FVector Limit = Blocked ? Wall.Location : End;
    TArray<FHitResult> Hits;
    GetWorld()->SweepMultiByObjectType(Hits, ProjectilePosition, Limit, FQuat::Identity,
        FCollisionObjectQueryParams(ECC_Pawn), Shape, Query);
    Hits.Sort([](const FHitResult& A, const FHitResult& B) { return A.Time < B.Time; });
    for (const FHitResult& Hit : Hits)
    {
        auto* Enemy = Cast<ARainStationEncounter>(Hit.GetActor());
        if (Enemy && ConfirmHit(Enemy, Hit, ProjectilePower, 0, ProjectilePosition))
        {
            ProjectileRemaining = 0.f;
            ProjectileRibbon->Hide();
            return;
        }
    }
    ProjectilePosition = Limit;
    ProjectileRemaining = Blocked ? 0.f : ProjectileRemaining - Travel;
    if (!HasActiveProjectile()) { ProjectileRibbon->Hide(); return; }
    const FVector Side = FVector::CrossProduct(FVector::UpVector, ProjectileDirection);
    const FVector Tail = ProjectilePosition - ProjectileDirection * 82.f;
    ProjectileRibbon->BeginStroke();
    ProjectileRibbon->Segment(Tail, ProjectilePosition + ProjectileDirection*10.f, 8.f, 8.f);
    ProjectileRibbon->Segment(ProjectilePosition - ProjectileDirection*17.f, ProjectilePosition + ProjectileDirection*15.f, 19.f, 19.f);
    for (float Sign : {-1.f, 1.f})
        ProjectileRibbon->Segment(Tail + Side*Sign*13.f, ProjectilePosition - ProjectileDirection*7.f, 4.f, 4.f);
    ProjectileRibbon->EndStroke();
}

void ARainActionCharacter::DrawMove(float Phase)
{
    const float Travel = FMath::Clamp((Phase - Move.ActiveStart)/(Move.ActiveEnd - Move.ActiveStart), 0.f, 1.f);
    const float Fade = 1.f - FMath::SmoothStep(Move.ActiveEnd, 1.f, Phase);
    const FVector Center = GetActorLocation();
    const FVector Side = FVector::CrossProduct(FVector::UpVector, MoveDirection);
    StrikeRibbon->BeginStroke();
    if (Move.Pose == ERainCombatPose::GroundImpact)
    {
        const float Floor = -GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+5.f;
        const float Size = Phase < Move.ActiveStart ? 24.f + 16.f*Phase/Move.ActiveStart :
            FMath::Lerp(Move.Radius, MoveReach, FMath::Sqrt(Travel));
        for (int32 Ring = 0; Ring < 2; ++Ring)
        {
            const float Radius = Size * (Ring == 0 ? 1.f : .68f);
            const FVector Base = Center + FVector(0, 0, Floor + Ring*6.f);
            FVector Last = Base + MoveDirection * Radius;
            for (int32 Segment = 1; Segment <= 24; ++Segment)
            {
                const FVector Next = Base + MoveDirection.RotateAngleAxis(Segment*15.f, FVector::UpVector)*Radius;
                StrikeRibbon->Segment(Last, Next, (Ring == 0 ? 9.f : 4.f)*Fade, 3.4f*Fade);
                Last = Next;
            }
        }
    }
    else if (Move.Pose == ERainCombatPose::Projectile)
    {
        if (Phase < Move.ActiveStart)
        {
            const float Focus = Phase/Move.ActiveStart;
            const FVector Palm = Center + MoveDirection*(28.f + 20.f*Focus) + FVector(0,0,17);
            for (int32 Ray = 0; Ray < 4; ++Ray)
            {
                const FVector Wing = Side.RotateAngleAxis(Ray*90.f + Focus*75.f, MoveDirection);
                StrikeRibbon->Segment(Palm + Wing*(28.f - 16.f*Focus), Palm + Wing*3.f, 4.f, 4.f);
            }
        }
    }
    else if (Move.Pose == ERainCombatPose::DashStrike)
    {
        for (float Sign : {-1.f, 1.f})
        {
            const FVector Tip = Center + Side*Sign*23.f + MoveDirection*38.f + FVector(0, 0, 8);
            const float Length = Phase >= Move.ActiveStart ? 42.f + 150.f*FMath::Sin(Travel*PI) : 20.f*Phase/Move.ActiveStart;
            StrikeRibbon->Segment(Tip - MoveDirection*Length - FVector(0, 0, 6), Tip, 6.f*Fade, 4.f*Fade);
            StrikeRibbon->Segment(Tip - MoveDirection*(Length*.72f) + Side*Sign*8.f, Tip + Side*Sign*5.f, 2.5f*Fade, 2.5f*Fade);
        }
    }
    else if (Phase >= Move.ActiveStart)
    {
        const bool Heavy = Move.Pose == ERainCombatPose::ArcSlash;
        const float Width = Heavy ? 17.f : 8.f;
        const float Start = FMath::Max(0.f, Travel - (Heavy ? .68f : .55f)*Fade);
        auto PointAt = [&](float T, float Radius)
        {
            if (Move.Pose == ERainCombatPose::Overhead)
            {
                const float Angle = FMath::DegreesToRadians(92.f - 135.f*T);
                return Center + MoveDirection*(45.f + Radius*.56f*FMath::Cos(Angle)) +
                    FVector::UpVector*(14.f + Radius*.55f*FMath::Sin(Angle)) + Side*(12.f - 24.f*T);
            }
            const FVector Dir = MoveDirection.RotateAngleAxis((T-.5f)*Move.SweepDegrees, FVector::UpVector);
            return Center + Dir*Radius + FVector(0, 0, (Move.Pose == ERainCombatPose::Backhand ? 36.f*T-17.f : 20.f-30.f*T));
        };
        for (int32 Band = 0; Band < (Heavy ? 2 : 1); ++Band)
        {
            const float Radius = MoveReach*(Band == 0 ? .88f : .72f);
            FVector Last = PointAt(Start, Radius);
            for (int32 Segment = 1; Segment <= 14; ++Segment)
            {
                const float Fraction = Segment/14.f;
                const FVector Next = PointAt(FMath::Lerp(Start, Travel, Fraction), Radius);
                const float Taper = FMath::Sin(Fraction*.91f*PI)*Fade;
                StrikeRibbon->Segment(Last, Next, (Band == 0 ? Width : 4.f)*Taper, (Heavy ? 6.f : 3.f)*Taper);
                Last = Next;
            }
        }
    }
    StrikeRibbon->EndStroke();
}
