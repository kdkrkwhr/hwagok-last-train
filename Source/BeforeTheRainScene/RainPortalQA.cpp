#include "RainPlayController.h"

#if !UE_BUILD_SHIPPING
#include "RainActionCharacter.h"
#include "RainDialogueGameMode.h"
#include "RainParty.h"
#include "RainStagePortal.h"
#include "RainStageQAContent.h"
#include "RainStageScreenshot.h"
#include "RainStationEncounter.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Camera/CameraComponent.h"
#include "Components/ProgressBar.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputKeyEventArgs.h"
#include "RainCombatHUD.h"
#include "TimerManager.h"
#include "UnrealClient.h"

namespace
{
class FPortalTrial : public TSharedFromThis<FPortalTrial>
{
public:
    explicit FPortalTrial(ARainPlayController* Controller): PC(Controller) {}
    void Start()
    {
        PC->GetWorldTimerManager().SetTimer(Timer,FTimerDelegate::CreateLambda([Self=AsShared()]{ Self->Tick(); }),.12f,true,1.f);
    }
private:
    TWeakObjectPtr<ARainPlayController> PC;
    FTimerHandle Timer;
    int32 Step=0,Checks=0,Errors=0;
    double StepStart=0.;
    float Health=0.f;
    FVector WalkStart=FVector::ZeroVector, WalkDirection=FVector::ForwardVector;
    FRainStageScreenshot Screenshot;
    TWeakObjectPtr<AActor> ViewMarker;
    void Capture(const TCHAR* Name)
    {
        const auto Result=Screenshot.Poll(Name,*PC.Get(),ViewMarker.Get(),false);
        if (Result==ERainShotResult::Pending) return;
        Check(Result==ERainShotResult::Saved,Name);
        if (Result==ERainShotResult::Failed) { Done(); return; }
        Check(CheckRainStageShot(*PC.Get(),ViewMarker.Get(),Name,false),TEXT("Metro screenshot tracks pawn and shows the authored tunnel"));
        Next();
    }
    void Check(bool Value,const TCHAR* Message)
    {
        ++Checks;
        if (!Value) ++Errors;
        UE_LOG(LogTemp,Display,TEXT("RAIN_PORTAL_CHECK %s %s"),Value?TEXT("PASS"):TEXT("FAIL"),Message);
    }
    void Next() { ++Step; StepStart=PC->GetWorld()->GetTimeSeconds(); }
    void Done()
    {
        UE_LOG(LogTemp,Display,TEXT("RAIN_PORTAL_QA result=%s checks=%d failures=%d"),Errors?TEXT("FAIL"):TEXT("PASS"),Checks,Errors);
        PC->GetWorldTimerManager().ClearTimer(Timer);
    }
    void Press(FKey Key)
    {
        auto controller=PC;
        auto Send=[controller,Key](EInputEvent Event) {
            if(controller.IsValid()) controller->InputKey(FInputKeyEventArgs(GEngine->GameViewport->Viewport,FInputDeviceId::CreateFromInternalId(0),Key,Event,FPlatformTime::Cycles64()));
        };
        Send(IE_Pressed);
        FTimerHandle Release;
        PC->GetWorldTimerManager().SetTimer(Release,FTimerDelegate::CreateLambda([Send]{ Send(IE_Released); }),.07f,false);
    }
    bool WalkInto(ERainPortalDestination Destination)
    {
        for (TActorIterator<ARainStagePortal> It(PC->GetWorld());It;++It)
        {
            if (It->Destination!=Destination || !PC->GetPawn()) continue;
            const FVector Feet=It->GetActorLocation();
            PC->GetPawn()->SetActorLocation(Feet,false,nullptr,ETeleportType::TeleportPhysics);
            return true;
        }
        return false;
    }
    int32 DungeonActors() const
    {
        int32 Count=0;
        for(TActorIterator<ARainStationEncounter> It(PC->GetWorld());It;++It)
        {
            if(It->GetLevel()!=PC->GetWorld()->PersistentLevel && It->GetLevel()->GetOutermost()->GetName().Contains(TEXT("HaewonDungeon"))) ++Count;
        }
        return Count;
    }
    void FrameStation(FName Marker, bool bReverse)
    {
        ViewMarker.Reset();
        APawn* Pawn=PC->GetPawn();
        if (!Pawn) return;
        FRotator View=PC->GetControlRotation();
        if (bReverse) View.Yaw+=180.f;
        for (TActorIterator<AActor> It(PC->GetWorld()); It; ++It)
        {
            if (!It->ActorHasTag(Marker)) continue;
            ViewMarker=*It;
            View=It->GetActorRotation();
            Pawn->SetActorLocation(It->GetActorLocation(),false,nullptr,ETeleportType::TeleportPhysics);
            break;
        }
        Pawn->SetActorRotation(FRotator(0,View.Yaw,0));
        PC->SetControlRotation(View);
    }
    void Tick()
    {
        if(!PC.IsValid()) return;
        if ((Step==4 || Step==11) && PC->IsStageLoading()) { StepStart=PC->GetWorld()->GetTimeSeconds(); return; }
        const double Elapsed=PC->GetWorld()->GetTimeSeconds()-StepStart;
        if (Step && Step!=13 && Step!=15 && !PC->IsStageLoading() && Elapsed>60.) {Check(false,TEXT("timed out waiting for stage"));Done();return;}
        auto* Mode=PC->GetWorld()->GetAuthGameMode<ARainDialogueGameMode>();
        if (!Mode) { Check(false,TEXT("campaign game mode")); Done(); return; }
        switch (Step)
        {
        case 0:
            Check(Mode->IsDialogueVisible() && DungeonActors()==0,TEXT("café starts without battle actors"));
            Check(PC->EnterCourtyard(),TEXT("depart through café button action")); Next(); break;
        case 1:
            if (Elapsed<2.) break;
            Check(PC->IsInCourtyard() && !PC->IsInDungeon() && !Mode->IsCombatHUDVisible(),TEXT("courtyard permits exploration with combat HUD hidden"));
            if(auto* C=Cast<ARainActionCharacter>(PC->GetPawn()))
                Check(!C->RequestAttack() && !C->RequestSkill(),TEXT("safe area rejects combat inputs"));
            Check(!PC->CanUsePortal(),TEXT("arrival point outside interaction volumes"));
            FScreenshotRequest::RequestScreenshot(TEXT("RainTeaCourtyard"),true,false,false,FIntRect(),true);
            Press(EKeys::F);Next();break;
        case 2:
            if(Elapsed<.28) break;
            Check(PC->IsInCourtyard() && !PC->IsStageLoading(),TEXT("F outside portal has no effect"));
            Check(WalkInto(ERainPortalDestination::Dungeon),TEXT("authored courtyard entrance"));Next();break;
        case 3:
            if(Elapsed<.24) break;
            Check(PC->CanUsePortal(),TEXT("F is available only inside trigger"));
            Press(EKeys::F);Next();break;
        case 4:
            if(!PC->IsInDungeon() || Elapsed<1.2) break;
            Check(DungeonActors()==3,TEXT("three enemies in an independently streamed level"));
            for (TActorIterator<ARainStationEncounter> It(PC->GetWorld()); It; ++It)
            {
                const FRainStageQAContent Content(*It->GetLevel(),TEXT("/Game/ModularSubwayTunnels/"),TEXT("S_StationAir"));
                Check(Content.VisibleVendorMeshes>=100,TEXT("metro contains the visible vendor tunnel assembly"));
                Check(Content.bHasRoomTone,TEXT("metro has the authored looping station ambience"));
                break;
            }
            Check(Mode->IsCombatHUDVisible(),TEXT("combat HUD visible on entry"));
            Press(EKeys::Two);Next();break;
        case 5:
        {
            if(Elapsed<.6) break;
            Check(PC->Party->GetActiveSlot()==1,TEXT("tag on dungeon arrival"));
            PC->Party->ApplyDamage(1,7.f);
            Health=PC->Party->GetHP(1);
            Next();break;
        }
        case 6:
        {
            if(Elapsed<.55) break;
            TArray<UUserWidget*> Widgets;
            UWidgetBlueprintLibrary::GetAllWidgetsOfClass(PC.Get(),Widgets,URainCombatHUD::StaticClass(),true);
            auto* HUD=Widgets.IsEmpty()?nullptr:Widgets[0];
            auto* HP=HUD?Cast<UProgressBar>(HUD->GetWidgetFromName(TEXT("ActiveHealthBar"))):nullptr;
            const auto* Row=PC->Party->GetStats(1);
            Check(HUD && HUD->GetClass()->GetName()==TEXT("WBP_CombatHUD_C") && HP && Row && FMath::IsNearlyEqual(HP->GetPercent(),Health/Row->MaxHP,.02f),TEXT("WBP active health bar follows injured tag member"));
            Check(WalkInto(ERainPortalDestination::Courtyard),TEXT("station return portal in dungeon"));Next();break;
        }
        case 7:
            if(Elapsed<.24)break;
            Check(PC->CanUsePortal(),TEXT("station return volume interactable"));Press(EKeys::F);Next();break;
        case 8:
            if(!PC->IsInCourtyard() || DungeonActors()!=0 || Elapsed<.65)break;
            Check(PC->Party->GetActiveSlot()==1 && FMath::IsNearlyEqual(PC->Party->GetHP(1),Health) && !Mode->IsCombatHUDVisible(),TEXT("station hidden; persistent party and UI restored"));
            Check(WalkInto(ERainPortalDestination::Cafe),TEXT("physical café entrance"));Next();break;
        case 9:
            if(Elapsed<.24)break;
            Press(EKeys::F);Next();break;
        case 10:
            if(PC->GetPlayMode()!=EGamePlayMode::HubDialogue || Elapsed<.9)break;
            Check(Mode->IsDialogueVisible() && PC->bShowMouseCursor,TEXT("F restores dialogue and mouse at café"));Press(EKeys::Tab);Next();break;
        case 11:
        {
            if(!PC->IsInDungeon() || Elapsed<.8)break;
            const int32 Enemies=DungeonActors(), Slot=PC->Party->GetActiveSlot();
            const float CurrentHP=PC->Party->GetHP(1);
            UE_LOG(LogTemp,Display,TEXT("RAIN_PORTAL_REENTRY enemies=%d expected=3 slot=%d expected=1 hp=%.2f expected=%.2f"),Enemies,Slot,CurrentHP,Health);
            Check(Enemies==3 && Slot==1 && FMath::IsNearlyEqual(Health,CurrentHP),TEXT("Tab re-entry restores three enemies and original vitals"));
            if (!PC->GetPawn()) {Check(false,TEXT("possessed pawn at station arrival"));Done();return;}
            WalkStart=PC->GetPawn()->GetActorLocation();
            WalkDirection=FRotator(0,PC->GetControlRotation().Yaw,0).Vector();
            Next();break;
        }
        case 12:
        {
            auto* Pawn=Cast<ARainActionCharacter>(PC->GetPawn());
            if (!Pawn) {Check(false,TEXT("lost pawn walking into metro"));Done();return;}
            const double Progress=FVector::DotProduct(Pawn->GetActorLocation()-WalkStart,WalkDirection);
            if (Progress<115. && Elapsed<15.)
            {
                Pawn->AddMovementInput(WalkDirection);
                break;
            }
            const double Clearance=FVector::Dist(Pawn->FollowCamera->GetComponentLocation(),Pawn->CameraBoom->GetComponentLocation());
            Check(Progress>=115. && Pawn->GetCharacterMovement()->IsMovingOnGround(),TEXT("walked the arrival lane on the station floor"));
            Check(Clearance>95.,TEXT("station shoulder camera has clearance after walking"));
            UE_LOG(LogTemp,Display,TEXT("RAIN_METRO_ROUTE forwardCm=%.1f boomCm=%.1f"),Progress,Clearance);
            Pawn->GetCharacterMovement()->StopMovementImmediately();
            FrameStation(TEXT("RainMetroMainView"),false);Next();break;
        }
        case 13:
            if(Elapsed<1.4)break;
            Capture(TEXT("RainMetroMain"));break;
        case 14:
            if(Elapsed<.3)break;
            FrameStation(TEXT("RainMetroReverseView"),true);Next();break;
        case 15:
            if(Elapsed<1.4)break;
            Capture(TEXT("RainMetroReverse"));break;
        case 16:
            if(Elapsed<.3)break;
            Press(EKeys::Tab);Next();break;
        default:
            if(Elapsed<.8)break;
            Check(PC->GetPlayMode()==EGamePlayMode::HubDialogue && !Mode->IsCombatHUDVisible() && !PC->GetPawn(),TEXT("Tab returns to café"));
            Done();break;
        }
    }
};
}

void StartRainPortalQA(ARainPlayController* Controller)
{
    MakeShared<FPortalTrial>(Controller)->Start();
}
#endif
