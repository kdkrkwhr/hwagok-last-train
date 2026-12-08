#include "RainFriendLooks.h"
#include "CasualHeroine.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Engine/SkeletalMesh.h"
#include "Components/MeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "GameFramework/Actor.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/PackageName.h"
#include "UObject/Package.h"

namespace RainFriendLooks
{
namespace
{
enum class EProp : uint8 { PlanTube, Trainer, Catalog, Laptop, Cargo, FitKit, Camera, Pizza, Keys, Commute, PhotoTote, Practicum, FlashBook, Receipts, ClassArt };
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
    { TEXT("M03"), TEXT("667152"), EProp::PlanTube, {1.10,1.10,1.00} },
    { TEXT("M04"), TEXT("2A456A"), EProp::Trainer, {1.06,1.16,1.11} },
    { TEXT("M02"), TEXT("686E75"), EProp::Catalog, FVector(.97) },
    { TEXT("M01"), TEXT("26485D"), EProp::Laptop, FVector(.98) },
    { TEXT("M02"), TEXT("646949"), EProp::Cargo, FVector(1.02) },
    { TEXT("M04"), TEXT("7E633F"), EProp::FitKit, FVector(1.01) },
    { TEXT("M01"), TEXT("243041"), EProp::Camera, FVector(1.02) },
    { TEXT("M04"), TEXT("7A3044"), EProp::Pizza, {.94,.92,1.10} },
    { TEXT("M03"), TEXT("585054"), EProp::Keys, FVector(.98) },
    { TEXT("M02"), TEXT("39486A"), EProp::Commute, {1.20,1.23,1.15} },
    { TEXT("Knit"), TEXT("494D55"), EProp::PhotoTote, {.98,1.00,1.02}, 1 },
    { TEXT("F03"), TEXT("507883"), EProp::Practicum, {.98,1.01,.95} },
    { TEXT("Hoodie"), TEXT("79568E"), EProp::FlashBook, {1.,1.,1.02}, 2 },
    { TEXT("F02"), TEXT("3F5872"), EProp::Receipts, {1.01,1.03,.99} },
    { TEXT("Captain"), TEXT("CC8D42"), EProp::ClassArt, {1.14,1.15,1.02}, 3 },
};

// Stance is separate from the interaction anchor. Static scans can turn,
// but only characters with an imported sequence get a different body pose.
struct FStance
{
    float Yaw;
    float PosePhase;
};
const FStance Stances[] = {
    {-11.f,.23f}, {12.f,0.f}, {-9.f,0.f}, {8.f,.32f}, {11.f,0.f},
    {-9.f,0.f}, {-12.f,.68f}, {5.f,0.f}, {11.f,.58f}, {-8.f,0.f},
    {7.f,0.f}, {-13.f,.31f}, {-8.f,0.f}, {10.f,.44f}, {0.f,0.f}
};
static_assert(UE_ARRAY_COUNT(Stances)==UE_ARRAY_COUNT(Looks));

bool ApplyImportedStance(AActor& Model,const FStance& Stance)
{
    if (Stance.PosePhase<=0.f) return false;
    auto* Mesh=Model.FindComponentByClass<USkeletalMeshComponent>();
    const auto* Body=Mesh ? Mesh->GetSkeletalMeshAsset() : nullptr;
    if (!Body) return false;
    const FString Base=Body->GetName();
    const FString Path=FPackageName::GetLongPackagePath(Body->GetOutermost()->GetName())
        / (Base+TEXT("_Anim.")+Base+TEXT("_Anim"));
    auto* Sequence=LoadObject<UAnimSequence>(nullptr,*Path);
    if (!Sequence || Sequence->GetPlayLength()<=KINDA_SMALL_NUMBER) return false;
    Mesh->PlayAnimation(Sequence,false);
    auto* Node=Mesh->GetSingleNodeInstance();
    if (!Node) return false;
    Node->SetPlaying(false);
    Mesh->SetPosition(Sequence->GetPlayLength()*Stance.PosePhase,false);
    Mesh->RefreshBoneTransforms();
    return true;
}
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
    if (Variant==2)
    {
        if (!Apply(TEXT("Trousers"),Knit[3]) || !Apply(TEXT("Shoes"),Knit[5])) return false;
        // Swap only the hoodie albedo; keep its own UVs, normals and fitted sleeve mesh.
        auto* Hoodie=LoadObject<UTexture>(nullptr,TEXT("/Game/Sample/Tex/T_Hoodie_4.T_Hoodie_4"));
        if (auto* Top=FindPart(TEXT("Sweater")); Top && Hoodie)
            if (auto* Material=Top->CreateDynamicMaterialInstance(0))
                Material->SetTextureParameterValue(TEXT("Param_2"),Hoodie);
    }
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
        Piece->SetRelativeLocationAndRotation(Point,Angle);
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
    // A rigid scan cannot take a convincing grip. Give each prop a visible
    // contact with the floor, a box or an easel. Keep the aisle side clear.
    const FLinearColor Chalk(.72f,.66f,.56f,1.f);
    const FLinearColor Reflective(.73f,.65f,.22f,1.f);
    const double Side=(Look.Prop==EProp::Camera || Look.Prop==EProp::Practicum || Look.Prop==EProp::Receipts) ? -1. : 1.;
    const FVector Spot(9,Side*41,0);
    const auto Bag=[&](FVector Floor,FVector Size,FLinearColor Color)
    {
        const FVector Center=Floor+FVector(0,0,Size.Z*.5);
        Box(Center,Size,Color);
        Box(Center+FVector(Size.X*.51,0,2),{1.4,Size.Y*.86,3},Ink);
        Box(Center+FVector(0,0,Size.Z*.5+1.5),{3,Size.Y*.42,3},Metal);
    };
    const auto Case=[&](FVector Floor,double Height,FLinearColor Color)
    {
        Box(Floor+FVector(0,0,Height*.5),{29,30,Height},Color);
        Box(Floor+FVector(0,0,Height-1.5),{30,31,3},Ink);
        Box(Floor+FVector(15,0,Height*.63),{1,12,3},Metal);
        Box(Floor+FVector(0,0,2),{30,31,4},Ink);
        return Floor+FVector(0,0,Height);
    };
    const auto Pages=[&](FVector Surface,FLinearColor Cover)
    {
        Box(Surface+FVector(0,0,1.2),{19,23,2.4},Cover);
        Box(Surface+FVector(1,0,2.9),{16,20,1},Paper);
        Box(Surface+FVector(4,0,3.5),{.9,12,.4},Ink);
    };
    switch (Look.Prop)
    {
    case EProp::PlanTube:
    {
        const FVector Top=Case(Spot,23,Ink);
        Tube(Top+FVector(0,0,28),{10,10,56},Accent);
        Tube(Top+FVector(0,0,57),{11,11,2},Ink);
        Tube(Top+FVector(0,0,9),{10.5,10.5,4},Metal);
        break;
    }
    case EProp::Trainer:
    {
        Bag(Spot,{26,35,25},Accent);
        Tube(Spot+FVector(12,21,11),{7,7,22},Lens);
        Tube(Spot+FVector(12,21,23),{7.5,7.5,2},Metal);
        Box(Spot+FVector(14,0,17),{1,12,3},Reflective);
        break;
    }
    case EProp::Catalog:
        Pages(Case(Spot,37,Accent),Ink);
        break;
    case EProp::Laptop:
    {
        const FVector Top=Case(Spot,38,Ink);
        Box(Top+FVector(0,0,1),{22,25,2},Accent);
        Box(Top+FVector(-10,0,9),{2,24,16},Ink);
        Box(Top+FVector(-8.8,0,9.5),{.5,21,12},Lens);
        break;
    }
    case EProp::Cargo:
    {
        const FVector Top=Case(Spot,27,Accent);
        Pages(Top,Ink);
        Box(Spot+FVector(15.2,0,14),{1,13,8},Chalk);
        Box(Spot+FVector(15.8,0,15),{.4,9,1},Ink);
        break;
    }
    case EProp::FitKit:
    {
        Bag(Spot,{33,28,24},Accent);
        Box(Spot+FVector(4,8,25.2),{21,10,2.4},Chalk);
        Box(Spot+FVector(9,-8,25.6),{11,7,3.2},Reflective);
        Box(Spot+FVector(0,-8,25.2),{7,3,2.4},Metal);
        break;
    }
    case EProp::Camera:
    {
        const FVector Top=Case(Spot,44,Ink);
        Box(Top+FVector(0,0,7),{14,21,14},Accent);
        Part(Shapes.Tube,Top+FVector(9,0,7),{10,10,5},Lens,FRotator(90,0,0));
        Box(Top+FVector(-3,6,14.7),{5,5,1.4},Metal);
        break;
    }
    case EProp::Pizza:
    {
        const FVector Top=Case(Spot,24,Accent);
        Box(Top+FVector(0,0,2),{29,30,4},Paper);
        Box(Top+FVector(0,0,6),{28,29,4},Paper);
        Box(Top+FVector(7,0,8.3),{4,13,.6},Ink);
        break;
    }
    case EProp::Keys:
    {
        const FVector Top=Case(Spot,42,Accent);
        Box(Top+FVector(0,0,1.1),{21,25,2.2},Paper);
        Tube(Top+FVector(4,2,3.3),{5,5,2.2},Metal);
        Box(Top+FVector(-3,2,3.3),{11,2,2.2},Reflective);
        Box(Top+FVector(-7,3.5,3.3),{2,3,2.2},Metal);
        break;
    }
    case EProp::Commute:
    {
        Bag(Spot,{15,27,35},Ink);
        Box(Spot+FVector(8,0,23),{1,10,7},Chalk);
        Box(Spot+FVector(8.8,0,23),{.4,7,1.4},Accent);
        Box(Spot+FVector(0,0,40),{4,12,4},Metal);
        break;
    }
    case EProp::PhotoTote:
    {
        const FVector Top=Case(Spot,38,Accent);
        Box(Top+FVector(0,0,.9),{17,22,1.8},Chalk);
        Box(Top+FVector(1,0,1.95),{13,17,.3},Lens);
        Box(Top+FVector(4,0,2.2),{2,12,.3},Reflective);
        break;
    }
    case EProp::Practicum:
        Pages(Case(Spot,36,Accent),Chalk);
        break;
    case EProp::FlashBook:
    {
        const FVector Top=Case(Spot,42,Ink);
        Pages(Top,Accent);
        Box(Top+FVector(0,-5,3.6),{11,.8,.5},Accent);
        Box(Top+FVector(0,5,3.6),{11,.8,.5},Lens);
        break;
    }
    case EProp::Receipts:
    {
        const FVector Top=Case(Spot,40,Accent);
        Pages(Top,Ink);
        Box(Top+FVector(2,4,3.7),{12,6,.5},Chalk);
        Box(Top+FVector(1,4,4.05),{.8,4,.2},Ink);
        break;
    }
    case EProp::ClassArt:
    {
        const FVector Top=Case(Spot,51,Accent);
        Box(Top+FVector(-7,0,10),{3,24,20},Paper);
        Box(Top+FVector(-5.3,0,10),{.4,20,16},Chalk);
        Box(Top+FVector(-4.9,-6,11),{.3,4,5},Reflective);
        Box(Top+FVector(-4.9,0,11),{.3,4,5},Lens);
        Box(Top+FVector(-4.9,6,11),{.3,4,5},Accent);
        Box(Top+FVector(-4.8,7,15),{.3,3,4},Ink);
        break;
    }
    }
    if (Parts<4) return false;
    Anchor.Tags.Add(TEXT("RainStoryCostume"));
    return true;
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
    const FStance& Stance=Stances[Index];
    const float LookYaw=FaceYaw+Stance.Yaw;
    const float ModelYaw=FRotator::NormalizeAxis(LookYaw+180.f+GalleryYaw);
    AActor* Model=World.SpawnActor<AActor>(Class,Anchor.GetActorLocation(),FRotator(0,ModelYaw,0),Params);
    if (!Model) return false;
    Model->SetActorEnableCollision(false);
    Model->AttachToActor(&Anchor,FAttachmentTransformRules::KeepWorldTransform);
    Model->SetActorScale3D(Look.Silhouette);
    const TCHAR* StanceKind=TEXT("static");
    if (Look.Portrait)
    {
        auto* Portrait=Cast<ACasualHeroine>(Model);
        if (!Portrait || !FitEverydayPortrait(*Portrait,Look.Portrait))
        {
            Model->Destroy();
            return false;
        }
        StanceKind=TEXT("modular-idle");
        Model->Tags.Add(TEXT("RainNpcPortrait"));
        const auto* Body=Portrait->GetSkeletalMeshComponent();
        if (Body->DoesSocketExist(TEXT("PortraitEye_L")) && Body->DoesSocketExist(TEXT("PortraitEye_R")))
        {
            const FVector Delta=Body->GetSocketLocation(TEXT("PortraitEye_R"))-Body->GetSocketLocation(TEXT("PortraitEye_L"));
            const float Correction=FRotator::NormalizeAxis(LookYaw-FMath::RadiansToDegrees(FMath::Atan2(-Delta.X,Delta.Y)));
            Model->SetActorRotation(FRotator(0,FRotator::NormalizeAxis(ModelYaw+Correction),0));
        }
    }
    else
    {
        const auto* Skeletal=Model->FindComponentByClass<USkeletalMeshComponent>();
        if (Skeletal && Skeletal->GetSkeletalMeshAsset()) StanceKind=TEXT("imported-default");
        if (ApplyImportedStance(*Model,Stance))
        {
            StanceKind=TEXT("imported-keyframe");
            Model->Tags.Add(TEXT("RainAuthoredStance"));
        }
        if (!Skeletal || !Skeletal->GetSkeletalMeshAsset()) Model->Tags.Add(TEXT("RainStaticStance"));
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
    Anchor.Tags.Add(TEXT("RainNpcStance"));
    UE_LOG(LogTemp,Display,TEXT("RAIN_NPC_STANCE scene=%s index=%02d kind=%s yaw=%.1f phase=%.2f"),
        Anchor.ActorHasTag(TEXT("RainNeighborhoodFriend")) ? TEXT("courtyard") : TEXT("opening"),
        Index+1,StanceKind,Stance.Yaw,Stance.PosePhase);
    return true;
}
}
