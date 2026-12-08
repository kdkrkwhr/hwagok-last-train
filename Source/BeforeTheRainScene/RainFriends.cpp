#include "RainFriends.h"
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

FText Line(int32 Index)
{
    static const TCHAR* Lines[Count] = {
        TEXT("막차 시간이야. 역에 갈 거면 지금 출발하는 게 좋겠어."),
        TEXT("책방 불은 아직 안 꺼졌네. 들어가 봐도 되겠어."),
        TEXT("역 입구 표지판은 마당 반대편에 있어."),
        TEXT("승강장 안이 조용해도 방심하지 마."),
        TEXT("비 냄새가 나네. 돌아올 때는 마당에서 보자."),
        TEXT("귀환 표지판을 봐 둬. 길을 잃으면 거기로 와."),
        TEXT("달리다가 방향이 헷갈리면 카메라부터 돌려 봐."),
        TEXT("상대가 크게 휘두르면 한 박자 보고 피하는 게 좋아."),
        TEXT("빛나는 물건이 떨어지면 가까이에서 확인해 봐."),
        TEXT("책방에서 잠깐 쉬고 가도 돼."),
        TEXT("내 옆에 있는 사람? 내 자매야. 같이 기다리고 있었어."),
        TEXT("응, 우리는 자매야. 막차 놓치기 전에 다녀와."),
        TEXT("여기서는 역까지 금방이야. 표지판을 따라가 봐."),
        TEXT("오늘은 마당이 꽤 북적이네."),
        TEXT("돌아오면 어떤 일이 있었는지 들려줘.")};
    return Index>=0 && Index<Count ? FText::FromString(Lines[Index]) : FText::GetEmpty();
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
        if (!Models[Body] || !Idles[Body]) continue;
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
