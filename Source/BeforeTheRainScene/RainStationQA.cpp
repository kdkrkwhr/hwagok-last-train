#include "RainPlayController.h"

#if !UE_BUILD_SHIPPING
#include "RainActionCharacter.h"
#include "RainDialogueGameMode.h"
#include "RainEncounterJournal.h"
#include "RainEncounterPickup.h"
#include "RainParty.h"
#include "RainStagePortal.h"
#include "RainStationEncounter.h"
#include "Components/CapsuleComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "InputKeyEventArgs.h"
#include "TimerManager.h"
#include "UnrealClient.h"

namespace
{
enum class EStationTrial : uint8
{
    Enter, Arrival, Patrol, Approach, Fight, Loot, ExitStation, ExitCourtyard, Hub, Reenter
};

struct FStationTrial
{
    TArray<TWeakObjectPtr<ARainStationEncounter>> Enemies;
    FVector Initial[2];
    FVector Arrival=FVector::ZeroVector;
    int32 States[3] = {};
    int32 DeathVisible = 0;
    int32 Target = 0;
    int32 StonesBefore = 0;
    int32 ExpectedStones = 0;
    int32 Unclaimed = 0;
    float OriginalHP = 0.f;
    bool bLocked = false;
    bool bBossUnlocked = false;
    bool bHeavy = false;
    bool bDamage = false;
    bool bSkill = false;
    bool bWolfShot = false;
    bool bRivalShot = false;
    EStationTrial Phase = EStationTrial::Enter;
    double Started = 0.;
    double PhaseStart = 0.;
    double LastPress = -10.;
    double LastFightReport = -10.;
    FKey Held;
    FTimerHandle Timer;

    bool Saw(int32 Index, ERainEnemyState State) const { return (States[Index] & (1 << int32(State))) != 0; }

    void Change(EStationTrial Next, double Now)
    {
        Phase = Next;
        PhaseStart = Now;
    }

    void Key(ARainPlayController& PC, FKey Code, EInputEvent Event)
    {
        PC.InputKey(FInputKeyEventArgs(GEngine->GameViewport->Viewport, FInputDeviceId::CreateFromInternalId(0),
            Code, Event, FPlatformTime::Cycles64()));
    }

    void Press(ARainPlayController& PC, FKey Code, double Now)
    {
        Key(PC, Code, IE_Pressed);
        Held = Code;
        LastPress = Now;
    }

    void End(ARainPlayController& PC, bool Success, const TCHAR* Detail)
    {
        UE_LOG(LogTemp, Display,
            TEXT("RAIN_STATION_QA result=%s detail=%s phase=%d target=%d stateMasks=%x/%x/%x deathVisible=%x locked=%d unlock=%d heavy=%d hpLoss=%d skillHit=%d stones=%d unclaimed=%d"),
            Success ? TEXT("PASS") : TEXT("FAIL"), Detail, int32(Phase), Target, States[0], States[1], States[2],
            DeathVisible, bLocked, bBossUnlocked, bHeavy, bDamage, bSkill, PC.Party->GetSoulStones(), Unclaimed);
        if (FParse::Param(FCommandLine::Get(),TEXT("RainChapterQA")))
            UE_LOG(LogTemp,Display,TEXT("RAIN_CHAPTER_QA result=%s"),Success ? TEXT("PASS") : TEXT("FAIL"));
        if (FParse::Param(FCommandLine::Get(),TEXT("RainChapterReverseQA")))
        {
            auto* Hub=PC.GetWorld()->GetAuthGameMode<ARainDialogueGameMode>();
            if (!Success || !Hub || !PC.SwitchPlayMode(EGamePlayMode::HubDialogue))
            {
                UE_LOG(LogTemp,Display,TEXT("RAIN_CHAPTERREVERSE_QA result=FAIL station or cafe return"));
            }
            else Hub->RunWorkshopQA();
        }
        FTimerHandle FinishedTimer=Timer;
        PC.GetWorldTimerManager().ClearTimer(FinishedTimer);
    }

    static void Shot(const TCHAR* Name)
    {
        FScreenshotRequest::RequestScreenshot(Name, true, false, false, FIntRect(), true);
    }

