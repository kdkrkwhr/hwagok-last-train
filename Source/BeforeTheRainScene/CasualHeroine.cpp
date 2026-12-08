#include "CasualHeroine.h"
#include "AnimationRuntime.h"
#include "CineCameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/RectLightComponent.h"
#include "Engine/RectLight.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "ContentStreaming.h"
#include "Engine/Texture.h"
#include "Materials/MaterialInterface.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SkeletalMeshSocket.h"

#if WITH_EDITOR
#include "Animation/MorphTarget.h"
#include "Rendering/SkeletalMeshModel.h"
#include "Rendering/SkeletalMeshLODModel.h"
#endif

namespace
{
const FName EyeSockets[] = {TEXT("PortraitEye_L"), TEXT("PortraitEye_R")};
const FName Looks[][4] = {
    {TEXT("eyeLookInLeft"), TEXT("eyeLookOutLeft"), TEXT("eyeLookUpLeft"), TEXT("eyeLookDownLeft")},
    {TEXT("eyeLookInRight"), TEXT("eyeLookOutRight"), TEXT("eyeLookUpRight"), TEXT("eyeLookDownRight")}
};
}
ACasualHeroine::ACasualHeroine()
{
    for (FName Name : {FName("Hair"),FName("Sweater"),FName("Arms"),FName("Trousers"),FName("Legs"),FName("Shoes")})
    {
        auto* Part = CreateDefaultSubobject<USkeletalMeshComponent>(Name);
        Part->SetupAttachment(GetSkeletalMeshComponent());
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        OutfitComponents.Add(Part);
    }
}
void ACasualHeroine::Dress()
{
    const auto* Defaults = LookDefaults();
    auto* Body = GetSkeletalMeshComponent();
    if (Defaults->CharacterMesh && Body->GetSkeletalMeshAsset()!=Defaults->CharacterMesh)
    {
        CharacterMesh=Defaults->CharacterMesh;
        Body->SetSkeletalMesh(CharacterMesh,false);
        Body->EmptyOverrideMaterials();
        Body->SetForcedLOD(1);
    }
    EyeTravelDegrees=Defaults->EyeTravelDegrees;
    if (Body->GetSkeletalMeshAsset())
    {
        const auto& Materials = Body->GetSkeletalMeshAsset()->GetMaterials();
        for (int32 I=0; I<Materials.Num(); ++I)
            if (Materials[I].MaterialSlotName==TEXT("SK_CompleteSG5"))
                Body->SetMaterial(I,StagingDefaults()->IrisMaterial);
        for (const auto& Accent : Defaults->FaceAccents)
            Body->SetMorphTarget(Accent.Key,Accent.Value);
    }
    const auto& Parts = StagingDefaults()->Outfit;
    for (int32 I=0; I<OutfitComponents.Num(); ++I)
    {
        auto* Component = OutfitComponents[I].Get();
        USkeletalMesh* Mesh = Parts.IsValidIndex(I) ? Parts[I].Mesh.Get() : nullptr;
        if (Component->GetSkeletalMeshAsset()!=Mesh) Component->SetSkeletalMesh(Mesh);
        Component->SetVisibility(Mesh!=nullptr);
        if (!Mesh) continue;
        Component->SetLeaderPoseComponent(GetSkeletalMeshComponent());
        Component->SetMaterial(0,Parts[I].FirstMaterial);
        if (Mesh->GetMaterials().Num()>1) Component->SetMaterial(1,Parts[I].SecondMaterial);
        Component->SetForcedLOD(1);
    }
}
const ACasualHeroine* ACasualHeroine::LookDefaults() const
{
    return (PreviewClass ? PreviewClass.Get() : GetClass())->GetDefaultObject<ACasualHeroine>();
}
const ACasualHeroine* ACasualHeroine::StagingDefaults() const
{
#if WITH_EDITOR
    static const bool SameStaging=FParse::Param(FCommandLine::Get(),TEXT("RainCastFaceProof"));
    if (SameStaging) return GetClass()->GetDefaultObject<ACasualHeroine>();
#endif
    return LookDefaults();
}
FText ACasualHeroine::CurrentLookName() const { return LookDefaults()->LookName; }
void ACasualHeroine::PreparePreview() const
{
    TSet<UMaterialInterface*> Materials;
    auto collect=[&Materials](const ACasualHeroine* Look)
    {
        Materials.Add(Look->RoomMaterial.Get());
        Materials.Add(Look->IrisMaterial.Get());
        if (Look->CharacterMesh)
            for (const auto& Slot : Look->CharacterMesh->GetMaterials())
                Materials.Add(Slot.MaterialInterface.Get());
        for (const auto& Part : Look->Outfit)
        {
            if (!Part.Mesh) continue;
            const auto& Slots=Part.Mesh->GetMaterials();
            for (int32 I=0;I<Slots.Num();++I)
            {
                auto* Override=I==0?Part.FirstMaterial.Get():(I==1?Part.SecondMaterial.Get():nullptr);
                Materials.Add(Override?Override:Slots[I].MaterialInterface.Get());
            }
        }
    };
    collect(LookDefaults());
    for (const auto& Alternate : PreviewAlternates)
        if (Alternate) collect(Alternate->GetDefaultObject<ACasualHeroine>());
    TSet<UTexture*> Textures;
    for (const auto* Material : Materials)
    {
        if (!Material) continue;
        TArray<UTexture*> Used;
        Material->GetUsedTextures(Used);
        for (auto* Texture : Used) if (Texture) Textures.Add(Texture);
    }
    for (auto* Texture : Textures) Texture->SetForceMipLevelsToBeResident(45.f);
    IStreamingManager::Get().StreamAllResources(0.f);
}
void ACasualHeroine::ApplySceneMood() const
{
    const auto* Look=StagingDefaults();
    if (Look->RoomMaterial)
        for (TActorIterator<AStaticMeshActor> It(GetWorld());It;++It)
            if (It->ActorHasTag(TEXT("CafeBackdrop"))) It->GetStaticMeshComponent()->SetMaterial(0,Look->RoomMaterial);
    const FName FixtureTags[]={TEXT("CafeKey"),TEXT("CafeFill"),TEXT("CafeRim")};
    for (TActorIterator<ARectLight> It(GetWorld());It;++It)
        for (int32 I=0;I<3;++I)
            if (It->ActorHasTag(FixtureTags[I]))
            {
                auto* Light=It->FindComponentByClass<URectLightComponent>();
                Light->SetTemperature(Look->LightKelvin[I]);
                Light->SetIntensity(Look->LightCandela[I]);
            }
}
void ACasualHeroine::SetPreviewIndex(int32 Index)
{
    if (Index<0 || (Index>0 && !PreviewAlternates.IsValidIndex(Index-1))) return;
    UClass* Selected=Index==0?GetClass():PreviewAlternates[Index-1].Get();
    if (!Selected) return;
    for (const auto& Accent : LookDefaults()->FaceAccents)
        GetSkeletalMeshComponent()->SetMorphTarget(Accent.Key,0.f);
    PreviewClass=Selected;
    Dress();
    ApplySceneMood();
    UE_LOG(LogTemp,Display,TEXT("RAIN_CAST slot=%d class=%s hair=%s top=%s iris=%s accents=%d"),
        Index+1,*Selected->GetName(),*GetNameSafe(OutfitComponents[0]->GetSkeletalMeshAsset()),
        *GetNameSafe(OutfitComponents[1]->GetMaterial(0)),*GetNameSafe(LookDefaults()->IrisMaterial),LookDefaults()->FaceAccents.Num());
    const auto* Look=LookDefaults();
    const auto* Hair=OutfitComponents[0]->GetSkeletalMeshAsset();
    UE_LOG(LogTemp,Display,TEXT("RAIN_CAST_MOOD slot=%d cloth=%d backdrop=%s torso=%.1f head=%.1f"),
        Index+1,Hair?Hair->GetMeshClothingAssets().Num():0,*GetNameSafe(Look->RoomMaterial),
        Look->TorsoYaw,Look->HeadTilt);
}
void ACasualHeroine::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    Dress();
}
void ACasualHeroine::BeginPlay()
{
    Super::BeginPlay();
    EyeTravelDegrees=GetClass()->GetDefaultObject<ACasualHeroine>()->EyeTravelDegrees;
    Dress();
    for (const auto& Part : OutfitComponents)
        if (Part->GetSkeletalMeshAsset())
            UE_LOG(LogTemp, Display, TEXT("RAIN_CASUAL_PART %s mesh=%s material=%s followsBody=%d"),
                *Part->GetName(), *Part->GetSkeletalMeshAsset()->GetName(), *GetNameSafe(Part->GetMaterial(0)),
                Part->LeaderPoseComponent.Get()==GetSkeletalMeshComponent());
}
FName ACasualHeroine::EyeBone(int32 Side) const { return EyeSockets[Side]; }
bool ACasualHeroine::HasPortraitRig() const
{
    const auto* Mesh=GetSkeletalMeshComponent();
    if (!CharacterMesh || !Idle || !Mesh->GetAnimInstance() || !Mesh->GetAnimInstance()->IsA(DialogueAnimation) || Lines.Num()!=3) return false;
    for (const auto& Line : Lines) if (!Line.Wave || Line.Cues.IsEmpty()) return false;
    for (FName Socket : EyeSockets) if (!Mesh->DoesSocketExist(Socket)) return false;
    return CharacterMesh->FindMorphTarget(TEXT("jawOpen")) && CharacterMesh->FindMorphTarget(TEXT("eyeBlinkLeft"))
        && CharacterMesh->FindMorphTarget(TEXT("eyeLookInRight"));
}
void ACasualHeroine::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    auto* Mesh=GetSkeletalMeshComponent();
    const auto& Accents=LookDefaults()->FaceAccents;
    auto morph=[Mesh,&Accents](FName Name,float Value){ Mesh->SetMorphTarget(Name,FMath::Clamp(Value+Accents.FindRef(Name),0.f,1.f)); };
    const float* V=VisemeWeights;
    const float Open=V[0]*.87f+V[1]*.23f+V[2]*.36f+V[3]*.48f+V[4]*.67f;
    morph(TEXT("jawOpen"),Open);
    morph(TEXT("mouthFunnel"),V[4]*.77f+V[2]*.21f);
    morph(TEXT("mouthPucker"),V[2]*.67f+V[4]*.22f);
    const float Smile=SmileWeight()*.74f;
    for (int32 Side=0;Side<2;++Side)
    {
        const bool Left=Side==0;
        morph(Left?TEXT("eyeBlinkLeft"):TEXT("eyeBlinkRight"),BlinkWeight);
        morph(Left?TEXT("mouthSmileLeft"):TEXT("mouthSmileRight"),Smile);
        morph(Left?TEXT("mouthStretchLeft"):TEXT("mouthStretchRight"),V[1]*.42f+V[3]*.23f);
        morph(Left?TEXT("mouthLowerDownLeft"):TEXT("mouthLowerDownRight"),Open*.19f);
        morph(Left?TEXT("eyeSquintLeft"):TEXT("eyeSquintRight"),Smile*.13f*(1.f-BlinkWeight));
        if (!PortraitLens.IsValid()) continue;
        const FTransform Socket=Mesh->GetSocketTransform(EyeSockets[Side]);
        const FVector Local=Socket.InverseTransformPosition(PortraitLens->GetComponentLocation());
        const FRotator Aim=Local.Rotation();
        if (EyeTravelDegrees.Num()!=8) continue;
        const float Inward=Left?Aim.Yaw:-Aim.Yaw;
        const float Targets[]={Inward,-Inward,float(Aim.Pitch),float(-Aim.Pitch)};
        for (int32 D=0;D<4;++D)
            morph(Looks[Side][D],Targets[D]/FMath::Max(EyeTravelDegrees[4*Side+D],1.f));
    }
}

