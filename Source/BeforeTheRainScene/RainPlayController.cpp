#include "RainPlayController.h"
#include "RainDialogueGameMode.h"
#include "RainActionCharacter.h"
#include "RainParty.h"
#include "RainStationEncounter.h"
#include "RainStagePortal.h"
#include "RainFriends.h"
#include "RainExitFourQuest.h"
#include "RainLastTrainPrologue.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/BoxComponent.h"
#include "Components/InputComponent.h"
#include "EngineUtils.h"
#include "Engine/DataTable.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerStart.h"
#include "RainRpgCameraArm.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/PackageName.h"
#include "Framework/Application/SlateApplication.h"
#include "RainMetroEntrance.inl"
#include "RainFriendMotion.inl"

void ARainWorldGameState::SetPlayMode(EGamePlayMode NewMode)
{
    if (!HasAuthority() || NewMode == PlayMode) return;
    const auto Previous = PlayMode;
    PlayMode = NewMode;
    OnRep_PlayMode(Previous);
}

void ARainWorldGameState::OnRep_PlayMode(EGamePlayMode Previous)
{
    OnPlayModeChanged.Broadcast(Previous, PlayMode);
}

void ARainWorldGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ARainWorldGameState, PlayMode);
}

ARainModeGate::ARainModeGate()
{
    Trigger = CreateDefaultSubobject<UBoxComponent>(TEXT("Doorway"));
    RootComponent = Trigger;
    Trigger->InitBoxExtent(FVector(85,120,145));
    Trigger->SetCollisionProfileName(TEXT("Trigger"));
    Trigger->SetCollisionResponseToAllChannels(ECR_Ignore);
    Trigger->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
    Trigger->SetGenerateOverlapEvents(true);
    SetActorHiddenInGame(true);
}

void ARainModeGate::NotifyActorBeginOverlap(AActor* Other)
{
    Super::NotifyActorBeginOverlap(Other);
    const auto* Character = Cast<ARainActionCharacter>(Other);
    auto* PC = Character ? Cast<ARainPlayController>(Character->GetController()) : nullptr;
    if (!PC || PC->IsRpgFlow() || PC->GetPawn() != Character || PC->GetPlayMode() != FromMode || FromMode == ToMode) return;
    // Possession changes collision. Finish the physics overlap notification first.
    GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this,
        [this, Player=TWeakObjectPtr<ARainPlayController>(PC), Member=TWeakObjectPtr<AActor>(Other)]
        {
            if (Player.IsValid() && Member.IsValid() && Player->GetPawn() == Member.Get() &&
                Player->GetPlayMode() == FromMode && Player->SwitchPlayMode(ToMode))
            {
                UE_LOG(LogTemp, Display, TEXT("RAIN_GATE actor=%s"), *GetName());
            }
        }));
}

ARainPlayController::ARainPlayController()
{
    bAutoManageActiveCameraTarget = false;
    Party = CreateDefaultSubobject<UPartyManagerComponent>(TEXT("PartyManager"));
}

