#define LOCTEXT_NAMESPACE "RainTrackZero"

namespace
{
const FVector TrackZero(6910,2600,11000);
const FVector TrackPoints[]={{-345,-230,0},{0,-230,0},{345,-230,0},{-606,-75,0},{0,2,0},{0,177,0}};
constexpr int32 TrackReturn=3, TrackBoard=4, TrackCabin=5;
constexpr float TrackRewind=3.f, TrackCycle=11.f;
const FColor Tunnel(31,45,62), Steel(90,110,129), TrainIvory(205,213,208);
const FColor MintSignal(100,227,200), AlertAmber(255,188,81), RailBlue(44,100,138);
const TCHAR* SignalIds[]={TEXT("01 / MOON"),TEXT("02 / MOON"),TEXT("02 / STAR")};
}

FVector ARainExitFourQuest::TrackEntrance() const
{
    return ChamberSpot(-130)+FVector(0,98,0);
}

FVector ARainExitFourQuest::TrackSpot(int32 Index) const
{
    check(Index>=0 && Index<UE_ARRAY_COUNT(TrackPoints));
    return GetActorLocation()+TrackZero+TrackPoints[Index];
}

bool ARainExitFourQuest::IsOnTrack(const APawn& Pawn) const
{
    const FVector Local=Pawn.GetActorLocation()-GetActorLocation()-TrackZero;
    return FMath::Abs(Local.X)<778.f && Local.Y>-327.f && Local.Y<370.f &&
        Local.Z>-95.f && Local.Z<290.f;
}

bool ARainExitFourQuest::TrackRewound() const { return TrackTime>=TrackRewind; }

