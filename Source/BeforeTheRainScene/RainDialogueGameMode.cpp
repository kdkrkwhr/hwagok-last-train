#include "RainDialogueGameMode.h"
#include "RainCastBrowser.h"
#include "RainCastGallery.h"
#include "RainCombatHUD.h"
#include "CasualHeroine.h"
#include "RainPlayController.h"
#include "RainFriends.h"
#include "RainExitFourQuest.h"
#include "RainParty.h"
#include "RainEncounterJournal.h"
#include "RainStationEncounter.h"
#include "Components/AudioComponent.h"
#include "CollisionQueryParams.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "InputKeyEventArgs.h"
#include "RainHeroine.h"
#include "Animation/AnimSequence.h"
#include "Engine/SkeletalMesh.h"
#include "Components/SkeletalMeshComponent.h"
#if WITH_EDITOR
#include "AssetCompilingManager.h"
#include "ContentStreaming.h"
#endif

#include "Brushes/SlateRoundedBoxBrush.h"
#include "CineCameraActor.h"
#include "CineCameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Styling/CoreStyle.h"
#include "TimerManager.h"
#include "UnrealClient.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SWeakWidget.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "RainDialogue"

ARainDialogueGameMode::ARainDialogueGameMode()
{
    DefaultPawnClass = nullptr;
    PlayerControllerClass = ARainPlayController::StaticClass();
    GameStateClass = ARainWorldGameState::StaticClass();
}

void ARainDialogueGameMode::BeginPlay()
{
    Super::BeginPlay();
    GetWorldTimerManager().SetTimerForNextTick(this, &ARainDialogueGameMode::ConnectScene);
}

void ARainDialogueGameMode::ConnectScene()
{
    auto* Controller = Cast<ARainPlayController>(GetWorld()->GetFirstPlayerController());
    ACineCameraActor* Camera = nullptr;
    for (TActorIterator<ACineCameraActor> It(GetWorld()); It; ++It)
    {
        if (It->ActorHasTag(DialogueLensTag)) { Camera = *It; break; }
    }
    for (TActorIterator<ARainHeroine> It(GetWorld()); It; ++It)
        if (!It->ActorHasTag(TEXT("RainNpcPortrait"))) { Heroine = *It; break; }
    if (!Controller || !Camera || !Heroine || !Heroine->HasPortraitRig())
    {
        UE_LOG(LogTemp, Error, TEXT("Rain dialogue: missing portrait lens, imported rig, animation BP or voice data."));
        return;
    }
    Performance = NewObject<USeatedPerformanceComponent>(Heroine);
    Heroine->AddInstanceComponent(Performance);
    Performance->RegisterComponent();
    Performance->OnSpeechCue.AddDynamic(this, &ARainDialogueGameMode::ShowResponse);
    auto* Lens = Camera->GetCineCameraComponent();
    Heroine->SetLens(Lens);
    const FVector Eyes = Heroine->EyeMidpoint();
    const float Distance = FVector::DotProduct(Eyes-Lens->GetComponentLocation(), Lens->GetForwardVector());
    FCameraFocusSettings Focus = Lens->FocusSettings;
    Focus.FocusMethod = ECameraFocusMethod::Manual;
    Focus.ManualFocusDistance = Distance;
    Focus.bSmoothFocusChanges = false;
    Lens->SetFocusSettings(Focus);
    if (auto* Cafe=Cast<ACasualHeroine>(Heroine))
    {
        Cafe->PreparePreview();
        Cafe->SetPreviewIndex(0);
#if WITH_EDITOR
        if (FParse::Param(FCommandLine::Get(),TEXT("RainCastPreview")))
        {
            FAssetCompilingManager::Get().FinishAllCompilation();
            IStreamingManager::Get().StreamAllResources(0.f);
            // Route the same number keys the player uses through the input stack.
            // Exercise a wrap back to Seoyeon after the fourth portrait.
            for (int32 Step=0;Step<5;++Step)
            {
                const FKey Keys[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four};
                const FKey Key=Keys[Step%4];
                FTimerHandle Press,Release,Capture;
                auto input=[Controller,Key](EInputEvent Event){
                    Controller->InputKey(FInputKeyEventArgs(GEngine->GameViewport->Viewport,
                        FInputDeviceId::CreateFromInternalId(0),Key,Event,FPlatformTime::Cycles64()));
                };
                const float At=1.f+Step*3.f+(FParse::Param(FCommandLine::Get(),TEXT("RainCastHeadshots"))?10.f:0.f);
                GetWorldTimerManager().SetTimer(Press,FTimerDelegate::CreateWeakLambda(this,[input]{input(IE_Pressed);}),At,false);
                GetWorldTimerManager().SetTimer(Release,FTimerDelegate::CreateWeakLambda(this,[input]{input(IE_Released);}),At+.15f,false);
                if (FParse::Param(FCommandLine::Get(),TEXT("RainCastStability")))
                {
                    for (int32 Sample=0;Sample<3;++Sample)
                    {
                        const float Offset[]={.28f,.83f,2.62f};
                        FTimerHandle Frame;
                        GetWorldTimerManager().SetTimer(Frame,FTimerDelegate::CreateWeakLambda(this,[Step,Sample]{
                            FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("CastMotion%d_%d"),Step+1,Sample),true,false,false,FIntRect(),true);
                        }),At+Offset[Sample],false);
                    }
                }
                GetWorldTimerManager().SetTimer(Capture,FTimerDelegate::CreateWeakLambda(this,[this,Cafe,Lens,Step]{
                    for (int32 Side=0;Side<2;++Side)
                    {
                        const auto Eye=Cafe->GetSkeletalMeshComponent()->GetSocketLocation(Cafe->EyeBone(Side));
                        const auto ToLens=(Lens->GetComponentLocation()-Eye).GetSafeNormal();
                        const double Error=FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(ToLens,Cafe->EvaluatedGaze(Side)),-1.,1.)));
                        UE_LOG(LogTemp,Display,TEXT("RAIN_CAST_CHECK step=%d lens=%.1f f/%.1f eyeMiss=%.3f"),Step,Lens->CurrentFocalLength,Lens->CurrentAperture,Error);
                    }
                    FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("CafeCast%d"),Step+1),true,false,false,FIntRect(),true);
                }),At+1.35f,false);
            }
        }
