#include "RainHeroine.h"
#include "CasualHeroine.h"
#include "ShinbiPortrait.h"

#include "Animation/AnimationPoseData.h"
#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimSequence.h"
#include "AnimationRuntime.h"
#include "CineCameraComponent.h"
#include "Components/AudioComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Sound/SoundWave.h"

namespace
{
const FName Eyes[] = { TEXT("J_Adj_L_FaceEye"), TEXT("J_Adj_R_FaceEye") };
const FName Mouths[] = { TEXT("A"), TEXT("I"), TEXT("U"), TEXT("E"), TEXT("O") };

// The imported eye pivots travel with the head. Solve each eye against the same
// world-space lens in the evaluated idle pose, including binocular convergence.
class FRainHeroineProxy final : public FAnimInstanceProxy
{
public:
    explicit FRainHeroineProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance) {}

    void PreUpdate(UAnimInstance* Instance, float DeltaSeconds) override
    {
        FAnimInstanceProxy::PreUpdate(Instance, DeltaSeconds);
        const auto* Actor = Cast<ARainHeroine>(Instance->GetOwningActor());
        if (!Actor) return;
        Sequence = Actor->Idle;
        const auto* Cafe = Cast<ACasualHeroine>(Actor);
        bCafePose = Cafe!=nullptr;
        if (Cafe)
        {
            const auto* Look=Cafe->StagingDefaults();
            TorsoYaw=FMath::FInterpTo(TorsoYaw,Look->TorsoYaw,DeltaSeconds,7.f);
            HeadTilt=FMath::FInterpTo(HeadTilt,Look->HeadTilt,DeltaSeconds,7.f);
            BreathPhase+=DeltaSeconds*2.*PI/FMath::Max(2.f,Look->BreathSeconds);
        }
        Time += DeltaSeconds;
        bHasLens = Actor->PortraitLens.IsValid() && Actor->UsesVrmExpressions();
        if (bHasLens)
        {
            Lens = Instance->GetSkelMeshComponent()->GetComponentTransform().InverseTransformPosition(
                Actor->PortraitLens->GetComponentLocation());
            if (EyeAxes[0].IsNearlyZero())
            {
                for (int32 Eye = 0; Eye < 2; ++Eye)
                    EyeAxes[Eye] = Actor->ReferenceGaze(Eyes[Eye]);
            }
        }
    }

