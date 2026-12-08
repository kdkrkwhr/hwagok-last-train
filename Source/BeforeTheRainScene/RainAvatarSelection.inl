#include "RainExplorationUi.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"
#include "UnrealClient.h"

#define LOCTEXT_NAMESPACE "RainAvatarSelection"

bool ARainPlayController::ShowAvatarSelection()
{
    if (!IsLocalController() || !CourtyardStart || !PartyPawns.IsValidIndex(0) ||
        !IsValid(PartyPawns[0]) || !GEngine || !GEngine->GameViewport) return false;
    auto* Lead=PartyPawns[0].Get();
    const bool bMaleAvailable=Lead->PrepareMaleLook();

    // Isolated preview set: no courtyard NPCs or interactable props in frame.
    const FVector Floor=CourtyardStart->GetActorLocation()+FVector(7500,8500,11500);
    const FVector At=Floor+FVector(0,0,Lead->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+3.f);
    const FVector Cam=At+FVector(413,0,13);
    const FVector Aim=At+FVector(0,84,0);
    FActorSpawnParameters Params;
    Params.Owner=this;
    Params.ObjectFlags=RF_Transient;
    AvatarPreviewCamera=GetWorld()->SpawnActor<ACameraActor>(Cam,(Aim-Cam).Rotation(),Params);
    if (!AvatarPreviewCamera) return false;
    auto* Lens=AvatarPreviewCamera->GetCameraComponent();
    Lens->bConstrainAspectRatio=false;
    Lens->SetFieldOfView(49.f);
    auto& Grade=Lens->PostProcessSettings;
    Grade.bOverride_AutoExposureBias=true;
    Grade.AutoExposureBias=-.87f;
    auto* Cube=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
    auto* Base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    if (!Cube || !Base) { CloseAvatarSelection(); return false; }
    const auto Part=[&](FVector Point,FVector Size,FColor Color)
    {
        auto* Mesh=NewObject<UStaticMeshComponent>(AvatarPreviewCamera);
        AvatarPreviewCamera->AddInstanceComponent(Mesh);
        Mesh->SetupAttachment(AvatarPreviewCamera->GetRootComponent());
        Mesh->SetStaticMesh(Cube);
        Mesh->SetCollisionProfileName(TEXT("NoCollision"));
        if (auto* Surface=UMaterialInstanceDynamic::Create(Base,Mesh))
        {
            Surface->SetVectorParameterValue(TEXT("Color"),FLinearColor::FromSRGBColor(Color));
            Mesh->SetMaterial(0,Surface);
        }
        Mesh->RegisterComponent();
        Mesh->SetWorldTransform(FTransform(FQuat::Identity,Floor+Point,Size/100.));
    };
    Part({-44,100,-16},{850,1050,29},FColor(57,67,72));
    Part({-142,100,133},{10,1050,270},FColor(27,45,51));
    Part({-135,100,51},{5,1050,5},FColor(133,102,61));
    Part({-132,100,227},{4,1050,8},FColor(78,145,143));
    for (float Y : {-156.f,40.f,236.f,432.f})
        Part({-128,Y,133},{9,9,270},FColor(16,28,34));
    Part({-28,0,-1},{236,216,5},FColor(85,105,109));
    Part({-29,0,2},{231,210,2},FColor(43,55,62));
    const auto Light=[&](FVector Point,FLinearColor Color,float Power,bool bShadow=false)
    {
        auto* Lamp=NewObject<UPointLightComponent>(AvatarPreviewCamera);
        AvatarPreviewCamera->AddInstanceComponent(Lamp);
        Lamp->SetupAttachment(AvatarPreviewCamera->GetRootComponent());
        Lamp->SetLightColor(Color);
        Lamp->SetIntensity(Power);
        Lamp->SetAttenuationRadius(620.f);
        Lamp->SetSourceRadius(24.f);
        Lamp->SetCastShadows(bShadow);
        Lamp->RegisterComponent();
        Lamp->SetWorldLocation(Floor+Point);
    };
    Light({198,-82,193},FLinearColor(1.f,.94f,.85f),1700.f,true);
    Light({65,180,144},FLinearColor(.56f,.91f,1.f),1400.f);
    Light({-100,-80,218},FLinearColor(.50f,.83f,.82f),1225.f);
    Lead->SetActorLocationAndRotation(At,FRotator::ZeroRotator,false,nullptr,ETeleportType::ResetPhysics);

    Lead->SetActorHiddenInGame(false);
    Hub->SetInterfaceMode(EGamePlayMode::ActionCombat);
    SetViewTarget(AvatarPreviewCamera);

    using namespace RainExplorationUi;
    static const FButtonStyle Choice=FButtonStyle()
        .SetNormal(Panel).SetHovered(FocusedNameplate).SetPressed(Resume)
        .SetNormalPadding(FMargin(0)).SetPressedPadding(FMargin(0));
    static const FButtonStyle Checked=FButtonStyle()
        .SetNormal(Resume).SetHovered(FocusedNameplate).SetPressed(Panel)
        .SetNormalPadding(FMargin(0)).SetPressedPadding(FMargin(0));
    static const FButtonStyle Primary=FButtonStyle()
        .SetNormal(FSlateRoundedBoxBrush(FLinearColor(.37f,.78f,.68f),8.f))
        .SetHovered(FSlateRoundedBoxBrush(FLinearColor(.54f,.91f,.80f),8.f))
        .SetPressed(FSlateRoundedBoxBrush(FLinearColor(.24f,.64f,.54f),8.f))
        .SetNormalPadding(FMargin(0)).SetPressedPadding(FMargin(0));
    auto MakeChoice=[this](bool bMale,FText Label,FText Index,bool bEnabled)
    {
        return SNew(SButton)
            .IsEnabled(bEnabled)
            .ButtonStyle(&Choice)
            .ContentPadding(FMargin(18,13))
            .OnClicked_Lambda([this,bMale] {
                if (AvatarSelection && PartyPawns.IsValidIndex(0) && IsValid(PartyPawns[0]) &&
                    PartyPawns[0]->SelectMaleLook(bMale))
                {
                    bAvatarMale=bMale;
                    AvatarMaleButton->SetButtonStyle(bMale ? &Checked : &Choice);
                    AvatarFemaleButton->SetButtonStyle(bMale ? &Choice : &Checked);
                }
                return FReply::Handled();
            })
            [
                SNew(SHorizontalBox)
                + SHorizontalBox::Slot().AutoWidth().Padding(0,0,16,0)
                [ SNew(STextBlock).Text(Index).ColorAndOpacity(Accent).Font(FCoreStyle::GetDefaultFontStyle("Bold",13)) ]
                + SHorizontalBox::Slot().FillWidth(1)
                [ SNew(STextBlock).Text(Label).ColorAndOpacity(Paper).Font(FCoreStyle::GetDefaultFontStyle("Bold",17)) ]
                + SHorizontalBox::Slot().AutoWidth()
                [ SNew(STextBlock).Text_Lambda([this,bMale] {return bAvatarMale==bMale ? LOCTEXT("Selected","선택됨") : FText::GetEmpty();})
                    .ColorAndOpacity(Muted).Font(FCoreStyle::GetDefaultFontStyle("Regular",13)) ]
            ];
    };
    AvatarMaleButton=MakeChoice(true,LOCTEXT("Male","남자 캐릭터"),FText::FromString(TEXT("01")),bMaleAvailable);
    AvatarFemaleButton=MakeChoice(false,LOCTEXT("Female","여자 캐릭터"),FText::FromString(TEXT("02")),true);
    AvatarMaleButton->SetButtonStyle(bAvatarMale ? &Checked : &Choice);
    AvatarFemaleButton->SetButtonStyle(bAvatarMale ? &Choice : &Checked);
    AvatarStartButton=SNew(SButton).ButtonStyle(&Primary).HAlign(HAlign_Center)
        .ContentPadding(FMargin(16,14)).OnClicked_Lambda([this] {
            if (AvatarSelection)
            {
                CloseAvatarSelection();
                if (!StartLastTrainOpening()) StartCourtyardPlay();
            }
            return FReply::Handled();
        })
        [SNew(STextBlock).Text(LOCTEXT("Start","막차 타러 가기")).Font(FCoreStyle::GetDefaultFontStyle("Bold",18)).ColorAndOpacity(FLinearColor(.02f,.055f,.06f))];
    const auto* White=FCoreStyle::Get().GetBrush("WhiteBrush");
    AvatarSelection=SNew(SOverlay)
        + SOverlay::Slot()
        [ SNew(SBorder).BorderImage(White).BorderBackgroundColor(FLinearColor(.010f,.018f,.022f,.22f)) ]
        + SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Fill)
        [
            SNew(SBox).WidthOverride(414.f)
            [ SNew(SBorder).BorderImage(White).BorderBackgroundColor(FLinearColor(.012f,.023f,.030f,.97f))
                .Padding(FMargin(35,20)).VAlign(VAlign_Center)
                [
                    SNew(SVerticalBox)
                    + SVerticalBox::Slot().AutoHeight().Padding(0,0,0,11)
                    [ SNew(STextBlock).Text(LOCTEXT("Station","화곡역 막차  /  23:59")).ColorAndOpacity(Accent)
                        .Font(FCoreStyle::GetDefaultFontStyle("Bold",13)) ]
                    + SVerticalBox::Slot().AutoHeight().Padding(0,0,0,12)
                    [ SNew(STextBlock).Text(LOCTEXT("Pick","주인공 선택")).ColorAndOpacity(Paper)
                        .Font(FCoreStyle::GetDefaultFontStyle("Bold",35)) ]
                    + SVerticalBox::Slot().AutoHeight().Padding(0,0,0,24)
                    [ SNew(STextBlock).Text(LOCTEXT("Help","김씨의 외형을 골라 주세요.\n이야기와 조작은 같아요.")).ColorAndOpacity(Muted)
                        .Font(FCoreStyle::GetDefaultFontStyle("Regular",15)) ]
                    + SVerticalBox::Slot().AutoHeight().Padding(0,0,0,8) [ AvatarMaleButton.ToSharedRef() ]
                    + SVerticalBox::Slot().AutoHeight().Padding(0,0,0,20) [ AvatarFemaleButton.ToSharedRef() ]
                    + SVerticalBox::Slot().AutoHeight().Padding(0,0,0,13) [ AvatarStartButton.ToSharedRef() ]
                    + SVerticalBox::Slot().AutoHeight()
                    [ SNew(STextBlock).Text(bMaleAvailable ? LOCTEXT("Keys","마우스 또는 Tab · Enter")
                        : LOCTEXT("Unavailable","남자 캐릭터 외형을 불러오지 못했습니다.")).ColorAndOpacity(Muted)
                        .Font(FCoreStyle::GetDefaultFontStyle("Regular",13)) ]
                ]
            ]
        ]
        + SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(0,0,35,25)
        [ SNew(STextBlock).Text(LOCTEXT("Preview","김씨  /  캐릭터 미리보기")).ColorAndOpacity(Paper)
            .Font(FCoreStyle::GetDefaultFontStyle("Bold",15)).ShadowOffset(FVector2D(1,1)) ];
    GEngine->GameViewport->AddViewportWidgetContent(AvatarSelection.ToSharedRef(),995);
    bShowMouseCursor=true;
    bEnableClickEvents=false;
    FlushPressedKeys();
    FInputModeUIOnly Input;
    Input.SetWidgetToFocus(AvatarFemaleButton);
    Input.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
    SetInputMode(Input);
    return true;
}