#endif
    }
    auto* Mesh = Heroine->GetSkeletalMeshComponent();
    UE_LOG(LogTemp, Display, TEXT("RAIN_PORTRAIT mesh=%s abp=%s idle=%s lens=%.1f f/%.1f focus=%.1f eyes=%s"),
        *GetNameSafe(Heroine->CharacterMesh), *GetNameSafe(Mesh->GetAnimInstance()->GetClass()), *GetNameSafe(Heroine->Idle),
        Lens->CurrentFocalLength, Lens->CurrentAperture, Distance, *Eyes.ToString());

    if (Heroine->PortraitPostProcess)
    {
        UE_LOG(LogTemp, Display, TEXT("RAIN_SHINBI_POST %s swordLeftHidden=%d swordRightHidden=%d"),
            *GetNameSafe(Mesh->GetPostProcessInstance()), Mesh->IsBoneHiddenByName(TEXT("weapon_l")), Mesh->IsBoneHiddenByName(TEXT("weapon_r")));
    }
    ReturnToChoices();
    if (GEngine && GEngine->GameViewport && FSlateApplication::IsInitialized())
    {
        BuildDialogue();
    }
    Controller->ConnectHub(this,Camera);
#if !UE_BUILD_SHIPPING
    if (FParse::Param(FCommandLine::Get(), TEXT("RainWorkshopQA")) ||
        FParse::Param(FCommandLine::Get(), TEXT("RainChapterQA"))) RunWorkshopQA();
#endif
#if WITH_EDITOR
    if (FParse::Param(FCommandLine::Get(), TEXT("RainCastGalleryQA")) ||
        FParse::Param(FCommandLine::Get(), TEXT("RainCastGalleryBoth"))) RunCastGalleryQA();
