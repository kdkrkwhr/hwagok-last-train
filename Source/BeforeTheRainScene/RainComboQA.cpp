#include "RainPlayController.h"

#if WITH_EDITOR
#include "RainActionCharacter.h"
#include "RainParty.h"
#include "RainStationEncounter.h"
#include "Components/BoxComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "InputKeyEventArgs.h"
#include "TimerManager.h"
#include "UnrealClient.h"

namespace
{
enum class EComboTest { Enter, SetWall, WallAttack, WallResult, StartCombo, Combo, Tag, Skill, SkillResult,
    QueueBeforeTag, InterruptTag, CheckTag, Return, Hub };

struct FComboTrial
{
    EComboTest Step = EComboTest::Enter;
    double Started = 0.;
    double LastInput = 0.;
    TWeakObjectPtr<AActor> Wall;
    TWeakObjectPtr<ARainStationEncounter> Target;
    TWeakObjectPtr<ARainActionCharacter> LastFighter;
    FTimerHandle Timer;
    TArray<FKey> Release;
    int32 Slot = 0;
    int32 BaselineHits = 0;
    int32 HitsPerStep[4] = {};
    int32 Stages = 0;
    int32 QueuedStages = 0;
    int32 SkillMask = 0;
    float BaselineHP = 0.f;
    double CooldownExpiry[4] = {};
    bool SawProjectile = false;
    bool RejectedExtraPress = false;
    bool RejectedEarlyPress = false;
    bool SawWallSwing = false;
    bool SawSkill = false;
    bool Pressed = false;
};

ARainStationEncounter* NextTarget(ARainPlayController* PC)
{
    ARainStationEncounter* Nearest = nullptr;
    double Distance = TNumericLimits<double>::Max();
    for (TActorIterator<ARainStationEncounter> It(PC->GetWorld()); It; ++It)
    {
        const double D = FVector::DistSquared2D(It->GetActorLocation(), PC->GetPawn()->GetActorLocation());
        if (It->IsUnlocked() && !It->IsDefeated() && D < Distance)
        {
            Nearest = *It;
            Distance = D;
        }
    }
    return Nearest;
}

void PlaceForTest(ARainPlayController* PC, ARainStationEncounter* Target, float Distance)
{
    auto* Pawn = CastChecked<ARainActionCharacter>(PC->GetPawn());
    Pawn->GetCharacterMovement()->StopMovementImmediately();
    Pawn->SetActorLocationAndRotation(Target->GetActorLocation() + FVector(-Distance,0,89), FRotator::ZeroRotator,
        false, nullptr, ETeleportType::TeleportPhysics);
    PC->SetControlRotation(FRotator(-4,0,0));
}
}

