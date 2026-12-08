#include "RainPlayController.h"
#include "RainStagePortal.h"
#include "RainFriends.h"
#include "RainExitFourQuest.h"
#include "RainCourtyardView.h"
#include "RainEncounterJournal.h"
#include "RainStageRendering.h"
#include "Camera/PlayerCameraManager.h"
#include "RainActionCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "RainDialogueGameMode.h"
#include "RainParty.h"
#include "Engine/LevelStreamingDynamic.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"
#include "TimerManager.h"

#define LOCTEXT_NAMESPACE "RainStageTravel"

ARainStagePortal* ARainPlayController::NearbyPortal() const
{
    if (GetPlayMode()!=EGamePlayMode::ActionCombat || !GetPawn() || IsStageLoading()) return nullptr;
    const ULevel* Level=GetWorld()->PersistentLevel;
    if (IsInDungeon()) Level=DungeonStream ? DungeonStream->GetLoadedLevel() : nullptr;
    else if (IsInWorkshop()) Level=WorkshopStream ? WorkshopStream->GetLoadedLevel() : nullptr;
    else if (!IsInCourtyard()) return nullptr;
    for (TActorIterator<ARainStagePortal> It(GetWorld()); It; ++It)
    {
        if (It->GetLevel()==Level && It->CanInteract(GetPawn())) return *It;
    }
    return nullptr;
}

bool ARainPlayController::CanUsePortal() const { return NearbyPortal()!=nullptr; }

bool ARainPlayController::IsAtWorkshopBook() const
{
    return IsInWorkshop() && GetPlayMode()==EGamePlayMode::ActionCombat && !IsStageLoading() &&
        GetPawn() && WorkshopBookArea.IsValid() && WorkshopBookArea->IsOverlappingActor(GetPawn());
}

FText ARainPlayController::GetStageTravelHint() const
{
    if (IsStageLoading())
        return PendingStream==WorkshopStream ? LOCTEXT("LoadingWorkshop","장난감 공방으로 이동 중…")
            : LOCTEXT("LoadingStation","화곡역으로 이동 중…");
    if (bStageTravelError) return LOCTEXT("StageRetry","장소를 준비하지 못했습니다. 다시 이동해 주세요.");
    if (bRpgFlow && IsInCourtyard() && GetPawn())
        if (const auto* Quest=ARainExitFourQuest::Find(*GetWorld()))
        {
            const FText PuzzleHint=Quest->Hint(*GetPawn());
            if (!PuzzleHint.IsEmpty()) return PuzzleHint;
        }
    if (const auto* Portal=NearbyPortal())
    {
        switch (Portal->Destination)
        {
        case ERainPortalDestination::Cafe:
            if (bRpgFlow && IsInCourtyard()) return LOCTEXT("RpgTalk", "F  ·  책방에서 대화하기");
            return LOCTEXT("CafeDoor","F  ·  카페로 돌아가기");
        case ERainPortalDestination::Dungeon: return LOCTEXT("StationDoor","F  ·  화곡역으로 들어가기");
        case ERainPortalDestination::Courtyard: return LOCTEXT("CourtyardDoor","F  ·  마당으로 돌아가기");
        }
    }
    if (IsInWorkshop())
    {
        const auto State=GetWorld()->GetSubsystem<URainEncounterJournal>()->GetTicketState();
        if (IsAtWorkshopBook())
        {
            if (State==ERainTicketState::InWorkshop) return LOCTEXT("ReadBook","F  ·  펼쳐진 책 살펴보기");
            if (State==ERainTicketState::Carried) return LOCTEXT("ReadTicket","책 사이에 낡은 승차권이 있었다. 행선지는 ‘화곡역’이다.");
        }
        if (State==ERainTicketState::InWorkshop) return LOCTEXT("FindBook","작업대 옆 책장에서 펼쳐진 책을 찾아보세요.");
        return LOCTEXT("WorkshopHelp","장난감 공방   ·   출입문에서 F로 카페 복귀");
    }
    if (bRpgFlow && IsInCourtyard() && GetPawn())
    {
        if (ActiveFriend!=INDEX_NONE && GetWorld()->GetTimeSeconds()<FriendLineUntil && RainFriends::Nearby(*GetPawn())==ActiveFriend)
        {
            const auto* Quest=ARainExitFourQuest::Find(*GetWorld());
            const FText QuestLine=Quest ? Quest->SearchFriendLine(ActiveFriend) : FText::GetEmpty();
            return FText::Format(LOCTEXT("FriendSpeechRole", "{0}  ·  {1}\n{2}"), RainFriends::Name(ActiveFriend),
                RainFriends::Role(ActiveFriend), QuestLine.IsEmpty() ? RainFriends::Line(ActiveFriend) : QuestLine);
        }
        if (const int32 Index=RainFriends::Nearby(*GetPawn()); Index!=INDEX_NONE)
            return FText::Format(LOCTEXT("TalkToFriend", "F  ·  {0}에게 말 걸기"), RainFriends::Name(Index));
    }
    if (bRpgFlow) return LOCTEXT("RpgCourtyardHelp", "WASD 이동  ·  마우스 시점  ·  가까이에서 F로 대화");
    return LOCTEXT("CourtyardHelp","화곡역 표식 앞에서 F   ·   카페로 돌아가기 Tab");
}