#endif

    if (FParse::Param(FCommandLine::Get(), TEXT("VerifyRainDialogue")))
    {
        Choose(ERainChoice::Stay);
    }
    if (FParse::Param(FCommandLine::Get(), TEXT("RainPortraitPreview")))
    {
#if WITH_EDITOR
        // Capture the actual PBR surfaces even on a workstation with a cold DDC.
        FAssetCompilingManager::Get().FinishAllCompilation();
        IStreamingManager::Get().StreamAllResources(0.f);
#endif
        GetWorldTimerManager().SetTimer(BlinkPreviewTimer, FTimerDelegate::CreateWeakLambda(this, [this, Mesh]
        {
            if (Heroine->BlinkWeight > .88f && !FScreenshotRequest::IsScreenshotRequested())
            {
                FScreenshotRequest::RequestScreenshot(TEXT("RainBlink"), true, false, false, FIntRect(), true);
                GetWorldTimerManager().ClearTimer(BlinkPreviewTimer);
            }
        }), 1.f/60.f, true);
        FTimerHandle RigProbe;
        GetWorldTimerManager().SetTimer(RigProbe, FTimerDelegate::CreateWeakLambda(this, [this, Mesh, Lens]
        {
            float Miss = 0;
            for (int32 Side=0;Side<2;++Side)
            {
                const FTransform Bone = Mesh->GetSocketTransform(Heroine->EyeBone(Side));
                const FVector Axis = Heroine->EvaluatedGaze(Side);
                const FVector ToLens = (Lens->GetComponentLocation()-Bone.GetLocation()).GetSafeNormal();
                Miss = FMath::Max(Miss, float(FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Axis,ToLens),-1.,1.)))));
            }
            const float* Weights=Heroine->VisemeWeights;
            const float Mouth=FMath::Max3(Weights[0],Weights[1],FMath::Max3(Weights[2],Weights[3],Weights[4]));
            UE_LOG(LogTemp, Display, TEXT("RAIN_RIG_SAMPLE lensMissDeg=%.3f mouth=%.3f smile=%.3f head=%s"),
                Miss, Mouth, Heroine->SmileWeight(), *Heroine->EyeMidpoint().ToString());
        }), .22f, true);
        FTimerHandle PortraitTimer;
        GetWorldTimerManager().SetTimer(PortraitTimer, FTimerDelegate::CreateWeakLambda(this, [this]
        {
            FScreenshotRequest::RequestScreenshot(TEXT("RainPortrait"), true, false, false, FIntRect(), true);
        }), 4.0f, false);
        FTimerHandle ChoiceTimer;
        GetWorldTimerManager().SetTimer(ChoiceTimer, FTimerDelegate::CreateWeakLambda(this, [this]
        {
            Choose(ERainChoice::Stay);
        }), 5.5f, false);
        FTimerHandle ReplyTimer;
        GetWorldTimerManager().SetTimer(ReplyTimer, FTimerDelegate::CreateWeakLambda(this, [this]
        {
            FScreenshotRequest::RequestScreenshot(TEXT("RainReply"), true, false, false, FIntRect(), true);
        }), 7.5f, false);
        FTimerHandle BookTimer;
        GetWorldTimerManager().SetTimer(BookTimer, FTimerDelegate::CreateWeakLambda(this, [this]
        {
            ReturnToChoices();
            Choose(ERainChoice::AskAboutBook);
        }), 8.5f, false);
    }
}

void ARainDialogueGameMode::EndPlay(const EEndPlayReason::Type Reason)
{
    if (GEngine && GEngine->GameViewport)
    {
        if (CastBrowser) GEngine->GameViewport->RemoveViewportWidgetContent(CastBrowser.ToSharedRef());
        for (const auto& Widget : {Dialogue,TravelHint,TravelCover,Menu})
            if (Widget) GEngine->GameViewport->RemoveViewportWidgetContent(Widget.ToSharedRef());
        Dialogue.Reset();
        TravelHint.Reset();
        TravelCover.Reset();
        Menu.Reset();
    }
    CastBrowser.Reset();
    GalleryButton.Reset();
    WorkshopButton.Reset();
    ReturnTicketButton.Reset();
    if (IsValid(CastGallery)) CastGallery->Destroy();
    RemoveCourtyardGuest();
    if (CombatHUD) CombatHUD->RemoveFromParent();
    CombatHUD = nullptr;
    Super::EndPlay(Reason);
}

bool ARainDialogueGameMode::SetPartyPortrait(int32 Slot, const FCharacterStatRow* Member)
{
    auto* Cafe=Cast<ACasualHeroine>(Heroine);
    if (!Cafe || Slot<0) return false;
    int32 Preview=Slot;
    if (Member)
    {
        UClass* Look=Member->PortraitClass.LoadSynchronous();
        if (!Look) return false;
        Preview=Look==Cafe->GetClass() ? 0 : Cafe->PreviewAlternates.AddUnique(Look)+1;
    }
    if (Preview>0 && !Cafe->PreviewAlternates.IsValidIndex(Preview-1)) return false;
    Cafe->SetPreviewIndex(Preview);
    return true;
}