void ARainExitFourQuest::BuildTrackZero()
{
    const auto Part=[&](FVector Pos,FVector Size,FColor Color,bool bSolid=false)
    { return Box(RootComponent,TrackZero+Pos,Size,Color,bSolid); };
    const auto Sign=[&](FVector Pos,float Yaw,const TCHAR* Text,float Size,FColor Color)
    {
        auto* Label=NewObject<UTextRenderComponent>(this);
        AddInstanceComponent(Label);
        Label->SetupAttachment(RootComponent);
        Label->SetRelativeLocationAndRotation(TrackZero+Pos,FRotator(0,Yaw,0));
        Label->SetHorizontalAlignment(EHTA_Center);
        Label->SetVerticalAlignment(EVRTA_TextCenter);
        Label->SetText(FText::FromString(Text));
        Label->SetWorldSize(Size);
        Label->SetTextRenderColor(Color);
        Label->RegisterComponent();
        return Label;
    };
    const auto Lamp=[&](FVector Pos,FLinearColor Color,float Power,float Radius)
    {
        auto* Light=NewObject<UPointLightComponent>(this);
        AddInstanceComponent(Light);
        Light->SetupAttachment(RootComponent);
        Light->SetRelativeLocation(TrackZero+Pos);
        Light->SetLightColor(Color);
        Light->SetIntensity(Power);
        Light->SetAttenuationRadius(Radius);
        Light->SetCastShadows(false);
        Light->RegisterComponent();
    };

    Part({0,-130,-20},{1540,386,40},Steel,true);
    Part({0,-311,151},{1540,20,302},Tunnel,true);
    Part({0,-126,317},{1540,390,18},Tunnel,true);
    for(float X : {-760.f,760.f})
        Part({X,-126,151},{20,385,302},Tunnel,true);
    for(float X : {-721.f,721.f})
        Part({X,44,148},{87,20,296},Tunnel,true);
    Part({0,-284,78},{1510,19,10},RailBlue);
    Part({0,-12,2},{1475,12,4},AlertAmber);
    for(int32 I=-19;I<=19;++I)
        Part({I*37.f,4,2},{24,8,3},AlertAmber);
    for(float X : {-570.f,-230.f,230.f,570.f})
    {
        Part({X,-128,305},{150,31,7},TrainIvory);
        Lamp({X,-120,240},FLinearColor(.65f,.8f,1.f),2650.f,440.f);
    }
    Part({-743,-75,109},{12,131,221},RailBlue);
    Sign({-732,-75,246},0,TEXT("RETURN"),24,TrainIvory);

    for(int32 I=0;I<3;++I)
    {
        const float X=TrackPoints[I].X;
        Part({X,-283,64},{109,47,128},Tunnel,true);
        Part({X,-264,124},{120,30,14},RailBlue);
        Part({X,-271,186},{185,14,95},Tunnel);
        Sign({X,-261,208},90,SignalIds[I],23,TrainIvory);
        TrackSignals.Add(Sign({X,-261,172},90,TEXT("23:59"),22,AlertAmber));
        Part({X,-250,132},{42,12,7},MintSignal);
    }

    // Waiting train. Walls and floor are walkable on both sides of the sliding doors.
    Part({0,181,-18},{1356,280,36},Steel,true);
    Part({0,181,289},{1356,280,25},TrainIvory,true);
    Part({0,325,132},{1356,17,265},RailBlue,true);
    Part({0,306,75},{1308,6,9},TrainIvory);
    Part({0,218,246},{1260,6,6},TrainIvory);
    for (float X : {-484.f,-240.f,240.f,484.f})
    {
        Part({X,256,127},{7,7,252},TrainIvory);
        Part({X,218,220},{8,10,34},TrainIvory);
    }
    for (float X : {-670.f,670.f}) Part({X,181,134},{18,289,268},RailBlue,true);
    for (float Side : {-1.f,1.f})
    {
        Part({Side*372.f,43,48},{605,16,96},TrainIvory,true);
        Part({Side*372.f,43,226},{605,16,88},TrainIvory,true);
        Part({Side*375.f,34,75},{598,3,16},RailBlue);
        for(float X : {147.f,315.f,483.f,631.f})
        {
            Part({Side*X,43,137},{18,16,83},TrainIvory,true);
            Part({Side*X,311,162},{117,8,66},Tunnel);
            Part({Side*X,286,49},{115,49,42},RailBlue,true);
        }
        Part({Side*66.f,44,127},{12,22,254},TrainIvory,true);
        auto* Door=Part({Side*33.f,43,117},{66,16,234},RailBlue,true);
        TrackDoors.Add(Door);
        Part({Side*71.f,29,232},{9,8,48},AlertAmber);
    }
    TrackThreshold=Part({0,43,117},{132,12,235},Tunnel,true);
    TrackThreshold->SetVisibility(false);
    TrackThreshold->SetCollisionResponseToAllChannels(ECR_Ignore);
    TrackThreshold->SetCollisionResponseToChannel(ECC_Pawn,ECR_Block);
    Part({0,44,258},{138,15,37},RailBlue);
    Sign({0,31,259},-90,TEXT("02"),22,TrainIvory);
    Part({0,-13,267},{333,13,87},Tunnel);
    Sign({0,-24,280},-90,TEXT("00  /  LAST TRAIN"),27,TrainIvory);
    TrackClock=Sign({0,-24,248},-90,TEXT("23:59"),22,AlertAmber);
    Part({651,177,178},{10,243,78},Tunnel);
    TrackCabinSign=Sign({642,177,178},180,TEXT("02  /  HWAGOK"),25,TrainIvory);
    for(float X : {-418.f,0.f,418.f})
    {
        Part({X,180,271},{190,28,7},TrainIvory);
        Lamp({X,178,228},FLinearColor(1.f,.87f,.69f),2950.f,370.f);
    }
    const FVector Door=TrackEntrance()-GetActorLocation();
    Box(RootComponent,Door+FVector(0,65,112),{101,10,216},RailBlue);
    Box(RootComponent,Door+FVector(0,59,183),{73,5,35},Tunnel);
    auto* Label=NewObject<UTextRenderComponent>(this);
    AddInstanceComponent(Label);
    Label->SetupAttachment(RootComponent);
    Label->SetRelativeLocationAndRotation(Door+FVector(0,52,183),FRotator(0,-90,0));
    Label->SetText(FText::FromString(TEXT("00")));
    Label->SetWorldSize(24.f);
    Label->SetHorizontalAlignment(EHTA_Center);
    Label->SetVerticalAlignment(EVRTA_TextCenter);
    Label->SetTextRenderColor(MintSignal);
    Label->RegisterComponent();
    Tags.Add(TEXT("RainTrackZeroInstalled"));
}

