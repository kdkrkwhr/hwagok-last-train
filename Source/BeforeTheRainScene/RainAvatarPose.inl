
#include "Components/PoseableMeshComponent.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "Misc/PackageName.h"

namespace
{
TArray<FTransform> AvatarReference(const FReferenceSkeleton& Skeleton)
{
    TArray<FTransform> Result=Skeleton.GetRefBonePose();
    for (int32 I=1; I<Result.Num(); ++I) Result[I]=Result[I]*Result[Skeleton.GetParentIndex(I)];
    return Result;
}
}

bool ARainActionCharacter::PrepareMaleLook()
{
    if (MaleLook) return true;
    auto* Base=GetMesh()->GetSkeletalMeshAsset();
    constexpr const TCHAR* StylePath=TEXT("/Game/Characters/SketchCast/KimStyle/SK_KimLastTrain.SK_KimLastTrain");
    // The source-only repository may not have the separately imported derivative.
    auto* Body=FindObject<USkeletalMesh>(nullptr,StylePath);
    if (!Body && FPackageName::DoesPackageExist(TEXT("/Game/Characters/SketchCast/KimStyle/SK_KimLastTrain")))
        Body=LoadObject<USkeletalMesh>(nullptr,StylePath);
    if (!Body && FPackageName::DoesPackageExist(TEXT("/Game/Characters/SketchCast/KimStyle/SK_KimNightFit")))
        Body=LoadObject<USkeletalMesh>(nullptr,
            TEXT("/Game/Characters/SketchCast/KimStyle/SK_KimNightFit.SK_KimNightFit"));
    if (!Body) Body=LoadObject<USkeletalMesh>(nullptr,
        TEXT("/Game/Characters/SketchCast/M01/Source_f215d38dbd1e/M01/SkeletalMeshes/M01.M01"));
    if (!Base || !Body) return false;
    const auto& Target=Body->GetRefSkeleton();
    const auto& Source=Base->GetRefSkeleton();
    SourceRest=AvatarReference(Source);
    MaleRest=AvatarReference(Target);
    MaleSourceBone.Init(INDEX_NONE,Target.GetNum());
    const FString Prefix=TEXT("mixamorig_");
    const auto Map=[&](const FString& From, const FString& To)
    {
        const int32 SourceIndex=Source.FindBoneIndex(FName(*From));
        if (SourceIndex==INDEX_NONE) return false;
        const FString Stem=Prefix+To+TEXT("_");
        for (int32 I=0; I<Target.GetNum(); ++I)
        {
            if (!Target.GetBoneName(I).ToString().StartsWith(Stem)) continue;
            MaleSourceBone[I]=SourceIndex;
            return true;
        }
        return false;
    };
    if (!Map(TEXT("pelvis"),TEXT("Hips")) || !Map(TEXT("head"),TEXT("Head"))) return false;
    Map(TEXT("spine_01"),TEXT("Spine")); Map(TEXT("spine_03"),TEXT("Spine1"));
    Map(TEXT("spine_05"),TEXT("Spine2")); Map(TEXT("neck_02"),TEXT("Neck"));
    for (bool bLeft : {true,false})
    {
        const FString Suffix=bLeft ? TEXT("_l") : TEXT("_r");
        const FString Side=bLeft ? TEXT("Left") : TEXT("Right");
        const auto Limb=[&](const TCHAR* Bone,const TCHAR* Alias){ return Map(FString(Bone)+Suffix,Side+Alias); };
        if (!Limb(TEXT("thigh"),TEXT("UpLeg")) || !Limb(TEXT("calf"),TEXT("Leg")) ||
            !Limb(TEXT("foot"),TEXT("Foot")) || !Limb(TEXT("upperarm"),TEXT("Arm")) ||
            !Limb(TEXT("lowerarm"),TEXT("ForeArm")) || !Limb(TEXT("hand"),TEXT("Hand"))) return false;
        Limb(TEXT("clavicle"),TEXT("Shoulder")); Limb(TEXT("ball"),TEXT("ToeBase"));
        for (const TCHAR* Finger : {TEXT("thumb"),TEXT("index"),TEXT("middle"),TEXT("ring"),TEXT("pinky")})
        for (int32 Digit=1; Digit<=3; ++Digit)
        {
            FString Capital(Finger); Capital[0]=FChar::ToUpper(Capital[0]);
            Map(FString::Printf(TEXT("%s_%02d%s"),Finger,Digit,*Suffix),Side+TEXT("Hand")+Capital+FString::FromInt(Digit));
        }
    }

    // The model already ships with a relaxed animation on its own skeleton.
    // Only upper-arm chains borrow this pose; the game still owns locomotion and combat.
    auto* Idle=LoadObject<UAnimSequence>(nullptr,
        TEXT("/Game/Characters/SketchCast/M01/Source_f215d38dbd1e/M01/SkeletalMeshes/M01_Anim.M01_Anim"));
    MaleRestArms.Reset();
    MaleIdleMask.Reset();
    if (Idle && Idle->GetSkeleton() != nullptr && Idle->GetPlayLength()>.01f)
    {
        const auto& IdleRig=Idle->GetSkeleton()->GetReferenceSkeleton();
        const FAnimExtractContext Sample(double(Idle->GetPlayLength())*.32);
        MaleRestArms.Init(FQuat::Identity,Target.GetNum());
        MaleIdleMask.Init(false,Target.GetNum());
        for (int32 I=0; I<Target.GetNum(); ++I)
        {
            const FString Name=Target.GetBoneName(I).ToString();
            for (const TCHAR* Side : {TEXT("Left"),TEXT("Right")})
            {
                const FString Limb=Prefix+Side;
                if (!Name.StartsWith(Limb+TEXT("Shoulder_")) && !Name.StartsWith(Limb+TEXT("Arm_")) &&
                    !Name.StartsWith(Limb+TEXT("ForeArm_")) && !Name.StartsWith(Limb+TEXT("Hand"))) continue;
                const int32 Bone=IdleRig.FindBoneIndex(Target.GetBoneName(I));
                if (Bone==INDEX_NONE) continue;
                FTransform Native=Target.GetRefBonePose()[I];
                Idle->GetBoneTransform(Native,FSkeletonPoseBoneIndex(Bone),Sample,false);
                MaleIdleMask[I]=true;
                MaleRestArms[I]=Native.GetRotation().GetNormalized();
                break;
            }
        }
    }

    const FBoxSphereBounds Bounds=Body->GetBounds();
    const float Scale=174.f/FMath::Max(1.f,2.f*Bounds.BoxExtent.Z);
    MaleLook=NewObject<UPoseableMeshComponent>(this,TEXT("KimMaleAvatar"));
    AddInstanceComponent(MaleLook);
    MaleLook->SetupAttachment(GetCapsuleComponent());
    MaleLook->SetSkinnedAssetAndUpdate(Body,true);
    MaleLook->SetRelativeLocationAndRotation(
        FVector(0.f,0.f,-GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight()-(Bounds.Origin.Z-Bounds.BoxExtent.Z)*Scale),
        FRotator(0.f,-90.f,0.f));
    MaleLook->SetRelativeScale3D(FVector(Scale*.975f,Scale*.965f,Scale));
    MaleLook->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    MaleLook->SetVisibility(false);
    MaleLook->SetForcedLOD(1);
    MaleLook->RegisterComponent();
    return true;
}

