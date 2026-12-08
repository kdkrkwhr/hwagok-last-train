#include "RainLastTrainPrologue.h"
#include "RainPlayController.h"
#include "RainFriends.h"
#include "RainFriendLooks.h"
#include "Animation/SkeletalMeshActor.h"
#include "CineCameraActor.h"
#include "CineCameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "HAL/FileManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Styling/CoreStyle.h"
#include "UnrealClient.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
constexpr float Arrival=4.1f;
constexpr float Rewind=7.4f;
constexpr float Courtyard=10.8f;
constexpr float ClipEnd=15.2f;
constexpr int32 Seats=15;

float Ease(float T, float A, float B)
{
    return FMath::SmoothStep(A,B,T);
}
}

ARainLastTrainPrologue::ARainLastTrainPrologue()
{
    PrimaryActorTick.bCanEverTick=true;
    PrimaryActorTick.bStartWithTickEnabled=false;
    RootComponent=CreateDefaultSubobject<USceneComponent>(TEXT("StationRoot"));
    RootComponent->SetMobility(EComponentMobility::Movable);
    Train=CreateDefaultSubobject<USceneComponent>(TEXT("LastTrain"));
    Train->SetupAttachment(RootComponent);
    Tags.Add(TEXT("RainLastTrainOpening"));
}

UStaticMeshComponent* ARainLastTrainPrologue::Box(USceneComponent* Parent,FVector Center,FVector Size,FColor Color)
{
    auto* Part=NewObject<UStaticMeshComponent>(this);
    AddInstanceComponent(Part);
    Part->SetupAttachment(Parent);
    Part->SetStaticMesh(Cube);
    Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Part->SetRelativeLocation(Center);
    Part->SetRelativeScale3D(Size/100.);
    if (auto* Mat=UMaterialInstanceDynamic::Create(BasicMaterial,Part))
    {
        Mat->SetVectorParameterValue(TEXT("Color"),FLinearColor::FromSRGBColor(Color));
        Part->SetMaterial(0,Mat);
    }
    Part->RegisterComponent();
    return Part;
}

void ARainLastTrainPrologue::Light(FVector Center,FColor Color,float Lumens,float Radius)
{
    auto* L=NewObject<UPointLightComponent>(this);
    AddInstanceComponent(L);
    L->SetupAttachment(RootComponent);
    L->SetRelativeLocation(Center);
    L->SetLightColor(Color);
    L->SetIntensity(Lumens);
    L->SetAttenuationRadius(Radius);
    L->SetCastShadows(false);
    L->RegisterComponent();
}
void ARainLastTrainPrologue::TextAt(FVector Center,float Yaw,const TCHAR* Value,float Size)
{
    auto* Label=NewObject<UTextRenderComponent>(this);
    AddInstanceComponent(Label);
    Label->SetupAttachment(RootComponent);
    Label->SetRelativeLocationAndRotation(Center,FRotator(0,Yaw,0));
    Label->SetText(FText::FromString(Value));
    Label->SetHorizontalAlignment(EHTA_Center);
    Label->SetVerticalAlignment(EVRTA_TextCenter);
    Label->SetTextRenderColor(FColor(224,238,231));
    Label->SetWorldSize(Size);
    Label->RegisterComponent();
}