void ARainExitFourQuest::TrackCue(APawn& Pawn,bool bBoarding)
{
    // Short original sine chime, local to the listener; no licensed media dependency.
    if (GetWorld()->GetNetMode()==NM_DedicatedServer || !Pawn.IsLocallyControlled()) return;
    constexpr int32 Rate=22050;
    const int32 Frames=bBoarding ? Rate : Rate/4;
    TArray<int16> Samples;
    Samples.SetNumUninitialized(Frames);
    for(int32 I=0;I<Frames;++I)
    {
        const float T=float(I)/Rate;
        const float T2=bBoarding ? T-.24f : T;
        const auto Tone=[](float Time,float Hz,float Len)
        {
            if(Time<=0.f || Time>=Len) return 0.f;
            const float A=FMath::Min(1.f,Time*70.f)*(1.f-Time/Len);
            return A*A*FMath::Sin(2.f*PI*Hz*Time);
        };
        Samples[I]=int16(4750.f*(Tone(T,bBoarding ? 528.f : 370.f,bBoarding ? .53f : .23f)
                              + (bBoarding ? Tone(T2,704.f,.65f) : 0.f)));
    }
    auto* Wave=NewObject<USoundWaveProcedural>(this);
    Wave->SetSampleRate(Rate);
    Wave->NumChannels=1;
    Wave->Duration=float(Frames)/Rate;
    Wave->bLooping=false;
    Wave->QueueAudio(reinterpret_cast<const uint8*>(Samples.GetData()),Frames*sizeof(int16));
    if (auto* Audio=UGameplayStatics::SpawnSound2D(this,Wave,.42f))
        Audio->FadeOut(Wave->Duration+.06f,0.f);
}

void ARainExitFourQuest::SetTrackClock()
{
    const FText Value=FText::FromString(bTrackCleared ? TEXT("00:00") :
        (TrackRewound() ? TEXT("23:58") : TEXT("23:59")));
    const FColor Color=bTrackCleared || TrackRewound() ? MintSignal : AlertAmber;
    TrackClock->SetText(Value);
    TrackClock->SetTextRenderColor(Color);
    for (const auto& Signal : TrackSignals)
    {
        Signal->SetText(Value);
        Signal->SetTextRenderColor(Color);
    }
}

void ARainExitFourQuest::TickTrackZero(float DeltaSeconds)
{
    if (bTrackCleared && TrackDoorSlide<1.f)
    {
        TrackDoorSlide=FMath::Min(1.f,TrackDoorSlide+DeltaSeconds*1.65f);
        const float SlideDistance=82.f*FMath::SmoothStep(0.f,1.f,TrackDoorSlide);
        for(int32 I=0;I<TrackDoors.Num();++I)
        {
            auto* Door=TrackDoors[I].Get();
            FVector Pos=Door->GetRelativeLocation();
            Pos.X=TrackZero.X+(I==0 ? -1.f : 1.f)*(33.f+SlideDistance);
            Door->SetRelativeLocation(Pos);
        }
        if (TrackDoorSlide>=1.f)
            for (const auto& Door : TrackDoors) Door->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    }
    if (bTrackCleared || !TrackVisitor.IsValid()) return;
    if (!IsOnTrack(*TrackVisitor.Get())) { TrackVisitor.Reset(); return; }
    if (const auto* PC=Cast<ARainPlayController>(TrackVisitor->GetController());
        PC && PC->GetPlayMode()==EGamePlayMode::UIMenu) return;
    const bool bBefore=TrackRewound();
    TrackTime=FMath::Fmod(TrackTime+DeltaSeconds,TrackCycle);
    if(bBefore!=TrackRewound())
    {
        SetTrackClock();
        if(TrackRewound()) TrackCue(*TrackVisitor.Get(),false);
    }
}

FText ARainExitFourQuest::TrackObjective() const
{
    if (bChapterEnded) return LOCTEXT("EndObjective","막차가 출발했다. 다음 정차역은 아직 알 수 없다.");
    if (bTrackCleared) return TrackVisitor.IsValid()
        ? LOCTEXT("BoardObjective","02번 차량의 문이 열린다. 노란 안전선 앞에서 F로 탑승하자.")
        : LOCTEXT("ReturnObjective","신호를 맞췄다. 0번 선로로 돌아가 막차에 타자.");
    if (TrackVisitor.IsValid()) return LOCTEXT("SignalObjective","운행수첩 · 02번 차량 / 달(MOON) · 시계가 23:58로 돌아갈 때 신호를 맞추자.");
    return LOCTEXT("EnterObjective","운행수첩을 돌려줬다. 4번 통로에서 ‘00’ 표지의 문을 찾자.");
}