void ARainPlayController::ConnectHub(ARainDialogueGameMode* Mode, AActor* Camera)
{
    if (!Mode || !Camera || !HasAuthority()) return;
    Hub = Mode;
    HubLens = Camera;
    bWorkshopAvailable = !WorkshopMap.IsNull() && FPackageName::DoesPackageExist(WorkshopMap.ToSoftObjectPath().GetLongPackageName());
    for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
    {
        if (It->ActorHasTag(TEXT("RainCourtyardStart"))) CourtyardStart=*It;
    }
    for (TActorIterator<ARainStagePortal> It(GetWorld());It;++It)
        if (It->Destination==ERainPortalDestination::Dungeon && !It->DungeonMap.IsNull()) {DungeonEntrance=*It;break;}
    // Keep the existing intro available for the old launch and scripted scenarios.
    const TCHAR* Args = FCommandLine::Get();
    bRpgFlow = true;
    for (const TCHAR* Legacy : {TEXT("RainLegacyIntro"), TEXT("RainFrameworkQA"), TEXT("RainComboQA"),
        TEXT("RainImpactQA"), TEXT("RainStationQA"), TEXT("RainPortalQA"), TEXT("RainWorkshopQA"),
        TEXT("RainChapterQA"), TEXT("RainChapterReverseQA"), TEXT("RainCastGalleryQA"),
        TEXT("RainCastGalleryBoth"), TEXT("VerifyRainDialogue"), TEXT("RainPortraitPreview"),
        TEXT("RainCastPreview"), TEXT("RainCastHeadshots"), TEXT("RainCastStability")})
        if (FParse::Param(Args, Legacy)) { bRpgFlow = false; break; }
    TArray<FName> ChosenRoster = Mode->PartyOrder;
    if (bRpgFlow && ChosenRoster.Num()>1) ChosenRoster.SetNum(1);
    UDataTable* PlayableStats=Mode->PartyStats;
    if (bRpgFlow && PlayableStats && !ChosenRoster.IsEmpty())
    {
        if (const auto* Template=PlayableStats->FindRow<FCharacterStatRow>(ChosenRoster[0],TEXT("RPG protagonist"),false))
        {
            FCharacterStatRow Solo=*Template;
            Solo.DisplayName=NSLOCTEXT("RainRPG","KimProtagonist","김씨");
            auto* LocalTable=NewObject<UDataTable>(this);
            LocalTable->RowStruct=FCharacterStatRow::StaticStruct();
            LocalTable->AddRow(ChosenRoster[0],Solo);
            PlayableStats=LocalTable;
        }
    }
    if (Party->Initialize(PlayableStats, ChosenRoster))
    {
        Party->OnVitalsChanged.AddUniqueDynamic(this,&ARainPlayController::PartyVitalsChanged);
        PartyPawns.SetNum(Party->NumMembers());
        // The hub shares the four action skins, so load their rigs while the café is on screen.
        if (CourtyardStart)
        {
            for (int32 Slot=0; Slot<Party->NumMembers(); ++Slot)
                AcquirePawn(Slot, CourtyardStart->GetActorTransform());
        }
    }
    if (!CourtyardStart || !DungeonEntrance || PartyPawns.IsEmpty())
        UE_LOG(LogTemp, Warning, TEXT("Rain travel requires a courtyard arrival, destination portal and valid roster."));
    SetViewTarget(Camera);
    if (bRpgFlow && CourtyardStart)
    {
        if (DungeonEntrance) DressMetroEntrance(*DungeonEntrance.Get());
        RainFriends::Spawn(*GetWorld(),*CourtyardStart);
        BindFriendMotion();
        if (!ARainExitFourQuest::Find(*GetWorld()))
        {
            FActorSpawnParameters QuestParams;
            QuestParams.ObjectFlags=RF_Transient;
            QuestParams.Owner=this;
            const FVector YardOrigin=CourtyardStart->GetActorLocation()+FVector(258,5,-96);
            if (auto* Quest=GetWorld()->SpawnActor<ARainExitFourQuest>(YardOrigin,FRotator::ZeroRotator,QuestParams))
                if (!Quest->Build()) Quest->Destroy();
        }
    }
#if WITH_EDITOR
    FString AvatarTrial;
    if (FParse::Value(Args,TEXT("RainAvatarQA="),AvatarTrial))
        GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this,[this,AvatarTrial]
        {
            RunAvatarSelectionQA(AvatarTrial.Equals(TEXT("male"),ESearchCase::IgnoreCase));
        }));
#endif
    const bool bExistingQA=FParse::Param(Args,TEXT("RainRpgQA")) ||
        FParse::Param(Args,TEXT("RainRpgJourneyQA")) || FParse::Param(Args,TEXT("RainSkipOpening"));
    FString RecordingDirectory;
    const bool bOpeningTrial=FParse::Param(Args,TEXT("RainOpeningQA")) ||
        FParse::Param(Args,TEXT("RainOpeningSkipQA")) || FParse::Value(Args,TEXT("RainOpeningRecord="),RecordingDirectory);
    if (!bRpgFlow || bExistingQA ||
        !((!bOpeningTrial && ShowAvatarSelection()) || StartLastTrainOpening()))
        StartCourtyardPlay();