bool ARainLastTrainPrologue::BuildPlatform(AActor& Protagonist)
{
    Cube=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
    BasicMaterial=LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    if (!Cube || !BasicMaterial) return false;
    const FColor Tile(125,137,140), Wall(99,120,125), Shadow(39,55,62), Black(18,29,38);
    const FColor Olive(77,128,102), Gold(243,189,62), White(220,230,227), Metal(179,201,206);
    const FColor Glass(39,96,112), Interior(174,153,107);

    Box(RootComponent,{0,-151,-18},{3100,580,36},Tile);
    Box(RootComponent,{0,-433,161},{3100,18,325},Wall);
    Box(RootComponent,{0,530,165},{3100,18,330},Shadow);
    Box(RootComponent,{0,44,327},{3100,970,23},Shadow);
    Box(RootComponent,{0,351,-61},{3300,374,48},Black);
    Box(RootComponent,{0,138,2},{3100,23,4},Gold);
    Box(RootComponent,{0,104,1},{3100,1.5,3},White);
    Box(RootComponent,{0,271,-34},{3100,9,7},Metal);
    Box(RootComponent,{0,393,-34},{3100,9,7},Metal);
    Box(RootComponent,{0,-419,207},{3060,9,25},Olive);

    for (int32 I=-7; I<=7; ++I)
    {
        const float X=I*198.f;
        Box(RootComponent,{X,-180,.2f},{1.2f,583,1},Shadow);
        Box(RootComponent,{X+10,134,3.8f},{100,11,2.5f},Gold);
        if (I%2==0)
        {
            Box(RootComponent,{X,-160,309},{113,19,7},White);
            Box(RootComponent,{X+6,-380,158},{36,41,320},Shadow);
            Box(RootComponent,{X,327,-39},{26,160,7},Shadow);
        }
    }
    Box(RootComponent,{-105,-403,253},{315,22,58},Black);
    Box(RootComponent,{-250,-389,253},{18,4,48},Gold);
    TextAt({-105,-389,254},90,TEXT("05   HWAGOK"),31);
    Box(RootComponent,{-114,57,271},{267,24,55},Black);
    TextAt({-114,43,271},-90,TEXT("LAST TRAIN"),24);
    for (float X : {-650.f,-200.f,260.f,715.f})
    {
        Light({X,-195,270},FColor(219,234,246),2100,610);
        Light({X,200,250},FColor(242,198,119),1450,560);
    }
    Light({-370,-345,155},FColor(219,238,246),420,420);

    // A separate stage prop never reuses or changes the dungeon train and encounters.
    Box(Train,{0,327,286},{1610,321,19},Metal);
    Box(Train,{0,330,-2},{1606,317,28},Shadow);
    Box(Train,{0,469,145},{1600,23,270},Interior);
    Box(Train,{-430,171,136},{686,25,267},Metal);
    Box(Train,{450,171,136},{692,25,267},Metal);
    Box(Train,{0,171,246},{206,24,51},Metal);
    Box(Train,{-451,157,67},{647,5,31},Olive);
    Box(Train,{444,157,67},{683,5,31},Olive);
    Box(Train,{0,176,21},{206,27,12},Gold);
    Box(Train,{0,440,61},{270,16,69},Shadow);
    Box(Train,{0,351,266},{315,18,7},White);
    for (float X : {-614.f,-421.f,-233.f,229.f,421.f,614.f})
    {
        Box(Train,{X,155,168},{139,9,81},Shadow);
        Box(Train,{X,150,168},{128,3,71},Glass);
        Box(Train,{X+43,147,171},{1.5f,1.5f,63},Metal);
    }
    LeftDoor=Box(Train,{-47,150,126},{92,11,207},Olive);
    RightDoor=Box(Train,{47,150,126},{92,11,207},Olive);
    for (auto* Door : {LeftDoor.Get(),RightDoor.Get()})
    {
        // Box scales its child transform, so windows use local unit-cube coordinates.
        Box(Door,{0,-.57f,.15f},{63,28,33},Glass);
        Box(Door,{0,-.57f,-.29f},{94,24,4},Metal);
    }

    const FVector Widths[] = {{-500,-226,0},{-324,-222,0},{-230,-81,0},{-84,-190,0},{68,-225,0},
        {230,-245,0},{410,-208,0},{556,-202,0},{676,-109,0},{734,-265,0},
        {-328,-74,0},{-152,-69,0},{43,-90,0},{225,-77,0},{415,-71,0}};
    static_assert(UE_ARRAY_COUNT(Widths)==Seats);
    FActorSpawnParameters Spawn;
    Spawn.ObjectFlags=RF_Transient;
    Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    Spawn.Owner=this;
    for (int32 I=0; I<Seats; ++I)
    {
        const float Yaw=82.f+(I%3-1)*12.f;
        auto* Anchor=GetWorld()->SpawnActor<ASkeletalMeshActor>(GetActorLocation()+Widths[I],FRotator(0,Yaw,0),Spawn);
        if (!Anchor) continue;
        SceneryActors.Add(Anchor);
        Anchor->SetActorEnableCollision(false);
        if (!RainFriendLooks::Dress(*GetWorld(),*Anchor,I,Yaw)) continue;
        ++CastCount;
        TArray<AActor*> Looks;
        Anchor->GetAttachedActors(Looks);
        for (auto* Look : Looks) SceneryActors.Add(Look);
    }

    Protagonist.SetActorLocationAndRotation(GetActorLocation()+FVector(-40,-72,92),FRotator(0,86,0));
    Protagonist.SetActorHiddenInGame(false);
    Camera=GetWorld()->SpawnActor<ACineCameraActor>(GetActorLocation(),FRotator::ZeroRotator,Spawn);
    if (!Camera) return false;
    SceneryActors.Add(Camera);
    auto* Lens=Camera->GetCineCameraComponent();
    Lens->SetCurrentFocalLength(26.f);
    Lens->FocusSettings.FocusMethod=ECameraFocusMethod::DoNotOverride;
    return true;
}