void ARainPlayController::CloseAvatarSelection()
{
    if (AvatarSelection && GEngine && GEngine->GameViewport)
        GEngine->GameViewport->RemoveViewportWidgetContent(AvatarSelection.ToSharedRef());
    AvatarSelection.Reset();
    AvatarMaleButton.Reset();
    AvatarFemaleButton.Reset();
    AvatarStartButton.Reset();
    if (IsValid(AvatarPreviewCamera)) AvatarPreviewCamera->Destroy();
    AvatarPreviewCamera=nullptr;
    if (PartyPawns.IsValidIndex(0) && IsValid(PartyPawns[0])) SetPawnParked(PartyPawns[0],true);
}

#if WITH_EDITOR
void ARainPlayController::RunAvatarSelectionQA(bool bMale)
{
    const auto Finish=[](bool bOk,const TCHAR* Why) {
        UE_LOG(LogTemp,Display,TEXT("RAIN_AVATAR_QA result=%s detail=%s"),bOk?TEXT("PASS"):TEXT("FAIL"),Why);
        FPlatformMisc::RequestExitWithStatus(false,bOk?0:1);
    };
    if (!AvatarSelection || !AvatarMaleButton || !AvatarFemaleButton || !AvatarStartButton ||
        !AvatarMaleButton->IsEnabled() || GetPawn() || LastTrainOpening || IsInCourtyard() || !bShowMouseCursor)
        return Finish(false,TEXT("selection must show both available looks before the cinematic and before possession"));
    const auto Shape=PartyPawns[0];
    const auto Button=bMale?AvatarMaleButton:AvatarFemaleButton;
    // Exercise the same Slate callback as the UI, including switching both ways.
    const auto Other=bMale?AvatarFemaleButton:AvatarMaleButton;
    Other->SimulateClick();
    if (Shape->IsMaleLook()==bMale) return Finish(false,TEXT("switch preview to other appearance"));
    Button->SimulateClick();
    if (Shape->IsMaleLook()!=bMale) return Finish(false,TEXT("switch preview back to chosen appearance"));
    FTimerHandle MenuFrame;
    GetWorldTimerManager().SetTimer(MenuFrame,FTimerDelegate::CreateWeakLambda(this,[this,Finish,bMale]
    {
        if (!AvatarSelection) return Finish(false,TEXT("must not auto-start"));
        if (bMale && FParse::Param(FCommandLine::Get(),TEXT("RainKimStyleQA")))
        {
            const auto* Styled=PartyPawns[0]->FindComponentByClass<UPoseableMeshComponent>();
            if (!Styled || !Styled->GetSkinnedAsset() ||
                Styled->GetSkinnedAsset()->GetFName()!=FName(TEXT("SK_KimLastTrain")))
                return Finish(false,TEXT("the selected male look must render the derived mesh, not the original fallback"));
        }
        if (bMale && FParse::Param(FCommandLine::Get(),TEXT("RainMaleArmsQA")))
        {
            auto* Pose=PartyPawns[0]->FindComponentByClass<UPoseableMeshComponent>();
            const auto* Asset=Pose ? Cast<USkeletalMesh>(Pose->GetSkinnedAsset()) : nullptr;
            if (!Asset) return Finish(false,TEXT("male preview pose mesh is required"));
            const auto& Rig=Asset->GetRefSkeleton();
            const auto Find=[&](const TCHAR* Prefix)
            {
                for (int32 I=0; I<Rig.GetNum(); ++I)
                {
                    const FName B=Rig.GetBoneName(I);
                    if (B.ToString().StartsWith(Prefix)) return Pose->GetBoneLocationByName(B,EBoneSpaces::ComponentSpace);
                }
                return FVector::ZeroVector;
            };
            const FVector L=Find(TEXT("mixamorig_LeftHand_")), R=Find(TEXT("mixamorig_RightHand_"));
            const FVector SL=Find(TEXT("mixamorig_LeftArm_")), SR=Find(TEXT("mixamorig_RightArm_"));
            const FVector S=SR-SL;
            // The model's local +Y faces forward (its mesh component is mounted at yaw -90).
            const double Lead=FVector::DotProduct((L+R-SL-SR)*.5,FVector::RightVector);
            const double Span=FVector::DotProduct(R-L,S.GetSafeNormal());
            UE_LOG(LogTemp,Display,TEXT("RAIN_AVATAR_IDLE_ARMS shoulder=%.2f wrist=%.2f forward=%.2f"),S.Size(),Span,Lead);
            if (S.IsNearlyZero() || Span<S.Size()*.78 || Lead>S.Size()*.40)
                return Finish(false,TEXT("resting male wrists should hang to the sides instead of being held forward or toward the center"));
        }
        FScreenshotRequest::RequestScreenshot(bMale?TEXT("Hwagok-Avatar-Male"):TEXT("Hwagok-Avatar-Female"),true,false,false,FIntRect(),true);
        FTimerHandle Confirm;
        GetWorldTimerManager().SetTimer(Confirm,FTimerDelegate::CreateWeakLambda(this,[this,Finish,bMale]
        {
            const auto Start=AvatarStartButton;
            Start->SimulateClick();
            if (AvatarSelection || !LastTrainOpening || GetPawn() || IsInCourtyard())
                return Finish(false,TEXT("start must remove picker then enter opening before possession"));
            if (PartyPawns[0]->IsMaleLook()!=bMale || Party->GetStats(0)->DisplayName.ToString()!=TEXT("김씨"))
                return Finish(false,TEXT("opening appearance must match choice and keep protagonist identity"));
            JumpPressed();
            if (!IsInCourtyard() || GetPawn()!=PartyPawns[0] || bShowMouseCursor)
                return Finish(false,TEXT("opening must hand off the selected, possessed pawn"));
            const FVector Before=GetPawn()->GetActorLocation();
            const FRotator Facing=GetControlRotation();
            const auto* Male=PartyPawns[0]->FindComponentByClass<UPoseableMeshComponent>();
            const int32 Leg=Male ? Male->GetBoneIndex(TEXT("mixamorig_LeftLeg_057")):INDEX_NONE;
            if (!Male || !Male->GetBoneSpaceTransforms().IsValidIndex(Leg) || Male->IsVisible()!=bMale || PartyPawns[0]->GetMesh()->IsVisible()==bMale)
                return Finish(false,TEXT("one visible character with a valid mapped rig"));
            const FQuat Rest=Male->GetBoneSpaceTransforms()[Leg].GetRotation();
            const auto Step=MakeShared<int32>(0);
            const auto MovingBone=MakeShared<bool>(false);
            const auto WalkTimer=MakeShared<FTimerHandle>();
            GetWorldTimerManager().SetTimer(*WalkTimer,FTimerDelegate::CreateWeakLambda(this,[this,bMale,Finish,Before,Facing,Leg,Rest,Step,MovingBone,WalkTimer]
            {
                if (!GetPawn()) return Finish(false,TEXT("lost possession"));
                SetControlRotation(Facing);
                MoveForward(1.f);
                const auto* Body=PartyPawns[0]->FindComponentByClass<UPoseableMeshComponent>();
                *MovingBone|=Rest.AngularDistance(Body->GetBoneSpaceTransforms()[Leg].GetRotation())>.14f;
                if (++*Step<70) return;
                GetWorldTimerManager().ClearTimer(*WalkTimer);
                const double Travel=FVector::Dist2D(Before,GetPawn()->GetActorLocation());
                const bool bMoved=Travel>15.f;
                UE_LOG(LogTemp,Display,TEXT("RAIN_AVATAR_MOTION distance=%.1f moved=%d animated=%d male=%d"),Travel,bMoved,*MovingBone,bMale);
                Finish(bMoved && (!bMale || *MovingBone) && PartyPawns[0]->IsMaleLook()==bMale,
                    bMale?TEXT("male preview, cinematic, courtyard, movement and retargeted leg animation"):
                          TEXT("female preview, cinematic, courtyard and movement"));
            }),.016f,true);
        }),.85f,false);
    }),2.f,false);
}
#endif

#undef LOCTEXT_NAMESPACE