#if WITH_EDITOR
    if (FParse::Param(Args,TEXT("RainOpeningQA")) || FParse::Param(Args,TEXT("RainOpeningSkipQA")))
    {
        GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this,[this]
        {
            bool bOpening=false;
            for (TActorIterator<AActor> It(GetWorld()); It; ++It)
                if (It->ActorHasTag(TEXT("RainLastTrainOpening"))) { bOpening=true; break; }
            if (!bOpening || IsInCourtyard())
            {
                UE_LOG(LogTemp,Display,TEXT("RAIN_RPG_QA result=FAIL detail=opening must precede the playable courtyard"));
                FPlatformMisc::RequestExitWithStatus(false,1);
                return;
            }
            if (GetPawn() || GetPlayMode()==EGamePlayMode::ActionCombat)
            {
                UE_LOG(LogTemp,Display,TEXT("RAIN_RPG_QA result=FAIL detail=opening must block player control"));
                FPlatformMisc::RequestExitWithStatus(false,1);
                return;
            }
            if (FParse::Param(FCommandLine::Get(),TEXT("RainOpeningSkipQA"))) JumpPressed();
        }));
    }
    if (FParse::Param(FCommandLine::Get(), TEXT("RainRpgQA"))) GetWorldTimerManager().SetTimerForNextTick(this,&ARainPlayController::RunRpgQA);
    if (FParse::Param(FCommandLine::Get(), TEXT("RainFrameworkQA"))) RunFrameworkQA();
    if (FParse::Param(FCommandLine::Get(), TEXT("RainComboQA")))
    {
        extern void StartRainComboQA(ARainPlayController*);
        StartRainComboQA(this);
    }
    if (FParse::Param(FCommandLine::Get(),TEXT("RainImpactQA")))
    {
        extern void StartRainImpactQA(ARainPlayController*);
        StartRainImpactQA(this);
    }
#endif
#if !UE_BUILD_SHIPPING
    if (FParse::Param(FCommandLine::Get(), TEXT("RainStationQA")) || FParse::Param(FCommandLine::Get(), TEXT("RainRpgJourneyQA")) ||
        FParse::Param(FCommandLine::Get(), TEXT("RainChapterReverseQA")))
    {
        extern void StartRainStationQA(ARainPlayController*);
        StartRainStationQA(this);
    }
    if (FParse::Param(FCommandLine::Get(), TEXT("RainPortalQA")))
    {
        extern void StartRainPortalQA(ARainPlayController*);
        StartRainPortalQA(this);
    }
#endif
}

bool ARainPlayController::StartLastTrainOpening()
{
    if (!IsLocalController() || !PartyPawns.IsValidIndex(0) || !IsValid(PartyPawns[0])) return false;
    FActorSpawnParameters Params;
    Params.Owner=this;
    Params.ObjectFlags=RF_Transient;
    LastTrainOpening=GetWorld()->SpawnActor<ARainLastTrainPrologue>(FVector(31000,25000,11000),FRotator::ZeroRotator,Params);
    if (!LastTrainOpening) return false;
    if (!LastTrainOpening->Play(*this,*PartyPawns[0]))
    {
        LastTrainOpening->Destroy();
        LastTrainOpening=nullptr;
        return false;
    }
    Hub->SetInterfaceMode(EGamePlayMode::ActionCombat);
    ApplyInput(EGamePlayMode::ActionCombat);
    return true;
}

void ARainPlayController::FinishLastTrainOpening(ARainLastTrainPrologue& Opening)
{
    if (LastTrainOpening!=&Opening) return;
    LastTrainOpening=nullptr;
    StartCourtyardPlay();
}

void ARainPlayController::StartCourtyardPlay()
{
    if (!bRpgFlow || !EnterCourtyard())
    {
        ApplyInput(EGamePlayMode::HubDialogue);
        Hub->SetInterfaceMode(EGamePlayMode::HubDialogue);
    }
    else
    {
        GetWorldTimerManager().ClearTimer(DoorCutTimer);
        GetWorldTimerManager().ClearTimer(DoorRevealTimer);
        TravelDestination.Reset();
        SetViewTarget(GetPawn());
        if (PlayerCameraManager)
        {
            PlayerCameraManager->StopCameraFade();
            PlayerCameraManager->SetGameCameraCutThisFrame();
        }
    }
}

EGamePlayMode ARainPlayController::GetPlayMode() const
{
    const auto* State = GetWorld() ? GetWorld()->GetGameState<ARainWorldGameState>() : nullptr;
    return State ? State->GetPlayMode() : EGamePlayMode::HubDialogue;
}