    static void Position(ARainActionCharacter& Player, const FVector& Location)
    {
        Player.SetActorLocation(Location, false, nullptr, ETeleportType::TeleportPhysics);
    }

    bool TakeApproach(ARainPlayController& PC, ARainActionCharacter& Player, ARainStationEncounter& Enemy) const
    {
        UWorld* World=PC.GetWorld();
        const FVector Feet=Enemy.GetActorLocation();
        const FVector TowardArrival=(Arrival-Feet).GetSafeNormal2D();
        FCollisionQueryParams Query(SCENE_QUERY_STAT(RainQAEngagement),false,&Player);
        Query.AddIgnoredActor(&Enemy);
        const auto* Capsule=Player.GetCapsuleComponent();
        const auto PlayerShape=Capsule->GetCollisionShape();
        const auto EnemyShape=Enemy.Hurtbox->GetCollisionShape(-1.f);
        FHitResult Hit;
        for (const double Range : {325.,260.,205.})
        {
            for (const double Angle : {0.,20.,-20.,40.,-40.,65.,-65.})
            {
                const FVector Candidate=Feet+TowardArrival.RotateAngleAxis(Angle,FVector::UpVector)*Range;
                if (!World->LineTraceSingleByChannel(Hit,Candidate+FVector(0,0,62),Candidate-FVector(0,0,62),ECC_Visibility,Query) ||
                    Hit.ImpactNormal.Z<Player.GetCharacterMovement()->GetWalkableFloorZ()) continue;
                const FVector Floor=Hit.ImpactPoint;
                const FVector Stand=Floor+FVector(0,0,Capsule->GetScaledCapsuleHalfHeight()+2.5);
                if (World->OverlapBlockingTestByChannel(Stand,FQuat::Identity,ECC_Pawn,PlayerShape,Query)) continue;
                const FVector Hurtbox=Enemy.Hurtbox->GetComponentLocation();
                if (World->LineTraceSingleByChannel(Hit,Hurtbox,Stand,ECC_Visibility,Query)) continue;
                const FVector End=Floor+FVector(0,0,Hurtbox.Z-Feet.Z+2.);
                if (World->SweepSingleByChannel(Hit,Hurtbox,End,FQuat::Identity,ECC_Pawn,EnemyShape,Query)) continue;
                const FRotator Facing=(Feet-Stand).GetSafeNormal2D().Rotation();
                if (!Player.TeleportTo(Stand,Facing,false,false)) continue;
                Player.GetCharacterMovement()->StopMovementImmediately();
                PC.SetControlRotation(FRotator(-6.,Facing.Yaw,0.));
                UE_LOG(LogTemp,Display,TEXT("RAIN_STATION_APPROACH id=%s player=%s enemy=%s range=%.0f laneAngle=%.0f"),
                    *Enemy.EncounterId.ToString(),*Player.GetActorLocation().ToCompactString(),*Feet.ToCompactString(),Range,Angle);
                return true;
            }
        }
        UE_LOG(LogTemp,Warning,TEXT("RAIN_STATION_APPROACH no clear stance id=%s enemy=%s approach=%s lastHit=%s"),
            *Enemy.EncounterId.ToString(),*Feet.ToCompactString(),*TowardArrival.ToCompactString(),*GetNameSafe(Hit.GetActor()));
        return false;
    }

