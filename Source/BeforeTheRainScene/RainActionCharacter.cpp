#include "RainActionCharacter.h"
#include "CasualHeroine.h"
#include "RainParty.h"
#include "RainCombatRibbon.h"
#include "Animation/AnimInstanceProxy.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/RootMotionSource.h"
#include "RainRpgCameraArm.h"
#include "Kismet/GameplayStatics.h"
#include "Particles/ParticleSystem.h"

ARainActionCharacter::ARainActionCharacter()
{
    PrimaryActorTick.bCanEverTick = true;
    AutoPossessAI = EAutoPossessAI::Disabled;
    bUseControllerRotationYaw = false;
    bUseControllerRotationPitch = false;
    bUseControllerRotationRoll = false;
    GetCapsuleComponent()->InitCapsuleSize(33.f, 89.f);
    GetMesh()->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -89.f), FRotator(0.f, -90.f, 0.f));
    GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);

    auto* Movement = GetCharacterMovement();
    Movement->bOrientRotationToMovement = true;
    Movement->RotationRate = FRotator(0.f, 790.f, 0.f);
    Movement->JumpZVelocity = 500.f;
    Movement->AirControl = .35f;
    Movement->BrakingDecelerationWalking = 2450.f;
    Movement->MaxAcceleration = 2800.f;
    Movement->GroundFriction = 9.f;

    CameraBoom = CreateDefaultSubobject<URainRpgCameraArm>(TEXT("SpringArm"));
    CameraBoom->SetupAttachment(RootComponent);
    CameraBoom->SetRelativeLocation(FVector(0.f, 0.f, 48.f));
    CameraBoom->TargetArmLength = 375.f;
    CameraBoom->SocketOffset = FVector(0.f, 32.f, 7.f);
    CameraBoom->ProbeSize = 14.f;
    CameraBoom->bUsePawnControlRotation = true;
    CameraBoom->bEnableCameraLag = true;
    CameraBoom->CameraLagSpeed = 13.f;
    CameraBoom->CameraLagMaxDistance = 48.f;
    CameraBoom->bUseCameraLagSubstepping = true;
    FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
    FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
    FollowCamera->bUsePawnControlRotation = false;
    FollowCamera->FieldOfView = 74.f;
    auto& Grade = FollowCamera->PostProcessSettings;
    Grade.bOverride_AutoExposureBias = true;
    Grade.AutoExposureBias = -1.f;
    Grade.bOverride_FilmToe = true;
    Grade.FilmToe = .43f;
    Grade.bOverride_LocalExposureShadowContrastScale = true;
    Grade.LocalExposureShadowContrastScale = .86f;

    TagEffectAnchor = CreateDefaultSubobject<USceneComponent>(TEXT("TagEffectAnchor"));
    TagEffectAnchor->SetupAttachment(RootComponent);
    StrikeRibbon = CreateDefaultSubobject<URainCombatRibbon>(TEXT("StrikeRibbon"));
    StrikeRibbon->SetupAttachment(RootComponent);
    ProjectileRibbon = CreateDefaultSubobject<URainCombatRibbon>(TEXT("ProjectileRibbon"));
    ProjectileRibbon->SetupAttachment(RootComponent);
}

void ARainActionCharacter::SetWorkshopCamera(bool bInWorkshop)
{
    if (bInWorkshop == OutdoorArmLength.IsSet()) return;
    if (bInWorkshop)
    {
        OutdoorArmLength=CameraBoom->TargetArmLength;
        OutdoorShoulderOffset=CameraBoom->SocketOffset.Y;
        CameraBoom->TargetArmLength=180.f;
        CameraBoom->SocketOffset.Y=24.f;
    }
    else
    {
        CameraBoom->TargetArmLength=OutdoorArmLength.GetValue();
        CameraBoom->SocketOffset.Y=OutdoorShoulderOffset;
        OutdoorArmLength.Reset();
    }
}