void ARainPlayController::ApplyInput(EGamePlayMode Mode)
{
    const bool bAction = Mode == EGamePlayMode::ActionCombat;
    bShowMouseCursor = !bAction;
    bEnableClickEvents = !bAction;
    if (!IsLocalController()) return;
    if (bRpgFlow) FlushPressedKeys(); // Do not carry movement across GameOnly and Slate focus.
    if (bAction)
    {
        FInputModeGameOnly Input;
        Input.SetConsumeCaptureMouseDown(false);
        SetInputMode(Input);
    }
    else
    {
        FInputModeGameAndUI Input;
        Input.SetHideCursorDuringCapture(false);
        Input.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
        SetInputMode(Input);
    }
    if (FSlateApplication::IsInitialized())
        FSlateApplication::Get().SetAllUserFocusToGameViewport(EFocusCause::SetDirectly);
}

void ARainPlayController::SetPawnParked(ARainActionCharacter* Member, bool bParked)
{
    if (bParked)
    {
        Member->CancelCombat();
        Member->StopJumping();
        Member->ConsumeMovementInputVector();
        Member->GetCharacterMovement()->StopMovementImmediately();
        Member->GetCharacterMovement()->DisableMovement();
    }
    Member->SetActorEnableCollision(!bParked);
    Member->SetActorHiddenInGame(bParked);
    Member->SetActorTickEnabled(!bParked);
    Member->GetCharacterMovement()->SetComponentTickEnabled(!bParked);
    Member->CameraBoom->SetComponentTickEnabled(!bParked);
}

ARainActionCharacter* ARainPlayController::AcquirePawn(int32 Slot, const FTransform& Transform)
{
    const FCharacterStatRow* Row = Party->GetStats(Slot);
    if (!Row || !Row->ActionClass || !PartyPawns.IsValidIndex(Slot)) return nullptr;
    if (IsValid(PartyPawns[Slot])) return PartyPawns[Slot];
    FActorSpawnParameters Params;
    Params.Owner = this;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Member = GetWorld()->SpawnActor<ARainActionCharacter>(Row->ActionClass, Transform, Params);
    if (!Member) return nullptr;
    if (!Member->ConfigurePartyMember(Party, Slot, *Row))
    {
        Member->Destroy();
        return nullptr;
    }
    // Fit the mesh and every attached outfit piece as one unit; the collision capsule and feet stay put.
    if (bRpgFlow) Member->GetMesh()->SetRelativeScale3D(FVector(.945f,.950f,1.f));
    SetPawnParked(Member, true);
    PartyPawns[Slot] = Member;
    return Member;
}

bool ARainPlayController::EnterActionAt(AActor* Start, float ViewPitch, bool bWorkshopCamera,
    const FTransform* ReturnTransform, const FRotator* ReturnView)
{
    if (!IsValid(Start)) return false;
    const int32 Slot = Party->GetActiveSlot();
    if (Party->GetHP(Slot) <= 0.f) return false;
    const FTransform Target = ReturnTransform ? *ReturnTransform : Start->GetActorTransform();
    auto* Member = AcquirePawn(Slot, Target);
    if (!Member) return false;
    const bool bMovingPossessedPawn=(GetPawn()==Member);
    Member->CancelCombat();
    Member->GetCharacterMovement()->StopMovementImmediately();
    Member->SetActorLocationAndRotation(Target.GetLocation(),FRotator(0.f,Target.Rotator().Yaw,0.f),false,nullptr,ETeleportType::ResetPhysics);
    SetPawnParked(Member,false);
    Possess(Member);
    if (GetPawn() != Member)
    {
        SetPawnParked(Member,true);
        return false;
    }
    Member->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    SetControlRotation(ReturnView ? *ReturnView : FRotator(ViewPitch, Target.Rotator().Yaw, 0.f));
    Member->SetWorkshopCamera(bWorkshopCamera);
    auto* Arm=Member->CameraBoom.Get();
    if (auto* FollowArm = Cast<URainRpgCameraArm>(Arm)) FollowArm->ResetRecovery();
    Arm->PreviousDesiredLoc=Arm->GetComponentLocation()+Arm->TargetOffset;
    Arm->PreviousArmOrigin=Arm->PreviousDesiredLoc;
    Arm->PreviousDesiredRot=Arm->GetTargetRotation();
    Arm->TickComponent(0.f,LEVELTICK_All,&Arm->PrimaryComponentTick);
    if (bMovingPossessedPawn && PlayerCameraManager)
    {
        GetWorldTimerManager().ClearTimer(DoorCutTimer);
        GetWorldTimerManager().ClearTimer(DoorRevealTimer);
        TravelDestination.Reset();
        SetViewTarget(Member);
        PlayerCameraManager->SetGameCameraCutThisFrame();
        PlayerCameraManager->StartCameraFade(1.f,0.f,ModeBlendTime,FLinearColor::Black);
    }
    else BlendToModeCamera(Member);
    return true;
}