void ARainLastTrainPrologue::BuildOverlay()
{
    if (!GEngine || !GEngine->GameViewport) return;
    const FLinearColor Muted(.67f,.78f,.80f), Cyan(.61f,.94f,.87f), Paper(.96f,.97f,.95f), Orange(.99f,.62f,.30f);
    const auto Card=FLinearColor(.014f,.026f,.035f,.9f);
    Overlay=SNew(SOverlay).Visibility(EVisibility::HitTestInvisible)
        +SOverlay::Slot()
        [
            SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
            .BorderBackgroundColor_Lambda([this]{
                return FLinearColor(0.007f,.015f,.025f,Ease(Time,8.55f,9.25f));
            })
        ]
        +SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(34,26)
        [
            SNew(SVerticalBox)
            +SVerticalBox::Slot().AutoHeight()
            [ SNew(STextBlock).Text(FText::FromString(TEXT("PROLOGUE  /  LINE 05")))
                .Font(FCoreStyle::GetDefaultFontStyle("Bold",11)).ColorAndOpacity(Muted) ]
            +SVerticalBox::Slot().AutoHeight().Padding(0,3)
            [ SNew(STextBlock).Text(FText::FromString(TEXT("화곡역 · 막차")))
                .Font(FCoreStyle::GetDefaultFontStyle("Bold",24)).ColorAndOpacity(Paper) ]
        ]
        +SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(30,23)
        [
            SNew(SBorder).Padding(FMargin(20,8,20,11)).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(Card)
            [
                SNew(SVerticalBox)
                +SVerticalBox::Slot().AutoHeight()
                [ SNew(STextBlock).Text(FText::FromString(TEXT("승강장 안내")))
                    .Font(FCoreStyle::GetDefaultFontStyle("Regular",10)).ColorAndOpacity(Muted) ]
                +SVerticalBox::Slot().AutoHeight()
                [ SNew(STextBlock).Text_Lambda([this]{
                    return FText::FromString(Time<Rewind ? TEXT("23:59") : TEXT("23:58"));
                }).Font(FCoreStyle::GetDefaultFontStyle("Bold",27))
                .ColorAndOpacity_Lambda([this,Cyan,Orange]{return FSlateColor(Time<Rewind ? Cyan : Orange);}) ]
            ]
        ]
        +SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
        [
            SNew(SVerticalBox).Visibility_Lambda([this] {return Time>=9.f ? EVisibility::HitTestInvisible : EVisibility::Collapsed;})
            +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
            [ SNew(STextBlock).Text(FText::FromString(TEXT("화곡역 막차")))
               .Font(FCoreStyle::GetDefaultFontStyle("Bold",46)).ColorAndOpacity(Paper) ]
            +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0,10)
            [ SNew(STextBlock).Text(FText::FromString(TEXT("01   낯선 마당")))
                .Font(FCoreStyle::GetDefaultFontStyle("Regular",14)).ColorAndOpacity(Cyan) ]
        ]
        +SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(20,0,20,50)
        [
            SNew(SBorder).Padding(FMargin(16,9)).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(Card)
            .Visibility_Lambda([this]{return Time<9.f ? EVisibility::HitTestInvisible : EVisibility::Collapsed;})
            [
                SNew(STextBlock).Text_Lambda([this]{
                    const TCHAR* Line=Time<2.8f ? TEXT("김씨와 동네 사람들은 오늘도 같은 막차를 기다렸다.")
                        : Time<5.8f ? TEXT("안내방송  |  이번 열차가 오늘의 마지막 열차입니다.")
                        : Time<Rewind ? TEXT("김씨  |  내리는 사람이 아무도 없어.")
                        : TEXT("김씨  |  잠깐. 시간이 뒤로 갔어.");
                    return FText::FromString(Line);
                }).Font(FCoreStyle::GetDefaultFontStyle("Regular",17)).ColorAndOpacity(Paper)
            ]
        ]
        +SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(24,18)
        [ SNew(STextBlock).Text(FText::FromString(TEXT("SPACE  건너뛰기")))
            .Font(FCoreStyle::GetDefaultFontStyle("Bold",11)).ColorAndOpacity(Muted) ];
    GEngine->GameViewport->AddViewportWidgetContent(Overlay.ToSharedRef(),970);
}

