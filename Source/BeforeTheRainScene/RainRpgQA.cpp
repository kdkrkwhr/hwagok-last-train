#include "RainPlayController.h"
#if WITH_EDITOR
#include "EngineUtils.h"
#include "Engine/World.h"
#include "RainStagePortal.h"
#include "RainParty.h"
#include "RainFriends.h"
#include "RainRpgCameraArm.h"
#include "Camera/PlayerCameraManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "TimerManager.h"
#include "UnrealClient.h"

void ARainPlayController::RunRpgQA()
{
    const auto Finish = [](bool bPassed, const TCHAR* Reason)
    {
        UE_LOG(LogTemp, Display, TEXT("RAIN_RPG_QA result=%s detail=%s"), bPassed ? TEXT("PASS") : TEXT("FAIL"), Reason);
        FPlatformMisc::RequestExitWithStatus(false, bPassed ? 0 : 1);
    };
    if (!Party || Party->NumMembers()!=1 || SelectPartyMember(1))
        return Finish(false, TEXT("only the original protagonist may be playable in RPG mode"));
    APawn* Member = GetPawn();
    if (!IsInCourtyard() || GetPlayMode()!=EGamePlayMode::ActionCombat || !Member || bShowMouseCursor)
        return Finish(false, TEXT("startup must directly possess the courtyard pawn"));
    TSet<FString> Seen;
    for (int32 Index=0; Index<RainFriends::Count; ++Index)
    {
        AActor* NPC = RainFriends::Find(*GetWorld(), Index);
        const FString Display = RainFriends::Name(Index).ToString();
        if (!NPC || NPC==Member || Seen.Contains(Display) || RainFriends::Line(Index).IsEmpty())
            return Finish(false, TEXT("15 distinct colocated NPC records are required"));
        Seen.Add(Display);
    }
    if (GetViewTarget()!=Member)
        return Finish(false, TEXT("startup follow camera must track the possessed pawn"));
    const FVector Expected = FRotator(0, GetControlRotation().Yaw, 0).Vector();
    MoveForward(1.f);
    if (!Member->ConsumeMovementInputVector().Equals(Expected,.01))
        return Finish(false, TEXT("movement must be relative to camera heading"));
    InteractPressed();
    if (GetPlayMode()!=EGamePlayMode::ActionCombat)
        return Finish(false, TEXT("F away from NPC must not switch mode"));
    ARainStagePortal* Cafe = nullptr;
    for (TActorIterator<ARainStagePortal> It(GetWorld()); It; ++It)
        if (It->Destination==ERainPortalDestination::Cafe && It->GetLevel()==GetWorld()->PersistentLevel) { Cafe=*It; break; }
    if (!Cafe) return Finish(false, TEXT("missing cafe interaction"));
    const FVector Location = Cafe->GetActorLocation() - FVector(0,0,22);
    const FRotator View(-16,37,0);
    Member->SetActorLocation(Location,false,nullptr,ETeleportType::ResetPhysics);
    SetControlRotation(View);
    if (!Cafe->CanInteract(Member)) return Finish(false, TEXT("could not approach cafe"));
    InteractPressed();
    if (GetPlayMode()!=EGamePlayMode::HubDialogue || !bShowMouseCursor)
        return Finish(false, TEXT("F at cafe should open dialogue"));
    const bool bSaved = CourtyardDialogueReturn.IsSet();
    const FVector Saved = bSaved ? CourtyardDialogueReturn->GetLocation() : FVector::ZeroVector;
    const FRotator SavedView = CourtyardDialogueView;
    InteractPressed();
    const bool bResumed = IsInCourtyard() && GetPlayMode()==EGamePlayMode::ActionCombat;
    const FVector Restored = GetPawn() ? GetPawn()->GetActorLocation() : FVector::ZeroVector;
    UE_LOG(LogTemp, Display, TEXT("RAIN_RPG_RESUME saved=%d resumed=%d expected=%s stored=%s restored=%s wantView=%s storedView=%s restoredView=%s"),
        bSaved, bResumed, *Location.ToCompactString(), *Saved.ToCompactString(), *Restored.ToCompactString(),
        *View.ToCompactString(), *SavedView.ToCompactString(), *GetControlRotation().ToCompactString());
    // Refreshing walking mode snaps a teleported test capsule to the floor. That is
    // desirable; sideways drift or losing the saved heading is not.
    if (!bSaved || !bResumed || !GetPawn() || FVector::Dist2D(Restored, Location)>1. ||
        FMath::Abs(Restored.Z - Location.Z)>6. || !GetControlRotation().Equals(View,.1))
        return Finish(false, TEXT("dialogue exit must restore position and view"));
    const double Retracted = URainRpgCameraArm::RecoverFraction(1., .3, 1.f/60);
    const double Revealed = URainRpgCameraArm::RecoverFraction(Retracted, 1., 1.f/60);
    if (Retracted != .3 || Revealed <= Retracted || Revealed >= 1.)
        return Finish(false, TEXT("camera must retract immediately and recover smoothly"));
    AActor* Friend = RainFriends::Find(*GetWorld(), 10);
    const FVector TowardCenter=Friend->GetActorForwardVector().GetSafeNormal2D();
    Member=GetPawn();
    Member->SetActorLocation(Friend->GetActorLocation()+TowardCenter*110+FVector(0,0,92), false, nullptr, ETeleportType::ResetPhysics);
    InteractPressed();
    if (ActiveFriend!=10 || GetPlayMode()!=EGamePlayMode::ActionCombat ||
        !GetStageTravelHint().ToString().Contains(RainFriends::Name(10).ToString()) ||
        !GetStageTravelHint().ToString().Contains(RainFriends::Line(10).ToString()))
        return Finish(false, TEXT("nearby NPC must speak without switching possession"));
    if (FParse::Param(FCommandLine::Get(), TEXT("RainFriendCapture")))
    {
        // Photograph this live interaction after the ordinary follow camera settles.
        GetWorldTimerManager().ClearTimer(DoorCutTimer);
        GetWorldTimerManager().ClearTimer(DoorRevealTimer);
        TravelDestination.Reset();
        SetViewTarget(Member);
        const FRotator Aim=(-TowardCenter).Rotation();
        SetControlRotation(FRotator(-11.,Aim.Yaw,0.));
        if (PlayerCameraManager) PlayerCameraManager->StopCameraFade();
        FTimerHandle Shot;
        GetWorldTimerManager().SetTimer(Shot, FTimerDelegate::CreateWeakLambda(this, [this]
        {
            FriendLineUntil=GetWorld()->GetTimeSeconds()+5.f;
            FScreenshotRequest::RequestScreenshot(TEXT("Hwagok-NPC-Conversation"), true, false, false, FIntRect(), true);
            FTimerHandle Exit;
            GetWorldTimerManager().SetTimer(Exit, FTimerDelegate::CreateWeakLambda(this, []
            {
                UE_LOG(LogTemp, Display, TEXT("RAIN_RPG_QA result=PASS detail=friend conversation screenshot"));
                FPlatformMisc::RequestExitWithStatus(false, 0);
            }), 1.2f, false);
        }), 1.6f, false);
        return;
    }
    return Finish(true, TEXT("solo protagonist, fifteen distinct NPCs, talk, cafe resume and camera recovery"));
}
#endif