    bool Evaluate(FPoseContext& Output) override
    {
        Output.ResetToRefPose();
        if (Sequence && Sequence->GetPlayLength() > 0)
        {
            FAnimationPoseData PoseData(Output);
            Sequence->GetAnimationPose(PoseData, FAnimExtractContext(FMath::Fmod(Time, Sequence->GetPlayLength())));
        }
        if (bCafePose)
        {
            // The cafe rig faces +Y in component space. Keep the legs planted as
            // the rib cage turns five degrees and lifts a few millimetres per breath.
            auto& Pose=Output.Pose;
            const auto& Bones=Pose.GetBoneContainer();
            const FMeshPoseBoneIndex Index(Bones.GetPoseBoneIndexForBoneName(TEXT("spine_03")));
            if (Index.IsValid())
            {
                const auto Spine=Bones.MakeCompactPoseIndex(Index);
                if (Spine.IsValid())
                {
                    FCSPose<FCompactPose> Body;
                    Body.InitPose(Pose);
                    auto Chest=Body.GetComponentSpaceTransform(Spine);
                    const double Breath=.5-.5*FMath::Cos(BreathPhase);
                    const FQuat Turn(FVector::UpVector,FMath::DegreesToRadians(double(TorsoYaw)));
                    const FQuat Rise(FVector::ForwardVector,FMath::DegreesToRadians(.8*(Breath-.5)));
                    Chest.SetRotation((Turn*Rise*Chest.GetRotation()).GetNormalized());
                    Chest.AddToTranslation(FVector(0,.13*Breath,.36*Breath));
                    Pose[Spine]=Chest.GetRelativeTransform(Body.GetComponentSpaceTransform(Pose.GetParentBoneIndex(Spine)));
                    const FMeshPoseBoneIndex NeckIndex(Bones.GetPoseBoneIndexForBoneName(TEXT("neck_01")));
                    if (NeckIndex.IsValid())
                    {
                        const auto Neck=Bones.MakeCompactPoseIndex(NeckIndex);
                        if (Neck.IsValid())
                        {
                            Body.InitPose(Pose);
                            auto Tilted=Body.GetComponentSpaceTransform(Neck);
                            Tilted.SetRotation((FQuat(FVector::RightVector,FMath::DegreesToRadians(double(HeadTilt)))*Tilted.GetRotation()).GetNormalized());
                            Pose[Neck]=Tilted.GetRelativeTransform(Body.GetComponentSpaceTransform(Pose.GetParentBoneIndex(Neck)));
                        }
                    }
                }
            }
        }
        if (!bHasLens) return true;
        FCSPose<FCompactPose> Body;
        Body.InitPose(Output.Pose);
        const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
        for (int32 Eye = 0; Eye < 2; ++Eye)
        {
            const FMeshPoseBoneIndex MeshIndex(Bones.GetPoseBoneIndexForBoneName(Eyes[Eye]));
            if (!MeshIndex.IsValid() || EyeAxes[Eye].IsNearlyZero()) continue;
            const auto Bone = Bones.MakeCompactPoseIndex(MeshIndex);
            if (!Bone.IsValid()) continue;
            FTransform EyePose = Body.GetComponentSpaceTransform(Bone);
            const FVector Desired = (Lens - EyePose.GetLocation()).GetSafeNormal();
            const FVector Forward = EyePose.TransformVectorNoScale(EyeAxes[Eye]);
            const FQuat Rotation = FQuat::FindBetweenNormals(Forward, Desired);
            const double Angle = Rotation.GetAngle();
            const double MaxAngle = FMath::DegreesToRadians(30.0);
            const FQuat Limited = Angle > MaxAngle ? FQuat::Slerp(FQuat::Identity, Rotation, MaxAngle/Angle) : Rotation;
            EyePose.SetRotation((Limited * EyePose.GetRotation()).GetNormalized());
            // Eye joints are leaves and the independently evaluated sibling keeps its parent pose.
            Output.Pose[Bone] = EyePose.GetRelativeTransform(Body.GetComponentSpaceTransform(Output.Pose.GetParentBoneIndex(Bone)));
        }
        return true;
    }

private:
    const UAnimSequence* Sequence = nullptr;
    FVector Lens = FVector::ZeroVector;
    FVector EyeAxes[2]{FVector::ZeroVector, FVector::ZeroVector};
    double Time = 0;
    bool bHasLens = false;
    bool bCafePose = false;
    float TorsoYaw=5.f,HeadTilt=0.f;
    double BreathPhase=0.;
};
}

ARainHeroine::ARainHeroine()
{
    PrimaryActorTick.bCanEverTick = true;
    Speech = CreateDefaultSubobject<UAudioComponent>(TEXT("DialogueVoice"));
    Speech->SetupAttachment(GetRootComponent());
    Speech->bAutoActivate = false;
    Speech->bAllowSpatialization = false;
}

void ARainHeroine::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    auto* Mesh = GetSkeletalMeshComponent();
    Mesh->SetSkeletalMesh(CharacterMesh);
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    if (DialogueAnimation && Mesh->GetAnimClass() != DialogueAnimation)
        Mesh->SetAnimInstanceClass(DialogueAnimation);
    if (PortraitPostProcess) Mesh->SetOverridePostProcessAnimBP(PortraitPostProcess);
    Mesh->AddTickPrerequisiteActor(this);
}

void ARainHeroine::BeginPlay()
{
    Super::BeginPlay();
    auto* Mesh = GetSkeletalMeshComponent();
    // Older placed instances can serialize a null override for newly introduced
    // defaults-only rig fields. Use the matching blueprint's authored rig on play.
    const auto* Defaults=GetClass()->GetDefaultObject<ARainHeroine>();
    if (Defaults && CharacterMesh==Defaults->CharacterMesh)
    {
        PortraitPostProcess=Defaults->PortraitPostProcess;
        HiddenBones=Defaults->HiddenBones;
    }
    // A placed actor can have an editor-serialized component template from the previous rig.
    // Reconcile the component on load as well as when the construction script is rerun.
    if (CharacterMesh && Mesh->GetSkeletalMeshAsset()!=CharacterMesh) Mesh->SetSkeletalMesh(CharacterMesh);
    if (DialogueAnimation && (!Mesh->GetAnimInstance() || !Mesh->GetAnimInstance()->IsA(DialogueAnimation)))
        Mesh->SetAnimInstanceClass(DialogueAnimation);
    if (PortraitPostProcess && (!Mesh->GetPostProcessInstance() || !Mesh->GetPostProcessInstance()->IsA(PortraitPostProcess)))
    {
        Mesh->SetDisablePostProcessBlueprint(false);
        Mesh->SetOverridePostProcessAnimBP(PortraitPostProcess,false);
        Mesh->InitAnim(true);
    }
    UE_LOG(LogTemp,Display,TEXT("RAIN_BIND actor=%s mesh=%s expected=%s idle=%s base=%s post=%s requestedPost=%s lines=%d eye=%d jaw=%d"),
        *GetName(),*GetNameSafe(Mesh->GetSkeletalMeshAsset()),*GetNameSafe(CharacterMesh),*GetNameSafe(Idle),
        *GetNameSafe(Mesh->GetAnimInstance()),*GetNameSafe(Mesh->GetPostProcessInstance()),*GetNameSafe(PortraitPostProcess.Get()),
        Lines.Num(),Mesh->GetBoneIndex(EyeBone(0)),Mesh->GetBoneIndex(TEXT("C_jaw")));
    for (FName Bone : HiddenBones)
    {
        if (Mesh->GetBoneIndex(Bone) != INDEX_NONE) Mesh->HideBoneByName(Bone,PBO_None);
    }
}