void ARainPlayController::EnterHub()
{
    if (auto* Member = Cast<ARainActionCharacter>(GetPawn()))
    {
        UnPossess();
        SetPawnParked(Member,true);
        // Retain the outgoing silhouette for the first few frames of the doorway fade.
        DepartingMember=Member;
        Member->SetActorHiddenInGame(false);
    }
    BlendToModeCamera(HubLens);
    if (const auto* Row = Party->GetStats(Party->GetActiveSlot()))
        Hub->SetPartyPortrait(Party->GetActiveSlot(), Row);
}

void ARainPlayController::ConcealDepartingMember()
{
    if (DepartingMember.IsValid() && DepartingMember.Get()!=GetPawn())
        DepartingMember->SetActorHiddenInGame(true);
    DepartingMember.Reset();
}

void ARainPlayController::BlendToModeCamera(AActor* Destination)
{
    auto& Timers=GetWorldTimerManager();
    const bool bInterrupted=Timers.IsTimerActive(DoorCutTimer) || Timers.IsTimerActive(DoorRevealTimer);
    Timers.ClearTimer(DoorCutTimer);
    Timers.ClearTimer(DoorRevealTimer);
    TravelDestination=Destination;
    const bool bDistant=PlayerCameraManager &&
        FVector::DistSquared(PlayerCameraManager->GetCameraLocation(),Destination->GetActorLocation())>FMath::Square(MaskTravelBeyond);
    if (ModeBlendTime<=KINDA_SMALL_NUMBER || !PlayerCameraManager || (!bInterrupted && !bDistant))
    {
        SetViewTargetWithBlend(Destination,ModeBlendTime,VTBlend_Cubic,0.f,true);
        ConcealDepartingMember();
        TravelDestination.Reset();
        return;
    }
    // Fade out at the source. The actual view target interpolation runs only under black,
    // so the outside of the set is never a rendered transition frame.
    const float Out=ModeBlendTime*.30f, Crossing=ModeBlendTime*.18f, In=ModeBlendTime*.52f;
    const float Alpha=PlayerCameraManager->bEnableFading?PlayerCameraManager->FadeAmount:0.f;
    PlayerCameraManager->StartCameraFade(Alpha,1.f,Out,FLinearColor::Black,false,true);
    Timers.SetTimer(DoorCutTimer, FTimerDelegate::CreateWeakLambda(this,[this,Crossing,In] {
        if (!TravelDestination.IsValid() || !PlayerCameraManager) return;
        PlayerCameraManager->SetManualCameraFade(1.f,FLinearColor::Black,false);
        SetViewTargetWithBlend(TravelDestination.Get(),Crossing,VTBlend_Cubic,0.f,true);
        ConcealDepartingMember();
        GetWorldTimerManager().SetTimer(DoorRevealTimer,FTimerDelegate::CreateWeakLambda(this,[this,In] {
            if (!PlayerCameraManager || !TravelDestination.IsValid()) return;
            // Commit the destination before revealing even on a long shader-compilation frame.
            SetViewTarget(TravelDestination.Get());
            PlayerCameraManager->SetGameCameraCutThisFrame();
            PlayerCameraManager->StartCameraFade(1.f,0.f,In,FLinearColor::Black);
            TravelDestination.Reset();
        }),Crossing,false);
    }),Out,false);
}

