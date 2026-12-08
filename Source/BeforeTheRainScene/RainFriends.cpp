#include "RainFriends.h"
#include "RainFriendLooks.h"
#include "Animation/AnimationAsset.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Animation/SkeletalMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "Misc/FileHelper.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"

namespace RainFriends
{
namespace
{
const FName FriendTag(TEXT("RainNeighborhoodFriend"));
FName IndexTag(int32 Index) { return FName(*FString::Printf(TEXT("RainFriend_%02d"), Index)); }

const TArray<FString>& LocalNames()
{
    static const TArray<FString> Names = []
    {
        TArray<FString> Lines;
        if (FParse::Param(FCommandLine::Get(), TEXT("RainPublicPreview"))) return Lines;
        FFileHelper::LoadFileToStringArray(Lines, *(FPaths::ProjectSavedDir() / TEXT("RainFriends.local.txt")));
        TSet<FString> Unique;
        for (FString& Text : Lines)
        {
            Text.TrimStartAndEndInline();
            if (Text.IsEmpty() || Text.Len()>24 || Unique.Contains(Text)) return TArray<FString>{};
            Unique.Add(Text);
        }
        return Lines.Num()==Count ? MoveTemp(Lines) : TArray<FString>{};
    }();
    return Names;
}

constexpr const TCHAR* MeshPath[2] = {
    TEXT("/Game/Sample/Demo/ThirdPersonTemplate/Characters/Mannequins/Meshes/SKM_Manny.SKM_Manny"),
    TEXT("/Game/Sample/Demo/ThirdPersonTemplate/Characters/Mannequins/Meshes/SKM_Quinn.SKM_Quinn")};
constexpr const TCHAR* IdlePath[2] = {
    TEXT("/Game/Sample/Demo/ThirdPersonTemplate/Characters/Mannequins/Animations/Manny/MM_Idle.MM_Idle"),
    TEXT("/Game/Sample/Demo/ThirdPersonTemplate/Characters/Mannequins/Animations/Quinn/MF_Idle.MF_Idle")};
const FVector2D Spots[Count] = {
    {-360,-300},{-220,-300},{-80,-300},{80,-300},{240,-300},{400,-300},
    {-360,295},{-225,295},{-90,295},{45,295},{200,295},{320,295},
    {420,168},{-430,-167},{-445,170}};
}

FText Name(int32 Index)
{
    const TArray<FString>& Names = LocalNames();
    return Names.IsValidIndex(Index) ? FText::FromString(Names[Index])
        : FText::FromString(FString::Printf(TEXT("동네 친구 %02d"), Index+1));
}

namespace
{
struct FFriendStory { const TCHAR* Role; const TCHAR* Dialogue; };
const FFriendStory Stories[Count] = {
    { TEXT("사라진 계단을 찾는 설계자"), TEXT("안내도에는 계단이 둘뿐이야. 방금 기둥 뒤에서 세 번째 계단을 봤어.") },
    { TEXT("회피 박자를 알려주는 코치"), TEXT("휘두르기 직전 어깨가 먼저 움직여. 그때 한 박자 쉬고 Shift로 피해.") },
    { TEXT("조명 순서를 기억하는 납품 담당"), TEXT("늘 켜져 있던 두 번째 등이 오늘은 마지막에 켜졌어. 그 아래를 살펴봐.") },
    { TEXT("안내판과 기록을 대조하는 개발자"), TEXT("안내판은 23시 59분인데 로그의 다음 줄은 23시 58분이야. 시간이 거꾸로 갔어.") },
    { TEXT("수상한 화물표를 챙긴 하역 기사"), TEXT("마지막 화물표에 배달처 대신 ‘화곡역 0번 승강장’이라고 찍혀 있었어.") },
    { TEXT("벽 뒤 옛 출입구를 찾는 시공 디자이너"), TEXT("마감재 아래 옛 출입구 테두리가 남아 있어. 벽 색이 달라지는 곳을 봐.") },
    { TEXT("막차를 지켜보는 동네 관찰자"), TEXT("매일 이 자리에 앉는 사람이 있었는데, 오늘은 사진에 가방만 찍혔어.") },
    { TEXT("사라진 배달 주소를 기억하는 가게 주인"), TEXT("마지막 주문은 4번 출구였어. 근데 새 안내판엔 3번이 끝이더라.") },
    { TEXT("단골이 놓고 간 열쇠를 맡은 가게 주인"), TEXT("마감 때 단골이 이 열쇠를 두고 갔어. 번호가 아니라 ‘막차’라고 적혀 있어.") },
    { TEXT("잘못 열린 문을 알아챈 퇴근길 승객"), TEXT("늘 오른쪽으로 내렸거든. 오늘 막차는 왼쪽 문만 열렸어.") },
    { TEXT("동생을 기다리며 안내판을 찍은 언니"), TEXT("동생 기다리면서 찍은 사진엔 ‘정상 운행’이었어. 안내판이 바뀌기 전 사진이야.") },
    { TEXT("같은 말을 반복하는 승객을 본 실습생"), TEXT("벤치에 앉은 사람이 언니가 올 때마다 같은 말부터 다시 해. 시작하는 시간도 똑같아.") },
    { TEXT("낙서에서 방향을 읽는 도안 작업자"), TEXT("벽의 낙서, 같은 모양인데 끝이 전부 한쪽을 가리켜. 출구 표지보다 먼저 생긴 표시야.") },
    { TEXT("영수증에서 이상한 날짜를 찾는 정산 담당"), TEXT("정산 파일에 이미 끝난 어제 날짜로 오늘 막차 요금이 찍혔어. 금액은 0원이야.") },
    { TEXT("아이들의 그림을 읽는 안내자"), TEXT("아이들이 그린 그림마다 창문이 하나 더 있어. 그 창문이 보이면 여기 남은 사람들부터 불러 줘.") },
};
}

FText Role(int32 Index)
{
    return Index>=0 && Index<Count ? FText::FromString(Stories[Index].Role) : FText::GetEmpty();
}

FText Line(int32 Index)
{
    return Index>=0 && Index<Count ? FText::FromString(Stories[Index].Dialogue) : FText::GetEmpty();
}

AActor* Find(UWorld& World, int32 Index)
{
    const FName Tag = IndexTag(Index);
    for (TActorIterator<ASkeletalMeshActor> It(&World); It; ++It)
        if (It->ActorHasTag(Tag)) return *It;
    return nullptr;
}

void Spawn(UWorld& World, const AActor& Start)
{
    if (Find(World, 0)) return;
    const FVector Origin = Start.GetActorLocation() + FVector(258,5,0);
    USkeletalMesh* Models[] = {LoadObject<USkeletalMesh>(nullptr, MeshPath[0]), LoadObject<USkeletalMesh>(nullptr, MeshPath[1])};
    UAnimationAsset* Idles[] = {LoadObject<UAnimationAsset>(nullptr,IdlePath[0]),LoadObject<UAnimationAsset>(nullptr,IdlePath[1])};
    int32 Created = 0;
    for (int32 I=0; I<Count; ++I)
    {
        const int32 Body=I>=10 ? 1 : 0;

        const FVector Spot=Origin+FVector(Spots[I].X, Spots[I].Y,0);
        FHitResult Floor;
        if (!World.LineTraceSingleByObjectType(Floor, Spot+FVector(0,0,12), Spot-FVector(0,0,225),
            FCollisionObjectQueryParams(ECC_WorldStatic)) || Floor.ImpactNormal.Z<.7) continue;
        FActorSpawnParameters Params;
        Params.ObjectFlags=RF_Transient;
        Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        const float Face=Spots[I].Y>0 ? -90.f : 90.f;
        ASkeletalMeshActor* NPC=World.SpawnActor<ASkeletalMeshActor>(Floor.ImpactPoint+FVector(0,0,.45),
            FRotator(0,Face+(I%3-1)*12,0),Params);
        if (!NPC) continue;
        NPC->SetActorEnableCollision(false);
        NPC->Tags.Add(FriendTag);
        NPC->Tags.Add(IndexTag(I));
        NPC->SetActorScale3D(FVector(.95+(I%5)*.025));
        auto* Mesh=NPC->GetSkeletalMeshComponent();
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        if (RainFriendLooks::Dress(World,*NPC,I,Face+(I%3-1)*12.f))
        {
            NPC->Tags.Add(TEXT("RainDressedFriend"));
            ++Created;
            continue;
        }
        if (!Models[Body] || !Idles[Body])
        {
            NPC->Destroy();
            continue;
        }
        Mesh->SetSkeletalMesh(Models[Body]);
        Mesh->PlayAnimation(Idles[Body],true);
        if (Mesh->GetSingleNodeInstance())
            Mesh->SetPosition(FMath::Fmod(I*.33f, FMath::Max(.05f,Idles[Body]->GetPlayLength())),false);
        ++Created;
    }
    UE_LOG(LogTemp,Display,TEXT("RAIN_FRIENDS spawned=%d local_names=%d"), Created, LocalNames().Num());
}

int32 Nearby(const APawn& Player)
{
    const FVector Center=Player.GetActorLocation();
    int32 Nearest=INDEX_NONE;
    double Best=FMath::Square(154.);
    for (TActorIterator<ASkeletalMeshActor> It(Player.GetWorld()); It; ++It)
    {
        if (!It->ActorHasTag(FriendTag)) continue;
        const FVector Delta=It->GetActorLocation()-Center;
        if (FMath::Abs(Delta.Z)>150.) continue;
        const double Dist=Delta.SizeSquared2D();
        if (Dist>Best) continue;
        for (int32 I=0; I<Count; ++I)
        {
            if (!It->ActorHasTag(IndexTag(I))) continue;
            Nearest=I;
            Best=Dist;
            break;
        }
    }
    return Nearest;
}
}
