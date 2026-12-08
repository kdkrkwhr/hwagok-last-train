#include "RainExitFourQuest.h"
#include "RainPlayController.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"

#define LOCTEXT_NAMESPACE "RainClockLoop"

namespace
{
const FVector Platform(4700,2600,11000);
constexpr float RevealAt=3.2f;
constexpr float ResetAt=25.f;
constexpr int32 RoundCount=3;
constexpr int32 Solutions[RoundCount]={1,0,2};
const FColor Panel(20,37,47), Teal(49,117,121), Chalk(194,219,213), Gold(230,183,97);

bool NearLoop(const APawn& Pawn,const FVector& Spot,float Reach)
{
    const FVector Delta=Pawn.GetActorLocation()-Spot;
    return FMath::Abs(Delta.Z)<155.f && Delta.SizeSquared2D()<=FMath::Square(Reach);
}
}

FVector ARainExitFourQuest::LoopAt(float X,float Y) const
{
    return GetActorLocation()+Platform+FVector(X,Y,0);
}

FVector ARainExitFourQuest::LoopEntrance() const
{
    return ChamberSpot(327)+FVector(0,-102,0);
}

FVector ARainExitFourQuest::LoopSign(int32 Index) const
{
    return LoopAt(221,(FMath::Clamp(Index,0,2)-1)*199.f);
}

FVector ARainExitFourQuest::LoopExit() const { return LoopAt(75,270); }
FVector ARainExitFourQuest::LoopReturn() const { return LoopAt(-276,-226); }

bool ARainExitFourQuest::IsInLoop(const APawn& Pawn) const
{
    const FVector Offset=Pawn.GetActorLocation()-LoopAt(0,0);
    return FMath::Abs(Offset.X)<365.f && FMath::Abs(Offset.Y)<355.f && FMath::Abs(Offset.Z)<245.f;
}

bool ARainExitFourQuest::HasRewound() const
{
    return bLoopRunning && LoopElapsed>=RevealAt;
}

void ARainExitFourQuest::BuildClockLoop()
{
    const auto Part=[&](FVector P,FVector Size,FColor Color,bool bSolid=false)
    {
        return Box(RootComponent,Platform+P,Size,Color,bSolid);
    };
    const auto TextAt=[&](FVector P,float Yaw,const TCHAR* Value,float Size,FColor Color)
    {
        auto* Text=NewObject<UTextRenderComponent>(this);
        AddInstanceComponent(Text);
        Text->SetupAttachment(RootComponent);
        Text->SetRelativeLocationAndRotation(Platform+P,FRotator(0,Yaw,0));
        Text->SetHorizontalAlignment(EHTA_Center);
        Text->SetVerticalAlignment(EVRTA_TextCenter);
        Text->SetText(FText::FromString(Value));
        Text->SetWorldSize(Size);
        Text->SetTextRenderColor(Color);
        Text->RegisterComponent();
        return Text;
    };
    Part({0,0,-18},{720,700,36},FColor(95,111,116),true);
    Part({0,0,283},{720,700,22},Panel,true);
    for (float Y : {-342.f,342.f})
    {
        Part({0,Y,137},{720,25,274},Panel,true);
        Part({0,Y*.67f,1},{680,6,2},Gold);
    }
    for (float X : {-350.f,350.f}) Part({X,0,137},{25,700,274},FColor(62,88,94),true);
    for (int32 I=0;I<3;++I)
    {
        const float Y=(I-1)*199.f;
        Part({331,Y,150},{15,156,63},Panel);
        Part({320,Y,150},{4,142,55},Teal);
        const FString Label=FString::Chr(TCHAR('A'+I));
        TextAt({316,Y-40,150},180,*Label,36,Chalk);
        LoopArrows.Add(TextAt({312,Y+20,150},180,TEXT(">"),43,Chalk));
        Part({329,Y,45},{17,119,8},Teal);
    }
    Part({330,0,229},{15,216,57},Panel);
    LoopClock=TextAt({315,0,229},180,TEXT("23:59"),40,Chalk);
    Part({74,324,113},{139,12,211},FColor(18,27,34));
    LoopGate=Part({74,313,113},{132,10,205},Teal);
    TextAt({74,310,226},-90,TEXT("EXIT"),28,Gold);
    Part({-276,-319,118},{110,12,200},Teal);
    TextAt({-276,-309,218},90,TEXT("BACK"),24,Chalk);
    for (float X : {-219.f,0.f,216.f})
    {
        Part({X,0,267},{60,205,7},Chalk);
        auto* Lamp=NewObject<UPointLightComponent>(this);
        AddInstanceComponent(Lamp);
        Lamp->SetupAttachment(RootComponent);
        Lamp->SetRelativeLocation(Platform+FVector(X,0,232));
        Lamp->SetLightColor(FLinearColor(.74f,.90f,1.f));
        Lamp->SetIntensity(2250.f);
        Lamp->SetAttenuationRadius(520.f);
        Lamp->SetCastShadows(false);
        Lamp->RegisterComponent();
    }
    // The new route is beside the existing fragment stand, not on top of it.
    Box(RootComponent,LoopEntrance()-GetActorLocation()+FVector(25,-30,131),{12,98,204},Panel);
    Box(RootComponent,LoopEntrance()-GetActorLocation()+FVector(20,-29,225),{17,111,13},Teal);
    Tags.Add(TEXT("RainClockLoopInstalled"));
}