bool ARainActionCharacter::ConfigurePartyMember(UPartyManagerComponent* InParty, int32 InSlot, const FCharacterStatRow& Stats)
{
    UClass* LookClass = Stats.PortraitClass.LoadSynchronous();
    const auto* Look = LookClass ? LookClass->GetDefaultObject<ACasualHeroine>() : nullptr;
    if (!InParty || !InParty->GetStats(InSlot) || !Look || !Look->CharacterMesh || !ActionAnimation)
    {
        UE_LOG(LogTemp, Error, TEXT("Could not configure action member %s: party=%s appearance=%s animation=%s"),
            *Stats.CharacterId.ToString(), *GetNameSafe(InParty), *GetNameSafe(LookClass), *GetNameSafe(ActionAnimation.Get()));
        return false;
    }

    if (Party) Party->OnVitalsChanged.RemoveDynamic(this, &ARainActionCharacter::VitalsChanged);
    Party = InParty;
    PartySlot = InSlot;
    Party->OnVitalsChanged.AddUniqueDynamic(this, &ARainActionCharacter::VitalsChanged);
    StrikeRibbon->InitializeMaterial(CombatLight);
    ProjectileRibbon->InitializeMaterial(CombatLight);
    GetCharacterMovement()->MaxWalkSpeed = Stats.MoveSpeed;
    GetMesh()->SetSkeletalMeshAsset(Look->CharacterMesh);
    GetMesh()->SetAnimInstanceClass(ActionAnimation);
    if (StrikeLayer) GetMesh()->SetOverridePostProcessAnimBP(StrikeLayer, true);
    GetMesh()->EmptyOverrideMaterials();
    if (Look->IrisMaterial && GetMesh()->GetMaterialIndex(IrisMaterialSlot) != INDEX_NONE)
    {
        GetMesh()->SetMaterialByName(IrisMaterialSlot, Look->IrisMaterial);
    }
    GetMesh()->ClearMorphTargets();
    for (const auto& Accent : Look->FaceAccents)
    {
        GetMesh()->SetMorphTarget(Accent.Key, Accent.Value);
    }
    AssembleOutfit(*Look);
    UE_LOG(LogTemp, Display, TEXT("RAIN_ACTION_MEMBER slot=%d id=%s mesh=%s parts=%d animation=%s speed=%.0f"),
        InSlot+1, *Stats.CharacterId.ToString(), *GetNameSafe(Look->CharacterMesh.Get()), Look->Outfit.Num(),
        *GetNameSafe(ActionAnimation.Get()), Stats.MoveSpeed);
    return true;
}

void ARainActionCharacter::AssembleOutfit(const ACasualHeroine& Appearance)
{
    while (OutfitMeshes.Num() < Appearance.Outfit.Num())
    {
        auto* Part = NewObject<USkeletalMeshComponent>(this);
        AddInstanceComponent(Part);
        Part->SetupAttachment(GetMesh());
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetGenerateOverlapEvents(false);
        Part->RegisterComponent();
        OutfitMeshes.Add(Part);
    }

    for (int32 Index = 0; Index < OutfitMeshes.Num(); ++Index)
    {
        auto* Component = OutfitMeshes[Index].Get();
        const FRainClothingPart* Part = Appearance.Outfit.IsValidIndex(Index) ? &Appearance.Outfit[Index] : nullptr;
        USkeletalMesh* Garment = Part ? Part->Mesh.Get() : nullptr;
        Component->SetSkeletalMeshAsset(Garment);
        Component->EmptyOverrideMaterials();
        Component->SetVisibility(Garment != nullptr);
        if (!Garment) continue;

        Component->SetLeaderPoseComponent(GetMesh(), true);
        if (Part->FirstMaterial) Component->SetMaterial(0, Part->FirstMaterial);
        if (Part->SecondMaterial && Component->GetNumMaterials() > 1) Component->SetMaterial(1, Part->SecondMaterial);
        Component->ForceClothNextUpdateTeleportAndReset();
    }
}

bool ARainActionCharacter::TryDodge()
{
    if (!Party || !Controller || !GetCharacterMovement()->IsMovingOnGround() || Party->GetHP(PartySlot) <= 0.f)
        return false;
    const double Now = GetWorld()->GetTimeSeconds();
    if (Now - DodgeStarted < FMath::Max(DodgeSeconds, DodgeCooldown))
        return false;
    if (DodgeStaminaCost > 0.f && !Party->TrySpendStamina(PartySlot, DodgeStaminaCost))
        return false;
    FinishMove();

    FVector Direction = GetPendingMovementInputVector().GetSafeNormal2D();
    if (Direction.IsNearlyZero()) Direction = GetLastMovementInputVector().GetSafeNormal2D();
    if (Direction.IsNearlyZero()) Direction = GetActorForwardVector().GetSafeNormal2D();
    auto Motion = MakeShared<FRootMotionSource_ConstantForce>();
    Motion->InstanceName = TEXT("PartyDodge");
    Motion->Priority = 100;
    Motion->AccumulateMode = ERootMotionAccumulateMode::Override;
    Motion->Duration = DodgeSeconds;
    Motion->Force = Direction * DodgeSpeed;
    Motion->FinishVelocityParams.Mode = ERootMotionFinishVelocityMode::ClampVelocity;
    Motion->FinishVelocityParams.ClampVelocity = GetCharacterMovement()->MaxWalkSpeed;
    GetCharacterMovement()->ApplyRootMotionSource(Motion);
    DodgeStarted = Now;
    return true;
}