void ARainPlayController::InteractPressed()
{
    if (LastTrainOpening!=nullptr) return;
    if (bChangingMode || IsStageLoading()) return;
    if (bRpgFlow && GetPlayMode()==EGamePlayMode::HubDialogue && CourtyardDialogueReturn.IsSet())
    {
        EnterCourtyard();
        return;
    }
    if (bRpgFlow && IsInCourtyard() && GetPawn())
        if (auto* Quest=ARainExitFourQuest::Find(*GetWorld()); Quest && Quest->Interact(*GetPawn()))
        {
            ActiveFriend=INDEX_NONE;
            return;
        }
    if (const auto* Portal=NearbyPortal())
    {
        UE_LOG(LogTemp,Display,TEXT("RAIN_INTERACT destination=%s"),*UEnum::GetValueAsString(Portal->Destination));
        switch (Portal->Destination)
        {
        case ERainPortalDestination::Dungeon: RequestDungeon(); break;
        case ERainPortalDestination::Courtyard: EnterCourtyard(); break;
        case ERainPortalDestination::Cafe:
            if (bRpgFlow && IsInCourtyard())
            {
                CourtyardDialogueReturn = GetPawn()->GetActorTransform();
                CourtyardDialogueView = GetControlRotation();
            }
            if (!SwitchPlayMode(EGamePlayMode::HubDialogue)) CourtyardDialogueReturn.Reset();
            break;
        }
    }
    else if (bRpgFlow && IsInCourtyard() && GetPawn())
    {
        ActiveFriend = RainFriends::Nearby(*GetPawn());
        if (ActiveFriend!=INDEX_NONE)
        {
            FriendLineUntil=GetWorld()->GetTimeSeconds()+6.f;
            if (auto* Quest=ARainExitFourQuest::Find(*GetWorld())) Quest->HeardFriend(ActiveFriend);
        }
    }
    else if (IsAtWorkshopBook())
    {
        GetWorld()->GetSubsystem<URainEncounterJournal>()->TakeTicket();
    }
}