bool ARainActionCharacter::SelectMaleLook(bool bMale)
{
    if (bMale && !PrepareMaleLook()) return false;
    if (bMale==bMaleAvatar) return true;
    bMaleAvatar=bMale;
    if (bMale)
    {
        SavedLookTick=GetMesh()->VisibilityBasedAnimTickOption;
        GetMesh()->VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
        PoseDelegate=GetMesh()->RegisterOnBoneTransformsFinalizedDelegate(
            FOnBoneTransformsFinalizedMultiCast::FDelegate::CreateUObject(this,&ARainActionCharacter::RefreshMalePose));
        RefreshMalePose();
    }
    else
    {
        GetMesh()->UnregisterOnBoneTransformsFinalizedDelegate(PoseDelegate);
        PoseDelegate.Reset();
        GetMesh()->VisibilityBasedAnimTickOption=SavedLookTick;
    }
    GetMesh()->SetVisibility(!bMale);
    for (const auto& Part : OutfitMeshes) Part->SetVisibility(!bMale && Part->GetSkeletalMeshAsset()!=nullptr);
    MaleLook->SetVisibility(bMale);
    return true;
}

void ARainActionCharacter::RefreshMalePose()
{
    if (!bMaleAvatar || !MaleLook || !MaleLook->GetSkinnedAsset()) return;
    const auto& Source=GetMesh()->GetComponentSpaceTransforms();
    auto& Local=MaleLook->BoneSpaceTransforms;
    const auto& Target=MaleLook->GetSkinnedAsset()->GetRefSkeleton();
    if (Local.Num()!=MaleRest.Num() || Source.Num()!=SourceRest.Num()) return;
    const auto& TargetRef=Target.GetRefBonePose();
    const auto* Movement=GetCharacterMovement();
    const double Now=GetWorld()->GetTimeSeconds();
    const bool bAction=MoveDuration>0.f || Now-DodgeStarted<DodgeSeconds ||
        (Movement && Movement->IsFalling());
    const float Desired=bAction ? 0.f : 1.f-FMath::SmoothStep(6.f,100.f,float(GetVelocity().Size2D()));
    MaleIdleBlend=bAction ? 0.f : FMath::FInterpTo(MaleIdleBlend,Desired,
        FMath::Min(GetWorld()->GetDeltaSeconds(),.05f),12.f);
    const FQuat SourceToMale=MaleLook->GetRelativeRotation().Quaternion().Inverse()*GetMesh()->GetRelativeRotation().Quaternion();
    TArray<FTransform,TInlineAllocator<80>> Component;
    Component.SetNumUninitialized(Local.Num());
    for (int32 I=0; I<Local.Num(); ++I)
    {
        const int32 Parent=Target.GetParentIndex(I), Driver=MaleSourceBone[I];
        Local[I]=TargetRef[I];
        if (Source.IsValidIndex(Driver))
        {
            const FQuat Delta=Source[Driver].GetRotation()*SourceRest[Driver].GetRotation().Inverse();
            const FQuat Aim=SourceToMale*Delta*SourceToMale.Inverse()*MaleRest[I].GetRotation();
            Local[I].SetRotation((Parent==INDEX_NONE ? Aim : Component[Parent].GetRotation().Inverse()*Aim).GetNormalized());
            if (MaleIdleMask.IsValidIndex(I) && MaleIdleMask[I] && MaleIdleBlend>KINDA_SMALL_NUMBER)
                Local[I].SetRotation(FQuat::Slerp(Local[I].GetRotation(),MaleRestArms[I],MaleIdleBlend).GetNormalized());
            // Keep the target rig bone lengths and root height; capsule movement owns translation.
        }
        Component[I]=Parent==INDEX_NONE ? Local[I] : Local[I]*Component[Parent];
    }
    MaleLook->MarkRefreshTransformDirty();
}