bool ARainLastTrainPrologue::Play(ARainPlayController& Controller,AActor& Protagonist)
{
    PC=&Controller;
    if (!BuildPlatform(Protagonist)) return false;
#if WITH_EDITOR
    const TCHAR* Args=FCommandLine::Get();
    bQA=FParse::Param(Args,TEXT("RainOpeningQA"));
    bSkipQA=FParse::Param(Args,TEXT("RainOpeningSkipQA"));
    bRecord=FParse::Value(Args,TEXT("RainOpeningRecord="),RecordDirectory);
    if (bRecord) IFileManager::Get().MakeDirectory(*RecordDirectory,true);
#endif
    Train->SetRelativeLocation(FVector(-2500,0,0));
    PC->SetViewTarget(Camera);
    BuildOverlay();
    SetActorTickEnabled(true);
    UE_LOG(LogTemp,Display,TEXT("RAIN_OPENING cast=%d plus protagonist"),CastCount);
    return true;
}

void ARainLastTrainPrologue::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!PC) return;
    Time+=DeltaSeconds;
    if (!bHandedOff)
    {
        const float ArrivalAlpha=Ease(Time,1.8f,Arrival);
        Train->SetRelativeLocation(FVector(FMath::Lerp(-2500.f,0.f,ArrivalAlpha),0,0));
        if (LeftDoor && RightDoor)
        {
            Roll=Ease(Time,5.2f,6.45f);
            LeftDoor->SetRelativeLocation(FVector(-47.f-88.f*Roll,150,126));
            RightDoor->SetRelativeLocation(FVector(47.f+88.f*Roll,150,126));
            bSawDoors |= Roll>.99f;
        }
        if (Time>=Rewind) bSawRewind=true;
        const float Push=Ease(Time,0.f,4.7f);
        const float Cut=Ease(Time,4.7f,6.4f);
        const FVector View=FMath::Lerp(FVector(-710,-355,214),FVector(-590,-334,204),Push);
        const FVector DoorView=FMath::Lerp(View,FVector(-202,-340,183),Cut);
        const FVector Target=FMath::Lerp(FVector(-52,30,120),FVector(-10,150,128),Cut);
        if (Camera) Camera->SetActorLocationAndRotation(GetActorLocation()+DoorView,(Target-DoorView).Rotation());
        if (Time>=Courtyard) HandOff();
    }
