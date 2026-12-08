#include "ShinbiPortrait.h"
#include "RainHeroine.h"
#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimationPoseData.h"
#include "CineCameraComponent.h"
#include "Components/SkeletalMeshComponent.h"

#if WITH_EDITOR
#include "Animation/AnimBlueprint.h"
#include "AnimGraphNode_LinkedInputPose.h"
#include "AnimGraphNode_Root.h"
#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphSchema.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"

bool UShinbiPortrait::ConnectSourcePose(UAnimBlueprint* Blueprint)
{
    if (!Blueprint) return false;
    for (UEdGraph* Graph : Blueprint->FunctionGraphs)
    {
        if (!Graph || Graph->GetFName() != TEXT("AnimGraph")) continue;
        TArray<UAnimGraphNode_Root*> Roots;
        TArray<UAnimGraphNode_LinkedInputPose*> Inputs;
        Graph->GetNodesOfClass(Roots);
        Graph->GetNodesOfClass(Inputs);
        if (Roots.Num()!=1 || Inputs.Num()>1) return false;
        UAnimGraphNode_LinkedInputPose* Input = nullptr;
        if (Inputs.IsEmpty())
        {
            FGraphNodeCreator<UAnimGraphNode_LinkedInputPose> Creator(*Graph);
            Input = Creator.CreateNode();
            Input->NodePosX=Roots[0]->NodePosX-250;
            Input->NodePosY=Roots[0]->NodePosY;
            Creator.Finalize();
        }
        else Input=Inputs[0];
        UEdGraphPin* OutPin=nullptr;
        UEdGraphPin* InPin=nullptr;
        for (UEdGraphPin* Pin : Input->Pins) if (Pin->Direction==EGPD_Output) OutPin=Pin;
        for (UEdGraphPin* Pin : Roots[0]->Pins) if (Pin->Direction==EGPD_Input) InPin=Pin;
        if (!OutPin || !InPin) return false;
        if (!OutPin->LinkedTo.Contains(InPin) && !Graph->GetSchema()->TryCreateConnection(OutPin,InPin)) return false;
        FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
        FKismetEditorUtilities::CompileBlueprint(Blueprint);
        return Blueprint->Status!=BS_Error;
    }
    return false;
}
#endif

namespace
{
class FShinbiPortraitProxy final : public FAnimInstanceProxy
{
public:
    explicit FShinbiPortraitProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance) {}

    void PreUpdate(UAnimInstance* Instance,float DeltaSeconds) override
    {
        FAnimInstanceProxy::PreUpdate(Instance,DeltaSeconds);
        const auto* Actor=Cast<ARainHeroine>(Instance->GetOwningActor());
        if (!Actor) return;
        Blink=Actor->BlinkWeight;
        Smile=Actor->SmileWeight();
        for(int32 I=0;I<5;++I) Mouth[I]=Actor->VisemeWeights[I];
        HasLens=Actor->PortraitLens.IsValid();
        if (HasLens)
        {
            Lens=Instance->GetSkelMeshComponent()->GetComponentTransform().InverseTransformPosition(Actor->PortraitLens->GetComponentLocation());
            if (EyeAxis[0].IsNearlyZero())
                for(int32 I=0;I<2;++I) EyeAxis[I]=Actor->ReferenceGaze(Actor->EyeBone(I));
        }
        Idle=Actor->Idle;
        Time+=DeltaSeconds;
    }

