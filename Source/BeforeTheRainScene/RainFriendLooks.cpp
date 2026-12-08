#include "RainFriendLooks.h"
#include "CasualHeroine.h"
#include "Components/MeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "GameFramework/Actor.h"
#include "Misc/ConfigCacheIni.h"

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
    // Use mounted costume pieces and hand/side props, not a second skin mesh.
    // Positions are in the same forward-facing frame as the interaction anchor.
    const FLinearColor Chalk(.72f,.66f,.56f,1.f);
    const FLinearColor Reflective(.73f,.65f,.22f,1.f);
    const auto Strap=[&](FVector P,float Length,FLinearColor Color,float Slant=0.f)
    {
        Part(Shapes.Box,P,{1.7,3.2,Length},Color,FRotator(0,0,Slant));
    };
    const auto Folder=[&](FVector P,FLinearColor Cover)
    {
        Box(P,{6,22,30},Cover);
        Box(P+FVector(3,1,1),{.8,17,23},Paper);
        Box(P+FVector(4,1,10),{1.0,11,2},Ink);
    };
    const auto Bag=[&](FVector P,FVector Size,FLinearColor Color)
    {
        Box(P,Size,Color);
        Box(P+FVector(Size.X*.51,0,3),{2,Size.Y*.86,5},Ink);
        Box(P+FVector(0,0,Size.Z*.5+3),{4,Size.Y*.44,5},Metal);
    };
    const auto Apron=[&](float Chest,float Waist,FLinearColor Color)
    {
        Box({Chest,0,103},{2.3,29,23},Color);
        Part(Shapes.Box,{Waist,0,74},{2,33,36},Color,FRotator(6,0,0));
        Box({Waist+1,0,77},{1.5,17,11},Ink);
        Box({Waist,0,91},{3,38,4},Color);
        Strap({Chest-3,-10,124},24,Color,-18);
        Strap({Chest-3,10,124},24,Color,18);
    };
    switch (Look.Prop)
    {
    case EProp::PlanTube:
        Part(Shapes.Tube,{8,32,76},{11,11,65},Accent,FRotator(0,0,-13));
        Tube({8,25,108},{12,12,6},Ink);
        Box({18,9,102},{3,15,13},Accent);
        Strap({17,-7,119},38,Ink,20);
        break;
    case EProp::Trainer:
        Bag({14,48,14},{26,36,27},Accent);
        Strap({13,-17,132},19,Accent,-6);
        Strap({13,17,132},19,Accent,6);
        Strap({19,0,133},22,Ink,0);
        Tube({22,0,119},{8,8,3},Ink);
        Box({24,0,119},{1,5,3},Lens);
        break;
    case EProp::Catalog:
        Bag({11,31,69},{11,27,32},Accent);
        Folder({22,28,89},Ink);
        Box({27,29,92},{1,9,2},Reflective);
        break;
    case EProp::Laptop:
        Bag({8,32,86},{10,29,33},Ink);
        Strap({17,-2,118},65,Ink,30);
        Box({14,34,92},{1,12,3},Accent);
        Box({15,28,92},{1,2,2},Lens);
        break;
    case EProp::Cargo:
        Bag({16,41,19},{33,35,36},Accent);
        Box({34,38,26},{1,16,13},Chalk);
        Box({35,38,28},{1,10,2},Ink);
        Strap({16,-12,121},27,Reflective,-12);
        Strap({16,12,121},27,Reflective,12);
        break;
    case EProp::FitKit:
        Bag({14,44,13},{36,24,25},Accent);
        Box({24,44,29},{21,16,3},Chalk);
        Box({21,23,93},{7,8,8},Reflective);
        Box({19,0,91},{2,32,4},Ink);
        break;
    case EProp::Camera:
        Box({23,17,112},{12,22,16},Ink);
        Part(Shapes.Tube,{31,17,113},{15,15,12},Lens,FRotator(90,0,0));
        Box({23,22,121},{7,7,4},Accent);
        Strap({17,-7,125},31,Accent,24);
        break;
    case EProp::Pizza:
        Apron(20,16,Accent);
        Bag({18,42,19},{35,42,36},Accent);
        Box({21,42,40},{30,31,5},Paper);
        Box({35,42,40},{2,24,2},Ink);
        break;
    case EProp::Keys:
        Apron(19,16,Accent);
        Bag({13,24,77},{9,14,17},Ink);
        Part(Shapes.Tube,{24,20,79},{8,8,1.3},Metal,FRotator(90,0,0));
        Box({24,17,73},{2,2,9},Reflective);
        Box({24,23,71},{2,2,12},Metal);
        break;
    case EProp::Commute:
        Bag({10,37,62},{12,28,33},Ink);
        Strap({20,-4,130},23,Accent,-14);
        Box({21,2,115},{2,9,12},Chalk);
        Box({23,2,116},{.8,5,2},Accent);
        break;
    case EProp::PhotoTote:
        Bag({12,27,76},{13,26,30},Accent);
        Strap({14,13,112},47,Ink,-9);
        Box({21,25,87},{1,12,8},Lens);
        break;
    case EProp::Practicum:
        Bag({-13,2,102},{13,28,34},Accent);
        Strap({13,-12,122},35,Accent,-10);
        Strap({13,12,122},35,Accent,10);
        Folder({16,21,94},Accent);
        break;
    case EProp::FlashBook:
        Folder({15,24,84},Accent);
        Box({20,26,91},{1,13,3},Accent);
        Box({12,-15,96},{4,10,9},Accent);
        Strap({14,12,119},29,Accent,-18);
        break;
    case EProp::Receipts:
        Folder({16,20,92},Accent);
        Box({20,19,99},{1,9,24},Chalk);
        Box({21,19,104},{.7,6,1},Ink);
        Box({21,19,100},{.7,6,1},Ink);
        break;
    case EProp::ClassArt:
        Apron(22,18,Accent);
        Folder({15,27,84},Accent);
        // Three colored marks and an extra window drawn on the station card.
        Box({20,23,87},{1,4,6},Reflective);
        Box({20,29,87},{1,4,6},Lens);
        Box({20,33,87},{1,3,6},Accent);
        Box({20,35,94},{1,3,5},Ink);
        break;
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