bool ARainPlayController::SwitchPlayMode(EGamePlayMode NewMode)
{
    auto* State = GetWorld()->GetGameState<ARainWorldGameState>();
    if (!HasAuthority() || !Hub || !HubLens || !State || bChangingMode) return false;
    const EGamePlayMode Previous = State->GetPlayMode();
    if (Previous==EGamePlayMode::HubDialogue && NewMode==EGamePlayMode::ActionCombat) return RequestDungeon();
    if (Previous == NewMode) return true;
    TGuardValue<bool> Guard(bChangingMode,true);
    if (NewMode == EGamePlayMode::UIMenu)
    {
        if (bRpgFlow && GetNetMode()==NM_Standalone)
        {
            // Preserve the live state of puzzles and encounters under the modal menu.
            if (!GetWorld()->IsPaused())
            {
                if (!SetPause(true)) return false;
                bMenuOwnsPause=true;
            }
        }
        else if (IsStageLoading()) HideStreamedStages();
        BeforeMenu = Previous;
        if (auto* CurrentMember=Cast<ARainActionCharacter>(GetPawn()))
        {
            CurrentMember->StopJumping();
            if (!GetWorld()->IsPaused()) CurrentMember->CancelCombat();
        }
    }
    else if (Previous == EGamePlayMode::UIMenu && NewMode != BeforeMenu)
    {
        return false;
    }
    else if (Previous != EGamePlayMode::UIMenu)
    {
        if (NewMode == EGamePlayMode::HubDialogue)
        {
            EnterHub();
            ActiveStage=ERainStage::Cafe;
            HideStreamedStages(true);
        }
        else return false;
    }

    if (Previous==EGamePlayMode::UIMenu && bMenuOwnsPause)
    {
        if (GetWorld()->IsPaused() && !SetPause(false)) return false;
        bMenuOwnsPause=false;
    }
    State->SetPlayMode(NewMode);
    Hub->SetInterfaceMode(NewMode);
    ApplyInput(NewMode);
    UE_LOG(LogTemp,Display,TEXT("RAIN_MODE previous=%s current=%s slot=%d pawn=%s cursor=%d"),
        *UEnum::GetValueAsString(Previous),*UEnum::GetValueAsString(NewMode),Party->GetActiveSlot()+1,*GetNameSafe(GetPawn()),bShowMouseCursor);
    return true;
}