void ARainDialogueGameMode::SetInterfaceMode(EGamePlayMode Mode)
{
    const bool bHub=Mode==EGamePlayMode::HubDialogue;
    if (!bHub && CastBrowser) CloseCastGallery();
    if (Dialogue) Dialogue->SetVisibility(bHub?EVisibility::SelfHitTestInvisible:EVisibility::Collapsed);
    const auto* PC = Cast<ARainPlayController>(GetWorld()->GetFirstPlayerController());
    if (!PC || !PC->IsInCourtyard()) RemoveCourtyardGuest();
    const bool bExplore = Mode == EGamePlayMode::ActionCombat && PC && (PC->IsInCourtyard() || PC->IsInWorkshop());
    const bool bCombat = Mode == EGamePlayMode::ActionCombat && PC && PC->IsInDungeon();
    if (CombatHUD)
    {
        CombatHUD->SetVisibility(bCombat ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
        if (bCombat)
            if (auto* HUD = Cast<URainCombatHUD>(CombatHUD)) HUD->Refresh();
    }
    if (TravelHint) TravelHint->SetVisibility(bExplore ? EVisibility::HitTestInvisible : EVisibility::Collapsed);
    if (Menu) Menu->SetVisibility(Mode==EGamePlayMode::UIMenu?EVisibility::SelfHitTestInvisible:EVisibility::Collapsed);
    if (Performance) Performance->SetComponentTickEnabled(bHub);
    if (!bHub && Heroine)
    {
        if (auto* Speech=Heroine->FindComponentByClass<UAudioComponent>()) Speech->Stop();
    }
}

bool ARainDialogueGameMode::IsDialogueVisible() const
{
    return Dialogue && Dialogue->GetVisibility().IsVisible();
}

void ARainDialogueGameMode::SetTravelCover(bool bVisible)
{
    if (TravelCover) TravelCover->SetVisibility(bVisible ? EVisibility::Visible : EVisibility::Collapsed);
}

bool ARainDialogueGameMode::IsCombatHUDVisible() const
{
    return CombatHUD && CombatHUD->IsInViewport() && CombatHUD->IsVisible();
}

void ARainDialogueGameMode::ReturnToChoices()
{
    Performance->EndResponse();
    Heroine->Speak(0);
    bAwaitingResponse = false;
    bResponseShown = false;
    Line = LOCTEXT("Intro", "비가 더 세졌네요. 괜찮으면 여기 앉아요. 이 자리에서 창밖 보는 거, 꽤 좋거든요.");
}

void ARainDialogueGameMode::Choose(ERainChoice Choice)
{
    if (!Performance || bAwaitingResponse || bResponseShown || !Performance->BeginResponse(Choice))
    {
        return;
    }
    bAwaitingResponse = true;
    Line = FText::GetEmpty();
}

void ARainDialogueGameMode::ShowResponse(ERainChoice Choice)
{
    bAwaitingResponse = false;
    bResponseShown = true;
    ++ResponsesShown;
    Heroine->Speak(Choice == ERainChoice::Stay ? 1 : 2);
    Line = Choice == ERainChoice::Stay
        ? LOCTEXT("StayResponse", "좋아요. 아까부터 시계만 보고 있었는데, 오늘은 좀 늦게 가도 되겠네요.")
        : LOCTEXT("BookResponse", "아, 이거요? 마음에 드는 문장이 있으면 접어 두는데, 벌써 책이 두꺼워졌어요.");
    UE_LOG(LogTemp, Display, TEXT("RAIN_DIALOGUE_RESPONSE %d head=%.3f eye=%.3f"),
        static_cast<int32>(Choice), Performance->HeadFocus, Performance->EyeFocus);

    if (FParse::Param(FCommandLine::Get(), TEXT("VerifyRainDialogue")) && ResponsesShown == 1)
    {
        GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this]
        {
            ReturnToChoices();
            Choose(ERainChoice::AskAboutBook);
        }));
    }
}