FName ARainHeroine::EyeBone(int32 Side) const
{
    return PortraitPostProcess ? (Side == 0 ? FName(TEXT("L_eye")) : FName(TEXT("R_eye"))) : Eyes[Side];
}

bool ARainHeroine::HasPortraitRig() const
{
    const auto* Mesh = GetSkeletalMeshComponent();
    if (!CharacterMesh || !Idle || !Mesh->GetAnimInstance() || !Mesh->GetAnimInstance()->IsA(DialogueAnimation) || Lines.Num() != 3) return false;
    for (const auto& Line : Lines) if (!Line.Wave || Line.Cues.IsEmpty()) return false;
    if (PortraitPostProcess)
        return Cast<UShinbiPortrait>(Mesh->GetPostProcessInstance()) && Mesh->GetBoneIndex(EyeBone(0)) != INDEX_NONE
            && Mesh->GetBoneIndex(EyeBone(1)) != INDEX_NONE && Mesh->GetBoneIndex(TEXT("C_jaw")) != INDEX_NONE;
    for (FName Eye : Eyes) if (Mesh->GetBoneIndex(Eye) == INDEX_NONE) return false;
    for (FName Name : Mouths) if (!CharacterMesh->FindMorphTarget(Name)) return false;
    return CharacterMesh->FindMorphTarget(TEXT("Blink")) && CharacterMesh->FindMorphTarget(TEXT("SoftSmile"));
}

FVector ARainHeroine::EyeMidpoint() const
{
    auto* Mesh = GetSkeletalMeshComponent();
    return (Mesh->GetSocketLocation(EyeBone(0)) + Mesh->GetSocketLocation(EyeBone(1)))*.5;
}

FVector ARainHeroine::ReferenceGaze(FName Eye) const
{
    if (!CharacterMesh) return FVector::ZeroVector;
    const FReferenceSkeleton& Ref = CharacterMesh->GetRefSkeleton();
    const auto EyeIndex = Ref.FindBoneIndex(Eye);
    const auto Left = Ref.FindBoneIndex(EyeBone(0)), Right = Ref.FindBoneIndex(EyeBone(1));
    if (EyeIndex == INDEX_NONE || Left == INDEX_NONE || Right == INDEX_NONE) return FVector::ZeroVector;
    const FTransform L = FAnimationRuntime::GetComponentSpaceTransformRefPose(Ref, Left);
    const FTransform R = FAnimationRuntime::GetComponentSpaceTransformRefPose(Ref, Right);
    const FVector Forward = FVector::CrossProduct(R.GetLocation()-L.GetLocation(), FVector::UpVector).GetSafeNormal2D();
    return (Eye == EyeBone(0) ? L : R).InverseTransformVectorNoScale(Forward).GetSafeNormal();
}

void ARainHeroine::SetLens(UCineCameraComponent* Lens)
{
    PortraitLens = Lens;
}

FVector ARainHeroine::EvaluatedGaze(int32 Side) const
{
    const FName Eye = EyeBone(Side);
    return GetSkeletalMeshComponent()->GetSocketTransform(Eye).TransformVectorNoScale(ReferenceGaze(Eye)).GetSafeNormal();
}

void ARainHeroine::Speak(int32 Index)
{
    if (!Lines.IsValidIndex(Index)) return;
    ActiveLine = Index;
    LineStarted = GetWorld()->GetTimeSeconds();
    Speech->Stop();
    Speech->SetSound(Lines[Index].Wave);
    Speech->Play();
    UE_LOG(LogTemp, Display, TEXT("RAIN_VOICE line=%d seconds=%.2f cues=%d"), Index, Lines[Index].Wave->GetDuration(), Lines[Index].Cues.Num());
}

