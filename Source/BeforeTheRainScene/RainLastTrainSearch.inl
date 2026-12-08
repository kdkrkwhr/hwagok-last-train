#define LOCTEXT_NAMESPACE "RainLastTrainSearch"

namespace
{
const FVector LostPropertyRoom(5630,2600,11000);
constexpr int32 RecordDesk=0, SealBoard=1, LockerA=2, LockerB=3, LockerC=4, ReturnDoor=5;

const FVector SearchPoints[]={
    {-125,-225,0},{105,225,0},
    {279,-183,0},{279,0,0},{279,183,0},
    {-300,0,0}
};
const FColor NightInk(28,40,51), Olive(75,113,113), Brass(227,182,101), Ivory(231,222,194);
}

FVector ARainExitFourQuest::SearchEntrance() const
{
    return ChamberSpot(40)+FVector(0,96,0);
}

FVector ARainExitFourQuest::SearchSpot(int32 Index) const
{
    return GetActorLocation()+LostPropertyRoom+SearchPoints[Index];
}

bool ARainExitFourQuest::IsInSearch(const APawn& Pawn) const
{
    const FVector Offset=Pawn.GetActorLocation()-GetActorLocation()-LostPropertyRoom;
    return FMath::Abs(Offset.X)<426 && FMath::Abs(Offset.Y)<328 && Offset.Z>-95 && Offset.Z<270;
}

int32 ARainExitFourQuest::SearchClueCount() const
{
    return int32(bReadSearchRegister)+int32(bReadSearchSeal);
}

void ARainExitFourQuest::BuildLastTrainSearch()
{
    const auto Part=[&](FVector P,FVector Size,FColor Color,bool bSolid=false)
    {
        return Box(RootComponent,LostPropertyRoom+P,Size,Color,bSolid);
    };
    const auto Sign=[&](FVector P,float Yaw,const TCHAR* Value,float Size,FColor Color)
    {
        auto* Text=NewObject<UTextRenderComponent>(this);
        AddInstanceComponent(Text);
        Text->SetupAttachment(RootComponent);
        Text->SetRelativeLocationAndRotation(LostPropertyRoom+P,FRotator(0,Yaw,0));
        Text->SetHorizontalAlignment(EHTA_Center);
        Text->SetVerticalAlignment(EVRTA_TextCenter);
        Text->SetText(FText::FromString(Value));
        Text->SetWorldSize(Size);
        Text->SetTextRenderColor(Color);
        Text->RegisterComponent();
    };
    Part({0,0,-19},{855,650,38},FColor(91,99,101),true);
    Part({0,0,288},{855,650,18},NightInk,true);
    for (float Y : {-317.f,317.f})
    {
        Part({0,Y,143},{855,20,286},FColor(65,81,89),true);
        Part({0,Y*.966f,110},{838,4,13},Olive);
        Part({0,Y*.965f,23},{838,7,36},NightInk);
    }
    for (float X : {-418.f,418.f})
        Part({X,0,143},{20,650,286},NightInk,true);
    Part({-402,0,118},{12,125,208},Olive);
    Sign({-393,0,233},0,TEXT("RETURN"),24,Ivory);
    Sign({401,0,248},180,TEXT("LOST PROPERTY"),42,Brass);
    Part({-125,-280,44},{123,67,88},NightInk,true);
    Part({-125,-279,90},{135,79,8},Olive);
    Part({-127,-265,96},{55,34,4},Ivory);
    for(float X : {-150.f,-126.f,-101.f}) Part({X,-264,99},{13,22,1},Brass);
    Sign({-125,-300,152},90,TEXT("REGISTER"),24,Ivory);
    Part({105,303,145},{147,12,114},NightInk);
    Part({105,296,145},{137,4,101},Olive);
    Sign({105,290,163},-90,TEXT("SEAL LOG"),27,Ivory);
    Sign({105,290,127},-90,TEXT("23:58"),27,Brass);
    const TCHAR* Labels[]={TEXT("A / 02 / STAR"),TEXT("B / 02 / MOON"),TEXT("C / 01 / MOON")};
    for (int32 I=0; I<3; ++I)
    {
        const float Y=SearchPoints[LockerA+I].Y;
        const FColor Paints[]={FColor(111,94,72),FColor(71,107,109),FColor(81,87,109)};
        Part({381,Y,107},{52,153,210},Paints[I],true);
        Part({353,Y,157},{4,142,43},NightInk);
        Sign({349,Y,158},180,Labels[I],20,Ivory);
        Part({347,Y+47,111},{10,7,26},Brass);
        Part({359,Y,16},{8,141,7},NightInk);
    }
    for (float X : {-290.f,0.f,260.f})
    {
        Part({X,0,274},{76,260,7},Ivory);
        auto* Light=NewObject<UPointLightComponent>(this);
        AddInstanceComponent(Light);
        Light->SetupAttachment(RootComponent);
        Light->SetRelativeLocation(LostPropertyRoom+FVector(X,0,233));
        Light->SetLightColor(X<0 ? FLinearColor(.75f,.91f,1.f) : FLinearColor(1.f,.90f,.76f));
        Light->SetIntensity(2350.f);
        Light->SetAttenuationRadius(551.f);
        Light->SetCastShadows(false);
        Light->RegisterComponent();
    }
    const FVector Door=SearchEntrance()-GetActorLocation();
    Box(RootComponent,Door+FVector(0,65,109),{116,8,207},NightInk);
    Box(RootComponent,Door+FVector(0,60,116),{102,5,192},Olive);
    Box(RootComponent,Door+FVector(37,55,103),{5,8,18},Brass);
    Box(RootComponent,Door+FVector(0,54,190),{65,4,17},Brass);
    Tags.Add(TEXT("RainSearchInstalled"));
}

