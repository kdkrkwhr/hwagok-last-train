#include "SeoyeonDialogueAnimInstance.h"

#include "Animation/AnimSingleNodeInstanceProxy.h"
#include "Animation/AnimSequence.h"
#include "AnimNodes/AnimNode_CopyPoseFromMesh.h"
#include "UObject/ConstructorHelpers.h"
#include "BoneContainer.h"
#include "BonePose.h"
#include "SeatedPerformanceComponent.h"

namespace
{
class FSeoyeonDialogueProxy final : public FAnimSingleNodeInstanceProxy
{
public:
    explicit FSeoyeonDialogueProxy(UAnimInstance* Instance)
        : FAnimSingleNodeInstanceProxy(Instance)
    {
    }

    void PreUpdate(UAnimInstance* Instance, float DeltaSeconds) override
    {
        FAnimSingleNodeInstanceProxy::PreUpdate(Instance, DeltaSeconds);
        const auto* Dialogue = CastChecked<USeoyeonDialogueAnimInstance>(Instance);
        if (const auto* Performance = Dialogue->Performance.Get())
        {
            HeadFocus = Performance->HeadFocus;
        }
    }

    bool Evaluate(FPoseContext& Output) override
    {
        if (!FAnimSingleNodeInstanceProxy::Evaluate(Output))
        {
            return false;
        }

        // Keep the eye line near the reader even at the widest sway in the standing take.
        const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
        for (FName Name : {FName(TEXT("neck_01")), FName(TEXT("neck_02")), FName(TEXT("head"))})
        {
            auto Index = FMeshPoseBoneIndex(Bones.GetPoseBoneIndexForBoneName(Name));
            if (Index.IsValid())
            {
                auto Bone = Bones.MakeCompactPoseIndex(Index);
                if (Bone.IsValid())
                {
                    const FQuat Bind = Bones.GetRefPoseTransform(Bone).GetRotation();
                    Output.Pose[Bone].SetRotation(FQuat::Slerp(Bind, Output.Pose[Bone].GetRotation(), .54).GetNormalized());
                }
            }
        }
        OffsetYaw(Output.Pose, TEXT("head"), FMath::Lerp(4.0f, 0.0f, HeadFocus));
        return true;
    }

private:
    static void OffsetYaw(FCompactPose& Pose, FName Name, float Degrees)
    {
        const FBoneContainer& Bones = Pose.GetBoneContainer();
        const auto MeshIndex = FMeshPoseBoneIndex(Bones.GetPoseBoneIndexForBoneName(Name));
        if (!MeshIndex.IsValid())
        {
            return;
        }

        const FCompactPoseBoneIndex Bone = Bones.MakeCompactPoseIndex(MeshIndex);
        if (!Bone.IsValid())
        {
            return;
        }

        FQuat ParentRotation = FQuat::Identity;
        for (auto Parent = Pose.GetParentBoneIndex(Bone); Parent.IsValid(); Parent = Pose.GetParentBoneIndex(Parent))
        {
            ParentRotation = Pose[Parent].GetRotation() * ParentRotation;
        }

        const FVector LocalUp = ParentRotation.UnrotateVector(FVector::UpVector);
        FTransform& Transform = Pose[Bone];
        Transform.SetRotation((FQuat(LocalUp, FMath::DegreesToRadians(Degrees)) *
            Transform.GetRotation()).GetNormalized());
    }

    float HeadFocus = 0.0f;
};
}

FAnimInstanceProxy* USeoyeonDialogueAnimInstance::CreateAnimInstanceProxy()
{
    return new FSeoyeonDialogueProxy(this);
}

void USeoyeonDialogueAnimInstance::DestroyAnimInstanceProxy(FAnimInstanceProxy* Proxy)
{
    delete Proxy;
}

namespace
{
// The body's pose supplies the neck and head transform. The captured facial curves
// go to the existing MetaHuman RigLogic post-process on the separate face mesh.
class FSeoyeonFaceProxy final : public FAnimInstanceProxy
{
public:
    explicit FSeoyeonFaceProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance)
    {
        BodyPose.bUseAttachedParent = true;
    }

    void Initialize(UAnimInstance* Instance) override
    {
        FAnimInstanceProxy::Initialize(Instance);
        BodyPose.Initialize_AnyThread(FAnimationInitializeContext(this));
    }

    void PreUpdate(UAnimInstance* Instance, float DeltaSeconds) override
    {
        FAnimInstanceProxy::PreUpdate(Instance, DeltaSeconds);
        BodyPose.PreUpdate(Instance);
        const auto* Face = CastChecked<USeoyeonFaceAnimInstance>(Instance);
        Listening = Face->ListeningTake.Get();
        Happy = Face->SmileTake.Get();
        Time += DeltaSeconds;
        if (const auto* Acting = Face->Performance.Get())
        {
            Warmth = 0.10f + 0.40f * Acting->Smile;
            Focus = Acting->EyeFocus;
        }
    }

