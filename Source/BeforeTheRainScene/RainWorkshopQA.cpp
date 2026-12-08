#include "RainDialogueGameMode.h"

#if !UE_BUILD_SHIPPING
#include "RainActionCharacter.h"
#include "RainEncounterJournal.h"
#include "RainParty.h"
#include "RainPlayController.h"
#include "RainStagePortal.h"
#include "RainStageQAContent.h"
#include "RainStageScreenshot.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputKeyEventArgs.h"
#include "TimerManager.h"
#include "UnrealClient.h"
#include "Widgets/Input/SButton.h"

void ARainDialogueGameMode::RunWorkshopQA()
{
    enum class EStep { Depart, Arrive, MainView, MainShot, ReadBook, ReadTicket, TicketShot, ReverseView, ReverseShot, WalkToDoor, Return, CheckCourtyard, Finish };
    struct FTrial
    {
        EStep Step=EStep::Depart;
        FTimerHandle Timer;
        uint64 Frame=MAX_uint64;
        double Since=0.;
        int32 Slot=INDEX_NONE;
        float HP=0.f;
        int32 Failures=0, Checks=0;
        FVector Arrival;
        TWeakObjectPtr<ARainStagePortal> Exit;
        TWeakObjectPtr<AActor> Main;
        TWeakObjectPtr<AActor> Reverse;
        TWeakObjectPtr<AActor> Book;
        FRainStageScreenshot Screenshot;
    };
    auto* PC=Cast<ARainPlayController>(GetWorld()->GetFirstPlayerController());
    if (!PC || !WorkshopButton || !PC->IsWorkshopAvailable() || !GEngine || !GEngine->GameViewport || !GEngine->GameViewport->Viewport)
    {
        UE_LOG(LogTemp,Display,TEXT("RAIN_WORKSHOP_QA result=FAIL reason=missing_workshop_or_viewport"));
        return;
    }
    const auto Trial=MakeShared<FTrial>();
    Trial->Since=GetWorld()->GetTimeSeconds();
    GetWorldTimerManager().SetTimer(Trial->Timer,FTimerDelegate::CreateWeakLambda(this,[this,PC,Trial] {
        if (Trial->Frame==GFrameCounter) return;
        Trial->Frame=GFrameCounter;
        const double Now=GetWorld()->GetTimeSeconds(), Elapsed=Now-Trial->Since;
        if (Trial->Step==EStep::Arrive && PC->IsStageLoading()) { Trial->Since=Now; return; }
        auto Next=[&](EStep Step) { Trial->Step=Step; Trial->Since=Now; };
        auto Check=[&](bool bPass,const TCHAR* Detail) {
            Trial->Failures+=bPass ? 0 : 1;
            ++Trial->Checks;
            UE_LOG(LogTemp,Display,TEXT("RAIN_WORKSHOP_CHECK %s %s"),bPass ? TEXT("PASS") : TEXT("FAIL"),Detail);
        };
        auto Finish=[&] {
            UE_LOG(LogTemp,Display,TEXT("RAIN_WORKSHOP_QA result=%s checks=%d failures=%d step=%d"),
                Trial->Failures ? TEXT("FAIL") : TEXT("PASS"),Trial->Checks,Trial->Failures,int32(Trial->Step));
            if (FParse::Param(FCommandLine::Get(),TEXT("RainChapterQA")))
            {
                if (Trial->Failures) { UE_LOG(LogTemp,Display,TEXT("RAIN_CHAPTER_QA result=FAIL workshop")); }
                else
                {
                    extern void StartRainStationQA(ARainPlayController*);
                    StartRainStationQA(PC);
                }
            }
            if (FParse::Param(FCommandLine::Get(),TEXT("RainChapterReverseQA")))
                UE_LOG(LogTemp,Display,TEXT("RAIN_CHAPTERREVERSE_QA result=%s"),Trial->Failures ? TEXT("FAIL") : TEXT("PASS"));
            FTimerHandle FinishedTimer=Trial->Timer;
            GetWorldTimerManager().ClearTimer(FinishedTimer);
        };
        if (Trial->Step!=EStep::MainShot && Trial->Step!=EStep::ReverseShot && Trial->Step!=EStep::TicketShot &&
            !PC->IsStageLoading() && Elapsed>60.)
            { Check(false,TEXT("timed out waiting for travel or movement")); Finish(); return; }
        auto* Pawn=Cast<ARainActionCharacter>(PC->GetPawn());
        auto* Journal=GetWorld()->GetSubsystem<URainEncounterJournal>();
        auto PressF=[&] {
            for (const auto Event : {IE_Pressed,IE_Released})
                PC->InputKey(FInputKeyEventArgs(GEngine->GameViewport->Viewport,FInputDeviceId::CreateFromInternalId(0),
                    EKeys::F,Event,FPlatformTime::Cycles64()));
        };
        auto WalkTo=[&](FVector Position) {
            if (!Pawn) return false;
            const FVector Delta=Position-Pawn->GetActorLocation();
            if (Delta.SizeSquared2D()>FMath::Square(16.))
            {
                Pawn->AddMovementInput(Delta.GetSafeNormal2D());
                return false;
            }
            Pawn->GetCharacterMovement()->StopMovementImmediately();
            return true;
        };
        auto FrameMarker=[&](AActor* Marker) {
            if (!Pawn) return false;
            if (!Marker) return true;
            if (!WalkTo(Marker->GetActorLocation())) return false;
            const auto View=Marker->GetActorRotation();
            Pawn->SetActorRotation(FRotator(0,View.Yaw,0));
            PC->SetControlRotation(View);
            return true;
        };
        auto Capture=[&](const TCHAR* Name,AActor* Marker,EStep Following) {
            const auto Result=Trial->Screenshot.Poll(Name,*PC,Marker,true);
            if (Result==ERainShotResult::Pending) return;
            Check(Result==ERainShotResult::Saved,Name);
            if (Result==ERainShotResult::Failed) { Finish(); return; }
            Check(CheckRainStageShot(*PC,Marker,Name,true),TEXT("workshop screenshot tracks pawn above the floorboards and shows furnishings"));
            Next(Following);
        };
        switch (Trial->Step)
        {
        case EStep::Depart:
            Check(IsDialogueVisible() && WorkshopButton->GetVisibility().IsVisible(),TEXT("workshop entry is visible in cafe"));
            Trial->Slot=PC->Party->GetActiveSlot();
            PC->Party->ApplyDamage(Trial->Slot,5.f);
            Trial->HP=PC->Party->GetHP(Trial->Slot);
            WorkshopButton->SimulateClick();
            Check(PC->IsStageLoading() && !PC->GetStageTravelHint().IsEmpty(),TEXT("cafe button starts streaming and shows travel status"));
            Check(PC->EnterWorkshop(),TEXT("repeat entry shares the pending stream"));
            Next(EStep::Arrive);
            break;
        case EStep::Arrive:
            if (!Pawn || !PC->IsInWorkshop() || Elapsed<1.) return;
            for (TActorIterator<ARainStagePortal> It(GetWorld()); It; ++It)
                if (It->ActorHasTag(TEXT("RainWorkshopExit")) && It->Destination==ERainPortalDestination::Cafe)
                    Trial->Exit=*It;
            if (!Trial->Exit.IsValid()) { Check(false,TEXT("tagged cafe return door")); Finish(); return; }
            {
                const FRainStageQAContent Content(*Trial->Exit->GetLevel(),TEXT("/Game/ToyWorkshop/"),TEXT("S_WorkshopRoom"));
                Check(Content.VisibleVendorMeshes>=100,TEXT("furnished workshop contains visible vendor meshes"));
                Check(Content.bHasRoomTone,TEXT("workshop has the authored looping room tone"));
            }
            for (AActor* Actor : Trial->Exit->GetLevel()->Actors)
            {
                if (!IsValid(Actor)) continue;
                if (Actor->ActorHasTag(TEXT("RainWorkshopMainView"))) Trial->Main=Actor;
                if (Actor->ActorHasTag(TEXT("RainWorkshopReverseView"))) Trial->Reverse=Actor;
                if (Actor->ActorHasTag(PC->WorkshopBookTag)) Trial->Book=Actor;
            }
            if (!Trial->Book.IsValid()) { Check(false,TEXT("authored book interaction next to shelf")); Finish(); return; }
            PressF();
            Check(!PC->IsAtWorkshopBook() && Journal->GetTicketState()==ERainTicketState::InWorkshop,
                TEXT("the ticket cannot be taken from the workshop entrance"));
            Trial->Arrival=Pawn->GetActorLocation();
            Check(!IsCombatHUDVisible() && !IsDialogueVisible() && TravelHint && TravelHint->GetVisibility().IsVisible() &&
                !PC->IsInDungeon() && !Pawn->RequestAttack() && !Pawn->RequestSkill(),TEXT("safe exploration shows travel prompt and rejects combat"));
            Check(!PC->CanUsePortal() && Pawn->GetCharacterMovement()->IsMovingOnGround(),TEXT("arrival is grounded and outside return trigger"));
            Check(PC->Party->NumMembers()>1 && PC->SelectPartyMember((Trial->Slot+1)%PC->Party->NumMembers()) &&
                CastChecked<ARainActionCharacter>(PC->GetPawn())->CameraBoom->TargetArmLength==180.f &&
                PC->SelectPartyMember(Trial->Slot),TEXT("party tag retains the indoor camera"));
            Next(EStep::MainView);
            break;
        case EStep::MainView:
            if (FrameMarker(Trial->Main.Get())) Next(EStep::MainShot);
            break;
        case EStep::MainShot:
            if (Elapsed<1.6) return;
            Capture(TEXT("RainWorkshopMain"),Trial->Main.Get(),EStep::ReadBook);
            break;
        case EStep::ReadBook:
            if (!FrameMarker(Trial->Book.Get()) || !PC->IsAtWorkshopBook()) return;
            Check(PC->GetStageTravelHint().ToString().Contains(TEXT("책 살펴보기")),TEXT("reading prompt appears near book"));
            PressF();
            Next(EStep::ReadTicket);
            break;
        case EStep::ReadTicket:
            if (Elapsed<.2) return;
            Check(Journal->GetTicketState()==ERainTicketState::Carried && PC->GetStageTravelHint().ToString().Contains(TEXT("화곡역")),
                TEXT("F reads the ticket and reveals its destination"));
            PressF();
            Check(!Journal->TakeTicket(),TEXT("the ticket can only be taken once"));
            Next(EStep::TicketShot);
            break;
        case EStep::TicketShot:
            if (Elapsed<.5) return;
            Capture(TEXT("RainWorkshopTicket"),Trial->Book.Get(),EStep::ReverseView);
            break;
        case EStep::ReverseView:
            if (Elapsed<.3 || !FrameMarker(Trial->Reverse.Get())) return;
            if (!Trial->Reverse.IsValid() && Pawn)
            {
                const auto Direction=(Trial->Exit->GetActorLocation()-Pawn->GetActorLocation()).Rotation();
                PC->SetControlRotation(FRotator(-5.f,Direction.Yaw,0));
            }
            Next(EStep::ReverseShot);
            break;
        case EStep::ReverseShot:
            if (Elapsed<1.3) return;
            Capture(TEXT("RainWorkshopReverse"),Trial->Reverse.Get(),EStep::WalkToDoor);
            break;
        case EStep::WalkToDoor:
            if (Elapsed<.3 || !Pawn) return;
            if (!PC->CanUsePortal()) { WalkTo(Trial->Exit->GetActorLocation()); return; }
            Check(FVector::Dist2D(Pawn->GetActorLocation(),Trial->Arrival)>50. && PC->CanUsePortal(),
                TEXT("walked to the physical workshop return trigger"));
            PC->InputKey(FInputKeyEventArgs(GEngine->GameViewport->Viewport,FInputDeviceId::CreateFromInternalId(0),
                EKeys::F,IE_Pressed,FPlatformTime::Cycles64()));
            Next(EStep::Return);
            break;
        case EStep::Return:
            if (Elapsed<1.1) return;
            PC->InputKey(FInputKeyEventArgs(GEngine->GameViewport->Viewport,FInputDeviceId::CreateFromInternalId(0),
                EKeys::F,IE_Released,FPlatformTime::Cycles64()));
            Check(PC->GetPlayMode()==EGamePlayMode::HubDialogue && !PC->IsInWorkshop() && !PC->GetPawn() &&
                PC->bShowMouseCursor && IsDialogueVisible() && !IsCombatHUDVisible(),TEXT("F returns to the cafe portrait and dialogue"));
            Check(!Trial->Exit.IsValid() || !Trial->Exit->GetLevel()->bIsVisible,TEXT("workshop environment hidden on return"));
            Check(PC->Party->GetActiveSlot()==Trial->Slot && FMath::IsNearlyEqual(Trial->HP,PC->Party->GetHP(Trial->Slot)),
                TEXT("party slot and injured HP preserved through round trip"));
            Check(Journal->GetTicketState()==ERainTicketState::Carried,TEXT("cafe retains the clue across travel"));
            if (Journal->StationCleared())
                Check(TestReturnTicketButton() && !Journal->ReturnTicket(),TEXT("station-first route closes through the cafe button once"));
            else
                Check(!ReturnTicketButton->GetVisibility().IsVisible() && !Journal->ReturnTicket(),TEXT("return waits for station investigation"));
            Check(PC->EnterCourtyard(),TEXT("courtyard remains reachable after workshop"));
            Next(EStep::CheckCourtyard);
            break;
        case EStep::CheckCourtyard:
            if (Elapsed<.8) return;
            Check(PC->IsInCourtyard() && Pawn && Pawn->CameraBoom->TargetArmLength>180.f,
                TEXT("original outdoor camera returns"));
            PC->SwitchPlayMode(EGamePlayMode::HubDialogue);
            Next(EStep::Finish);
            break;
        case EStep::Finish:
            if (Elapsed>.8) Finish();
            break;
        }
    }),.035f,true,1.f);
}
#endif