FText ARainExitFourQuest::SearchObjective() const
{
    if (bSearchReturned) return LOCTEXT("Returned","완료 · 운행수첩 전달 · 다음 단서: 0번 선로");
    if (bHasRunLog)
        return FText::Format(LOCTEXT("FindOwner","운행수첩을 찾았다. 마당의 {0}에게 보여주자."),RainFriends::Name(NotebookOwner));
    if (SearchClueCount()==2) return LOCTEXT("Match","02번 차량 · 달(MOON) 봉인. 두 기록에 맞는 보관함을 찾자.");
    if (bReadSearchRegister) return LOCTEXT("OneCar","기록 1/2 · 02번 차량. 봉인 일지를 확인하자.");
    if (bReadSearchSeal) return LOCTEXT("OneSeal","기록 1/2 · 달(MOON) 봉인. 승차 기록을 확인하자.");
    return LOCTEXT("Start","자정행 승차권으로 4번 통로의 분실물 보관실을 열자.");
}

FText ARainExitFourQuest::SearchHint(const APawn& Pawn) const
{
    if (Near(Pawn,SearchEntrance(),74.f))
    {
        if (!Feedback.IsEmpty() && GetWorld()->GetTimeSeconds()<FeedbackUntil) return Feedback;
        return bLoopReward ? LOCTEXT("Unlock","F · 분실물 보관실 들어가기") : LOCTEXT("Locked","F · 보관실 문 조사");
    }
    if (!IsInSearch(Pawn)) return FText::GetEmpty();
    if (!Feedback.IsEmpty() && GetWorld()->GetTimeSeconds()<FeedbackUntil) return Feedback;
    if (Near(Pawn,SearchSpot(RecordDesk),90.f)) return LOCTEXT("Desk","F · 승차 기록 읽기");
    if (Near(Pawn,SearchSpot(SealBoard),90.f)) return LOCTEXT("Board","F · 봉인 일지 읽기");
    if (Near(Pawn,SearchSpot(ReturnDoor),90.f)) return LOCTEXT("Return","F · 4번 통로로 돌아가기");
    for (int32 I=LockerA; I<=LockerC; ++I)
        if (Near(Pawn,SearchSpot(I),90.f))
            return FText::Format(LOCTEXT("Locker","F · 보관함 {0} 확인"),FText::FromString(FString::Chr(TCHAR('A'+I-LockerA))));
    return LOCTEXT("Explore","보관실 · 승차 기록과 봉인 일지를 대조하자");
}

bool ARainExitFourQuest::InteractSearch(APawn& Pawn)
{
    if (Near(Pawn,SearchEntrance(),74.f))
    {
        if (!bLoopReward) Show(LOCTEXT("LockedMsg","‘자정행 승차권 전용’이라고 적혀 있다."));
        else Move(Pawn,GetActorLocation()+LostPropertyRoom+FVector(-140,0,0),0.f);
        return true;
    }
    if (!IsInSearch(Pawn)) return false;
    if (Near(Pawn,SearchSpot(ReturnDoor),90.f))
        Move(Pawn,SearchEntrance()-FVector(0,84,0),-90.f);
    else if (Near(Pawn,SearchSpot(RecordDesk),90.f))
    {
        bReadSearchRegister=true;
        Show(LOCTEXT("CarNumber","승차 기록 · 23:58에 02번 차량에서 수첩이 발견됐다."));
    }
    else if (Near(Pawn,SearchSpot(SealBoard),90.f))
    {
        bReadSearchSeal=true;
        Show(LOCTEXT("SealMark","봉인 일지 · 23:58에 들어온 수첩은 달(MOON) 표식으로 봉인했다."));
    }
    else for (int32 I=LockerA; I<=LockerC; ++I)
    {
        if (!Near(Pawn,SearchSpot(I),90.f)) continue;
        if (SearchClueCount()!=2)
            Show(LOCTEXT("NeedRecords","승차 기록과 봉인 표시를 먼저 확인하자."));
        else if (I!=LockerB)
            Show(I==LockerA ? LOCTEXT("WrongSeal","차량 번호는 맞지만 봉인 표시가 일치하지 않는다.")
                             : LOCTEXT("WrongCar","봉인 표시는 맞지만 차량 번호가 일치하지 않는다."));
        else if (bHasRunLog)
            Show(LOCTEXT("Empty","보관함은 비어 있다. 운행수첩은 이미 챙겼다."));
        else
        {
            bHasRunLog=true;
            Show(LOCTEXT("Recovered","운행수첩을 챙겼다. 마당으로 돌아가 주인을 찾자."));
        }
        break;
    }
    return true;
}

FText ARainExitFourQuest::SearchFriendLine(int32 Index) const
{
    if (Index!=NotebookOwner || !bLoopReward) return FText::GetEmpty();
    if (bSearchReturned) return LOCTEXT("Owner","내 수첩이 맞아. 마지막 줄을 봐. 이 열차는 종점 대신 0번 선로로 회송된다고 적혀 있어.");
    if (GetWorld()->GetSubsystem<URainEncounterJournal>()->GuardsCleared())
        return LOCTEXT("AfterFight","화곡역 통로가 조용해졌네. 개찰구에서 본 봉인은 달 모양이었어. 찾은 물건은 내게 가져와.");
    return LOCTEXT("Missing","막차를 기다리다 운행수첩을 잃어버렸어. 보관실 기록 두 가지를 대조해 봐. 화곡역 통로를 되찾으면 나도 봉인 표시를 확인해 볼게.");
}

#undef LOCTEXT_NAMESPACE