bool ARainPlayController::SelectPartyMember(int32 Slot)
{
    if (bRpgFlow && Slot != 0) return false;
    if (!HasAuthority() || bChangingMode || IsStageLoading() || !Hub || GetPlayMode() == EGamePlayMode::UIMenu) return false;
    const FCharacterStatRow* Row = Party->GetStats(Slot);
    if (GetPlayMode() == EGamePlayMode::HubDialogue)
    {
        if (Row && !Party->SelectSlot(Slot)) return false;
        return Hub->SetPartyPortrait(Slot,Row);
    }

    auto* Old = Cast<ARainActionCharacter>(GetPawn());
    if (!Old || !Row || Party->GetHP(Slot) <= 0.f) return false;
    if (Party->GetActiveSlot() == Slot) return true;
    TGuardValue<bool> Guard(bChangingMode,true);
    const FTransform Transform = Old->GetActorTransform();
    const FRotator View = GetControlRotation();
    const FVector Velocity = Old->GetVelocity();
    const auto MovementMode = Old->GetCharacterMovement()->MovementMode;
    const uint8 CustomMode = Old->GetCharacterMovement()->CustomMovementMode;
    const int32 JumpCount = Old->JumpCurrentCount;
    const FVector PendingInput = Old->GetPendingMovementInputVector();
    auto* Next = AcquirePawn(Slot, Transform);
    if (!Next) return false;
    Next->SetActorLocationAndRotation(Transform.GetLocation(),Transform.GetRotation(),false,nullptr,ETeleportType::ResetPhysics);
    Old->SetActorEnableCollision(false);
    SetPawnParked(Next,false);
    Possess(Next);
    if (GetPawn() != Next || !Party->SelectSlot(Slot))
    {
        SetPawnParked(Next,true);
        Old->SetActorEnableCollision(true);
        Possess(Old);
        Old->GetCharacterMovement()->SetMovementMode(MovementMode,CustomMode);
        Old->GetCharacterMovement()->Velocity=Velocity;
        SetControlRotation(View);
        return false;
    }
    SetPawnParked(Old,true);
    Next->GetCharacterMovement()->SetMovementMode(MovementMode,CustomMode);
    Next->GetCharacterMovement()->Velocity=Velocity;
    Next->JumpCurrentCount=JumpCount;
    Next->AddMovementInput(PendingInput,1.f,true);
    SetControlRotation(View);
    // A cached pawn may be kilometres from its last tag. Carry the boom's lag history
    // with the moving character before the new view target is sampled.
    Next->SetWorkshopCamera(IsInWorkshop());
    auto* NextArm=Next->CameraBoom.Get();
    if (auto* FollowArm = Cast<URainRpgCameraArm>(NextArm))
        FollowArm->CopyRecovery(Cast<URainRpgCameraArm>(Old->CameraBoom.Get()));
    NextArm->PreviousDesiredLoc=Old->CameraBoom->PreviousDesiredLoc;
    NextArm->PreviousArmOrigin=Old->CameraBoom->PreviousArmOrigin;
    NextArm->PreviousDesiredRot=Old->CameraBoom->PreviousDesiredRot;
    NextArm->TickComponent(0.f,LEVELTICK_All,&NextArm->PrimaryComponentTick);
    if (TravelDestination.IsValid()) TravelDestination=Next;
    else SetViewTarget(Next);
    Next->PlayTagEffect();
#if WITH_EDITOR
    if (bFrameworkQA)
    {
        bTransfersExact &= Transform.GetLocation().Equals(Next->GetActorLocation(),.01) &&
            Transform.GetRotation().Equals(Next->GetActorQuat(),.0001) && Velocity.Equals(Next->GetVelocity(),.01);
        if (Velocity.Size()>20.f) ++MovingTransfers;
    }
#endif
    UE_LOG(LogTemp,Display,TEXT("RAIN_PARTY_TAG slot=%d id=%s old=%s new=%s positionError=%.3f angleError=%.4f velocityError=%.3f speed=%.1f"),
        Slot+1,*Row->CharacterId.ToString(),*Old->GetName(),*Next->GetName(),
        FVector::Distance(Transform.GetLocation(),Next->GetActorLocation()),
        FMath::RadiansToDegrees(Transform.GetRotation().AngularDistance(Next->GetActorQuat())),
        FVector::Distance(Velocity,Next->GetVelocity()),Next->GetVelocity().Size());
    return true;
}

void ARainPlayController::ToggleMenu()
{
    if (LastTrainOpening) return;
    SwitchPlayMode(GetPlayMode() == EGamePlayMode::UIMenu ? BeforeMenu : EGamePlayMode::UIMenu);
}

void ARainPlayController::PartyVitalsChanged(int32 Slot,float HP,float Stamina)
{
    if (HP<=0.f && Slot==Party->GetActiveSlot() && GetPlayMode()==EGamePlayMode::ActionCombat)
        GetWorldTimerManager().SetTimerForNextTick(this,&ARainPlayController::ResolveActiveKnockout);
}

void ARainPlayController::ResolveActiveKnockout()
{
    if (GetPlayMode()!=EGamePlayMode::ActionCombat || Party->GetHP(Party->GetActiveSlot())>0.f) return;
    for (int32 Slot=0; Slot<Party->NumMembers(); ++Slot)
        if (Party->GetHP(Slot)>0.f && SelectPartyMember(Slot)) return;
    SwitchPlayMode(EGamePlayMode::HubDialogue);
}

void ARainPlayController::RestPartyAtHub()
{
    if (GetPlayMode()==EGamePlayMode::HubDialogue) Party->RestAtHub();
}

void ARainPlayController::TogglePlayMode()
{
    if (bRpgFlow) return; // Story and dungeon entry are local interactions, not mode shortcuts.
    if (IsStageLoading()) {HideStreamedStages();return;}
    if (GetPlayMode() != EGamePlayMode::UIMenu)
        SwitchPlayMode(GetPlayMode() == EGamePlayMode::HubDialogue ? EGamePlayMode::ActionCombat : EGamePlayMode::HubDialogue);
}