bool ARainActionCharacter::IsInvulnerable() const
{
    return GetWorld() && GetWorld()->GetTimeSeconds() - DodgeStarted < FMath::Min(InvulnerabilitySeconds, DodgeSeconds);
}

void ARainActionCharacter::UnPossessed()
{
    CancelCombat();
    auto* Movement = GetCharacterMovement();
    const FName DodgeSource(TEXT("PartyDodge"));
    if (auto Motion = Movement->GetRootMotionSource(DodgeSource))
    {
        // A parked pawn next ticks with the velocity inherited from another member.
        Motion->FinishVelocityParams.Mode = ERootMotionFinishVelocityMode::MaintainLastRootMotionVelocity;
        Movement->RemoveRootMotionSource(DodgeSource);
    }
    Movement->ClearAccumulatedForces();
    Super::UnPossessed();
}

float ARainActionCharacter::TakeDamage(float DamageAmount, const FDamageEvent& Event, AController* InstigatorController, AActor* DamageCauser)
{
    if (!Party || !Controller || DamageAmount <= 0.f || IsInvulnerable() || !CanBeDamaged())
        return 0.f;
    const float Available = FMath::Min(Party->GetHP(PartySlot), DamageAmount);
    if (Available <= 0.f) return 0.f;
    const float Effective = Super::TakeDamage(Available, Event, InstigatorController, DamageCauser);
    return Party->ApplyDamage(PartySlot, Effective);
}

void ARainActionCharacter::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    AdvanceCombat(DeltaSeconds);
    if (Party && Controller && GetWorld()->GetTimeSeconds()-DodgeStarted > StaminaRegenDelay)
    {
        Party->RestoreStamina(PartySlot, StaminaRegenPerSecond*DeltaSeconds);
    }
}

void ARainActionCharacter::PlayTagEffect()
{
    if (TagEffect)
        UGameplayStatics::SpawnEmitterAtLocation(GetWorld(), TagEffect, TagEffectAnchor->GetComponentTransform());
    OnTaggedIn(TagEffectAnchor);
}

void ARainActionCharacter::PlayStrikeCue()
{
    RequestAttack();
}