    void ReportFight(ARainPlayController& PC, const ARainActionCharacter& Player, const ARainStationEncounter& Enemy) const
    {
        const FVector P=Player.GetActorLocation(), E=Enemy.GetActorLocation(), Body=Enemy.Hurtbox->GetComponentLocation();
        FCollisionQueryParams Query(SCENE_QUERY_STAT(RainQAFightSight),false,&Enemy);
        Query.AddIgnoredActor(&Player);
        FHitResult Sight, Obstacle;
        PC.GetWorld()->LineTraceSingleByChannel(Sight,Body,P,ECC_Visibility,Query);
        PC.GetWorld()->SweepSingleByChannel(Obstacle,Body,Body+(P-E).GetSafeNormal2D()*50.,FQuat::Identity,ECC_Pawn,
            Enemy.Hurtbox->GetCollisionShape(-1.f),Query);
        const auto* Record=PC.GetWorld()->GetSubsystem<URainEncounterJournal>()->FindEnemy(Enemy.EncounterId);
        UE_LOG(LogTemp,Display,TEXT("RAIN_STATION_FIGHT id=%s state=%s player=%s enemy=%s distance=%.0f homeDistance=%.0f leash=%.0f aggro=%.0f heightDelta=%.0f sightBlock=%s pathBlock=%s grounded=%d ai=%s enemyHP=%.0f playerHP=%.0f"),
            *Enemy.EncounterId.ToString(),*UEnum::GetValueAsString(Enemy.GetEncounterState()),*P.ToCompactString(),
            *E.ToCompactString(),FVector::Dist2D(P,E),Record ? FVector::Dist2D(P,Record->Home.GetLocation()) : -1.,
            Enemy.AggroRadius*1.65f,Enemy.AggroRadius,P.Z-Body.Z,*GetNameSafe(Sight.GetActor()),*GetNameSafe(Obstacle.GetActor()),
            Player.GetCharacterMovement()->IsMovingOnGround(),*GetNameSafe(Enemy.GetController()),Enemy.GetRemainingHP(),PC.Party->GetHP(Player.GetPartySlot()));
    }

    void UseDoor(ARainPlayController& PC, ARainActionCharacter& Player, ERainPortalDestination To, double Now)
    {
        for (TActorIterator<ARainStagePortal> It(PC.GetWorld()); It; ++It)
        {
            if (It->Destination != To) { continue; }
            if (!It->CanInteract(&Player)) { Position(Player, It->GetActorLocation()); }
            if (PC.CanUsePortal() && Now - LastPress > .25) { Press(PC, EKeys::F, Now); }
            return;
        }
    }

