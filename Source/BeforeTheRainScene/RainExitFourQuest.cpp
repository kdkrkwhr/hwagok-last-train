#include "RainExitFourQuest.h"
#include "RainEncounterJournal.h"
#include "RainActionCharacter.h"
#include "RainFriends.h"
#include "RainRpgCameraArm.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Kismet/GameplayStatics.h"
#include "RainPlayController.h"
#include "Sound/SoundWaveProcedural.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"

#define LOCTEXT_NAMESPACE "RainExitFour"

namespace
{
constexpr uint8 AllClues=7;
constexpr int32 NotebookOwner=8;
const FVector Chamber(3600,2200,0);
const FColor Timber(57,39,33), Trim(120,88,56), Stone(85,92,99), Deep(27,39,50);
const FColor PlainGlass(51,93,101), OddGlass(123,161,148), ClueGold(213,179,106);
bool Near(const APawn& Pawn,FVector Spot,float Reach)
{
    const FVector Delta=Pawn.GetActorLocation()-Spot;
    return FMath::Abs(Delta.Z)<150 && Delta.SizeSquared2D()<=FMath::Square(Reach);
}
}

ARainExitFourQuest::ARainExitFourQuest()
{
    PrimaryActorTick.bCanEverTick=true;
    PrimaryActorTick.bStartWithTickEnabled=false;
    RootComponent=CreateDefaultSubobject<USceneComponent>(TEXT("ExitFourRoot"));
    RootComponent->SetMobility(EComponentMobility::Movable);
    SlidingPanel=CreateDefaultSubobject<USceneComponent>(TEXT("OddWindowCover"));
    SlidingPanel->SetupAttachment(RootComponent);
    Tags.Add(TEXT("RainExitFourQuest"));
}

ARainExitFourQuest* ARainExitFourQuest::Find(const UWorld& World)
{
    for (TActorIterator<ARainExitFourQuest> It(&World);It;++It)
        if (It->Cube) return *It;
    return nullptr;
}

UStaticMeshComponent* ARainExitFourQuest::Box(USceneComponent* Parent,FVector Position,FVector Size,FColor Color,bool bSolid)
{
    auto* Piece=NewObject<UStaticMeshComponent>(this);
    AddInstanceComponent(Piece);
    Piece->SetupAttachment(Parent);
    Piece->SetStaticMesh(Cube);
    Piece->SetRelativeLocation(Position);
    Piece->SetRelativeScale3D(Size/100.);
    Piece->SetCollisionProfileName(bSolid ? TEXT("BlockAll") : TEXT("NoCollision"));
    Piece->SetGenerateOverlapEvents(false);
    if (auto* Mat=UMaterialInstanceDynamic::Create(Material,Piece))
    {
        Mat->SetVectorParameterValue(TEXT("Color"),FLinearColor::FromSRGBColor(Color));
        Piece->SetMaterial(0,Mat);
    }
    Piece->RegisterComponent();
    return Piece;
}

FVector ARainExitFourQuest::WindowSpot(bool bFalseWindow) const
{
    return GetActorLocation()+FVector(bFalseWindow ? 245. : -80.,-423,0);
}
FVector ARainExitFourQuest::ChamberSpot(float X) const
{
    return GetActorLocation()+Chamber+FVector(X,0,0);
}
bool ARainExitFourQuest::IsInside(const APawn& Pawn) const
{
    return Near(Pawn,ChamberSpot(0),430.f);
}