void ARainDialogueGameMode::BuildDialogue()
{
    static const FSlateRoundedBoxBrush Panel(FLinearColor(0.024f, 0.018f, 0.016f, 0.93f), 16.0f);
    static const FButtonStyle ChoiceStyle = FButtonStyle()
        .SetNormal(FSlateRoundedBoxBrush(FLinearColor(0.074f, 0.065f, 0.055f, 1), 9.0f,
            FLinearColor(0.32f, 0.27f, 0.21f, 1), 1.0f))
        .SetHovered(FSlateRoundedBoxBrush(FLinearColor(0.19f, 0.143f, 0.094f, 1), 9.0f,
            FLinearColor(0.72f, 0.54f, 0.34f, 1), 1.0f))
        .SetPressed(FSlateRoundedBoxBrush(FLinearColor(0.12f, 0.096f, 0.069f, 1), 9.0f))
        .SetNormalPadding(FMargin(0)).SetPressedPadding(FMargin(0));
    auto Button = [](FText Label, FOnClicked Click)
    {
        return SNew(SButton).ButtonStyle(&ChoiceStyle).ContentPadding(FMargin(21, 11)).IsFocusable(false)
            .HAlign(HAlign_Center).OnClicked(Click)
            [
                SNew(STextBlock).Text(Label)
                    .ColorAndOpacity(FLinearColor(0.98f, 0.94f, 0.87f))
                    .Font(FCoreStyle::GetDefaultFontStyle("Regular", 17))
            ];
    };
    auto Select = [this](ERainChoice Choice)
    {
        return FOnClicked::CreateLambda([this, Choice] { Choose(Choice); return FReply::Handled(); });
    };
    Dialogue = SNew(SOverlay)
        + SOverlay::Slot().VAlign(VAlign_Bottom).HAlign(HAlign_Fill).Padding(16, 0, 16, 28)
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().FillWidth(0.17f)[ SNullWidget::NullWidget ]
            + SHorizontalBox::Slot().FillWidth(0.66f)
            [
                SNew(SBorder).BorderImage(&Panel).Padding(FMargin(28, 18, 28, 20))
                [
                    SNew(SVerticalBox)
                    + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 5)
                    [
                        SNew(STextBlock).Text_Lambda([this] {
                            const auto* Cafe=Cast<ACasualHeroine>(Heroine);
                            return Cafe && !Cafe->CurrentLookName().IsEmpty() ? Cafe->CurrentLookName() : LOCTEXT("SpeakerFull","윤서연");
                        })
                            .Font(FCoreStyle::GetDefaultFontStyle("Bold", 17))
                            .ColorAndOpacity(FLinearColor(0.94f, 0.67f, 0.42f))
                    ]
                    + SVerticalBox::Slot().AutoHeight()
                    [
                        SNew(STextBlock).Text_Lambda([this] { return Line; }).AutoWrapText(true)
                            .ColorAndOpacity(FLinearColor(0.98f, 0.95f, 0.91f))
                            .Font(FCoreStyle::GetDefaultFontStyle("Regular", 21))
                    ]
                    + SVerticalBox::Slot().AutoHeight().Padding(0, 13, 0, 0)
                    [
                        SNew(SHorizontalBox).Visibility_Lambda([this] {
                            return bAwaitingResponse || bResponseShown ? EVisibility::Collapsed : EVisibility::Visible;
                        })
                        + SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 10, 0)
                        [ Button(LOCTEXT("Stay", "조금 더 같이 있을까요?"), Select(ERainChoice::Stay)) ]
                        + SHorizontalBox::Slot().AutoWidth()
                        [ Button(LOCTEXT("Book", "지금 읽는 책이 궁금해요."), Select(ERainChoice::AskAboutBook)) ]
                    ]
                    + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left)
                    [
                        SNew(SBox).Visibility_Lambda([this] {
                            return bResponseShown ? EVisibility::Visible : EVisibility::Collapsed;
                        })
                        [ Button(LOCTEXT("Restart", "다시 대답하기"), FOnClicked::CreateLambda([this] {
                            ReturnToChoices(); return FReply::Handled();
                        })) ]
                    ]
                ]
            ]
            + SHorizontalBox::Slot().FillWidth(0.17f)[ SNullWidget::NullWidget ]
        ];
    auto* PC=Cast<ARainPlayController>(GetWorld()->GetFirstPlayerController());
    if (PC)
    {
        GalleryButton = Button(LOCTEXT("CastGallery","인물 보기"), FOnClicked::CreateLambda([this] {
            OpenCastGallery();
            return FReply::Handled();
        }));
        WorkshopButton = Button(LOCTEXT("EnterWorkshop","공방으로 가기"), FOnClicked::CreateLambda([PC] {
            PC->EnterWorkshop();
            return FReply::Handled();
        }));
        WorkshopButton->SetVisibility(TAttribute<EVisibility>::CreateLambda([PC] {
            return PC->IsWorkshopAvailable() ? EVisibility::Visible : EVisibility::Collapsed;
        }));
        WorkshopButton->SetEnabled(TAttribute<bool>::CreateLambda([PC] { return !PC->IsStageLoading(); }));
        auto* Journal=GetWorld()->GetSubsystem<URainEncounterJournal>();
        ReturnTicketButton=Button(LOCTEXT("FileTicket","서연의 책에 승차권 끼워 두기"),FOnClicked::CreateLambda([this,PC,Journal] {
            if (PC->GetPlayMode()==EGamePlayMode::HubDialogue && IsDialogueVisible() &&
                !PC->IsStageLoading() && Journal->ReturnTicket())
                ReturnTicketButton->SetVisibility(EVisibility::Collapsed);
            return FReply::Handled();
        }));
        ReturnTicketButton->SetVisibility(TAttribute<EVisibility>::CreateLambda([PC,Journal] {
            return !PC->IsStageLoading() && Journal->CanReturnTicket() ? EVisibility::Visible : EVisibility::Collapsed;
        }));
        auto Overlay=StaticCastSharedPtr<SOverlay>(Dialogue);
        Overlay->AddSlot().VAlign(VAlign_Top).HAlign(HAlign_Right).Padding(14)
        [
            SNew(SVerticalBox)
            + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
            [
                SNew(SBorder).BorderImage(&Panel).Padding(FMargin(13,6))
                [
                    SNew(STextBlock).Text_Lambda([PC] {
                        TArray<FString> Slots;
                        for(int32 I=0; I<PC->Party->NumMembers(); ++I)
                            if(const auto* Row=PC->Party->GetStats(I)) Slots.Add(FString::Printf(TEXT("%d  %s"),I+1,*Row->DisplayName.ToString()));
                        return FText::FromString(FString::Join(Slots,TEXT("     ")));
                    }).ColorAndOpacity(FLinearColor(.96,.91,.84)).Font(FCoreStyle::GetDefaultFontStyle("Regular",15))
                ]
            ]
            + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right).Padding(0,5)
            [
                SNew(SHorizontalBox)
                + SHorizontalBox::Slot().AutoWidth().Padding(0,0,5,0)
                [ GalleryButton.ToSharedRef() ]
                + SHorizontalBox::Slot().AutoWidth().Padding(0,0,5,0)
                [ Button(LOCTEXT("Rest","파티 휴식"), FOnClicked::CreateLambda([PC] {
                    PC->RestPartyAtHub();
                    return FReply::Handled();
                })) ]
                + SHorizontalBox::Slot().AutoWidth()
                [ WorkshopButton.ToSharedRef() ]
                + SHorizontalBox::Slot().AutoWidth().Padding(5,0,0,0)
                [ Button(PC->CanResumeCourtyardDialogue() ? LOCTEXT("RpgResume", "탐험 계속  (F)") : LOCTEXT("EnterCourtyard","마당으로"), FOnClicked::CreateLambda([PC] {
                    PC->EnterCourtyard();
                    return FReply::Handled();
                })) ]
            ]
            + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right).Padding(0,2)
            [
                SNew(SBorder).BorderImage(&Panel).Padding(FMargin(10,4))
                [ SNew(STextBlock).Text_Lambda([this,PC,Journal] {
                    return (PC->IsStageLoading() || PC->HasStageTravelError()) ? PC->GetStageTravelHint()
                        : PC->IsWorkshopAvailable() ? Journal->TicketObjective() : ARainStationEncounter::ObjectiveText(GetWorld());
                })
                    .Font(FCoreStyle::GetDefaultFontStyle("Regular",14)).ColorAndOpacity(FLinearColor(.93,.82,.67)) ]
            ]
            + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
            [ ReturnTicketButton.ToSharedRef() ]
        ];
        if (CombatHUDClass)
        {
            CombatHUD = CreateWidget<UUserWidget>(PC, CombatHUDClass);
            if (CombatHUD)
            {
                CombatHUD->AddToViewport(1);
                CombatHUD->SetVisibility(ESlateVisibility::Collapsed);
            }
        }
        // Courtyard conversations have a legible two-tier card. Short prompts
        // and loading status keep the compact hint style.
        const auto SpeechPart=[PC](bool bBody)
        {
            FString Speaker, Body;
            PC->GetStageTravelHint().ToString().Split(TEXT("\n"),&Speaker,&Body);
            return FText::FromString(bBody ? MoveTemp(Body) : MoveTemp(Speaker));
        };
        const auto SpeechVisible=[SpeechPart]
        {
            return !SpeechPart(true).IsEmpty();
        };
        const auto DialogueWidth=[PC]
        {
            int32 W=0,H=0;
            PC->GetViewportSize(W,H);
            return FMath::Clamp(W*.68f,260.f,820.f);
        };
        static const FSlateRoundedBoxBrush NpcTalkPanel(FLinearColor(.016f,.028f,.037f,.96f),14.f);
        TravelHint=SNew(SOverlay)
            + SOverlay::Slot() [ RainFriends::MakeNameOverlay(PC) ]
            + SOverlay::Slot().VAlign(VAlign_Top).HAlign(HAlign_Left).Padding(FMargin(22,24,12,0))
            [
                SNew(SBorder).BorderImage(&NpcTalkPanel).Padding(FMargin(15,10,15,11))
                .Visibility_Lambda([PC] {return PC->IsRpgFlow() && PC->IsInCourtyard()
                    && ARainExitFourQuest::Find(*PC->GetWorld()) ? EVisibility::HitTestInvisible : EVisibility::Collapsed;})
                [
                    SNew(SVerticalBox)
                    + SVerticalBox::Slot().AutoHeight().Padding(0,0,0,5)
                    [
                        SNew(STextBlock).Text_Lambda([PC] {
                            if (const auto* Quest=ARainExitFourQuest::Find(*PC->GetWorld())) return Quest->Title();
                            return FText::GetEmpty();
                        })
                        .Font(FCoreStyle::GetDefaultFontStyle("Bold",19))
                        .ColorAndOpacity(FLinearColor(.58f,.92f,.80f))
                    ]
                    + SVerticalBox::Slot().AutoHeight()
                    [
                        SNew(STextBlock).Text_Lambda([PC] {
                            if (const auto* Quest=ARainExitFourQuest::Find(*PC->GetWorld())) return Quest->Objective();
                            return FText::GetEmpty();
                        }).Font(FCoreStyle::GetDefaultFontStyle("Regular",15)).WrapTextAt(310.f)
                        .ColorAndOpacity(FLinearColor(.94f,.95f,.94f))
                    ]
                ]
            ]
            + SOverlay::Slot().VAlign(VAlign_Bottom).HAlign(HAlign_Center).Padding(14)
            [
                SNew(SBorder).BorderImage(&Panel).Padding(FMargin(12,6))
                .Visibility_Lambda([SpeechVisible] {return SpeechVisible() ? EVisibility::Collapsed : EVisibility::HitTestInvisible;})
                [ SNew(STextBlock).Text_Lambda([PC] {
                    return PC->GetStageTravelHint();
                }).Font(FCoreStyle::GetDefaultFontStyle("Bold",15)).ColorAndOpacity(FLinearColor(.96f,.91f,.84f)) ]
            ]
            + SOverlay::Slot().VAlign(VAlign_Bottom).HAlign(HAlign_Center).Padding(FMargin(12,0,12,22))
            [
                SNew(SBox).WidthOverride_Lambda([DialogueWidth]{return FOptionalSize(DialogueWidth());})
                .Visibility_Lambda([SpeechVisible] {return SpeechVisible() ? EVisibility::HitTestInvisible : EVisibility::Collapsed;})
                [
                    SNew(SBorder).BorderImage(&NpcTalkPanel).Padding(FMargin(22,13,22,17))
                    [
                        SNew(SVerticalBox)
                        + SVerticalBox::Slot().AutoHeight().Padding(0,0,0,7)
                        [
                            SNew(STextBlock).Text_Lambda([SpeechPart]{return SpeechPart(false);})
                            .Font(FCoreStyle::GetDefaultFontStyle("Bold",22)).AutoWrapText(true)
                            .ColorAndOpacity(FLinearColor(.56f,.91f,.80f))
                        ]
                        + SVerticalBox::Slot().AutoHeight()
                        [
                            SNew(STextBlock).Text_Lambda([SpeechPart]{return SpeechPart(true);})
                            .Font(FCoreStyle::GetDefaultFontStyle("Regular",26)).AutoWrapText(true)
                            .ColorAndOpacity(FLinearColor(.96f,.97f,.97f))
                        ]
                    ]
                ]
            ];
        Menu=SNew(SOverlay)
            + SOverlay::Slot().VAlign(VAlign_Center).HAlign(HAlign_Center)
            [
                SNew(SBorder).BorderImage(&Panel).Padding(FMargin(24))
                [ Button(LOCTEXT("CloseMenu","게임으로 돌아가기  (Esc)"),FOnClicked::CreateLambda([PC] {
                    PC->ToggleMenu(); return FReply::Handled();
                })) ]
            ];
        TravelHint->SetVisibility(EVisibility::Collapsed);
        Menu->SetVisibility(EVisibility::Collapsed);
        GEngine->GameViewport->AddViewportWidgetContent(TravelHint.ToSharedRef());
        GEngine->GameViewport->AddViewportWidgetContent(Menu.ToSharedRef(),2);
        TravelCover=SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
            .BorderBackgroundColor(FLinearColor(.019f,.016f,.014f,1.f))
            .HAlign(HAlign_Center).VAlign(VAlign_Center)
            [ SNew(STextBlock).Text_Lambda([PC]{ return PC->GetStageTravelHint(); })
                .Font(FCoreStyle::GetDefaultFontStyle("Regular",20)).ColorAndOpacity(FLinearColor(.93f,.85f,.71f)) ];
        SetTravelCover(false);
        GEngine->GameViewport->AddViewportWidgetContent(TravelCover.ToSharedRef(),20);
    }
    GEngine->GameViewport->AddViewportWidgetContent(Dialogue.ToSharedRef());
}

