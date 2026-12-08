#include "RainCastGallery.h"
#include "CineCameraComponent.h"
#include "Components/RectLightComponent.h"
#include "Components/SkinnedMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkinnedAsset.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "Misc/ConfigCacheIni.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    constexpr TCHAR GallerySection[] = TEXT("RainCastGallery");
}

ARainCastGallery::ARainCastGallery()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickGroup = TG_PostUpdateWork;
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("PortraitSet"));
    Lens = CreateDefaultSubobject<UCineCameraComponent>(TEXT("PortraitCamera"));
    Lens->SetupAttachment(RootComponent);
    FCameraFilmbackSettings Filmback;
    Filmback.SensorWidth = 36.f;
    Filmback.SensorHeight = 20.25f;
    Lens->SetFilmback(Filmback);
    Lens->SetCurrentFocalLength(52.f);
    Lens->SetCurrentAperture(3.5f);
    Lens->bConstrainAspectRatio = true;
    auto& PP = Lens->PostProcessSettings;
    PP.bOverride_AutoExposureMethod = true;
    PP.AutoExposureMethod = EAutoExposureMethod::AEM_Manual;
    PP.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
    PP.AutoExposureApplyPhysicalCameraExposure = false;
    PP.bOverride_AutoExposureBias = true;
    PP.AutoExposureBias = -6.8f;
    PP.bOverride_MotionBlurAmount = true;
    PP.MotionBlurAmount = 0.f;

    static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane.Plane"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Cafe(TEXT("/Game/ReadingRoom/M_ReadingRoom.M_ReadingRoom"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Oak(TEXT("/Game/Framework/Station/M_Oak.M_Oak"));
    auto Surface = [this](FName Name, UStaticMesh* Mesh, UMaterialInterface* Material,
        FVector Location, FRotator Rotation, FVector Scale)
    {
        auto* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
        Part->SetupAttachment(RootComponent);
        Part->SetStaticMesh(Mesh);
        Part->SetMaterial(0, Material);
        Part->SetRelativeLocationAndRotation(Location, Rotation);
        Part->SetRelativeScale3D(Scale);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetCastShadow(false);
    };
    Surface(TEXT("ReadingRoom"), Plane.Object, Cafe.Object, FVector(310,0,120), FRotator(0,90,90), FVector(11.4,6.42,1));
    Surface(TEXT("OakFloor"), Plane.Object, Oak.Object, FVector(0,0,-.6), FRotator::ZeroRotator, FVector(14,14,1));

    auto Softbox = [this](FName Name, FVector Position, float Intensity, float Temperature, float Size)
    {
        auto* Light = CreateDefaultSubobject<URectLightComponent>(Name);
        Light->SetupAttachment(RootComponent);
        Light->SetRelativeLocationAndRotation(Position, (FVector(0,0,118) - Position).Rotation());
        Light->SetMobility(EComponentMobility::Movable);
        Light->SetIntensityUnits(ELightUnits::Candelas);
        Light->SetIntensity(Intensity);
        Light->SetAttenuationRadius(700.f);
        Light->bUseTemperature = true;
        Light->SetTemperature(Temperature);
        Light->SetSourceWidth(Size);
        Light->SetSourceHeight(Size * 1.25f);
    };
    Softbox(TEXT("WindowKey"), FVector(-168,-108,222), 1075.f, 5500.f, 120.f);
    Softbox(TEXT("SoftFill"), FVector(-148,122,132), 460.f, 6100.f, 110.f);
    Softbox(TEXT("WarmEdge"), FVector(80,105,212), 675.f, 4500.f, 82.f);
}

FString ARainCastGallery::GetId() const
{
    return Index < 5 ? FString::Printf(TEXT("F%02d"), Index + 1) : FString::Printf(TEXT("M%02d"), Index - 4);
}