    void Poll(ARainPlayController& PC)
    {
        UWorld* World = PC.GetWorld();
        const double Now = World->GetTimeSeconds();
        const double Here = Now - PhaseStart;
        if (Held.IsValid()) { Key(PC, Held, IE_Released); Held = FKey(); }
        if (Phase==EStationTrial::Arrival && PC.IsStageLoading()) { Started=PhaseStart=Now; return; }
        if (Now - Started > 70.) { End(PC, false, TEXT("70s timeout")); return; }
        auto* Player = Cast<ARainActionCharacter>(PC.GetPawn());
        auto* Journal = World->GetSubsystem<URainEncounterJournal>();
        for (int32 Index = 0; Index < Enemies.Num(); ++Index)
        {
            if (auto* E = Enemies[Index].Get())
            {
                States[Index] |= (1 << int32(E->GetEncounterState()));
                if (E->IsDefeated() && !E->IsDefeatAnimationFinished()) { DeathVisible |= 1 << Index; }
            }
        }

        switch (Phase)
        {
        case EStationTrial::Enter:
            if (Now - Started < 1.) { return; }
            if (PC.IsRpgFlow())
            {
                if (PC.IsStageLoading() || PC.IsInDungeon()) Change(EStationTrial::Arrival, Now);
                else if (PC.IsInCourtyard() && Player) UseDoor(PC, *Player, ERainPortalDestination::Dungeon, Now);
                else End(PC, false, TEXT("RPG did not start in courtyard"));
                return;
            }
            Press(PC, EKeys::Tab, Now);
            Change(EStationTrial::Arrival, Now);
            return;
        case EStationTrial::Arrival:
            if (!PC.IsInDungeon() || !Player) { return; }
            for (TActorIterator<ARainStationEncounter> It(World); It; ++It) { Enemies.Add(*It); }
            if (Enemies.Num() != 3) { End(PC, false, TEXT("dungeon population")); return; }
            Arrival=Player->GetActorLocation();
            Enemies.Sort([this](const auto& A, const auto& B)
            {
                return A->bRival != B->bRival ? !A->bRival :
                    FVector::DistSquared2D(Arrival,A->GetActorLocation()) < FVector::DistSquared2D(Arrival,B->GetActorLocation());
            });
            bLocked = !Enemies[2]->IsUnlocked();
            if (!bLocked || PC.Party->NumMembers() != (PC.IsRpgFlow() ? 1 : 4)) { End(PC, false, TEXT("boss gate or roster")); return; }
            for (int32 I = 0; I < 2; ++I) { Initial[I] = Enemies[I]->GetActorLocation(); }
            OriginalHP = PC.Party->GetHP(Player->GetPartySlot());
            Change(EStationTrial::Patrol, Now);
            return;
        case EStationTrial::Patrol:
            if (Here < 1. || !Saw(0, ERainEnemyState::Patrol) || !Saw(1, ERainEnemyState::Patrol)) { return; }
            for (int32 I = 0; I < 2; ++I)
            {
                if (FVector::DistSquared2D(Initial[I], Enemies[I]->GetActorLocation()) < 36.) { return; }
            }
            Shot(TEXT("HaewonPlatform"));
            Change(EStationTrial::Approach, Now);
            return;
        case EStationTrial::Approach:
        {
            if (!Player || !Enemies[Target].IsValid()) { End(PC, false, TEXT("lost encounter")); return; }
            auto& Enemy = *Enemies[Target].Get();
            if (!Enemy.IsUnlocked() || Here < .35) { return; }
            if (Target == 2) { bBossUnlocked = Journal->GetDefeatedCount() == 2; }
            if (!TakeApproach(PC,*Player,Enemy)) { End(PC,false,TEXT("no grounded engagement stance on arrival lane")); return; }
            LastFightReport=Now;
            Change(EStationTrial::Fight, Now);
            return;
        }
        case EStationTrial::Fight:
        {
            if (!Player || !Enemies[Target].IsValid()) { End(PC, false, TEXT("lost combat pawn")); return; }
            auto& Enemy = *Enemies[Target].Get();
            if (Now-LastFightReport>5.) { ReportFight(PC,*Player,Enemy); LastFightReport=Now; }
            bDamage |= PC.Party->GetHP(Player->GetPartySlot()) < OriginalHP;
            bSkill |= Player->GetConfirmedSkillHitCount() > 0;
            bHeavy |= Enemy.IsHeavyAttack() && Enemy.IsAttackPending();
            if (Enemy.IsDefeated())
            {
                if (!Enemy.IsDefeatAnimationFinished()) { return; }
                ++Target;
                if (Target < 3) { Change(EStationTrial::Approach, Now); }
                else
                {
                    StonesBefore = PC.Party->GetSoulStones();
                    Change(EStationTrial::Loot, Now);
                }
                return;
            }
            const FVector Toward = Enemy.GetActorLocation() - Player->GetActorLocation();
            if (Toward.Size2D() > 165. || !Saw(Target, ERainEnemyState::Chase)) { return; }
            PC.SetControlRotation(FRotator(-6., Toward.Rotation().Yaw, 0.));
            if (!Saw(Target, ERainEnemyState::Telegraph) || !Saw(Target, ERainEnemyState::Attack) ||
                (Target == 0 && !bDamage) || (Target == 2 && !bHeavy))
            {
                return;
            }
            if (Target == 2 && bSkill && !bRivalShot)
            {
                Shot(TEXT("HaewonRival"));
                bRivalShot = true;
            }
            if (Target == 0 && Player->GetConfirmedHitCount() > 0 && !bWolfShot)
            {
                Shot(TEXT("HaewonWolfStrike"));
                bWolfShot = true;
            }
            if (Now - LastPress < .15) { return; }
            if (Target == 2 && !bSkill && !Player->IsSkillActive()) { Press(PC, EKeys::E, Now); }
            else if (!Player->IsSkillActive() && (Player->GetComboStep() == 0 || Player->IsComboInputOpen()))
            {
                Press(PC, EKeys::LeftMouseButton, Now);
            }
            return;
        }
        case EStationTrial::Loot:
        {
            if (!Player) { End(PC, false, TEXT("no collector")); return; }
            const auto* Record = Journal->FindEnemy(Enemies[2]->EncounterId);
            const auto* Reward = Record ? Record->Rewards.FindByPredicate([](const FRainDroppedReward& Drop)
                { return Drop.Kind == ERainRewardKind::SoulStone; }) : nullptr;
            if (!Reward || Reward->Amount <= 0) { End(PC, false, TEXT("guaranteed boss reward missing")); return; }
            if (!Reward->bCollected)
            {
                if (!Reward->Pickup.IsValid()) { End(PC, false, TEXT("reward not spawned")); return; }
                Position(*Player, Reward->Position + FVector(0., 0., 55.));
                return;
            }
            ExpectedStones = StonesBefore + Reward->Amount;
            if (PC.Party->GetSoulStones() != ExpectedStones) { End(PC, false, TEXT("loot delta")); return; }
            Unclaimed = Journal->GetUnclaimedRewardCount();
            UE_LOG(LogTemp, Display, TEXT("RAIN_STATION_VICTORY %s"), *ARainStationEncounter::ObjectiveText(World).ToString());
            Change(EStationTrial::ExitStation, Now);
            return;
        }
        case EStationTrial::ExitStation:
            if (PC.IsInCourtyard()) { Change(EStationTrial::ExitCourtyard, Now); return; }
            if (Player) { UseDoor(PC, *Player, ERainPortalDestination::Courtyard, Now); }
            return;
        case EStationTrial::ExitCourtyard:
            if (PC.GetPlayMode() == EGamePlayMode::HubDialogue) { Change(EStationTrial::Hub, Now); return; }
            if (Player) { UseDoor(PC, *Player, ERainPortalDestination::Cafe, Now); }
            return;
        case EStationTrial::Hub:
            if (Here < 1.) { return; }
            if (Journal->GetDefeatedCount() != 3 || !ARainStationEncounter::ObjectiveText(World).ToString().Contains(TEXT("완료")))
            {
                End(PC, false, TEXT("victory lost in cafe"));
                return;
            }
            if (FParse::Param(FCommandLine::Get(),TEXT("RainChapterQA")))
            {
                auto* Hub=World->GetAuthGameMode<ARainDialogueGameMode>();
                if (!Journal->CanReturnTicket() || !Hub || !Hub->TestReturnTicketButton() || Journal->ReturnTicket())
                    { End(PC,false,TEXT("ticket return via cafe choice")); return; }
            }
            else if (Journal->CanReturnTicket()) { End(PC,false,TEXT("cannot return an undiscovered ticket")); return; }
            Press(PC, PC.IsRpgFlow() ? EKeys::F : EKeys::Tab, Now);
            Change(EStationTrial::Reenter, Now);
            return;
        case EStationTrial::Reenter:
        {
            if (PC.IsRpgFlow() && PC.IsInCourtyard() && Player && !PC.IsStageLoading())
            {
                UseDoor(PC, *Player, ERainPortalDestination::Dungeon, Now);
                return;
            }
            if (!PC.IsInDungeon() || !Player || Here < 1.) { return; }
            int32 StillDead = 0;
            for (TActorIterator<ARainStationEncounter> It(World); It; ++It)
            {
                if (It->IsDefeated() && It->IsDefeatAnimationFinished()) { ++StillDead; }
            }
            int32 PhysicalRewards = 0;
            for (TActorIterator<ARainEncounterPickup> It(World); It; ++It)
            {
                if (!It->IsActorBeingDestroyed() && !It->IsHidden()) { ++PhysicalRewards; }
            }
            for (int32 I = 0; I < 3; ++I)
            {
                if (!Saw(I, ERainEnemyState::HitReact) || !Saw(I, ERainEnemyState::Dead))
                {
                    End(PC, false, TEXT("missing hit/death state"));
                    return;
                }
            }
            const bool bPassed = StillDead == 3 && DeathVisible == 7 && bBossUnlocked && bHeavy && bDamage && bSkill &&
                PC.Party->GetSoulStones() == ExpectedStones && Journal->GetUnclaimedRewardCount() == Unclaimed &&
                PhysicalRewards == Unclaimed;
            End(PC, bPassed, TEXT("two guards, Shinbi, loot, cafe, dungeon revisit"));
            return;
        }
        }
    }
};
}

void StartRainStationQA(ARainPlayController* PC)
{
    auto Trial = MakeShared<FStationTrial>();
    Trial->Started = PC->GetWorld()->GetTimeSeconds();
    Trial->PhaseStart = Trial->Started;
    PC->GetWorldTimerManager().SetTimer(Trial->Timer, FTimerDelegate::CreateWeakLambda(PC,
        [PC, Trial] { Trial->Poll(*PC); }), .05f, true);
}
#endif
