#include "RainFriendLooks.h"
#include "CasualHeroine.h"
#include "Components/MeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "GameFramework/Actor.h"
#include "Misc/ConfigCacheIni.h"

namespace RainFriendLooks
{
namespace
{
enum class EProp : uint8 { Watch, Books, Map, Recorder, Umbrella, Tools, Camera, Gym, LostBox, Lantern, Satchel, Mic, Tea, Notepad, News };
struct FLook
{
    const TCHAR* Model;
    const TCHAR* Accent;
    EProp Prop;
    // Depth, width and height of the dressed model. Interaction stays on the anchor.
    FVector Silhouette;
    int32 Portrait = 0;
};
const FLook Looks[] = {
    { TEXT("M03"), TEXT("74634E"), EProp::Watch, {1.10,1.10,1.00} },
    { TEXT("M04"), TEXT("435546"), EProp::Books, {1.06,1.16,1.11} },
    { TEXT("M02"), TEXT("AA6A32"), EProp::Map, FVector(.97) },
    { TEXT("M01"), TEXT("2B5272"), EProp::Recorder, FVector(.98) },
    { TEXT("M02"), TEXT("56684C"), EProp::Umbrella, FVector(1.02) },
    { TEXT("M04"), TEXT("965644"), EProp::Tools, FVector(1.01) },
    { TEXT("M01"), TEXT("454C63"), EProp::Camera, FVector(1.02) },
    { TEXT("M04"), TEXT("266989"), EProp::Gym, {.94,.92,1.10} },
    { TEXT("M03"), TEXT("AF814E"), EProp::LostBox, FVector(.98) },
    { TEXT("M02"), TEXT("BA742C"), EProp::Lantern, {1.20,1.23,1.15} },
    { TEXT("Knit"), TEXT("87585B"), EProp::Satchel, {.98,1.00,1.02}, 1 },
    { TEXT("F03"), TEXT("426C7E"), EProp::Mic, {.98,1.01,.95} },
    { TEXT("Hoodie"), TEXT("327467"), EProp::Tea, {1.,1.,1.02}, 2 },
    { TEXT("F02"), TEXT("C18F36"), EProp::Notepad, {1.01,1.03,.99} },
    { TEXT("Captain"), TEXT("4B597F"), EProp::News, {1.14,1.15,1.02}, 3 },
};

const TCHAR* PortraitPath(int32 Variant)
{
    switch (Variant)
    {
    case 1: return TEXT("/Game/Characters/CasualPortrait/Variations/BP_Heroine_Var1.BP_Heroine_Var1_C");
    case 2: return TEXT("/Game/Characters/CasualPortrait/Variations/BP_Heroine_Var2.BP_Heroine_Var2_C");
    case 3: return TEXT("/Game/Characters/CasualPortrait/Variations/BP_Heroine_Var3.BP_Heroine_Var3_C");
    default: return nullptr;
    }
}

bool FitEverydayPortrait(ACasualHeroine& Model, int32 Variant)
{
    const auto* KnitClass = LoadClass<ACasualHeroine>(nullptr,PortraitPath(1));
    if (!KnitClass) return false;
    const auto& Knit = KnitClass->GetDefaultObject<ACasualHeroine>()->Outfit;
    auto* Body = Model.GetSkeletalMeshComponent();
    if (Knit.Num()!=6 || !Body) return false;

    TInlineComponentArray<USkeletalMeshComponent*> Parts;
    Model.GetComponents(Parts);
    const auto FindPart=[&Parts](FName Name) -> USkeletalMeshComponent*
    {
        for (auto* Part : Parts)
            if (Part && Part->GetFName()==Name) return Part;
        return nullptr;
    };
    const auto Apply=[&](FName Slot, const FRainClothingPart& Part, UMaterialInterface* Material=nullptr)
    {
        auto* Component=FindPart(Slot);
        if (!Component || !Part.Mesh) return false;
        Component->SetSkeletalMesh(Part.Mesh);
        Component->EmptyOverrideMaterials();
        if (Material || Part.FirstMaterial) Component->SetMaterial(0,Material ? Material : Part.FirstMaterial.Get());
        if (Part.SecondMaterial && !Material) Component->SetMaterial(1,Part.SecondMaterial);
        Component->SetLeaderPoseComponent(Body);
        return true;
    };
    // Reuse the rigged long trousers and closed shoes instead of painting over skin.
    if (Variant==2 && (!Apply(TEXT("Trousers"),Knit[3]) || !Apply(TEXT("Shoes"),Knit[5]))) return false;
    if (Variant==3)
    {
        auto* Ochre=LoadObject<UMaterialInterface>(nullptr,
            TEXT("/Game/Characters/CasualPortrait/MI_CafeYellowSweater.MI_CafeYellowSweater"));
        if (!Ochre || !Apply(TEXT("Sweater"),Knit[1],Ochre)) return false;
    }
    const auto* Trousers=FindPart(TEXT("Trousers"));
    const auto* Top=FindPart(TEXT("Sweater"));
    return Trousers && Trousers->GetSkeletalMeshAsset()==Knit[3].Mesh && Top && Top->GetSkeletalMeshAsset();
}

struct FShapes
{
    UStaticMesh* Box = nullptr;
    UStaticMesh* Tube = nullptr;
    UStaticMesh* Round = nullptr;
    UMaterialInterface* Base = nullptr;
};

bool AddProps(AActor& Anchor, const FLook& Look)
{
    const FShapes Shapes{
        LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube")),
        LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cylinder.Cylinder")),
        LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Sphere.Sphere")),
        LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"))};
    if (!Shapes.Box || !Shapes.Tube || !Shapes.Round || !Shapes.Base || !Anchor.GetRootComponent()) return false;
    const FLinearColor Accent=FLinearColor::FromSRGBColor(FColor::FromHex(Look.Accent));
    const FLinearColor Ink(.026f,.032f,.041f,1.f);
    const FLinearColor Paper(.52f,.43f,.30f,1.f);
    const FLinearColor Metal(.23f,.25f,.24f,1.f);
    const FLinearColor Lens(.025f,.12f,.18f,1.f);
    int32 Parts=0;
    const auto Part=[&](UStaticMesh* Shape,FVector Point,FVector Cm,FLinearColor Tint,FRotator Angle=FRotator::ZeroRotator)
    {
        auto* Piece=NewObject<UStaticMeshComponent>(&Anchor);
        if (!Piece) return;
        Anchor.AddInstanceComponent(Piece);
        Piece->SetupAttachment(Anchor.GetRootComponent());
        Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Piece->SetGenerateOverlapEvents(false);
        Piece->SetStaticMesh(Shape);
        Piece->SetRelativeLocationAndRotation(FVector(Point.X,Point.Y,Point.Z*Look.Silhouette.Z),Angle);
        Piece->SetRelativeScale3D(Cm / 100.);
        if (auto* Mat=UMaterialInstanceDynamic::Create(Shapes.Base,Piece))
        {
            Mat->SetVectorParameterValue(TEXT("Color"),Tint);
            Piece->SetMaterial(0,Mat);
        }
        Piece->RegisterComponent();
        ++Parts;
    };
    const auto Box=[&](FVector P,FVector Cm,FLinearColor Color){Part(Shapes.Box,P,Cm,Color);};
    const auto Tube=[&](FVector P,FVector Cm,FLinearColor Color){Part(Shapes.Tube,P,Cm,Color);};
    switch (Look.Prop)
    {
    case EProp::Watch:
        Box({17,18,104},{5,16,23},Accent); Box({20,18,104},{1,13,19},Paper);
        Tube({24,15,121},{9,9,4},Metal); break;
    case EProp::Books:
        Box({14,52,17},{33,31,35},Ink); Box({14,52,37},{21,29,6},Accent);
        Box({14,52,42},{20,27,3},Paper); Box({14,52,46},{18,23,5},Metal); break;
    case EProp::Map:
        Part(Shapes.Tube,{-5,28,84},{12,12,63},Accent,FRotator(0,0,-15));
        Tube({-5,21,113},{13,13,7},Metal); break;
    case EProp::Recorder:
        Box({14,22,92},{12,20,18},Accent); Box({21,21,94},{3,15,8},Ink);
        Tube({16,22,106},{5,5,12},Metal); break;
    case EProp::Umbrella:
        Part(Shapes.Tube,{12,42,42},{6,6,78},Accent,FRotator(0,0,8));
        Part(Shapes.Round,{12,37,83},{7,10,8},Ink);
        Tube({12,48,4},{4,4,7},Metal); break;
    case EProp::Tools:
        Box({22,41,13},{40,26,28},Accent); Box({22,41,29},{25,4,5},Ink);
        Box({40,41,16},{4,6,9},Metal); break;
    case EProp::Camera:
        Box({23,17,112},{12,22,16},Ink); Part(Shapes.Tube,{31,17,113},{15,15,12},Lens,FRotator(90,0,0));
        Box({23,22,121},{7,7,4},Accent); break;
    case EProp::Gym:
        Part(Shapes.Tube,{16,41,15},{26,25,45},Accent,FRotator(0,0,90));
        Box({16,40,29},{7,21,4},Ink); Tube({21,15,124},{5,5,8},Metal); break;
    case EProp::LostBox:
        Box({14,47,13},{35,30,26},Accent); Box({14,47,27},{37,32,4},Paper);
        Box({33,47,16},{3,11,7},Paper); break;
    case EProp::Lantern:
        Tube({12,43,18},{18,18,7},Metal); Tube({12,43,28},{11,11,19},Accent);
        Tube({12,43,40},{18,18,6},Ink); break;
    case EProp::Satchel:
        Box({12,26,78},{14,26,25},Accent); Box({20,26,84},{3,26,10},Paper); break;
    case EProp::Mic:
        Box({15,25,94},{9,15,19},Accent); Tube({15,25,108},{7,7,11},Ink);
        Part(Shapes.Round,{15,25,115},{8,8,8},Metal); break;
    case EProp::Tea:
        Box({17,41,14},{28,29,27},Ink); Tube({17,41,44},{13,13,31},Accent);
        Tube({17,41,61},{13,13,6},Paper); Tube({23,54,32},{8,8,9},Paper); break;
    case EProp::Notepad:
        Box({16,20,92},{8,18,24},Accent); Box({21,20,92},{2,15,21},Paper);
        Tube({23,27,95},{2.5,2.5,22},Accent); break;
    case EProp::News:
        Box({14,23,83},{13,26,29},Accent); Box({22,23,96},{4,21,14},Paper);
        Box({25,23,100},{1,16,3},Ink); break;
    }
    return Parts>=2;
}
}

float HeadHeight(int32 Index)
{
    if (Index<0 || Index>=UE_ARRAY_COUNT(Looks)) return 198.f;
    const FLook& Look=Looks[Index];
    const FString Id(Look.Model);
    float Height=Look.Portrait || Look.Model[0]==TEXT('F') ? 167.f : 178.f;
    GConfig->GetFloat(TEXT("RainCastGallery"),*(Id+TEXT(".Height")),Height,GGameIni);
    return FMath::Clamp(Height * Look.Silhouette.Z + 14.f, 145.f, 239.f);
}

bool Dress(UWorld& World, AActor& Anchor, int32 Index, float FaceYaw)
{
    if (Index<0 || Index>=UE_ARRAY_COUNT(Looks)) return false;
    const FLook& Look=Looks[Index];
    const FString Id(Look.Model);
    const FString Path=Look.Portrait ? FString(PortraitPath(Look.Portrait)) : FString::Printf(TEXT("/Game/Characters/SketchCast/%s/BP_%s.BP_%s_C"),*Id,*Id,*Id);
    UClass* Class=LoadClass<AActor>(nullptr,*Path);
    if (!Class) return false;
    float GalleryYaw=0.f;
    GConfig->GetFloat(TEXT("RainCastGallery"),*(Id+TEXT(".Yaw")),GalleryYaw,GGameIni);
    FActorSpawnParameters Params;
    Params.Owner=&Anchor;
    Params.ObjectFlags=RF_Transient;
    Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    // The gallery models were authored to face the gallery camera (-X).
    const float ModelYaw=FRotator::NormalizeAxis(FaceYaw+180.f+GalleryYaw);
    AActor* Model=World.SpawnActor<AActor>(Class,Anchor.GetActorLocation(),FRotator(0,ModelYaw,0),Params);
    if (!Model) return false;
    Model->SetActorEnableCollision(false);
    Model->AttachToActor(&Anchor,FAttachmentTransformRules::KeepWorldTransform);
    Model->SetActorScale3D(Look.Silhouette);
    if (Look.Portrait)
    {
        auto* Portrait=Cast<ACasualHeroine>(Model);
        if (!Portrait || !FitEverydayPortrait(*Portrait,Look.Portrait))
        {
            Model->Destroy();
            return false;
        }
        Model->Tags.Add(TEXT("RainNpcPortrait"));
        const auto* Body=Portrait->GetSkeletalMeshComponent();
        if (Body->DoesSocketExist(TEXT("PortraitEye_L")) && Body->DoesSocketExist(TEXT("PortraitEye_R")))
        {
            const FVector Delta=Body->GetSocketLocation(TEXT("PortraitEye_R"))-Body->GetSocketLocation(TEXT("PortraitEye_L"));
            const float Correction=FRotator::NormalizeAxis(FaceYaw-FMath::RadiansToDegrees(FMath::Atan2(-Delta.X,Delta.Y)));
            Model->SetActorRotation(FRotator(0,FRotator::NormalizeAxis(ModelYaw+Correction),0));
        }
    }
    if (Index>=10) Model->Tags.Add(TEXT("RainEverydayWardrobe"));
    TInlineComponentArray<UMeshComponent*> Parts;
    Model->GetComponents(Parts,true);
    bool bVisible=false;
    for (const UMeshComponent* Component : Parts)
        if (Component && Component->IsRegistered() && Component->IsVisible()) { bVisible=true; break; }
    if (!bVisible || !AddProps(Anchor,Look))
    {
        Model->Destroy();
        return false;
    }
    return true;
}
}