    bool Evaluate(FPoseContext& Output) override
    {
        BodyPose.Evaluate_AnyThread(Output);
        if (Listening && Happy)
        {
            // Both takes loop continuously, including while the player considers a choice.
            auto Sample = [this](const UAnimSequence* Sequence, FBlendedCurve& Curve)
            {
                const double Duration = Sequence->GetPlayLength();
                if (Duration > 0.0)
                {
                    Sequence->EvaluateCurveData(Curve, FAnimExtractContext(FMath::Fmod(Time, Duration)));
                }
            };
            Sample(Listening, Output.Curve);
            const float ListenBlinkL = Output.Curve.Get(TEXT("CTRL_expressions_eyeBlinkL"));
            const float ListenBlinkR = Output.Curve.Get(TEXT("CTRL_expressions_eyeBlinkR"));
            FBlendedCurve SmileCurve;
            SmileCurve.InitFrom(Output.Curve);
            Sample(Happy, SmileCurve);
            Output.Curve.LerpTo(SmileCurve, Warmth);
            Output.Curve.Set(TEXT("CTRL_expressions_eyeBlinkL"), FMath::Max(ListenBlinkL, Output.Curve.Get(TEXT("CTRL_expressions_eyeBlinkL"))));
            Output.Curve.Set(TEXT("CTRL_expressions_eyeBlinkR"), FMath::Max(ListenBlinkR, Output.Curve.Get(TEXT("CTRL_expressions_eyeBlinkR"))));
        }
        const float Gaze = (1.0f - Focus) * 0.035f;
        Output.Curve.Set(TEXT("CTRL_expressions_eyeLookRightL"), Gaze);
        Output.Curve.Set(TEXT("CTRL_expressions_eyeLookRightR"), Gaze);
        // Keep the invitation warm between phrases without holding her eyes open during a blink.
        auto AtLeast = [&Output](FName Curve, float Value)
        {
            Output.Curve.Set(Curve, FMath::Max(Output.Curve.Get(Curve), Value));
        };
        AtLeast(TEXT("CTRL_expressions_mouthCornerPullL"), 0.025f + Warmth * 0.43f);
        AtLeast(TEXT("CTRL_expressions_mouthCornerPullR"), 0.020f + Warmth * 0.43f);
        constexpr float ListeningWeight = 0.10f;
        const float ReplyBlend = FMath::Clamp((Warmth - ListeningWeight) / .24f, 0.0f, 1.0f);
        const FName Jaw(TEXT("CTRL_expressions_jawOpen"));
        Output.Curve.Set(Jaw, Output.Curve.Get(Jaw) * FMath::Lerp(.45f, .95f, ReplyBlend));
        AtLeast(TEXT("CTRL_expressions_eyeCheekRaiseL"), Warmth * 0.32f);
        AtLeast(TEXT("CTRL_expressions_eyeCheekRaiseR"), Warmth * 0.34f);
        AtLeast(TEXT("CTRL_expressions_browRaiseOuterL"), 0.095f);
        AtLeast(TEXT("CTRL_expressions_browRaiseOuterR"), 0.085f);
        AtLeast(TEXT("CTRL_expressions_eyeWidenL"), 0.28f * (1.0f - Output.Curve.Get(TEXT("CTRL_expressions_eyeBlinkL"))));
        AtLeast(TEXT("CTRL_expressions_eyeWidenR"), 0.28f * (1.0f - Output.Curve.Get(TEXT("CTRL_expressions_eyeBlinkR"))));
        return true;
    }

private:
    FAnimNode_CopyPoseFromMesh BodyPose;
    const UAnimSequence* Listening = nullptr;
    const UAnimSequence* Happy = nullptr;
    double Time = 0;
    float Warmth = 0.10f;
    float Focus = 0.0f;
};
}

USeoyeonFaceAnimInstance::USeoyeonFaceAnimInstance()
{
    static ConstructorHelpers::FObjectFinder<UAnimSequence> Idle(TEXT("/MetaHumanCharacter/Optional/Animation/TemplateAnimations/Technical_Loops/Idle/mhc_mh001_fmn_f_idle"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> Happy(TEXT("/MetaHumanCharacter/Optional/Animation/TemplateAnimations/Expression_Loops/HappyA/mhc_mh002_fmn_f_facialloop_happy_f_s001"));
    ListeningTake = Idle.Object;
    SmileTake = Happy.Object;
}

FAnimInstanceProxy* USeoyeonFaceAnimInstance::CreateAnimInstanceProxy()
{
    return new FSeoyeonFaceProxy(this);
}

void USeoyeonFaceAnimInstance::DestroyAnimInstanceProxy(FAnimInstanceProxy* Proxy)
{
    delete Proxy;
}