void ARainExitFourQuest::Window(FVector Position,bool bRight)
{
    const FColor Glass=bRight? OddGlass : PlainGlass;
    auto* Parent=bRight ? SlidingPanel.Get() : RootComponent.Get();
    if (bRight) SlidingPanel->SetRelativeLocation(Position);
    const FVector Base=bRight ? FVector::ZeroVector : Position;
    // Match the courtyard timber and add a small fourth pane in the right window.
    Box(Parent,Base+FVector(0,-12,119),{127,8,201},Deep);
    for (float X : {-65.f,65.f})
        Box(Parent,Base+FVector(X,0,117),{8,16,221},Timber);
    for (float Z : {22.f,215.f})
        Box(Parent,Base+FVector(0,0,Z),{142,18,9},Trim);
    for (float X : {-43.f,0.f,43.f})
        Box(Parent,Base+FVector(X,-3,115),{35,7,151},Glass);
    for (float Z : {66.f,135.f,190.f})
        Box(Parent,Base+FVector(0,4,Z),{130,7,5},Timber);
    if (bRight)
    {
        Box(Parent,Base+FVector(38,6,201),{17,5,15},ClueGold);
        Box(Parent,Base+FVector(28,6,201),{2,5,17},Trim);
        Box(Parent,Base+FVector(48,6,201),{2,5,17},Trim);
    }
}

bool ARainExitFourQuest::Build()
{
    Cube=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
    Material=LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    if (!Cube || !Material) return false;
    const FVector Right(-80,-456,0), Wrong(245,-456,0);
    Box(RootComponent,Right+FVector(0,-7,124),{145,5,231},Deep);
    Window(Right,true);
    Window(Wrong,false);
    // The tattoo artist's clue: three separate strokes point to the odd pane.
    Box(RootComponent,{-175,-442,143},{23,4,4},ClueGold);
    Box(RootComponent,{-166,-442,148},{13,4,3},ClueGold)->AddLocalRotation(FRotator(36,0,0));
    Box(RootComponent,{-166,-442,138},{13,4,3},ClueGold)->AddLocalRotation(FRotator(-36,0,0));

    // The entrance leads to a real, traversable side passage rather than the main combat map.
    Box(RootComponent,Chamber+FVector(0,0,-18),{780,370,36},Stone,true);
    Box(RootComponent,Chamber+FVector(0,0,263),{780,370,20},Deep,true);
    for (float Y : {-175.f,175.f})
        Box(RootComponent,Chamber+FVector(0,Y,129),{780,24,258},Stone,true);
    for (float X : {-382.f,382.f})
        Box(RootComponent,Chamber+FVector(X,0,129),{20,350,258},Deep,true);
    for (float X : {-275.f,-73.f,125.f,310.f})
    {
        Box(RootComponent,Chamber+FVector(X,-148,211),{28,8,33},ClueGold);
        auto* Lamp=NewObject<UPointLightComponent>(this);
        AddInstanceComponent(Lamp);
        Lamp->SetupAttachment(RootComponent);
        Lamp->SetRelativeLocation(Chamber+FVector(X,-133,200));
        Lamp->SetLightColor(FLinearColor(1.f,.83f,.6f));
        Lamp->SetIntensity(550.f);
        Lamp->SetAttenuationRadius(370.f);
        Lamp->SetCastShadows(false);
        Lamp->RegisterComponent();
    }
    // Two low, cool fills preserve the tunnel mood while revealing the walk
    // surface and keeping the reward visible from the entry.
    for (float X : {-241.f,209.f})
    {
        auto* Fill=NewObject<UPointLightComponent>(this);
        AddInstanceComponent(Fill);
        Fill->SetupAttachment(RootComponent);
        Fill->SetRelativeLocation(Chamber+FVector(X,49,202));
        Fill->SetLightColor(FLinearColor(.64f,.83f,1.f));
        Fill->SetIntensity(X<0 ? 340.f : 390.f);
        Fill->SetAttenuationRadius(415.f);
        Fill->SetCastShadows(false);
        Fill->RegisterComponent();
    }
    for (float Y : {-116.f,116.f})
        Box(RootComponent,Chamber+FVector(0,Y,1),{662,3,2},Trim);
    Box(RootComponent,Chamber+FVector(291,0,42),{60,103,84},Timber,true);
    Box(RootComponent,Chamber+FVector(285,0,86),{26,48,4},ClueGold);
    Box(RootComponent,Chamber+FVector(284,2,89),{19,38,3},PlainGlass);
    auto* Number=NewObject<UTextRenderComponent>(this);
    AddInstanceComponent(Number);
    Number->SetupAttachment(RootComponent);
    Number->SetRelativeLocationAndRotation(Chamber+FVector(366,0,177),FRotator(0,180,0));
    Number->SetHorizontalAlignment(EHTA_Center);
    Number->SetText(FText::FromString(TEXT("04")));
    Number->SetWorldSize(47.f);
    Number->SetTextRenderColor(ClueGold);
    Number->RegisterComponent();
    BuildClockLoop();
    BuildLastTrainSearch();
    BuildTrackZero();
    return true;
}