void ARainHeroine::SetSpeechPaused(bool bPause)
{
    if (bPause == (SpeechPausedAt >= 0.)) return;
    const double Now = GetWorld()->GetTimeSeconds();
    if (bPause)
    {
        SpeechPausedAt = Now;
        bResumeVoice = Speech->GetPlayState() == EAudioComponentPlayState::Playing;
        if (bResumeVoice) Speech->SetPaused(true);
    }
    else
    {
        LineStarted += Now - SpeechPausedAt;
        SpeechPausedAt = -1.;
        if (bResumeVoice) Speech->SetPaused(false);
        bResumeVoice = false;
    }
}

void ARainHeroine::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    SceneTime += DeltaSeconds;
    auto* Mesh = GetSkeletalMeshComponent();
    if (!UsesVrmExpressions() && PortraitLens.IsValid())
    {
        // Keep headroom and focus as she leans. Use the last evaluated eye
        // transforms and damp the framing independently of the character.
        UCineCameraComponent* Lens = PortraitLens.Get();
        const FVector FromLens = EyeMidpoint() - Lens->GetComponentLocation();
        const FRotator Framing = (FromLens - FVector(0,0,10)).Rotation();
        Lens->SetWorldRotation(FMath::RInterpTo(Lens->GetComponentRotation(), Framing, DeltaSeconds, 3.f));
        FCameraFocusSettings Focus = Lens->FocusSettings;
        const float EyeDepth = FVector::DotProduct(FromLens, Lens->GetForwardVector());
        Focus.ManualFocusDistance = FMath::FInterpTo(Focus.ManualFocusDistance, EyeDepth, DeltaSeconds, 8.f);
        Lens->SetFocusSettings(Focus);
    }
    const double BlinkTime = FMath::Fmod(SceneTime + 1.1, 3.87);
    const float Blink = FMath::SmoothStep(0.0, .085, BlinkTime) * (1.0-FMath::SmoothStep(.095, .20, BlinkTime));
    BlinkWeight = Blink;
    const float Smile = ActiveLine == 1 ? .51f : (ActiveLine == 2 ? .28f : .14f);
    Expression = FMath::FInterpTo(Expression, Smile, DeltaSeconds, 3.2f);
    if (UsesVrmExpressions())
    {
        Mesh->SetMorphTarget(TEXT("Blink"), Blink);
        Mesh->SetMorphTarget(TEXT("SoftSmile"), Expression);
        Mesh->SetMorphTarget(TEXT("EyeSmile"), Expression*.22f*(1.f-Blink));
        Mesh->SetMorphTarget(TEXT("BrowJoy"), Expression*.27f);
    }

    float Weights[5]{};
    const float Elapsed = (SpeechPausedAt >= 0. ? SpeechPausedAt : GetWorld()->GetTimeSeconds()) - LineStarted;
    if (Lines.IsValidIndex(ActiveLine))
    {
        for (const auto& Cue : Lines[ActiveLine].Cues)
        {
            if (Cue.Seconds > Elapsed+.035f) break;
            const float t = Elapsed-Cue.Seconds;
            if (t > Cue.Duration+.045f) continue;
            const float Amount = Cue.Weight * FMath::SmoothStep(-.035f, .018f, t)
                * (1.f-FMath::SmoothStep(Cue.Duration-.014f, Cue.Duration+.045f, t));
            for (int32 I=0; I<5; ++I)
                if (Cue.Shape == Mouths[I]) Weights[I] = FMath::Max(Weights[I], Amount);
        }
    }
    for (int32 I=0; I<5; ++I)
    {
        VisemeWeights[I] = Weights[I];
        if (UsesVrmExpressions()) Mesh->SetMorphTarget(Mouths[I], Weights[I]);
    }

    if (auto* Lens = PortraitLens.Get())
    {
        FCameraFocusSettings Focus = Lens->FocusSettings;
        const float Distance = FVector::DotProduct(EyeMidpoint() - Lens->GetComponentLocation(), Lens->GetForwardVector());
        if (Distance > 0 && FMath::Abs(Distance-Focus.ManualFocusDistance) > .015f)
        {
            Focus.ManualFocusDistance = Distance;
            Lens->SetFocusSettings(Focus);
        }
    }
}

FAnimInstanceProxy* URainHeroineAnimInstance::CreateAnimInstanceProxy() { return new FRainHeroineProxy(this); }
void URainHeroineAnimInstance::DestroyAnimInstanceProxy(FAnimInstanceProxy* Proxy) { delete Proxy; }