    bool Evaluate(FPoseContext& Output) override
    {
        // The linked input is populated by USkeletalMeshComponent with the current frame
        // from Shinbi_AnimBlueprint. Keep the lower body and secondary motion.
        EvaluateAnimationNode_WithRoot(Output,GetRootNode());
        const FBoneContainer& Bones=Output.Pose.GetBoneContainer();
        auto index=[&Bones](FName Name) {
            const FMeshPoseBoneIndex Mesh(Bones.GetPoseBoneIndexForBoneName(Name));
            return Mesh.IsValid()?Bones.MakeCompactPoseIndex(Mesh):FCompactPoseBoneIndex(INDEX_NONE);
        };
        if (Idle && Idle->GetPlayLength()>0)
        {
            FPoseContext Standing(Output);
            FAnimationPoseData Data(Standing);
            Idle->GetAnimationPose(Data,FAnimExtractContext(FMath::Fmod(Time,Idle->GetPlayLength())));
            // At the counter she stands at ease instead of holding the sword-ready silhouette.
            const auto Spine=index(TEXT("spine_01"));
            const auto Pelvis=index(TEXT("pelvis"));
            if (Spine.IsValid())
                for (auto Bone : Output.Pose.ForEachBoneIndex())
                    if (Bone==Pelvis || Bone==Spine || Bones.BoneIsChildOf(Bone,Spine))
                        Output.Pose[Bone].BlendWith(Standing.Pose[Bone],.94f);
        }
        const auto L=index(TEXT("L_eye")), R=index(TEXT("R_eye")), Jaw=index(TEXT("C_jaw"));
        if (!L.IsValid() || !R.IsValid() || !Jaw.IsValid()) return true;
        FCSPose<FCompactPose> Body;
        Body.InitPose(Output.Pose);
        // Rebuild child transforms after each joint turn. Both hands should rest
        // below the counter-top portrait crop once the swords are put away.
        auto turnJoint=[&](FCompactPoseBoneIndex Bone,const FQuat& Swing,float Weight)
        {
            auto Joint=Body.GetComponentSpaceTransform(Bone);
            Joint.SetRotation((FQuat::Slerp(FQuat::Identity,Swing,Weight)*Joint.GetRotation()).GetNormalized());
            Output.Pose[Bone]=Joint.GetRelativeTransform(Body.GetComponentSpaceTransform(Output.Pose.GetParentBoneIndex(Bone)));
            Body.InitPose(Output.Pose);
        };
        const FVector Across=(Body.GetComponentSpaceTransform(R).GetLocation()-Body.GetComponentSpaceTransform(L).GetLocation()).GetSafeNormal2D();
        const FVector Ahead=Body.GetComponentSpaceTransform(L).TransformVectorNoScale(EyeAxis[0]).GetSafeNormal2D();
        for (int32 Side=0;Side<2;++Side)
        {
            const auto Upper=index(Side?TEXT("upperarm_r"):TEXT("upperarm_l"));
            const auto Lower=index(Side?TEXT("lowerarm_r"):TEXT("lowerarm_l"));
            const auto Hand=index(Side?TEXT("hand_r"):TEXT("hand_l"));
            if (!Upper.IsValid() || !Lower.IsValid() || !Hand.IsValid()) continue;
            const FVector Out=Side?Across:-Across;
            auto relax=[&](FCompactPoseBoneIndex Parent,FCompactPoseBoneIndex Child,const FVector& Rest,float Weight)
            {
                const FVector Direction=(Body.GetComponentSpaceTransform(Child).GetLocation()-Body.GetComponentSpaceTransform(Parent).GetLocation()).GetSafeNormal();
                turnJoint(Parent,FQuat::FindBetweenNormals(Direction,Rest.GetSafeNormal()),Weight);
            };
            relax(Upper,Lower,FVector::DownVector+Out*.18-Ahead*.12,.82f);
            relax(Lower,Hand,FVector::DownVector+Ahead*.40-Out*.10,.78f);
        }
        const auto Neck=index(TEXT("neck_01"));
        if (HasLens && Neck.IsValid())
        {
            const auto Eye=Body.GetComponentSpaceTransform(L);
            const FVector Direction=Eye.TransformVectorNoScale(EyeAxis[0]).GetSafeNormal();
            const FVector Target=(Lens-Eye.GetLocation()).GetSafeNormal();
            turnJoint(Neck,FQuat::FindBetweenNormals(Direction,Target),.42f);
        }
        const FVector Right=(Body.GetComponentSpaceTransform(R).GetLocation()-Body.GetComponentSpaceTransform(L).GetLocation()).GetSafeNormal();
        const FVector Front=Body.GetComponentSpaceTransform(L).TransformVectorNoScale(EyeAxis[0]).GetSafeNormal();
        const FVector Up=FVector::CrossProduct(Front,Right).GetSafeNormal();
        auto shift=[&](FName Name,FVector Offset){
            const auto B=index(Name);
            if (!B.IsValid()) return;
            auto T=Body.GetComponentSpaceTransform(B);
            T.AddToTranslation(Offset);
            Body.SetComponentSpaceTransform(B,T);
        };
        auto JawPose=Body.GetComponentSpaceTransform(Jaw);
        const float Open=Mouth[0]+.43f*Mouth[1]+.36f*Mouth[2]+.64f*Mouth[3]+.78f*Mouth[4];
        JawPose.SetRotation((FQuat(Right,FMath::DegreesToRadians(FMath::Min(Open,1.f)*15.f))*JawPose.GetRotation()).GetNormalized());
        Body.SetComponentSpaceTransform(Jaw,JawPose);
        const float Round=Mouth[2]+Mouth[4], Spread=Mouth[1]+.55f*Mouth[3];
        for (int32 I=0;I<2;++I)
        {
            const auto Eye=I?R:L;
            auto E=Body.GetComponentSpaceTransform(Eye);
            const auto Top=index(I?TEXT("R_eye_lid_upper_mid"):TEXT("L_eye_lid_upper_mid"));
            const auto Bottom=index(I?TEXT("R_eye_lid_lower_mid"):TEXT("L_eye_lid_lower_mid"));
            if (!Top.IsValid() || !Bottom.IsValid()) continue;
            auto T=Body.GetComponentSpaceTransform(Top), B=Body.GetComponentSpaceTransform(Bottom);
            if (HasLens)
            {
                const FVector From=E.TransformVectorNoScale(EyeAxis[I]).GetSafeNormal();
                const FVector To=(Lens-E.GetLocation()).GetSafeNormal();
                const FQuat Aim=FQuat::FindBetweenNormals(From,To);
                const double Max=FMath::DegreesToRadians(32.);
                const double Angle=Aim.GetAngle();
                const FQuat Limited=Angle>Max?FQuat::Slerp(FQuat::Identity,Aim,Max/Angle):Aim;
                E.SetRotation((Limited*E.GetRotation()).GetNormalized());
                Body.SetComponentSpaceTransform(Eye,E);
            }
            // Keep eyelids independent from pupil aim, rotating over the eyeball surface.
            const FVector Gap=T.GetLocation()-B.GetLocation();
            const FVector Middle=B.GetLocation()+Gap*.19;
            auto lid=[&](FTransform& Lid,FCompactPoseBoneIndex Bone){
                const FVector Radial=Lid.GetLocation()-E.GetLocation();
                const FQuat Close=FQuat::FindBetweenNormals(Radial.GetSafeNormal(),(Middle-E.GetLocation()).GetSafeNormal());
                const FQuat Q=FQuat::Slerp(FQuat::Identity,Close,Blink);
                Lid.SetLocation(FMath::Lerp(E.GetLocation()+Q.RotateVector(Radial),Middle,Blink*Blink));
                Lid.SetRotation((Q*Lid.GetRotation()).GetNormalized());
                Body.SetComponentSpaceTransform(Bone,Lid);
            };
            lid(T,Top); lid(B,Bottom);
            const FVector Out=I?Right:-Right;
            shift(I?TEXT("R_lip_corner"):TEXT("L_lip_corner"),
                Out*(Smile*.18f+Spread*.19f-Round*.20f)+Up*(Smile*.20f-Open*.055f)+Front*Round*.10f);
        }
        shift(TEXT("C_lip_upper_mid"),Front*(Round*.18f)+Up*(Open*.08f));
        shift(TEXT("C_lip_lower_mid"),Front*(Round*.18f)-Up*(Open*.10f));
        FCSPose<FCompactPose>::ConvertComponentPosesToLocalPosesSafe(Body,Output.Pose);
        return true;
    }
private:
    bool HasLens=false;
    float Blink=0,Smile=0,Mouth[5]{};
    double Time=0;
    const UAnimSequence* Idle=nullptr;
    FVector EyeAxis[2]{FVector::ZeroVector,FVector::ZeroVector}, Lens=FVector::ZeroVector;
};
}
FAnimInstanceProxy* UShinbiPortrait::CreateAnimInstanceProxy() { return new FShinbiPortraitProxy(this); }
void UShinbiPortrait::DestroyAnimInstanceProxy(FAnimInstanceProxy* Proxy) { delete Proxy; }
