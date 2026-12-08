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
    { TEXT("막차 시간 기록자"), TEXT("어제 기록보다 막차가 2분 빨랐어. 오늘도 기록해 둘래.") },
    { TEXT("책방 마감 도우미"), TEXT("책방 불 하나는 켜 둘게. 돌아오면 쉬었다 가.") },
    { TEXT("골목 지도 제작자"), TEXT("기와담 끝 초록 간판이 화곡역이야. 그 앞에서 F.") },
    { TEXT("옛 안내방송 수집가"), TEXT("막차 방송 뒤에 본 적 없는 행선지가 들렸어.") },
    { TEXT("우산 수리점 주인"), TEXT("비 오면 이쪽 처마로 와. 우산 하나는 남겨 둘 테니.") },
    { TEXT("간판 수리공"), TEXT("나올 땐 ‘나가는 곳’ 표지부터 봐. 그게 마당으로 이어져.") },
    { TEXT("골목 사진가"), TEXT("급할수록 카메라부터 돌려. 뒤쪽에 길이 있을 수 있어.") },
    { TEXT("동네 체육관 코치"), TEXT("크게 휘두르기 직전에 한 박자. 그때 Shift로 피해.") },
    { TEXT("분실물 정리 담당"), TEXT("빛나는 게 떨어지면 다가가 봐. 놓친 물건이 있을지도.") },
    { TEXT("야간 순찰 이웃"), TEXT("서두르지 마. 역에 들어가기 전에 여기서 숨 고르고 가.") },
    { TEXT("약속을 기억하는 언니"), TEXT("정주연이랑 여기서 만나기로 했어. 막차가 와도 먼저 안 갈 거야.") },
    { TEXT("역 소리를 모으는 동생"), TEXT("언니랑 기다리는데, 오늘은 안내음보다 발소리가 먼저 들렸어.") },
    { TEXT("마당 찻집 주인"), TEXT("차 마시고 갈래? 화곡역은 초록 간판 쪽이야.") },
    { TEXT("골목 기록 노트 주인"), TEXT("평소엔 다들 바로 집에 가는데, 오늘은 마당에 그대로 있네.") },
    { TEXT("동네 소식 편집자"), TEXT("돌아오면 한 가지만 알려 줘. 막차에 누가 타고 있었어?") }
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