void ARainPlayController::SetupInputComponent()
{
    Super::SetupInputComponent();
    InputComponent->BindAction(TEXT("RainToggleMode"), IE_Pressed, this, &ARainPlayController::TogglePlayMode);
    InputComponent->BindAction(TEXT("RainMenu"), IE_Pressed, this, &ARainPlayController::ToggleMenu).bExecuteWhenPaused=true;
    InputComponent->BindAction(TEXT("RainJump"), IE_Pressed, this, &ARainPlayController::JumpPressed);
    InputComponent->BindAction(TEXT("RainJump"), IE_Released, this, &ARainPlayController::JumpReleased);
    InputComponent->BindAction(TEXT("RainDodge"), IE_Pressed, this, &ARainPlayController::DodgePressed);
    InputComponent->BindAction(TEXT("RainStrike"), IE_Pressed, this, &ARainPlayController::StrikePressed);
    InputComponent->BindAction(TEXT("RainSkill"), IE_Pressed, this, &ARainPlayController::SkillPressed);
    InputComponent->BindAction(TEXT("RainInteract"), IE_Pressed, this, &ARainPlayController::InteractPressed);
    for (int32 Slot=0; Slot<PartyInputActions.Num(); ++Slot)
    {
        FInputActionBinding Binding(PartyInputActions[Slot],IE_Pressed);
        Binding.ActionDelegate.GetDelegateForManualSet().BindUObject(this,&ARainPlayController::SelectInputSlot,Slot);
        InputComponent->AddActionBinding(MoveTemp(Binding));
    }
    InputComponent->BindAxis(TEXT("RainForward"),this,&ARainPlayController::MoveForward);
    InputComponent->BindAxis(TEXT("RainRight"),this,&ARainPlayController::MoveRight);
    InputComponent->BindAxis(TEXT("RainTurn"),this,&ARainPlayController::Turn);
    InputComponent->BindAxis(TEXT("RainLookUp"),this,&ARainPlayController::LookUp);
}

void ARainPlayController::SelectInputSlot(int32 Slot) { SelectPartyMember(Slot); }
void ARainPlayController::MoveForward(float Axis)
{
    if (Axis != 0.f && !bStageViewPrimed && GetPawn() && GetPlayMode() == EGamePlayMode::ActionCombat)
        GetPawn()->AddMovementInput(FRotator(0,GetControlRotation().Yaw,0).Vector(), Axis);
}
void ARainPlayController::MoveRight(float Axis)
{
    if (Axis != 0.f && !bStageViewPrimed && GetPawn() && GetPlayMode() == EGamePlayMode::ActionCombat)
        GetPawn()->AddMovementInput(FRotator(0,GetControlRotation().Yaw+90.f,0).Vector(), Axis);
}
void ARainPlayController::Turn(float Axis)
{
    if (!bStageViewPrimed && GetPlayMode() == EGamePlayMode::ActionCombat) AddYawInput(Axis);
}
void ARainPlayController::LookUp(float Axis)
{
    if (!bStageViewPrimed && GetPlayMode() == EGamePlayMode::ActionCombat) AddPitchInput(Axis);
}
void ARainPlayController::JumpPressed()
{
    if (LastTrainOpening) { LastTrainOpening->Skip(); return; }
    if (auto* C = Cast<ARainActionCharacter>(GetPawn()); C && !bStageViewPrimed && GetPlayMode() == EGamePlayMode::ActionCombat) C->Jump();
}
void ARainPlayController::JumpReleased()
{
    if (auto* C=Cast<ACharacter>(GetPawn())) C->StopJumping();
}
void ARainPlayController::DodgePressed()
{
    if (auto* C = Cast<ARainActionCharacter>(GetPawn()); C && !bStageViewPrimed && GetPlayMode() == EGamePlayMode::ActionCombat) C->TryDodge();
}
void ARainPlayController::StrikePressed()
{
    if (auto* C=Cast<ARainActionCharacter>(GetPawn()); C && IsInDungeon()) C->RequestAttack();
}
void ARainPlayController::SkillPressed()
{
    if (auto* C=Cast<ARainActionCharacter>(GetPawn()); C && IsInDungeon()) C->RequestSkill();
}

void ARainPlayController::EndPlay(const EEndPlayReason::Type Reason)
{
    if (AvatarSelection) CloseAvatarSelection();
    if (IsValid(LastTrainOpening)) LastTrainOpening->Destroy();
    for (const auto& Member : PartyPawns) if (IsValid(Member)) Member->Destroy();
    Super::EndPlay(Reason);
}

#include "RainAvatarSelection.inl"