void ARainExitFourQuest::SetClockVisual()
{
    if (!LoopClock) return;
    const bool bSolved=LoopRound>=RoundCount;
    const bool bShifted=HasRewound();
    LoopClock->SetText(FText::FromString(bSolved ? TEXT("00:00") : bShifted ? TEXT("23:58") : TEXT("23:59")));
    LoopClock->SetTextRenderColor(bShifted ? Gold : Chalk);
    for (int32 Index=0;Index<LoopArrows.Num();++Index)
        LoopArrows[Index]->SetText(FText::FromString(bShifted && !bSolved && Index==Solutions[LoopRound] ? TEXT("<") : TEXT(">")));
    if (LoopGate) LoopGate->SetVisibility(!bSolved);
}

void ARainExitFourQuest::RewindLoop(APawn& Pawn,FText Message)
{
    LoopElapsed=0.f;
    bLoopRunning=LoopRound<RoundCount;
    LoopVisitor=&Pawn;
    SetClockVisual();
    Move(Pawn,LoopAt(-135,0),0.f);
    if (!Message.IsEmpty()) Show(MoveTemp(Message));
    SetActorTickEnabled(bLoopRunning);
}

void ARainExitFourQuest::TickClockLoop(float DeltaSeconds)
{
    if (!bLoopRunning) return;
    auto* Pawn=LoopVisitor.Get();
    if (!Pawn || !IsInLoop(*Pawn))
    {
        bLoopRunning=false;
        return;
    }
    if (const auto* PC=Cast<ARainPlayController>(Pawn->GetController());
        PC && PC->GetPlayMode()==EGamePlayMode::UIMenu) return;
    const bool bShifted=HasRewound();
    LoopElapsed+=DeltaSeconds;
    if (!bShifted && HasRewound()) SetClockVisual();
    if (LoopElapsed>=ResetAt)
        RewindLoop(*Pawn,LOCTEXT("Timeout","막차 시간이 다시 돌아갔다. 바뀐 안내판을 찾아보자."));
}

FText ARainExitFourQuest::ClockObjective() const
{
    if (bLoopReward) return LOCTEXT("Done","완료 · 자정행 승차권을 챙겼다");
    if (LoopRound>=RoundCount) return LOCTEXT("Leave","시계가 자정으로 넘어갔다. 열린 문을 조사하자");
    if (!bLoopRunning) return LOCTEXT("Enter","노선도 조각이 가리키는 문을 4번 통로에서 조사하자");
    return FText::Format(HasRewound()
        ? LOCTEXT("Observe","{0}/3 · 달라진 안내판 하나를 조사하자 · {1}초")
        : LOCTEXT("Before","{0}/3 · 23:59의 안내판을 기억하자 · {1}초"),
        FText::AsNumber(LoopRound),
        FText::AsNumber(FMath::CeilToInt((HasRewound()?ResetAt:RevealAt)-LoopElapsed)));
}