void ARainPlayController::HideStreamedStages(bool bAfterCameraBlend)
{
    const bool bRestore=bStageViewPrimed;
    bStageViewPrimed=false;
    PendingStream=nullptr;
    StageSurfaces.Reset();
    GetWorldTimerManager().ClearTimer(StageLoadWatch);
    if (bRestore)
    {
        if (IsInCourtyard()) EnterActionAt(CourtyardStart,CourtyardStart->GetActorRotation().Pitch);
        else EnterHub();
    }
    if (Hub) Hub->SetTravelCover(false);
    auto HideInactive=[this] {
        if (DungeonStream && DungeonStream!=PendingStream && ActiveStage!=ERainStage::Dungeon)
            DungeonStream->SetShouldBeVisible(false);
        if (WorkshopStream && WorkshopStream!=PendingStream && !IsInWorkshop())
            WorkshopStream->SetShouldBeVisible(false);
    };
    if (bAfterCameraBlend && TravelDestination.IsValid() && ModeBlendTime>0.f)
    {
        FTimerHandle Timer;
        GetWorldTimerManager().SetTimer(Timer,FTimerDelegate::CreateWeakLambda(this,HideInactive),ModeBlendTime,false);
    }
    else HideInactive();
}

void ARainPlayController::ActivateWalkableStage(ERainStage Stage)
{
    ActiveStage=Stage;
    if (auto* CourtyardPawn=Cast<ARainActionCharacter>(GetPawn()); CourtyardPawn && CourtyardPawn->FollowCamera)
    {
        if (Stage==ERainStage::Courtyard)
            RainCourtyardView::Apply(*CourtyardPawn->FollowCamera);
        else
            CourtyardPawn->FollowCamera->PostProcessSettings.AutoExposureBias=-1.f;
    }
    ActiveFriend=INDEX_NONE;
    bStageTravelError=false;
    HideStreamedStages();
    GetWorld()->GetGameState<ARainWorldGameState>()->SetPlayMode(EGamePlayMode::ActionCombat);
    Hub->SetInterfaceMode(EGamePlayMode::ActionCombat);
    ApplyInput(EGamePlayMode::ActionCombat);
}

bool ARainPlayController::EnterCourtyard()
{
    if (!HasAuthority() || !GetWorld()->GetGameState<ARainWorldGameState>() || !Hub || !CourtyardStart ||
        bChangingMode || IsStageLoading() || GetPlayMode()==EGamePlayMode::UIMenu) return false;
    TGuardValue<bool> Guard(bChangingMode,true);
    const bool bResumeDialogue = bRpgFlow && CourtyardDialogueReturn.IsSet() &&
        GetPlayMode()==EGamePlayMode::HubDialogue;
    if (!EnterActionAt(CourtyardStart, CourtyardStart->GetActorRotation().Pitch, false,
        bResumeDialogue ? &CourtyardDialogueReturn.GetValue() : nullptr,
        bResumeDialogue ? &CourtyardDialogueView : nullptr)) return false;
    CourtyardDialogueReturn.Reset();
    ActivateWalkableStage(ERainStage::Courtyard);
    UE_LOG(LogTemp,Display,TEXT("RAIN_STAGE place=courtyard active=%d"),Party->GetActiveSlot());
    return true;
}

bool ARainPlayController::EnterWorkshop()
{
    return bWorkshopAvailable && ActiveStage==ERainStage::Cafe && RequestStreamedStage(ERainStage::Workshop);
}

bool ARainPlayController::RequestDungeon()
{
    return DungeonEntrance && !DungeonEntrance->DungeonMap.IsNull() && RequestStreamedStage(ERainStage::Dungeon);
}

bool ARainPlayController::RequestStreamedStage(ERainStage Destination)
{
    if (!HasAuthority() || !Hub || bChangingMode || GetPlayMode()==EGamePlayMode::UIMenu ||
        Party->GetHP(Party->GetActiveSlot())<=0.f) return false;
    const bool bWorkshop=Destination==ERainStage::Workshop;
    auto& Stream=bWorkshop ? WorkshopStream : DungeonStream;
    if (IsStageLoading()) return PendingStream==Stream;
    const auto& Map=bWorkshop ? WorkshopMap : DungeonEntrance->DungeonMap;
    if (!Stream || Stream->GetLevelStreamingState()==ELevelStreamingState::FailedToLoad)
    {
        if (Stream) Stream->SetIsRequestingUnloadAndRemoval(true);
        bool bSuccess=false;
        Stream=ULevelStreamingDynamic::LoadLevelInstanceBySoftObjectPtr(this,Map,
            bWorkshop ? WorkshopStreamOffset : DungeonStreamOffset,FRotator::ZeroRotator,bSuccess);
        if (!bSuccess || !Stream)
        {
            UE_LOG(LogTemp,Warning,TEXT("Could not stream stage %s"),*Map.ToString());
            return false;
        }
    }
    PendingStream=Stream;
    bStageTravelError=false;
    StageRequestTime=FPlatformTime::Seconds();
    Stream->SetShouldBeLoaded(true);
    Stream->SetShouldBeVisible(true);
    GetWorldTimerManager().SetTimer(StageLoadWatch,this,&ARainPlayController::CompleteStageEntry,.035f,true);
    return true;
}