void ARainExitFourQuest::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (bOpen && Slide<1.f)
    {
        Slide=FMath::Min(1.f,Slide+DeltaSeconds*2.3f);
        SlidingPanel->SetRelativeLocation(FVector(-80+FMath::SmoothStep(0.f,1.f,Slide)*130,-456,0));
    }
    TickClockLoop(DeltaSeconds);
    TickTrackZero(DeltaSeconds);
    const bool bTrackActive=(!bTrackCleared && TrackVisitor.IsValid()) || (bTrackCleared && TrackDoorSlide<1.f);
    if (Slide>=1.f && !bLoopRunning && !bTrackActive) SetActorTickEnabled(false);
}

int32 ARainExitFourQuest::ClueCount() const
{
    return int32(Clues&1)+int32((Clues>>1)&1)+int32((Clues>>2)&1);
}

void ARainExitFourQuest::HeardFriend(int32 Index)
{
    if (bLoopReward && Index==NotebookOwner)
    {
        if (bHasRunLog) bSearchReturned=true;
        else if (GetWorld()->GetSubsystem<URainEncounterJournal>()->GuardsCleared()) bReadSearchSeal=true;
    }
    const uint8 Clue=Index==7 ? 1 : Index==12 ? 2 : Index==14 ? 4 : 0;
    if (!(Clue && !(Clues&Clue))) return;
    Clues|=Clue;
}
FText ARainExitFourQuest::Objective() const
{
    if (bSearchReturned) return TrackObjective();
    if (bLoopReward) return SearchObjective();
    if (bHasMap) return ClockObjective();
    if (bOpen) return LOCTEXT("FindMap","열린 통로에 들어가 노선도 조각을 찾자");
    if (Clues==AllClues) return LOCTEXT("FindOdd","벽의 표시 끝, 작은 창이 하나 더 있는 창틀을 조사하자");
    const int32 Next=!(Clues&1) ? 7 : !(Clues&2) ? 12 : 14;
    return FText::Format(LOCTEXT("ClueCount","단서 {0}/3 · {1}에게 물어보자"),
        FText::AsNumber(ClueCount()),RainFriends::Name(Next));
}

FText ARainExitFourQuest::Title() const
{
    if (bChapterEnded) return LOCTEXT("ChapterEnd","1챕터 완료 · 화곡역 막차");
    if (bSearchReturned) return LOCTEXT("TrackTitle","0번 선로");
    if (bLoopReward) return LOCTEXT("SearchTitle","막차 수색");
    return bHasMap ? LOCTEXT("ClockTitle","23:58의 반복") : LOCTEXT("ExitTitle","사라진 4번 출구");
}