#if !UE_BUILD_SHIPPING
bool ARainDialogueGameMode::TestReturnTicketButton()
{
    if (!IsDialogueVisible() || !ReturnTicketButton || !ReturnTicketButton->GetVisibility().IsVisible()) return false;
    ReturnTicketButton->SimulateClick();
    return !ReturnTicketButton->GetVisibility().IsVisible() &&
        GetWorld()->GetSubsystem<URainEncounterJournal>()->GetTicketState()==ERainTicketState::Returned;
}
#endif

void ARainDialogueGameMode::OpenCastGallery()
{
    auto* PC = Cast<ARainPlayController>(GetWorld()->GetFirstPlayerController());
    if (CastBrowser || !IsDialogueVisible() || !PC || PC->GetPlayMode() != EGamePlayMode::HubDialogue ||
        PC->IsStageLoading() || !PC->GetViewTarget() || !PC->GetViewTarget()->ActorHasTag(DialogueLensTag)) return;
    GalleryReturnCamera = PC->GetViewTarget();
    FActorSpawnParameters Params;
    Params.ObjectFlags = RF_Transient;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    CastGallery = GetWorld()->SpawnActor<ARainCastGallery>(ARainCastGallery::StaticClass(),
        GalleryReturnCamera->GetActorLocation() + FVector(0,20000,0), FRotator::ZeroRotator, Params);
    if (!CastGallery) return;
    CastGallery->Select(0);
    PC->SetViewTarget(CastGallery);
    Performance->SetComponentTickEnabled(false);
    Heroine->SetSpeechPaused(true);
    Dialogue->SetVisibility(EVisibility::Collapsed);
    CastBrowser = SNew(SRainCastBrowser).Gallery(CastGallery)
        .OnVisit(FRainVisitCast::CreateUObject(this, &ARainDialogueGameMode::VisitSelectedCast))
        .OnClose(FSimpleDelegate::CreateUObject(this, &ARainDialogueGameMode::CloseCastGallery));
    GEngine->GameViewport->AddViewportWidgetContent(CastBrowser.ToSharedRef(), 5);
    FInputModeUIOnly Input;
    Input.SetWidgetToFocus(CastBrowser);
    Input.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
    PC->SetInputMode(Input);
}