void ARainPlayController::CompleteStageEntry()
{
    if (!IsStageLoading() || bChangingMode) return;
    if (PendingStream->GetLevelStreamingState()==ELevelStreamingState::FailedToLoad ||
        FPlatformTime::Seconds()-StageRequestTime>(WITH_EDITOR ? 420. : 120.))
    {
        UE_LOG(LogTemp,Warning,TEXT("Stage could not finish loading or rendering: %s"),*PendingStream->GetWorldAssetPackageName());
        bStageTravelError=true;
        HideStreamedStages();
        return;
    }
    // A warmed instance may still be removing its actors when the player turns
    // around. Wait for the new add-to-world operation to finish before possession.
    if (PendingStream->GetLevelStreamingState()!=ELevelStreamingState::LoadedVisible) return;
    ULevel* Level=PendingStream->GetLoadedLevel();
    if (!Level || !Level->bIsVisible || Level->bIsBeingRemoved ||
        Level->GetPendingVisibilityState()!=ELevelPendingVisibilityState::None) return;
    if (bStageViewPrimed) { FinishStageReveal(); return; }
    const bool bWorkshop=PendingStream==WorkshopStream;
    const FName ArrivalTag=bWorkshop ? FName(TEXT("RainWorkshopStart")) : ActionStartTag;
    APlayerStart* Start=nullptr;
    bool bHasExit=!bWorkshop;
    if (bWorkshop) WorkshopBookArea.Reset();
    for (AActor* Actor : Level->Actors)
    {
        if (!IsValid(Actor)) continue;
        if (bWorkshop && Actor->ActorHasTag(WorkshopBookTag)) WorkshopBookArea=Actor;
        if (auto* Marker=Cast<APlayerStart>(Actor); Marker && (Marker->ActorHasTag(ArrivalTag) || Marker->PlayerStartTag==ArrivalTag))
            Start=Marker;
        if (auto* Door=Cast<ARainStagePortal>(Actor); Door && Door->ActorHasTag(TEXT("RainWorkshopExit")) && Door->Destination==ERainPortalDestination::Cafe)
            bHasExit=true;
    }
    if (Start && !Start->HasActorBegunPlay()) return;
    TGuardValue<bool> Guard(bChangingMode,true);
    if (!Start || !bHasExit || !GetWorld()->GetGameState<ARainWorldGameState>() ||
        !EnterActionAt(Start,bWorkshop ? Start->GetActorRotation().Pitch : DungeonEntrance->DungeonArrivalViewPitch,bWorkshop))
    {
        UE_LOG(LogTemp,Warning,TEXT("Cannot enter %s. Check arrival %s, return doorway, and active party member."),
            *Level->GetOutermost()->GetName(),*ArrivalTag.ToString());
        bStageTravelError=true;
        HideStreamedStages();
        return;
    }
    // Leave the actual destination rendering below Slate while PSOs and scene
    // proxies arrive. A black camera fade alone can skip scene rendering.
    Hub->SetTravelCover(true);
    GetWorldTimerManager().ClearTimer(DoorCutTimer);
    GetWorldTimerManager().ClearTimer(DoorRevealTimer);
    TravelDestination.Reset();
    ConcealDepartingMember();
    SetViewTarget(GetPawn());
    if (PlayerCameraManager)
    {
        PlayerCameraManager->StopCameraFade();
        PlayerCameraManager->SetGameCameraCutThisFrame();
    }
    bStageViewPrimed=true;
    StageViewStartTime=GetWorld()->GetTimeSeconds();
    StageReadySince=0.;
    LastStageRenderReport=0.;
    CollectRainStageSurfaces(*Level,Start->GetActorLocation(),bWorkshop,StageSurfaces);
    UE_LOG(LogTemp,Display,TEXT("RAIN_STAGE_PRIME map=%s candidateSurfaces=%d"),*Level->GetOutermost()->GetName(),StageSurfaces.Num());
}