FText ARainExitFourQuest::TrackHint(const APawn& Pawn) const
{
    if (!IsOnTrack(Pawn) && !Near(Pawn,TrackEntrance(),65.f)) return FText::GetEmpty();
    if (bChapterEnded) return LOCTEXT("Arrived","다음 정차역은 아직 표시되지 않는다.");
    if (!Feedback.IsEmpty() && GetWorld()->GetTimeSeconds()<FeedbackUntil) return Feedback;
    if (!IsOnTrack(Pawn)) return bSearchReturned ? LOCTEXT("Enter","F · 0번 선로로 들어가기") : LOCTEXT("Locked","F · ‘00’ 표지가 달린 문 조사");
    if (Near(Pawn,TrackSpot(TrackReturn),108.f)) return LOCTEXT("Return","F · 4번 통로로 돌아가기");
    if (Near(Pawn,TrackSpot(TrackBoard),118.f))
    {
        if (!bTrackCleared) return LOCTEXT("BoardLocked","열차 문이 잠겨 있다. 뒤쪽 세 신호반을 살펴보자.");
        if (TrackDoorSlide<1.f) return LOCTEXT("Opening","02번 차량의 문이 열리고 있다…");
        return LOCTEXT("Board","F · 막차 탑승");
    }
    for (int32 I=0;I<3;++I)
        if (!bTrackCleared && Near(Pawn,TrackSpot(I),108.f))
            return FText::Format(LOCTEXT("Try","{0}   ·   F 신호 확인"),FText::FromString(SignalIds[I]));
    return bTrackCleared ? LOCTEXT("AlongPlatform","02번 차량의 노란 안전선 쪽으로 가자.") :
        LOCTEXT("Walk","0번 선로 · 플랫폼 뒤편에서 신호반을 확인하자.");
}

bool ARainExitFourQuest::InteractTrack(APawn& Pawn)
{
    if (Near(Pawn,TrackEntrance(),65.f))
    {
        if (!bSearchReturned) Show(LOCTEXT("NeedNotebook","문 옆에 운행수첩 표식이 있다. 수첩을 주인에게 먼저 돌려주자."));
        else if (!bChapterEnded)
        {
            TrackTime=0.f;
            TrackVisitor=&Pawn;
            SetTrackClock();
            Move(Pawn,GetActorLocation()+TrackZero+FVector(-490,-58,0),9.f);
            SetActorTickEnabled(true);
        }
        return true;
    }
    if (!IsOnTrack(Pawn)) return false;
    if (bChapterEnded) return true;
    if (Near(Pawn,TrackSpot(TrackReturn),108.f))
    {
        TrackVisitor.Reset();
        Move(Pawn,TrackEntrance()-FVector(0,96,0),-90.f);
        return true;
    }
    if (Near(Pawn,TrackSpot(TrackBoard),118.f))
    {
        if (!bTrackCleared) Show(LOCTEXT("StillLocked","막차의 문을 열려면 올바른 신호를 보내야 한다."));
        else if (TrackDoorSlide>=1.f)
        {
            bChapterEnded=true;
            TrackVisitor.Reset();
            Move(Pawn,TrackSpot(TrackCabin),0.f);
            TrackCabinSign->SetText(FText::FromString(TEXT("CHAPTER 01  /  END")));
            TrackCabinSign->SetTextRenderColor(MintSignal);
            for (const auto& Door : TrackDoors)
            {
                FVector Pos=Door->GetRelativeLocation();
                Pos.X=TrackZero.X+(Pos.X<TrackZero.X ? -33.f : 33.f);
                Door->SetRelativeLocation(Pos);
                Door->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
            }
            if (auto* PC=Cast<APlayerController>(Pawn.GetController()); PC && PC->PlayerCameraManager)
                PC->PlayerCameraManager->StartCameraFade(1.f,0.f,.8f,FLinearColor::Black);
            TrackCue(Pawn,true);
        }
        return true;
    }
    if (bTrackCleared) return true;
    for (int32 I=0;I<3;++I)
    {
        if (!Near(Pawn,TrackSpot(I),108.f)) continue;
        if (I!=1) Show(LOCTEXT("WrongSignal","운행수첩과 다르다. 차량 번호와 봉인 모양을 둘 다 확인하자."));
        else if (!TrackRewound()) Show(LOCTEXT("WrongTime","신호반은 맞다. 표시가 23:58로 바뀌면 다시 눌러보자."));
        else
        {
            bTrackCleared=true;
            SetTrackClock();
            SetActorTickEnabled(true);
            Show(LOCTEXT("Cleared","신호 확인. 02번 차량이 문을 연다."));
        }
        break;
    }
    return true;
}

#undef LOCTEXT_NAMESPACE