FVector ACasualHeroine::EvaluatedGaze(int32 Side) const
{
    const auto* Mesh=GetSkeletalMeshComponent();
    const FTransform Socket=Mesh->GetSocketTransform(EyeSockets[Side]);
    if (EyeTravelDegrees.Num()!=8) return Socket.GetUnitAxis(EAxis::X);
    auto angle=[&](int32 D){return Mesh->GetMorphTarget(Looks[Side][D])*EyeTravelDegrees[Side*4+D];};
    const FRotator Local(angle(2)-angle(3), (Side==0?1.f:-1.f)*(angle(0)-angle(1)), 0.);
    return Socket.TransformVectorNoScale(Local.Vector()).GetSafeNormal();
}

#if WITH_EDITOR
TArray<float> ACasualHeroine::MeasureEyeTravel(USkeletalMesh* Mesh,int32 EyeMaterial)
{
    TArray<float> Angles;
    if (!Mesh || !Mesh->GetImportedModel() || Mesh->GetImportedModel()->LODModels.IsEmpty()) return Angles;
    const auto& Ref=Mesh->GetRefSkeleton();
    const auto Head=FAnimationRuntime::GetComponentSpaceTransformRefPose(Ref,Ref.FindBoneIndex(TEXT("head")));
    const auto& Sections=Mesh->GetImportedModel()->LODModels[0].Sections;
    for (int32 Side=0;Side<2;++Side)
    {
        const auto* Socket=Mesh->FindSocket(EyeSockets[Side]);
        if (!Socket) return {};
        const FVector Center=Head.TransformPosition(Socket->RelativeLocation);
        const FQuat Frame=Head.GetRotation()*Socket->RelativeRotation.Quaternion();
        for (int32 D=0;D<4;++D)
        {
            const auto* Morph=Mesh->FindMorphTarget(Looks[Side][D]);
            if (!Morph) return {};
            TMap<uint32,FVector> Motion;
            for (const auto& Delta : Morph->GetMorphTargetDeltas(0)) Motion.Add(Delta.SourceIdx,FVector(Delta.PositionDelta));
            double Total=0;
            int32 Count=0;
            for (const auto& Section : Sections)
            {
                if (Section.MaterialIndex!=EyeMaterial) continue;
                for (int32 I=0;I<Section.SoftVertices.Num();++I)
                {
                    const FVector Rad=FVector(Section.SoftVertices[I].Position)-Center;
                    const FVector A=Frame.UnrotateVector(Rad);
                    // Track corneal vertices on the visible hemisphere of this eye.
                    if (A.SizeSquared()>6.25 || A.X<=.55*A.Size()) continue;
                    const FVector B=Frame.UnrotateVector(Rad+Motion.FindRef(Section.BaseVertexIndex+I));
                    const double Start=FMath::Atan2(D<2?A.Y:A.Z,A.X);
                    const double End=FMath::Atan2(D<2?B.Y:B.Z,B.X);
                    Total+=FMath::RadiansToDegrees(End-Start);
                    ++Count;
                }
            }
            const float Angle=Count?FMath::Abs(Total/Count):0.;
            UE_LOG(LogTemp,Display,TEXT("CASUAL_EYE_TRAVEL %s degrees=%.3f count=%d"),*Looks[Side][D].ToString(),Angle,Count);
            Angles.Add(Angle);
        }
    }
    return Angles;
}
bool ACasualHeroine::FitEyeSockets(USkeletalMesh* Mesh,int32 EyeMaterial)
{
    if (!Mesh || !Mesh->GetImportedModel() || Mesh->GetImportedModel()->LODModels.IsEmpty()) return false;
    const auto& Ref=Mesh->GetRefSkeleton();
    const int32 Head=Ref.FindBoneIndex(TEXT("head"));
    const int32 Left=Ref.FindBoneIndex(TEXT("upperarm_l")), Right=Ref.FindBoneIndex(TEXT("upperarm_r"));
    if (Head==INDEX_NONE || Left==INDEX_NONE || Right==INDEX_NONE) return false;
    auto bind=[&](int32 B){return FAnimationRuntime::GetComponentSpaceTransformRefPose(Ref,B);};
    const FTransform HeadPose=bind(Head);
    const FVector Across=(bind(Right).GetLocation()-bind(Left).GetLocation()).GetSafeNormal2D();
    const FVector Ahead=FVector::CrossProduct(Across,FVector::UpVector);
    TArray<FVector> Points;
    FBox Whole(ForceInit);
    for (const auto& Section : Mesh->GetImportedModel()->LODModels[0].Sections)
        if (Section.MaterialIndex==EyeMaterial)
            for (const auto& Vertex : Section.SoftVertices) { const FVector P(Vertex.Position); Points.Add(P); Whole+=P; }
    if (Points.IsEmpty()) return false;
    FBox Orbs[2]={FBox(ForceInit),FBox(ForceInit)};
    for (FVector P : Points) Orbs[FVector::DotProduct(P-Whole.GetCenter(),Across)>0 ? 1:0]+=P;
    if (!Orbs[0].IsValid || !Orbs[1].IsValid || FVector::Dist(Orbs[0].GetCenter(),Orbs[1].GetCenter())<3.) return false;
    Mesh->Modify();
    for (int32 I=0; I<2; ++I)
    {
        auto& Sockets=Mesh->GetMeshOnlySocketList();
        auto* Found=Sockets.FindByPredicate([I](const auto& S){return S && S->SocketName==EyeSockets[I];});
        USkeletalMeshSocket* S=Found?Found->Get():NewObject<USkeletalMeshSocket>(Mesh,NAME_None,RF_Transactional);
        if (!Found) Sockets.Add(S);
        S->Modify();
        S->SocketName=EyeSockets[I];
        S->BoneName=TEXT("head");
        S->RelativeLocation=HeadPose.InverseTransformPosition(Orbs[I].GetCenter());
        S->RelativeRotation=(HeadPose.GetRotation().Inverse()*Ahead.Rotation().Quaternion()).Rotator();
        UE_LOG(LogTemp,Display,TEXT("CASUAL_ORB %s center=%s forward=%s"),*S->SocketName.ToString(),*Orbs[I].GetCenter().ToString(),*Ahead.ToString());
    }
    Mesh->PostEditChange();
    Mesh->MarkPackageDirty();
    return true;
}
#endif