void ARainPlayController::FinishStageReveal()
{
    const auto* Member=Cast<ARainActionCharacter>(GetPawn());
    int32 Framed=0,Drawn=0,DistinctDrawn=0,Resident=0;
    const bool bSurfacesReady=RainStageSurfacesReady(*this,StageSurfaces,StageViewStartTime,Framed,Drawn,&DistinctDrawn,&Resident);
    const float Recent=FMath::Max(StageViewStartTime,GetWorld()->GetTimeSeconds()-.6f);
    const bool bPawnReady=Member && GetViewTarget()==Member && Member->GetMesh()->GetSceneProxy() &&
        !Member->GetMesh()->IsPSOPrecaching() && Member->GetMesh()->GetLastRenderTimeOnScreen()>Recent;
    // The global cache includes materials for other maps. Once the camera has drawn
    // this stage's own ready proxies, unrelated background compilation can continue.
    const bool bWorkshop=PendingStream==WorkshopStream;
    const bool bDrawCoverage=bWorkshop ? Drawn*5>=Framed*4 : Drawn*3>=Framed;
    const bool bViewReady=DistinctDrawn>=6 && Resident*10>=Framed*9 && bDrawCoverage;
    const bool bCacheReady=DistinctDrawn>=3 && !RainStagePSOsPending();
    const double Now=FPlatformTime::Seconds();
    if (!bPawnReady || !bSurfacesReady || (!bViewReady && !bCacheReady))
    {
        if (Now-LastStageRenderReport>10.)
        {
            UE_LOG(LogTemp,Display,TEXT("RAIN_STAGE_WAIT framed=%d resident=%d rendered=%d distinct=%d pso=%d shaderCache=%u pawnRendered=%d"),
                Framed,Resident,Drawn,DistinctDrawn,PipelineStateCache::GetNumActivePipelinePrecompileTasks(),FShaderPipelineCache::NumPrecompilesRemaining(),bPawnReady);
            LastStageRenderReport=Now;
        }
        StageReadySince=0.;
        return;
    }
    if (!StageReadySince) { StageReadySince=Now; StageReadyFrame=GFrameCounter; }
    if (Now-StageReadySince<.6 || GFrameCounter-StageReadyFrame<8) return;
    const FString Map=PendingStream->GetWorldAssetPackageName();
    bStageViewPrimed=false;
    ActivateWalkableStage(bWorkshop ? ERainStage::Workshop : ERainStage::Dungeon);
    if (PlayerCameraManager) PlayerCameraManager->StartCameraFade(1.f,0.f,.3f,FLinearColor::Black);
    UE_LOG(LogTemp,Display,TEXT("RAIN_STAGE_REVEAL %s projected=%d resident=%d rendered=%d distinct=%d pso=%d shaderCache=%u seconds=%.1f"),
        *Map,Framed,Resident,Drawn,DistinctDrawn,PipelineStateCache::GetNumActivePipelinePrecompileTasks(),FShaderPipelineCache::NumPrecompilesRemaining(),Now-StageRequestTime);
    UE_LOG(LogTemp,Display,TEXT("RAIN_STAGE place=%s map=%s active=%d"),bWorkshop ? TEXT("workshop") : TEXT("dungeon"),
        *Map,Party->GetActiveSlot());
}
#undef LOCTEXT_NAMESPACE