void ARainDialogueGameMode::CloseCastGallery()
{
    if (!CastBrowser) return;
    GEngine->GameViewport->RemoveViewportWidgetContent(CastBrowser.ToSharedRef());
    CastBrowser.Reset();
    if (auto* PC = Cast<ARainPlayController>(GetWorld()->GetFirstPlayerController()))
    {
        if (PC->GetViewTarget() == CastGallery && GalleryReturnCamera.IsValid()) PC->SetViewTarget(GalleryReturnCamera.Get());
        if (PC->GetPlayMode() == EGamePlayMode::HubDialogue)
        {
            Performance->SetComponentTickEnabled(true);
            Dialogue->SetVisibility(EVisibility::SelfHitTestInvisible);
            PC->RefreshInputMode();
        }
    }
    Heroine->SetSpeechPaused(false);
    if (IsValid(CastGallery)) CastGallery->Destroy();
    CastGallery = nullptr;
    GalleryReturnCamera.Reset();
}

bool ARainDialogueGameMode::VisitSelectedCast()
{
    auto* PC = Cast<ARainPlayController>(GetWorld()->GetFirstPlayerController());
    if (!IsValid(CastGallery) || !CastGallery->HasModel() || !PC) return false;
    UClass* Model = CastGallery->GetModelClass();
    const AActor* Arrival = PC->GetCourtyardArrival();
    if (!Model || !IsValid(Arrival)) return false;
    const float ModelYaw = CastGallery->GetModelYaw();
    const FName Id(*CastGallery->GetId());
    const FRotator Heading(0, Arrival->GetActorRotation().Yaw, 0);
    const FVector Offset = Heading.RotateVector(FVector(125,125,0));
    const FVector ArrivalPoint = Arrival->GetActorLocation() + Offset;
    FHitResult Floor;
    if (!GetWorld()->LineTraceSingleByObjectType(Floor, ArrivalPoint + FVector(0,0,60), ArrivalPoint - FVector(0,0,350),
        FCollisionObjectQueryParams(ECC_WorldStatic)) || Floor.ImpactNormal.Z < .7) return false;
    const FVector Feet = Floor.ImpactPoint;
    FActorSpawnParameters Params;
    Params.Owner = this;
    Params.ObjectFlags = RF_Transient;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Guest = GetWorld()->SpawnActor<AActor>(Model, Feet, FRotator(0, Offset.Rotation().Yaw + ModelYaw, 0), Params);
    if (!Guest) return false;
    Guest->SetActorEnableCollision(false);
    // Travel closes the gallery on success. Failed travel leaves the current portrait available.
    if (!PC->EnterCourtyard())
    {
        Guest->Destroy();
        return false;
    }
    RemoveCourtyardGuest();
    CourtyardGuest = Guest;
    Guest->Tags.AddUnique(TEXT("RainCourtyardGuest"));
    Guest->Tags.AddUnique(Id);
    UE_LOG(LogTemp, Display, TEXT("RAIN_GALLERY_GUEST id=%s class=%s feet=%s"), *Id.ToString(), *Model->GetName(), *Feet.ToString());
    return true;
}

void ARainDialogueGameMode::RemoveCourtyardGuest()
{
    if (IsValid(CourtyardGuest))
    {
        CourtyardGuest->SetActorHiddenInGame(true);
        CourtyardGuest->Destroy();
    }
    CourtyardGuest = nullptr;
}

#undef LOCTEXT_NAMESPACE