void StartRainComboQA(ARainPlayController* PC)
{
    auto T = MakeShared<FComboTrial>();
    T->Started = PC->GetWorld()->GetTimeSeconds();
    PC->GetWorldTimerManager().SetTimer(T->Timer, FTimerDelegate::CreateWeakLambda(PC,[PC,T]
    {
        const double Now = PC->GetWorld()->GetTimeSeconds();
        auto Key = [PC](FKey K, EInputEvent Event)
        {
            PC->InputKey(FInputKeyEventArgs(GEngine->GameViewport->Viewport, FInputDeviceId::CreateFromInternalId(0),
                K, Event, FPlatformTime::Cycles64()));
        };
        for (FKey K : T->Release) Key(K, IE_Released);
        T->Release.Reset();
        auto Press = [&](FKey K) { Key(K, IE_Pressed); T->Release.Add(K); T->LastInput = Now; };
        auto Finish = [&](bool OK, const TCHAR* Detail)
        {
            if (T->Wall.IsValid()) T->Wall->Destroy();
            PC->GetWorldTimerManager().ClearTimer(T->Timer);
            UE_LOG(LogTemp,Display,TEXT("RAIN_COMBO_QA result=%s detail=%s phase=%d slot=%d stages=%d skills=%d queues=%d early=%d extra=%d projectile=%d"),
                OK ? TEXT("PASS") : TEXT("FAIL"), Detail, int32(T->Step), FMath::Min(4,T->Slot+1), T->Stages, T->SkillMask,
                T->QueuedStages,T->RejectedEarlyPress,T->RejectedExtraPress,T->SawProjectile);
        };
        if (Now-T->Started > 48.) { Finish(false,TEXT("timeout")); return; }
        auto* Fighter = Cast<ARainActionCharacter>(PC->GetPawn());
        switch (T->Step)
        {
            case EComboTest::Enter:
                if (Now-T->Started < 2.) return;
                Press(EKeys::Tab);
                T->Step = EComboTest::SetWall;
                return;
            case EComboTest::SetWall:
            {
                if (!PC->IsInDungeon() || !Fighter || !NextTarget(PC)) return;
                T->Target = NextTarget(PC);
                PlaceForTest(PC,T->Target.Get(),131.f);
                const FVector Center = Fighter->GetActorLocation() + FVector(65,0,0);
                auto* Wall = PC->GetWorld()->SpawnActor<AActor>();
                auto* Box = NewObject<UBoxComponent>(Wall);
                Wall->SetRootComponent(Box);
                Wall->AddInstanceComponent(Box);
                Box->InitBoxExtent(FVector(8,350,140));
                Box->SetCollisionProfileName(TEXT("BlockAll"));
                Box->RegisterComponent();
                Wall->SetActorLocation(Center);
                T->Wall = Wall;
                T->BaselineHP = T->Target->GetRemainingHP();
                T->Step = EComboTest::WallAttack;
                return;
            }
            case EComboTest::WallAttack:
                Press(EKeys::LeftMouseButton);
                T->Step = EComboTest::WallResult;
                return;
            case EComboTest::WallResult:
                T->SawWallSwing |= Fighter && Fighter->GetComboStep() == 1;
                if (!T->SawWallSwing || Fighter->GetComboStep() != 0) return;
                if (Fighter->GetConfirmedHitCount() != 0 || T->Target->GetRemainingHP() != T->BaselineHP)
                { Finish(false,TEXT("through-wall hit")); return; }
                T->Wall->Destroy();
                T->Wall.Reset();
                T->Step = EComboTest::StartCombo;
                return;
            case EComboTest::StartCombo:
                if (Now-T->LastInput < .65) return;
                PlaceForTest(PC,T->Target.Get(),120.f);
                Fighter->OnConfirmedHit.AddLambda([Trial = T.ToWeakPtr()](ARainStationEncounter* Enemy, int32 Step, float Damage)
                {
                    const auto Active = Trial.Pin();
                    if (Active && Active->Step == EComboTest::Combo && Active->Target.Get() == Enemy &&
                        Step >= 1 && Step <= 3) ++Active->HitsPerStep[Step];
                });
                Press(EKeys::LeftMouseButton);
                T->Step = EComboTest::Combo;
                return;
            case EComboTest::Combo:
            {
                const int32 Step = Fighter->GetComboStep();
                if (Step > 0)
                {
                    T->Stages |= 1 << (Step-1);
                    if (Step == 1 && Fighter->GetStrikePhase() < .24f && !T->RejectedEarlyPress)
                        T->RejectedEarlyPress = !Fighter->RequestAttack();
                    if (Fighter->IsComboQueued()) T->RejectedExtraPress |= !Fighter->RequestAttack();
                    if (Fighter->IsComboInputOpen() && !(T->QueuedStages & (1 << Step)))
                    {
                        Press(EKeys::LeftMouseButton);
                        T->QueuedStages |= 1 << Step;
                    }
                    return;
                }
                if (T->Stages == 0) return;
                if (T->Stages != 7 || T->QueuedStages != 6 || !T->RejectedExtraPress || !T->RejectedEarlyPress ||
                    T->HitsPerStep[1] != 1 || T->HitsPerStep[2] != 1 || T->HitsPerStep[3] != 1 ||
                    T->Target->GetRemainingHP() >= T->BaselineHP)
                { Finish(false,TEXT("buffer or three unique combo hits")); return; }
                T->Step = EComboTest::Tag;
                return;
            }
            case EComboTest::Tag:
            {
                if (Fighter->GetPartySlot() != T->Slot)
                {
                    if (!T->Pressed)
                    {
                        const FKey Slots[] = {EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four};
                        Press(Slots[T->Slot]);
                        T->Pressed = true;
                    }
                    return;
                }
                T->Pressed = false;
                auto* Target = NextTarget(PC);
                if (!Target) return;
                T->Target = Target;
                const float Distance[] = {125.f,280.f,-115.f,485.f};
                PlaceForTest(PC,Target,Distance[T->Slot]);
                T->BaselineHP = Target->GetRemainingHP();
                T->BaselineHits = Fighter->GetConfirmedSkillHitCount();
                T->SawSkill = false;
                T->Step = EComboTest::Skill;
                return;
            }
            case EComboTest::Skill:
                Press(T->Slot%2 ? EKeys::RightMouseButton : EKeys::E);
                T->Step = EComboTest::SkillResult;
                return;
            case EComboTest::SkillResult:
            {
                const float Remaining = PC->Party->GetSkillRemaining(T->Slot);
                if (Remaining <= 0.f) return;
                if (T->CooldownExpiry[T->Slot] == 0.) T->CooldownExpiry[T->Slot] = Now+Remaining;
                T->SawSkill |= Fighter->IsSkillActive();
                T->SawProjectile |= Fighter->HasActiveProjectile();
                const bool Hit = Fighter->GetConfirmedSkillHitCount() >= T->BaselineHits+1 &&
                    T->Target->GetRemainingHP() < T->BaselineHP;
                if (!T->SawSkill || Fighter->IsSkillActive() || Fighter->HasActiveProjectile()) return;
                if (!Hit || Fighter->RequestSkill()) { Finish(false,TEXT("skill hit or cooldown lock")); return; }
                T->SkillMask |= 1 << T->Slot;
                UE_LOG(LogTemp,Display,TEXT("RAIN_COMBO_SKILL slot=%d damage=%.1f remaining=%.2f"),
                    T->Slot+1,T->BaselineHP-T->Target->GetRemainingHP(),Remaining);
                if (++T->Slot < 4) T->Step = EComboTest::Tag;
                else
                {
                    T->LastFighter = Fighter;
                    Press(EKeys::LeftMouseButton);
                    T->Step = EComboTest::QueueBeforeTag;
                }
                return;
            }
            case EComboTest::QueueBeforeTag:
                if (!Fighter->IsComboInputOpen()) return;
                Press(EKeys::LeftMouseButton);
                T->Step = EComboTest::InterruptTag;
                return;
            case EComboTest::InterruptTag:
                if (!Fighter->IsComboQueued()) return;
                Press(EKeys::One);
                T->Step = EComboTest::CheckTag;
                return;
            case EComboTest::CheckTag:
                if (!Fighter || Fighter->GetPartySlot() != 0) return;
                if (T->LastFighter->GetComboStep() != 0 || T->LastFighter->IsComboQueued())
                { Finish(false,TEXT("tag carried a queued swing")); return; }
                // The roster-level basic attack recovery from the previous attacker can still be running.
                if (Now-T->LastInput < .60) return;
                T->LastFighter = Fighter;
                Press(EKeys::LeftMouseButton);
                T->Step = EComboTest::Return;
                return;
            case EComboTest::Return:
                if (!Fighter || Fighter->GetComboStep() == 0) return;
                Press(EKeys::Tab);
                T->Step = EComboTest::Hub;
                return;
            case EComboTest::Hub:
                if (PC->GetPlayMode() != EGamePlayMode::HubDialogue) return;
                for (int32 Slot=0; Slot<4; ++Slot)
                {
                    const float Expected = float(FMath::Max(0.,T->CooldownExpiry[Slot]-Now));
                    if (!FMath::IsNearlyEqual(PC->Party->GetSkillRemaining(Slot),Expected,.05f))
                    { Finish(false,TEXT("cooldown changed across tag or return")); return; }
                }
                Finish(T->LastFighter.IsValid() && T->LastFighter->GetComboStep()==0 && !T->LastFighter->IsComboQueued()
                    && !T->LastFighter->HasActiveProjectile() && T->SkillMask==15 && T->SawProjectile,
                    TEXT("wall, buffer, one hit per stage, four skills, travel and roster cooldowns"));
                return;
        }
    }),.025f,true);
}
#endif