namespace
{
class FRainStrikeProxy final : public FAnimInstanceProxy
{
public:
    explicit FRainStrikeProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance) {}
    void PreUpdate(UAnimInstance* Instance, float DeltaSeconds) override
    {
        FAnimInstanceProxy::PreUpdate(Instance, DeltaSeconds);
        const auto* Fighter = Cast<ARainActionCharacter>(Instance->GetOwningActor());
        Phase = Fighter ? Fighter->GetStrikePhase() : 1.f;
        if (Fighter)
        {
            Style = Fighter->GetCombatPose();
            ActiveStart = Fighter->GetCombatActiveStart();
            ActiveEnd = Fighter->GetCombatActiveEnd();
        }
    }
    bool Evaluate(FPoseContext& Output) override
    {
        EvaluateAnimationNode_WithRoot(Output, GetRootNode());
        if (Phase >= 1.f) return true;
        auto& Pose = Output.Pose;
        const auto& Bones = Pose.GetBoneContainer();
        const auto bone = [&Bones](FName Name)
        {
            return Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Bones.GetPoseBoneIndexForBoneName(Name)));
        };
        const auto Chest = bone(TEXT("spine_03"));
        const auto Upper = bone(TEXT("upperarm_r")), Lower = bone(TEXT("lowerarm_r")), Hand = bone(TEXT("hand_r"));
        const auto LeftUpper = bone(TEXT("upperarm_l")), LeftLower = bone(TEXT("lowerarm_l")), LeftHand = bone(TEXT("hand_l"));
        if (!Chest.IsValid() || !Upper.IsValid() || !Lower.IsValid() || !Hand.IsValid() ||
            !LeftUpper.IsValid() || !LeftLower.IsValid() || !LeftHand.IsValid()) return true;
        FCSPose<FCompactPose> Space;
        Space.InitPose(Pose);
        const auto swing = [&](FCompactPoseBoneIndex Joint, const FQuat& Delta, float Alpha)
        {
            auto Current = Space.GetComponentSpaceTransform(Joint);
            Current.SetRotation((FQuat::Slerp(FQuat::Identity, Delta, Alpha)*Current.GetRotation()).GetNormalized());
            Pose[Joint] = Current.GetRelativeTransform(Space.GetComponentSpaceTransform(Pose.GetParentBoneIndex(Joint)));
            Space.InitPose(Pose);
        };
        const auto aim = [&](FCompactPoseBoneIndex Parent, FCompactPoseBoneIndex Child, FVector Goal, float Alpha)
        {
            const FVector Original = Space.GetComponentSpaceTransform(Child).GetTranslation() - Space.GetComponentSpaceTransform(Parent).GetTranslation();
            swing(Parent, FQuat::FindBetweenNormals(Original.GetSafeNormal(),Goal.GetSafeNormal()),Alpha);
        };
        const float Wind = FMath::SmoothStep(0.f, ActiveStart, Phase)*(1.f-FMath::SmoothStep(ActiveStart,ActiveEnd,Phase));
        const float Reach = FMath::SmoothStep(ActiveStart,ActiveEnd,Phase)*(1.f-FMath::SmoothStep(ActiveEnd,1.f,Phase));
        // Mesh local +Y is forward and -X is the character's right.
        const bool Reversed = Style == ERainCombatPose::Backhand;
        const bool Raised = Style == ERainCombatPose::Overhead || Style == ERainCombatPose::GroundImpact;
        const bool Thrust = Style == ERainCombatPose::DashStrike || Style == ERainCombatPose::Projectile;
        const double Turn = Style == ERainCombatPose::ArcSlash ? 56. : 34.;
        const double Yaw = Raised ? 8.*Wind-11.*Reach : (Reversed ? -1. : 1.)*(Turn*Wind - Turn*Reach);
        const double Pitch = Raised ? 18.*Wind-32.*Reach : (Thrust ? 8.*Wind-20.*Reach : -9.*Reach);
        swing(Chest, FQuat(FVector::UpVector, FMath::DegreesToRadians(Yaw)) *
            FQuat(FVector::XAxisVector, FMath::DegreesToRadians(Pitch)), 1.f);
        if (Raised)
        {
            for (int32 Arm=0; Arm<2; ++Arm)
            {
                const float Side = Arm==0 ? -1.f : 1.f;
                const auto A=Arm==0 ? Upper : LeftUpper, B=Arm==0 ? Lower : LeftLower, C=Arm==0 ? Hand : LeftHand;
                const bool Spread = Style == ERainCombatPose::GroundImpact;
                aim(A,B,FVector(.32f*Side, -.18f, 1.f), Wind);
                aim(B,C,FVector(-.20f*Side, -.65f, .42f), Wind);
                aim(A,B,FVector((Spread ? .85f : .22f)*Side, .55f, -.78f), Reach);
                aim(B,C,FVector((Spread ? .55f : -.12f)*Side, .8f, -.72f), Reach);
            }
        }
        else if (Thrust)
        {
            aim(Upper,Lower,FVector(-.6f,-.70f,-.3f),Wind);
            aim(Lower,Hand,FVector(.45f,.85f,.24f),Wind);
            aim(Upper,Lower,FVector(-.18f,.98f,.04f),Reach);
            aim(Lower,Hand,FVector(.05f,1.f,.03f),Reach);
            const bool Cast = Style == ERainCombatPose::Projectile;
            aim(LeftUpper,LeftLower,Cast ? FVector(.40f,.7f,.38f) : FVector(.7f,-.55f,.09f),Reach);
            aim(LeftLower,LeftHand,Cast ? FVector(-.45f,.75f,.2f) : FVector(.5f,-.75f,.28f),Reach);
        }
        else
        {
            const float Side = Reversed ? 1.f : -1.f;
            const auto A = Reversed ? LeftUpper : Upper, B = Reversed ? LeftLower : Lower, C = Reversed ? LeftHand : Hand;
            aim(A,B,FVector(Side,-.28f,.18f),Wind);
            aim(B,C,FVector(Side,.48f,.25f),Wind);
            aim(A,B,FVector(-.54f*Side,.85f,Reversed ? .26f : -.06f),Reach);
            aim(B,C,FVector(-.85f*Side,.48f,Reversed ? .24f : -.15f),Reach);
            const auto GuardA=Reversed ? Upper : LeftUpper, GuardB=Reversed ? Lower : LeftLower, GuardC=Reversed ? Hand : LeftHand;
            aim(GuardA,GuardB,FVector(-Side*.45f,.16f,-.7f),FMath::Max(Wind,Reach));
            aim(GuardB,GuardC,FVector(Side*.50f,.65f,.50f),FMath::Max(Wind,Reach));
        }
        return true;
    }
private:
    float Phase = 1.f;
    float ActiveStart = .22f;
    float ActiveEnd = .58f;
    ERainCombatPose Style = ERainCombatPose::Forehand;
};
}

FAnimInstanceProxy* URainStrikeLayer::CreateAnimInstanceProxy() { return new FRainStrikeProxy(this); }
void URainStrikeLayer::DestroyAnimInstanceProxy(FAnimInstanceProxy* Proxy) { delete Proxy; }

#include "RainAvatarPose.inl"