void ARainCastGallery::Select(int32 NewIndex)
{
    Index = ((NewIndex % NumLooks) + NumLooks) % NumLooks;
    if (IsValid(Subject))
    {
        Subject->SetActorHiddenInGame(true);
        Subject->Destroy();
    }
    Subject = nullptr;
    MeshCount = 0;
    SubjectBounds.Init();
    PortraitRig.Reset();
    HeadBone = INDEX_NONE;
    const FString Id = GetId();
    AuthoredHeight = Index < 5 ? 167.f : 178.f;
    GConfig->GetFloat(GallerySection, *(Id + TEXT(".Height")), AuthoredHeight, GGameIni);
    FString DisplayName = Id;
    FString Attribution;
    GConfig->GetString(GallerySection, *(Id + TEXT(".Title")), DisplayName, GGameIni);
    GConfig->GetString(GallerySection, *(Id + TEXT(".Credit")), Attribution, GGameIni);
    Title = FText::FromString(DisplayName.IsEmpty() ? Id : DisplayName);
    Credit = FText::FromString(Attribution);
    float Yaw = 0.f;
    GConfig->GetFloat(GallerySection, *(Id + TEXT(".Yaw")), Yaw, GGameIni);
    float Exposure = -6.8f;
    GConfig->GetFloat(GallerySection, TEXT("ExposureBias"), Exposure, GGameIni);
    GConfig->GetFloat(GallerySection, *(Id + TEXT(".ExposureBias")), Exposure, GGameIni);
    Lens->PostProcessSettings.AutoExposureBias = Exposure;

    const FString Path = FString::Printf(TEXT("/Game/Characters/SketchCast/%s/BP_%s.BP_%s_C"), *Id, *Id, *Id);
    if (UClass* Model = LoadClass<AActor>(nullptr, *Path))
    {
        FActorSpawnParameters Params;
        Params.Owner = this;
        Params.ObjectFlags = RF_Transient;
        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        Subject = GetWorld()->SpawnActor<AActor>(Model, GetActorLocation(), FRotator(0,Yaw,0), Params);
        if (Subject)
        {
            Subject->SetActorEnableCollision(false);
            TInlineComponentArray<UMeshComponent*> Parts;
            Subject->GetComponents(Parts, true);
            for (auto* Part : Parts)
            {
                const auto* Static = Cast<UStaticMeshComponent>(Part);
                auto* Skin = Cast<USkinnedMeshComponent>(Part);
                if (!Part->IsRegistered() || !Part->IsVisible() || Part->bHiddenInGame ||
                    !((Static && Static->GetStaticMesh()) || (Skin && Skin->GetSkinnedAsset()))) continue;
                ++MeshCount;
                SubjectBounds += Part->Bounds.GetBox();
                if (!Skin || PortraitRig.IsValid()) continue;
                for (int32 Bone = 0; Bone < Skin->GetNumBones(); ++Bone)
                {
                    const FString Name = Skin->GetBoneName(Bone).ToString();
                    if (!Name.Contains(TEXT("head")) || Name.Contains(TEXT("end")) ||
                        Name.Contains(TEXT("top")) || Name.Contains(TEXT("hair"))) continue;
                    // Measure the hair above the head joint in the normalized reference pose.
                    // Live ANIM bounds can include padding, bent limbs or old frames.
                    const FVector RefHead = Skin->GetComponentTransform().TransformPosition(
                        Skin->GetSkinnedAsset()->GetComposedRefPoseMatrix(Bone).GetOrigin()) - GetActorLocation();
                    PortraitRig = Skin;
                    HeadBone = Bone;
                    CrownAboveHead = RefHead.Z >= AuthoredHeight * .65f && RefHead.Z <= AuthoredHeight
                        ? FMath::Clamp(AuthoredHeight - float(RefHead.Z), 7.f, 27.f) : AuthoredHeight * .10f;
                    break;
                }
            }
        }
    }
    UE_LOG(LogTemp, Display, TEXT("RAIN_GALLERY_LOOK id=%s model=%s meshes=%d bounds=%s head=%s height=%.1f crown=%.1f"),
        *Id, *GetNameSafe(Subject), MeshCount, *SubjectBounds.ToString(),
        PortraitRig.IsValid() ? *PortraitRig->GetBoneName(HeadBone).ToString() : TEXT("authored height"), AuthoredHeight, CrownAboveHead);
    FrameSubject();
}

void ARainCastGallery::ToggleFraming()
{
    bFullLength = !bFullLength;
    FrameSubject();
}

void ARainCastGallery::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!bFullLength && PortraitRig.IsValid()) FrameSubject(DeltaSeconds);
}

void ARainCastGallery::FrameSubject(float DeltaSeconds)
{
    const FVector Origin = GetActorLocation();
    FVector Crown(0,0,AuthoredHeight);
    if (PortraitRig.IsValid())
    {
        const FVector Head = PortraitRig->GetBoneTransform(HeadBone).GetLocation() - Origin;
        if (Head.Z > AuthoredHeight * .55f && Head.Z < AuthoredHeight * 1.12f)
            Crown = Head + FVector(0,0,CrownAboveHead);
    }
    else if (SubjectBounds.IsValid)
    {
        Crown.X = SubjectBounds.GetCenter().X - Origin.X;
        Crown.Y = SubjectBounds.GetCenter().Y - Origin.Y;
    }
    if (DeltaSeconds == 0.f)
    {
        Lens->SetCurrentFocalLength(bFullLength ? 52.f : 70.f);
        Lens->SetCurrentAperture(bFullLength ? 3.5f : 2.8f);
    }
    const float ViewHeight = bFullLength ? FMath::Max(AuthoredHeight, float(Crown.Z)) * 1.18f : AuthoredHeight * .30f;
    const float Headroom = ViewHeight * .085f;
    const float Distance = ViewHeight * Lens->CurrentFocalLength / Lens->Filmback.SensorHeight;
    const FVector Target(Crown.X, Crown.Y - ViewHeight * .14f, Crown.Z + Headroom - ViewHeight * .5f);
    const FVector Camera = Target - FVector(Distance,0,0);
    Lens->SetRelativeLocation(DeltaSeconds > 0.f ? FMath::VInterpTo(Lens->GetRelativeLocation(),Camera,DeltaSeconds,8.f) : Camera);
    FCameraFocusSettings Focus;
    Focus.FocusMethod = ECameraFocusMethod::Manual;
    // The face is in front of the head pivot along the camera (X) axis.
    Focus.ManualFocusDistance = float(Crown.X - Lens->GetRelativeLocation().X) - (bFullLength ? 0.f : 6.f);
    Focus.bSmoothFocusChanges = false;
    Lens->SetFocusSettings(Focus);
}

void ARainCastGallery::EndPlay(const EEndPlayReason::Type Reason)
{
    if (IsValid(Subject)) Subject->Destroy();
    Super::EndPlay(Reason);
}