FText ARainExitFourQuest::Hint(const APawn& Pawn) const
{
    if (const FText Track=TrackHint(Pawn); !Track.IsEmpty()) return Track;
    if (const FText Search=SearchHint(Pawn); !Search.IsEmpty()) return Search;
    if (const FText Clock=ClockHint(Pawn); !Clock.IsEmpty()) return Clock;
    const bool bExit=Near(Pawn,ChamberSpot(-294),95.f);
    const bool bMap=Near(Pawn,ChamberSpot(266),100.f);
    const bool bWindow=Near(Pawn,WindowSpot(),88.f);
    const bool bFalse=Near(Pawn,WindowSpot(true),88.f);
    if (!(bExit||bMap||bWindow||bFalse))
        return IsInside(Pawn) ? LOCTEXT("PassageHelp","WASD · 통로 살피기     F · 가까운 물건 조사") : FText::GetEmpty();
    if (!Feedback.IsEmpty() && GetWorld()->GetTimeSeconds() < FeedbackUntil) return Feedback;
    if (bExit) return LOCTEXT("Return","F · 마당으로 돌아가기");
    if (bMap) return bHasMap ? LOCTEXT("Taken","노선도 조각은 이미 챙겼다") : LOCTEXT("CopyMap","F · 노선도 조각 챙기기");
    if (bWindow && bOpen) return Slide>=.95f ? LOCTEXT("Go","F · 열린 통로로 들어가기") : LOCTEXT("Opening","창틀이 천천히 밀려난다…");
    return LOCTEXT("Inspect","F · 창틀 조사하기");
}

void ARainExitFourQuest::Show(FText Caption)
{
    Feedback=MoveTemp(Caption);
    FeedbackUntil=GetWorld()->GetTimeSeconds()+2.8;
}

void ARainExitFourQuest::Move(APawn& Pawn,const FVector& Destination,float Yaw)
{
    const FRotator View(-8,Yaw,0);
    const FVector Point=Destination+FVector(0,0,Pawn.GetSimpleCollisionHalfHeight()+4.);
    Pawn.SetActorLocationAndRotation(Point,FRotator(0,Yaw,0),false,nullptr,ETeleportType::ResetPhysics);
    Pawn.ConsumeMovementInputVector();
    if (auto* Member=Cast<ARainActionCharacter>(&Pawn))
    {
        Member->GetCharacterMovement()->StopMovementImmediately();
        Member->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
        Member->SetWorkshopCamera(IsInLoop(Pawn) || IsInSearch(Pawn) || IsOnTrack(Pawn));
        if (auto* Arm=Cast<URainRpgCameraArm>(Member->CameraBoom.Get())) Arm->ResetRecovery();
    }
    if (auto* PC=Cast<APlayerController>(Pawn.GetController()))
    {
        PC->SetControlRotation(View);
        if (auto* Camera=PC->PlayerCameraManager.Get())
        {
            Camera->SetManualCameraFade(0.f,FLinearColor::Black,false);
            Camera->StopCameraFade();
            Camera->SetGameCameraCutThisFrame();
        }
    }
    Feedback=FText::GetEmpty();
}

bool ARainExitFourQuest::Interact(APawn& Pawn)
{
    if (InteractTrack(Pawn) || InteractSearch(Pawn) || InteractClock(Pawn)) return true;
    if (Near(Pawn,ChamberSpot(-294),95.f))
    {
        Move(Pawn,WindowSpot()+FVector(0,145,0),90.f);
        return true;
    }
    if (Near(Pawn,ChamberSpot(266),100.f))
    {
        if (!bHasMap)
        {
            bHasMap=true;
            Show(LOCTEXT("Found","노선도 조각을 챙겼다. 이곳에는 정말 4번 출구가 있었다."));
        }
        return true;
    }
    if (Near(Pawn,WindowSpot(true),88.f))
    {
        Show(LOCTEXT("FalseWindow","작은 칸이 더 있지는 않다. 그림 속 창이 아니다."));
        return true;
    }
    if (!Near(Pawn,WindowSpot(),88.f)) return false;
    if (bOpen)
    {
        if (Slide>=.95f) Move(Pawn,ChamberSpot(-167),0.f);
        return true;
    }
    if (Clues!=AllClues)
    {
        Show(LOCTEXT("NeedClues","창틀이 움직이지 않는다. 마당에서 단서를 더 모으자."));
        return true;
    }
    bOpen=true;
    Feedback=FText::GetEmpty();
    SetActorTickEnabled(true);
    return true;
}
#undef LOCTEXT_NAMESPACE

#include "RainClockLoop.inl"
#include "RainLastTrainSearch.inl"
#include "RainTrackZero.inl"
