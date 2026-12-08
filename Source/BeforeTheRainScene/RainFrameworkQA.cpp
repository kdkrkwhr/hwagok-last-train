#if WITH_EDITOR
#include "RainPlayController.h"
#include "RainActionCharacter.h"
#include "RainDialogueGameMode.h"
#include "RainParty.h"
#include "CasualHeroine.h"
#include "RainStagePortal.h"
#include "Engine/LevelStreamingDynamic.h"
#include "Engine/SkeletalMesh.h"
#include "CineCameraActor.h"
#include "CineCameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "InputKeyEventArgs.h"
#include "TimerManager.h"
#include "UnrealClient.h"

void ARainPlayController::RunFrameworkQA()
{
    if (!GEngine || !GEngine->GameViewport || !GEngine->GameViewport->Viewport)
    {
        UE_LOG(LogTemp,Error,TEXT("RAIN_FRAMEWORK_QA result=FAIL no game viewport"));
        return;
    }
    bFrameworkQA=true;
    // This regression suite samples airborne tags on an exact simulation frame.
    // The separate portal suite exercises a cold, asynchronous first entry.
    if (DungeonEntrance && !DungeonStream)
    {
        bool bSuccess=false;
        ULevelStreamingDynamic::FLoadLevelInstanceParams Params(GetWorld(),DungeonEntrance->DungeonMap.ToSoftObjectPath().GetLongPackageName(),FTransform(DungeonStreamOffset));
        Params.bInitiallyVisible=false;
        DungeonStream=ULevelStreamingDynamic::LoadLevelInstance(Params,bSuccess);
        if (bSuccess) GetWorld()->FlushLevelStreaming();
    }
    struct FPlayProbe
    {
        int32 Failures=0;
        int32 Checks=0;
        float HP=0;
        float Stamina=0;
        FVector Start=FVector::ZeroVector;
        FVector FootAtRest[2]={FVector::ZeroVector,FVector::ZeroVector};
        TSet<APawn*> PawnsSeen;
    };
    const auto Probe=MakeShared<FPlayProbe>();
    auto Check=[Probe](bool bPassed,const TCHAR* Name) {
        ++Probe->Checks;
        Probe->Failures+=bPassed?0:1;
        UE_LOG(LogTemp,Display,TEXT("RAIN_FRAMEWORK_CHECK %s %s"), bPassed?TEXT("PASS"):TEXT("FAIL"), Name);
    };
    struct FTimedInput { double At; FTimerDelegate Work; };
    struct FTrialClock
    {
        TArray<FTimedInput> Inputs;
        FTimerHandle Timer;
        double Previous=0., PlayableSeconds=0.;
        int32 Next=0;
    };
    const auto Clock=MakeShared<FTrialClock>();
    auto After=[this,Clock](float Seconds,auto Work) {
        Clock->Inputs.Add({Seconds,FTimerDelegate::CreateWeakLambda(this,MoveTemp(Work))});
    };
    auto Send=[this](const FKey& Key,EInputEvent Event) {
        InputKey(FInputKeyEventArgs(GEngine->GameViewport->Viewport,FInputDeviceId::CreateFromInternalId(0),
            Key,Event,FPlatformTime::Cycles64()));
    };
    auto Key=[After,Send](float At,FKey Value,float Held=.14f) {
        After(At,[Send,Value]{Send(Value,IE_Pressed);});
        After(At+Held,[Send,Value]{Send(Value,IE_Released);});
    };
    auto SamplePawn=[this,Probe,Check](int32 Slot) {
        auto* Current=Cast<ARainActionCharacter>(GetPawn());
        const auto* Row=Party->GetStats(Slot);
        Check(Current && Row && Current->IsA(Row->ActionClass) && Party->GetActiveSlot()==Slot,TEXT("possessed requested party class"));
        auto* Skin=Current?Current->GetMesh():nullptr;
        const auto* PortraitClass=Row?Row->PortraitClass.Get():nullptr;
        const auto* Look=PortraitClass?PortraitClass->GetDefaultObject<ACasualHeroine>():nullptr;
        const int32 Iris=Skin?Skin->GetMaterialIndex(Current->IrisMaterialSlot):INDEX_NONE;
        const int32 Face=Skin?Skin->GetMaterialIndex(TEXT("lambert3SG1")):INDEX_NONE;
        Check(Look && Skin && Look->CharacterMesh && Skin->GetSkeletalMeshAsset()==Look->CharacterMesh &&
            Iris!=INDEX_NONE && Skin->GetMaterial(Iris)==Look->IrisMaterial && Face!=INDEX_NONE &&
            Skin->GetMaterial(Face)==Look->CharacterMesh->GetMaterials()[Face].MaterialInterface,
            TEXT("action tag uses the dialogue portrait's face mesh, complexion and irises"));
        Check(Skin && Skin->GetAnimInstance() && Skin->GetAnimInstance()->IsA(Current->ActionAnimation) &&
            Skin->GetPostProcessInstance() && Skin->GetPostProcessInstance()->IsA(Current->StrikeLayer),
            TEXT("locomotion and strike animation instances attached to active skin"));
        if (Current) Probe->PawnsSeen.Add(Current);
        FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("RainActionSlot%d"),Slot+1),true,false,false,FIntRect(),true);
    };

    After(.35f,[this,Check] {
        auto* Cine=Cast<ACineCameraActor>(GetViewTarget());
        Check(Cine && FMath::IsNearlyEqual(Cine->GetCineCameraComponent()->CurrentFocalLength,70.f,.1f) &&
            FMath::IsNearlyEqual(Cine->GetCineCameraComponent()->CurrentAperture,2.2f,.02f) &&
            bShowMouseCursor && Hub->IsDialogueVisible(),TEXT("70mm f2.2 café camera and dialogue"));
        Check(Party->NumMembers()==4,TEXT("four initialized party members"));
    });
    Key(.65f,EKeys::Tab);
    After(1.55f,[this,Probe,Check,SamplePawn] {
        Check(GetPlayMode()==EGamePlayMode::ActionCombat && !bShowMouseCursor && !Hub->IsDialogueVisible() &&
            GetPawn() && GetViewTarget()==GetPawn(),TEXT("Tab to follow camera and game input"));
        SamplePawn(0);
        if (GetPawn()) Probe->Start=GetPawn()->GetActorLocation();
        if (auto* Current=Cast<ARainActionCharacter>(GetPawn()))
        {
            Probe->FootAtRest[0]=Current->GetMesh()->GetSocketTransform(TEXT("foot_l"),RTS_Component).GetLocation();
            Probe->FootAtRest[1]=Current->GetMesh()->GetSocketTransform(TEXT("foot_r"),RTS_Component).GetLocation();
        }
        Party->ApplyDamage(0,7.f);
        Probe->HP=Party->GetHP(0);
    });
    // Use the entrance-side wall of the platform for the movement trial. Running up the
    // central aisle would legitimately trigger a wolf attack during the persistence test.
    After(1.60f,[this] {
        FRotator AlongWall=GetControlRotation();
        AlongWall.Yaw-=55.f;
        SetControlRotation(AlongWall);
    });
    Key(1.65f,EKeys::W,1.12f);
    After(2.06f,[this,Probe,Check]{
        Check(GetPawn() && FVector::Dist2D(Probe->Start,GetPawn()->GetActorLocation())>8.f &&
            GetPawn()->GetVelocity().Size2D()>20.f,TEXT("W travels across collision floor"));
        auto* Current=Cast<ARainActionCharacter>(GetPawn());
        double Motion=0.;
        if (Current)
        {
            auto* Skin=Current->GetMesh();
            for (int32 Side=0; Side<2; ++Side)
            {
                const FName Bone=Side==0?TEXT("foot_l"):TEXT("foot_r");
                if (Skin->GetBoneIndex(Bone)!=INDEX_NONE)
                    Motion=FMath::Max(Motion,FVector::Distance(Probe->FootAtRest[Side],
                        Skin->GetSocketTransform(Bone,RTS_Component).GetLocation()));
            }
        }
        Check(Motion>2.,TEXT("locomotion animates skinned feet independently of capsule travel"));
        UE_LOG(LogTemp,Display,TEXT("RAIN_GAIT ankleDisplacementCm=%.2f"),Motion);
    });
    Key(2.15f,EKeys::Two);
    After(2.42f,[SamplePawn]{SamplePawn(1);});
    Key(2.49f,EKeys::SpaceBar);
    After(2.68f,[this,Check]{
        const auto* C=Cast<ARainActionCharacter>(GetPawn());
        Check(C && C->GetCharacterMovement()->IsFalling() && C->GetVelocity().Z>0.f,TEXT("Space jumps"));
    });
    Key(2.77f,EKeys::Three);
    After(3.03f,[this,Check,SamplePawn]{
        SamplePawn(2);
        const auto* C=Cast<ARainActionCharacter>(GetPawn());
        Check(C && C->GetCharacterMovement()->IsFalling(),TEXT("tag continues airborne movement"));
    });
    Key(3.13f,EKeys::Four);
    After(3.42f,[SamplePawn]{SamplePawn(3);});
    Key(3.84f,EKeys::One);
    After(4.14f,[this,Probe,Check] {
        Check(Probe->PawnsSeen.Num()==4 && Probe->PawnsSeen.Contains(GetPawn()) && Party->GetActiveSlot()==0,
            TEXT("four distinct controllable pawns and return to first"));
        Check(bTransfersExact && MovingTransfers>=2,TEXT("moving tag retains position rotation and velocity"));
        Check(FMath::IsNearlyEqual(Party->GetHP(0),Probe->HP),TEXT("member damage retained across tags"));
        UE_LOG(LogTemp,Display,TEXT("RAIN_FRAMEWORK_HP after-tags expected=%.1f actual=%.1f"),Probe->HP,Party->GetHP(0));
    });
    Key(4.28f,EKeys::LeftShift);
    After(4.37f,[this,Probe,Check] {
        auto* C=Cast<ARainActionCharacter>(GetPawn());
        const auto* Row=Party->GetStats(0);
        Probe->Stamina=Party->GetStamina(0);
        Check(C && Row && C->IsInvulnerable() && Probe->Stamina<Row->MaxStamina,TEXT("Shift spends stamina and starts iframes"));
        const float Before=Party->GetHP(0);
        const float Received=C?UGameplayStatics::ApplyDamage(C,9.f,this,this,nullptr):-1.f;
        Check(C && Received==0.f && FMath::IsNearlyEqual(Before,Party->GetHP(0)) && FMath::IsNearlyEqual(Before,Probe->HP),
            TEXT("dodge rejects incoming damage"));
        UE_LOG(LogTemp,Display,TEXT("RAIN_FRAMEWORK_HP iframe before=%.1f after=%.1f damage=%.1f"),Before,Party->GetHP(0),Received);
    });
    After(4.58f,[this,Probe,Check] {
        auto* C=Cast<ARainActionCharacter>(GetPawn());
        const float Before=Party->GetHP(0);
        const float Received=C?UGameplayStatics::ApplyDamage(C,3.f,this,this,nullptr):0.f;
        Check(C && !C->IsInvulnerable() && FMath::IsNearlyEqual(Received,3.f) &&
            FMath::IsNearlyEqual(Party->GetHP(0),Before-3.f),TEXT("damage applies after the iframe window"));
        Probe->HP-=3.f;
        UE_LOG(LogTemp,Display,TEXT("RAIN_FRAMEWORK_HP after-iframe before=%.1f after=%.1f damage=%.1f"),Before,Party->GetHP(0),Received);
    });
    Key(4.62f,EKeys::Two);
    After(5.05f,[this,Probe,Check]{
        Check(Party->GetActiveSlot()==1 && FMath::IsNearlyEqual(Party->GetStamina(0),Probe->Stamina,.2f),TEXT("off-field stamina retained"));
    });
    Key(5.17f,EKeys::Escape);
    After(5.48f,[this,Check]{
        Check(GetPlayMode()==EGamePlayMode::UIMenu && bShowMouseCursor && GetPawn(),TEXT("action menu preserves possession"));
    });
    Key(5.65f,EKeys::Escape);
    After(5.96f,[this,Check]{
        Check(GetPlayMode()==EGamePlayMode::ActionCombat && !bShowMouseCursor,TEXT("menu resumes prior action mode"));
    });
    After(6.18f,[this,Check] {
        ARainModeGate* Gate=nullptr;
        for(TActorIterator<ARainModeGate> It(GetWorld());It;++It)
            if(It->FromMode==EGamePlayMode::ActionCombat && It->ToMode==EGamePlayMode::HubDialogue) { Gate=*It;break; }
        Check(Gate && GetPawn(),TEXT("playable return doorway present"));
        if(Gate && GetPawn()) GetPawn()->SetActorLocation(Gate->GetActorLocation(),false,nullptr,ETeleportType::TeleportPhysics);
    });
    After(7.24f,[this,Probe,Check]{
        Check(GetPlayMode()==EGamePlayMode::HubDialogue && !GetPawn() && GetViewTarget()==HubLens &&
            Hub->IsDialogueVisible() && bShowMouseCursor,TEXT("door overlap restores café camera mouse and choices"));
        Check(FMath::IsNearlyEqual(Party->GetHP(0),Probe->HP),TEXT("ordinary hub travel preserves HP"));
        UE_LOG(LogTemp,Display,TEXT("RAIN_FRAMEWORK_HP after-door expected=%.1f actual=%.1f"),Probe->HP,Party->GetHP(0));
    });
    Key(7.42f,EKeys::Tab);
    After(8.45f,[this,Check] {
        Check(Party->GetActiveSlot()==1 && GetPlayMode()==EGamePlayMode::ActionCombat && GetPawn(),TEXT("return to action remembers active member"));
        Party->ApplyDamage(1,100000.f);
    });
    After(8.77f,[this,Check]{
        Check(Party->GetActiveSlot()!=1 && GetPawn() && Party->GetHP(1)==0.f,TEXT("knockout promotes living party member"));
        for(int32 Slot=0;Slot<Party->NumMembers();++Slot) Party->ApplyDamage(Slot,100000.f);
    });
    After(9.31f,[this,Check]{
        Check(GetPlayMode()==EGamePlayMode::HubDialogue && !SwitchPlayMode(EGamePlayMode::ActionCombat),TEXT("party wipe returns to café and prevents dead entry"));
        RestPartyAtHub();
        bool bRecovered=Party->NumMembers()>0;
        for(int32 Slot=0;Slot<Party->NumMembers();++Slot)
        {
            const auto* Row=Party->GetStats(Slot);
            bRecovered&=Row && FMath::IsNearlyEqual(Party->GetHP(Slot),Row->MaxHP) &&
                FMath::IsNearlyEqual(Party->GetStamina(Slot),Row->MaxStamina);
        }
        Check(bRecovered,TEXT("explicit café rest fully recovers party"));
    });
    After(9.77f,[this,Probe]{
        bFrameworkQA=false;
        UE_LOG(LogTemp,Display,TEXT("RAIN_FRAMEWORK_QA result=%s checks=%d failures=%d"),
            Probe->Failures==0?TEXT("PASS"):TEXT("FAIL"),Probe->Checks,Probe->Failures);
    });
    // Keep the airborne tag and dodge timings relative to playable frames.
    // Loading the first visible dungeon frame can take longer on a cold GPU.
    Clock->Inputs.StableSort([](const FTimedInput& A,const FTimedInput& B){return A.At<B.At;});
    Clock->Previous=GetWorld()->GetTimeSeconds();
    GetWorldTimerManager().SetTimer(Clock->Timer,FTimerDelegate::CreateWeakLambda(this,[this,Clock]{
        const double Now=GetWorld()->GetTimeSeconds(), Delta=Now-Clock->Previous;
        Clock->Previous=Now;
        if (IsStageLoading()) return;
        Clock->PlayableSeconds+=Delta;
        while (Clock->Inputs.IsValidIndex(Clock->Next) && Clock->Inputs[Clock->Next].At<=Clock->PlayableSeconds)
        {
            Clock->Inputs[Clock->Next++].Work.ExecuteIfBound();
            if (IsStageLoading()) return;
        }
        if (Clock->Next==Clock->Inputs.Num()) GetWorldTimerManager().ClearTimer(Clock->Timer);
    }),.01f,true);
}
#endif