FText ARainExitFourQuest::ClockHint(const APawn& Pawn) const
{
    if (NearLoop(Pawn,LoopEntrance(),79.f))
        return !Feedback.IsEmpty() && GetWorld()->GetTimeSeconds()<FeedbackUntil ? Feedback
            : bHasMap ? LOCTEXT("EnterLoop","F · 노선도에 표시된 승강장 문 열기")
                      : LOCTEXT("Locked","F · 잠긴 문 조사하기");
    if (!IsInLoop(Pawn)) return FText::GetEmpty();
    if (!Feedback.IsEmpty() && GetWorld()->GetTimeSeconds()<FeedbackUntil) return Feedback;
    if (NearLoop(Pawn,LoopReturn(),82.f)) return LOCTEXT("Return","F · 4번 통로로 돌아가기");
    if (NearLoop(Pawn,LoopExit(),105.f))
        return LoopRound>=RoundCount ? LOCTEXT("Claim","F · 자정행 승차권 챙기기")
                                     : LOCTEXT("Gate","시계가 되감기는 동안에는 문이 열리지 않는다");
    for (int32 I=0;I<3;++I)
        if (NearLoop(Pawn,LoopSign(I),110.f))
            return FText::Format(LOCTEXT("Check","F · 안내판 {0} 조사"),FText::FromString(FString::Chr(TCHAR('A'+I))));
    return LOCTEXT("Explore","WASD · 승강장 둘러보기     F · 안내판 조사");
}

bool ARainExitFourQuest::InteractClock(APawn& Pawn)
{
    if (NearLoop(Pawn,LoopEntrance(),79.f))
    {
        if (!bHasMap)
        {
            Show(LOCTEXT("NeedFragment","문에 노선도 모양 홈이 있다. 먼저 통로를 더 살펴보자."));
            return true;
        }
        if (!bLoopReward) RewindLoop(Pawn,FText::GetEmpty());
        else Move(Pawn,LoopAt(-135,0),0.f);
        return true;
    }
    if (!IsInLoop(Pawn)) return false;
    if (NearLoop(Pawn,LoopReturn(),82.f))
    {
        bLoopRunning=false;
        Move(Pawn,LoopEntrance()+FVector(-93,0,0),0.f);
    }
    else if (NearLoop(Pawn,LoopExit(),105.f) && LoopRound>=RoundCount)
    {
        const bool bNew=!bLoopReward;
        bLoopReward=true;
        Move(Pawn,LoopEntrance()+FVector(-93,0,0),0.f);
        if (bNew) Show(LOCTEXT("Ticket","00:00. 자정행 승차권을 챙겨 4번 통로로 돌아왔다."));
    }
    else if (LoopRound<RoundCount)
    {
        for (int32 I=0;I<3;++I)
        {
            if (!NearLoop(Pawn,LoopSign(I),110.f)) continue;
            if (!HasRewound())
            {
                Show(LOCTEXT("NotYet","아직 23:59다. 시계가 돌아가기 전, 화살표를 기억하자."));
                break;
            }
            if (I!=Solutions[LoopRound])
            {
                RewindLoop(Pawn,LOCTEXT("Wrong","그 안내판은 그대로다. 승강장이 처음으로 돌아갔다."));
                break;
            }
            ++LoopRound;
            if (LoopRound<RoundCount)
                RewindLoop(Pawn,LOCTEXT("Correct","바뀐 안내판을 찾았다. 다음 반복에는 다른 안내판이 바뀐다."));
            else
            {
                bLoopRunning=false;
                SetClockVisual();
                Show(LOCTEXT("Open","시계가 00:00으로 넘어갔다. 출구가 열렸다."));
            }
            break;
        }
    }
    return true;
}
#undef LOCTEXT_NAMESPACE