#if WITH_EDITOR
    if (bRecord)
    {
        if (bHandedOff && Time>Courtyard+.9f && Time<Courtyard+3.5f)
            if (APawn* Pawn=PC->GetPawn())
                Pawn->AddMovementInput(PC->GetControlRotation().Yaw==0.f ? FVector::ForwardVector :
                    FRotator(0,PC->GetControlRotation().Yaw,0).Vector(),1.f);
        if (Time<ClipEnd) RecordFrame();
        else VerifyFinish();
    }
    else if (bHandedOff && (bQA || bSkipQA)) VerifyFinish();
#endif
}

void ARainLastTrainPrologue::Skip()
{
    if (!bHandedOff) HandOff();
}

void ARainLastTrainPrologue::RemoveOverlay()
{
    if (Overlay && GEngine && GEngine->GameViewport)
        GEngine->GameViewport->RemoveViewportWidgetContent(Overlay.ToSharedRef());
    Overlay.Reset();
}

void ARainLastTrainPrologue::HandOff()
{
    if (bHandedOff || !PC) return;
    bHandedOff=true;
    RemoveOverlay();
    PC->FinishLastTrainOpening(*this);
#if WITH_EDITOR
    if (const APawn* Pawn=PC->GetPawn()) HandoffLocation=Pawn->GetActorLocation();
    if (bRecord || bQA || bSkipQA)
    {
        SetActorHiddenInGame(true);
        for (AActor* Actor : SceneryActors) if (IsValid(Actor)) Actor->SetActorHiddenInGame(true);
        return;
    }
#endif
    Destroy();
}

void ARainLastTrainPrologue::EndPlay(const EEndPlayReason::Type Reason)
{
    RemoveOverlay();
    for (int32 I=SceneryActors.Num()-1;I>=0;--I)
        if (IsValid(SceneryActors[I])) SceneryActors[I]->Destroy();
    SceneryActors.Reset();
    Super::EndPlay(Reason);
}

#if WITH_EDITOR
void ARainLastTrainPrologue::RecordFrame()
{
    const FString Name=FPaths::Combine(RecordDirectory,FString::Printf(TEXT("last-train-%05d.png"),Frame++));
    FScreenshotRequest::RequestScreenshot(Name,true,false,false,FIntRect(),true);
}
void ARainLastTrainPrologue::VerifyFinish()
{
    const APawn* Pawn=PC->GetPawn();
    const bool bWalked=!bRecord || (Pawn && FVector::Dist2D(HandoffLocation,Pawn->GetActorLocation())>25.);
    const bool bPassed=CastCount==Seats && (bSkipQA || (bSawDoors && bSawRewind))
        && PC->IsInCourtyard() && PC->GetPlayMode()==EGamePlayMode::ActionCombat
        && Pawn && PC->GetViewTarget()==Pawn && !PC->bShowMouseCursor && !Overlay && bWalked;
    UE_LOG(LogTemp,Display,TEXT("RAIN_RPG_QA result=%s detail=opening %s cast=%d doors=%d rewind=%d courtyard=%d moved=%d frames=%d"),
        bPassed ? TEXT("PASS") : TEXT("FAIL"),bSkipQA ? TEXT("skip") : TEXT("complete"),CastCount,
        bSawDoors,bSawRewind,PC->IsInCourtyard(),bWalked,Frame);
    FPlatformMisc::RequestExitWithStatus(false,bPassed ? 0 : 1);
    Destroy();
}
#endif
