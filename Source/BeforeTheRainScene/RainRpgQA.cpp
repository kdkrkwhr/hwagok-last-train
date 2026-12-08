#include "RainPlayController.h"
#if WITH_EDITOR
#include "EngineUtils.h"
#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "InputKeyEventArgs.h"
#include "Engine/World.h"
#include "RainStagePortal.h"
#include "RainParty.h"
#include "RainFriends.h"
#include "RainExitFourQuest.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "RainRpgCameraArm.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "RainActionCharacter.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "TimerManager.h"
#include "UnrealClient.h"

void ARainPlayController::RunRpgQA()
{
    const auto Finish = [](bool bPassed, const TCHAR* Reason)
    {
        UE_LOG(LogTemp, Display, TEXT("RAIN_RPG_QA result=%s detail=%s"), bPassed ? TEXT("PASS") : TEXT("FAIL"), Reason);
        FPlatformMisc::RequestExitWithStatus(false, bPassed ? 0 : 1);
    };
    if (!Party || Party->NumMembers()!=1 || SelectPartyMember(1))
        return Finish(false, TEXT("only the original protagonist may be playable in RPG mode"));
    if (FParse::Param(FCommandLine::Get(),TEXT("RainMetroEntranceQA")) &&
        (!DungeonEntrance || !DungeonEntrance->ActorHasTag(TEXT("RainMetroFacade"))))
        return Finish(false,TEXT("the courtyard station-side door must use the modern metro facade"));
    const FCharacterStatRow* Lead=Party->GetStats(0);
    if (!Lead || Lead->DisplayName.ToString()!=TEXT("김씨"))
        return Finish(false, TEXT("RPG protagonist display name"));
    APawn* Member = GetPawn();
    if (!IsInCourtyard() || GetPlayMode()!=EGamePlayMode::ActionCombat || !Member || bShowMouseCursor)
        return Finish(false, TEXT("startup must directly possess the courtyard pawn"));
    TSet<FString> Seen;
    TMap<int32,FVector> BodyScales;
    for (int32 Index=0; Index<RainFriends::Count; ++Index)
    {
        AActor* NPC = RainFriends::Find(*GetWorld(), Index);
        const FString Display = RainFriends::Name(Index).ToString();
        if (!NPC || NPC==Member || Seen.Contains(Display) || RainFriends::Role(Index).IsEmpty() || RainFriends::Line(Index).IsEmpty())
            return Finish(false, TEXT("15 distinct colocated NPC records are required"));
        if (!NPC->ActorHasTag(TEXT("RainDressedFriend")))
            return Finish(false,TEXT("NPC must have a human model and distinctive role props"));
        TArray<AActor*> Attached;
        NPC->GetAttachedActors(Attached);
        if (Attached.Num()!=1) return Finish(false,TEXT("NPC must have one dressed model"));
        if (FParse::Param(FCommandLine::Get(),TEXT("RainProportionQA")))
        {
            const FVector Scale=Attached[0]->GetActorScale3D();
            if (Scale.X<.9f || Scale.Y<.9f || Scale.Z<.9f || Scale.X>1.10f || Scale.Y>1.10f || Scale.Z>1.10f ||
                FMath::Max(Scale.X,Scale.Y)/Scale.Z>1.08 || FMath::Min(Scale.X,Scale.Y)/Scale.Z<.93)
                return Finish(false,TEXT("NPC proportion pass must preserve varied but restrained depth, width and height"));
        }
        BodyScales.Add(Index,Attached[0]->GetActorScale3D());
        if (Index>=10)
        {
            if (Attached.Num()!=1 || !Attached[0]->ActorHasTag(TEXT("RainEverydayWardrobe")))
                return Finish(false,TEXT("female NPC must have an approved everyday outfit"));
            const FVector Scale=Attached[0]->GetActorScale3D();
            if (FMath::IsNearlyEqual(Scale.Y,Scale.Z))
                return Finish(false,TEXT("female NPC must use a separately fitted silhouette"));
        }
        if (!NPC->ActorHasTag(TEXT("RainStoryCostume")) ||
            (Index==14 && !RainFriends::Line(Index).ToString().Contains(TEXT("그림"))))
            return Finish(false,TEXT("each NPC needs a story costume, including the children's drawing clue"));
        if (Display.StartsWith(TEXT("동네 친구")))
            return Finish(false,TEXT("every build must use the canonical cast names"));
        Seen.Add(Display);
    }
    const FVector Stocky=BodyScales[0], Strong=BodyScales[1], Lean=BodyScales[7], TallBroad=BodyScales[9];
    if (!(TallBroad.Z>Strong.Z && Strong.Z>Stocky.Z && Lean.Z>Stocky.Z &&
        TallBroad.Y>Strong.Y && Strong.Y>Stocky.Y && Stocky.Y>Lean.Y &&
        BodyScales[14].Y>BodyScales[12].Y))
        return Finish(false,TEXT("requested body silhouettes must be visibly distinct"));
    if (GetViewTarget()!=Member)
        return Finish(false, TEXT("startup follow camera must track the possessed pawn"));
    const FVector Expected = FRotator(0, GetControlRotation().Yaw, 0).Vector();
    MoveForward(1.f);
    if (!Member->ConsumeMovementInputVector().Equals(Expected,.01))
        return Finish(false, TEXT("movement must be relative to camera heading"));
    InteractPressed();
    if (GetPlayMode()!=EGamePlayMode::ActionCombat)
        return Finish(false, TEXT("F away from NPC must not switch mode"));
    ARainStagePortal* Cafe = nullptr;
    for (TActorIterator<ARainStagePortal> It(GetWorld()); It; ++It)
        if (It->Destination==ERainPortalDestination::Cafe && It->GetLevel()==GetWorld()->PersistentLevel) { Cafe=*It; break; }
    if (!Cafe) return Finish(false, TEXT("missing cafe interaction"));
    const FVector Location = Cafe->GetActorLocation() - FVector(0,0,22);
    const FRotator View(-16,37,0);
    Member->SetActorLocation(Location,false,nullptr,ETeleportType::ResetPhysics);
    SetControlRotation(View);
    if (!Cafe->CanInteract(Member)) return Finish(false, TEXT("could not approach cafe"));
    InteractPressed();
    if (GetPlayMode()!=EGamePlayMode::HubDialogue || !bShowMouseCursor)
        return Finish(false, TEXT("F at cafe should open dialogue"));
    const bool bSaved = CourtyardDialogueReturn.IsSet();
    const FVector Saved = bSaved ? CourtyardDialogueReturn->GetLocation() : FVector::ZeroVector;
    const FRotator SavedView = CourtyardDialogueView;
    InteractPressed();
    const bool bResumed = IsInCourtyard() && GetPlayMode()==EGamePlayMode::ActionCombat;
    const FVector Restored = GetPawn() ? GetPawn()->GetActorLocation() : FVector::ZeroVector;
    UE_LOG(LogTemp, Display, TEXT("RAIN_RPG_RESUME saved=%d resumed=%d expected=%s stored=%s restored=%s wantView=%s storedView=%s restoredView=%s"),
        bSaved, bResumed, *Location.ToCompactString(), *Saved.ToCompactString(), *Restored.ToCompactString(),
        *View.ToCompactString(), *SavedView.ToCompactString(), *GetControlRotation().ToCompactString());
    // Refreshing walking mode snaps a teleported test capsule to the floor. That is
    // desirable; sideways drift or losing the saved heading is not.
    if (!bSaved || !bResumed || !GetPawn() || FVector::Dist2D(Restored, Location)>1. ||
        FMath::Abs(Restored.Z - Location.Z)>6. || !GetControlRotation().Equals(View,.1))
        return Finish(false, TEXT("dialogue exit must restore position and view"));
    const double Retracted = URainRpgCameraArm::RecoverFraction(1., .3, 1.f/60);
    const double Revealed = URainRpgCameraArm::RecoverFraction(Retracted, 1., 1.f/60);
    if (Retracted != .3 || Revealed <= Retracted || Revealed >= 1.)
        return Finish(false, TEXT("camera must retract immediately and recover smoothly"));
    AActor* Friend = RainFriends::Find(*GetWorld(), 10);
    const FVector TowardCenter=Friend->GetActorForwardVector().GetSafeNormal2D();
    Member=GetPawn();
    Member->SetActorLocation(Friend->GetActorLocation()+TowardCenter*110+FVector(0,0,92), false, nullptr, ETeleportType::ResetPhysics);
    InteractPressed();
    if (ActiveFriend!=10 || GetPlayMode()!=EGamePlayMode::ActionCombat ||
        !GetStageTravelHint().ToString().Contains(RainFriends::Name(10).ToString()) ||
        !GetStageTravelHint().ToString().Contains(RainFriends::Line(10).ToString()))
        return Finish(false, TEXT("nearby NPC must speak without switching possession"));
    if (FParse::Param(FCommandLine::Get(),TEXT("RainNpcMotionQA")))
    {
        // A baked scan cannot bend, but it can turn to acknowledge a player as they approach.
        AActor* Speaker=RainFriends::Find(*GetWorld(),7);
        TArray<AActor*> Attached;
        if (Speaker) Speaker->GetAttachedActors(Attached);
        if (Attached.Num()!=1 || !Attached[0]->ActorHasTag(TEXT("RainStaticStance")))
            return Finish(false,TEXT("the static character must retain its own look"));
        auto* Visual=Attached[0];
        const FRotator Neutral=Visual->GetActorRotation();
        const FVector Side=Speaker->GetActorForwardVector().RotateAngleAxis(42.f,FVector::UpVector);
        Member->SetActorLocation(Speaker->GetActorLocation()+Side*76+FVector(0,0,92),false,nullptr,ETeleportType::ResetPhysics);
        GetWorldTimerManager().ClearTimer(DoorCutTimer);
        GetWorldTimerManager().ClearTimer(DoorRevealTimer);
        TravelDestination.Reset();
        SetViewTarget(Member);
        if (PlayerCameraManager)
        {
            PlayerCameraManager->SetManualCameraFade(0.f,FLinearColor::Black,false);
            PlayerCameraManager->StopCameraFade();
            PlayerCameraManager->SetGameCameraCutThisFrame();
        }
        SetControlRotation(FRotator(-6.f,(-Side).Rotation().Yaw,0.f));
        InteractPressed();
        if (ActiveFriend!=7) return Finish(false,TEXT("motion test must talk to the intended character"));
        const auto* Rigged=RainFriends::Find(*GetWorld(),3);
        TArray<AActor*> RiggedVisuals;
        if (Rigged) Rigged->GetAttachedActors(RiggedVisuals);
        auto* Mesh=RiggedVisuals.Num()==1 ? RiggedVisuals[0]->FindComponentByClass<USkeletalMeshComponent>() : nullptr;
        if (!Mesh) return Finish(false,TEXT("missing an animated NPC for idle test"));
        const float T=Mesh->GetPosition();
        FTimerHandle Face;
        GetWorldTimerManager().SetTimer(Face,FTimerDelegate::CreateWeakLambda(this,[this,Visual,Neutral,Mesh,T,Member,Finish]
        {
            if (FMath::Abs(FMath::FindDeltaAngleDegrees(Neutral.Yaw,Visual->GetActorRotation().Yaw))<18.)
                return Finish(false,TEXT("the talking NPC must ease its facing toward the player"));
            if (FMath::IsNearlyEqual(T,Mesh->GetPosition(),.003f))
                return Finish(false,TEXT("a rigged NPC must not freeze on a single frame in the courtyard"));
            if (FParse::Param(FCommandLine::Get(),TEXT("RainNpcMotionShot")))
                FScreenshotRequest::RequestScreenshot(TEXT("Hwagok-NPC-Turn"),true,false,false,FIntRect(),true);
            FTimerHandle Leave;
            GetWorldTimerManager().SetTimer(Leave,FTimerDelegate::CreateWeakLambda(this,[this,Member,Visual,Neutral,Finish]
            {
                Member->SetActorLocation(CourtyardStart->GetActorLocation(),false,nullptr,ETeleportType::ResetPhysics);
                FTimerHandle Relax;
                GetWorldTimerManager().SetTimer(Relax,FTimerDelegate::CreateWeakLambda(this,[Visual,Neutral,Finish]
                {
                    if (!Neutral.Equals(Visual->GetActorRotation(),2.f))
                        return Finish(false,TEXT("an NPC should return to its starting stance after the player leaves"));
                    Finish(true,TEXT("NPC turns, retains its look, resumes original stance, and rigged idle continues"));
                }),1.04f,false);
            }),.45f,false);
        }),.64f,false);
        return;
    }
    if (FParse::Param(FCommandLine::Get(),TEXT("RainExitFourQA")) || (FParse::Param(FCommandLine::Get(),TEXT("Rain2358QA")) || FParse::Param(FCommandLine::Get(),TEXT("RainSearchQA"))))
    {
        auto* Quest=ARainExitFourQuest::Find(*GetWorld());
        if (!Quest || Quest->ClueCount()!=0 || Quest->IsOpen())
            return Finish(false,TEXT("exit four quest must start locked"));
        auto At=[Member](FVector Floor)
        {
            if (auto* Body=Cast<ARainActionCharacter>(Member))
                Body->GetCharacterMovement()->StopMovementImmediately();
            Member->SetActorLocation(Floor+FVector(0,0,Member->GetSimpleCollisionHalfHeight()+4.),
                false,nullptr,ETeleportType::ResetPhysics);
        };
        if (FParse::Param(FCommandLine::Get(),TEXT("RainSearchQA")) && Quest->ActorHasTag(TEXT("RainSearchInstalled")))
        {
            At(Quest->SearchEntrance());
            InteractPressed();
            if (Quest->IsInSearch(*Member) || !GetStageTravelHint().ToString().Contains(TEXT("자정행 승차권")))
                return Finish(false,TEXT("lost property room must stay locked until ticket is earned"));
        }
        const FVector NearOdd=Quest->WindowSpot()+FVector(0,56,0);
        At(NearOdd);
        InteractPressed();
        if (Quest->IsOpen() || !GetStageTravelHint().ToString().Contains(TEXT("단서")))
            return Finish(false,TEXT("opening early must give a clue hint, not open the passage"));
        const int32 Indices[]={12,7,7,14};
        const int32 Counts[]={1,2,2,3};
        for (int32 I=0;I<UE_ARRAY_COUNT(Indices);++I)
        {
            AActor* NPC=RainFriends::Find(*GetWorld(),Indices[I]);
            if (!NPC) return Finish(false,TEXT("quest clue NPC unavailable"));
            const FVector Face=NPC->GetActorForwardVector().GetSafeNormal2D();
            const FVector Side=FVector::CrossProduct(FVector::UpVector,Face);
            bool bReachable=false;
            for (float Range : {98.f,75.f,54.f,32.f})
            {
                for (float Offset : {28.f,-28.f,52.f,-52.f,0.f})
                {
                    At(NPC->GetActorLocation()+Face*Range+Side*Offset);
                    if (!NearbyPortal() && RainFriends::Nearby(*Member)==Indices[I] && Quest->Hint(*Member).IsEmpty())
                    { bReachable=true; break; }
                }
                if (bReachable) break;
            }
            if (!bReachable) return Finish(false,TEXT("quest NPC must be reachable by normal interaction"));
            InteractPressed();
            if (ActiveFriend!=Indices[I] || Quest->ClueCount()!=Counts[I])
                return Finish(false,TEXT("NPC clues must work out of order and never duplicate"));
        }
        At(Quest->WindowSpot(true)+FVector(0,55,0));
        InteractPressed();
        if (Quest->IsOpen() || !GetStageTravelHint().ToString().Contains(TEXT("그림")))
            return Finish(false,TEXT("the ordinary window must reject the three clues"));
        At(NearOdd);
        InteractPressed();
        if (!Quest->IsOpen() || Quest->IsInside(*Member))
            return Finish(false,TEXT("the matching window must reveal, not skip, the passage"));
        Quest->Tick(.6f); // Advance the same slide animation before testing the second press.
        InteractPressed();
        if (GetPawn()!=Member || !Quest->IsInside(*Member) || Quest->HasMap())
            return Finish(false,TEXT("entering the passage must retain the protagonist and leave the reward collectible"));
        FHitResult Floor;
        const FVector RoomCenter=Quest->ChamberSpot(0);
        if (!GetWorld()->LineTraceSingleByChannel(Floor,RoomCenter+FVector(0,0,60),RoomCenter-FVector(0,0,70),ECC_Visibility))
            return Finish(false,TEXT("the passage requires a solid walkable floor"));
        const bool bTestClock=(FParse::Param(FCommandLine::Get(),TEXT("Rain2358QA")) || FParse::Param(FCommandLine::Get(),TEXT("RainSearchQA")));
        if (bTestClock)
        {
            At(Quest->LoopEntrance());
            InteractPressed();
            if (Quest->IsInLoop(*Member) || Quest->HasMap())
                return Finish(false,TEXT("the clock room must be locked without the fragment"));
        }
        At(Quest->ChamberSpot(214));
        InteractPressed();
        InteractPressed();
        if (!Quest->HasMap()) return Finish(false,TEXT("the route fragment was not collected"));
        At(Quest->ChamberSpot(-267));
        InteractPressed();
        if (Quest->IsInside(*Member) || !Quest->IsOpen() || !Quest->HasMap() || GetPawn()!=Member)
            return Finish(false,TEXT("return to the courtyard must retain quest completion"));
        if (bTestClock)
        {
            At(NearOdd);
            InteractPressed();
            At(Quest->LoopEntrance());
            InteractPressed();
            if (GetPawn()!=Member || !Quest->IsInLoop(*Member) || Quest->HasRewound() || Quest->SolvedLoops()!=0)
                return Finish(false,TEXT("the fragment must reveal the normal 23:59 platform first"));
            if (FParse::Param(FCommandLine::Get(),TEXT("Rain2358EntryShot")))
            {
                GetWorldTimerManager().ClearTimer(DoorCutTimer);
                GetWorldTimerManager().ClearTimer(DoorRevealTimer);
                TravelDestination.Reset();
                SetViewTarget(Member);
                FTimerHandle Snap;
                GetWorldTimerManager().SetTimer(Snap,FTimerDelegate::CreateWeakLambda(this,[this,Finish]
                {
                    UE_LOG(LogTemp,Display,TEXT("RAIN_ENTRY_FADE enabled=%d amount=%.2f"),
                        PlayerCameraManager->bEnableFading,PlayerCameraManager->FadeAmount);
                    FScreenshotRequest::RequestScreenshot(TEXT("Hwagok-2358-Entry"),true,false,false,FIntRect(),true);
                    FTimerHandle Stop;
                    GetWorldTimerManager().SetTimer(Stop,FTimerDelegate::CreateWeakLambda(this,[Finish]
                    { Finish(true,TEXT("23:58 screenshot at normal entry")); }),.8f,false);
                }),1.2f,false);
                return;
            }
            At(Quest->LoopSign(1));
            InteractPressed();
            if (Quest->SolvedLoops()!=0) return Finish(false,TEXT("a sign must not count before rewind"));
            Quest->Tick(3.4f);
            if (!Quest->HasRewound()) return Finish(false,TEXT("the platform clock must rewind automatically"));
            At(Quest->LoopSign(0));
            InteractPressed();
            if (Quest->SolvedLoops()!=0 || Quest->HasRewound())
                return Finish(false,TEXT("a wrong sign must repeat without advancing"));
            At(Quest->LoopSign(2));
            Quest->Tick(26.f);
            if (Quest->HasRewound() || FVector::Dist2D(Member->GetActorLocation(),Quest->LoopSign(2))<300.f)
                return Finish(false,TEXT("timeout must return to the start of the same platform"));
            const int32 Answers[]={1,0,2};
            for (int32 I=0;I<3;++I)
            {
                Quest->Tick(3.4f);
                At(Quest->LoopSign(Answers[I]));
                InteractPressed();
                if (Quest->SolvedLoops()!=I+1 || Quest->HasMidnightTicket())
                    return Finish(false,TEXT("three distinct changes must unlock, not auto-claim, the ticket"));
            }
            At(Quest->LoopExit());
            InteractPressed();
            if (GetPawn()!=Member || Quest->IsInLoop(*Member) || !Quest->IsInside(*Member) ||
                !Quest->HasMidnightTicket() || !Quest->HasMap())
                return Finish(false,TEXT("ticket claim must return with both rewards intact"));
            if (FParse::Param(FCommandLine::Get(),TEXT("RainSearchQA")))
            {
                if (!Quest->ActorHasTag(TEXT("RainSearchInstalled")))
                    return Finish(false,TEXT("midnight ticket must unlock the lost property puzzle"));
                At(Quest->SearchEntrance());
                InteractPressed();
                if (!Quest->IsInSearch(*Member)) return Finish(false,TEXT("ticket must open the search office"));
                At(Quest->SearchSpot(3));
                InteractPressed();
                if (Quest->HasRunLog() || !GetStageTravelHint().ToString().Contains(TEXT("봉인")))
                    return Finish(false,TEXT("cannot guess a locker before inspecting the records"));
                At(Quest->SearchSpot(0)); InteractPressed(); InteractPressed();
                if (Quest->SearchClueCount()!=1) return Finish(false,TEXT("repeated reading must not count twice"));
                At(Quest->SearchSpot(5)); InteractPressed();
                At(Quest->SearchEntrance()); InteractPressed();
                if (!Quest->IsInSearch(*Member) || Quest->SearchClueCount()!=1)
                    return Finish(false,TEXT("leaving must preserve read records"));
                At(Quest->SearchSpot(1)); InteractPressed();
                At(Quest->SearchSpot(2)); InteractPressed();
                if (Quest->HasRunLog() || Quest->SearchClueCount()!=2 ||
                    !GetStageTravelHint().ToString().Contains(TEXT("일치하지")))
                    return Finish(false,TEXT("one matching attribute is not enough; retry keeps evidence"));
                At(Quest->SearchSpot(4)); InteractPressed();
                if (Quest->HasRunLog()) return Finish(false,TEXT("the third locker matches only the seal"));
                At(Quest->SearchSpot(3)); InteractPressed(); InteractPressed();
                if (!Quest->HasRunLog() || Quest->IsSearchDone())
                    return Finish(false,TEXT("correct locker retrieves an item, not automatic delivery"));
                At(Quest->SearchSpot(5)); InteractPressed();
                if (!Quest->IsInside(*Member)) return Finish(false,TEXT("return to passage with recovered item"));
                if (FParse::Param(FCommandLine::Get(),TEXT("RainTrackZeroQA")))
                {
                    At(Quest->TrackEntrance()); InteractPressed();
                    if (Quest->IsOnTrack(*Member) || !GetStageTravelHint().ToString().Contains(TEXT("주인에게 먼저")))
                        return Finish(false,TEXT("carrying the notebook alone cannot unlock track zero"));
                }
                At(Quest->ChamberSpot(-294)); InteractPressed();
                const auto DeliverTo=[&](int32 Index)
                {
                    const auto* NPC=RainFriends::Find(*GetWorld(),Index);
                    if (!NPC) return false;
                    const FVector Face=NPC->GetActorForwardVector().GetSafeNormal2D();
                    const FVector Side=FVector::CrossProduct(FVector::UpVector,Face);
                    for (float Range : {98.f,75.f,54.f,32.f})
                    for (float Offset : {28.f,-28.f,52.f,-52.f,0.f})
                    {
                        At(NPC->GetActorLocation()+Face*Range+Side*Offset);
                        if (NearbyPortal() || RainFriends::Nearby(*Member)!=Index || !Quest->Hint(*Member).IsEmpty()) continue;
                        InteractPressed();
                        return ActiveFriend==Index;
                    }
                    return false;
                };
                if (!DeliverTo(7) || Quest->IsSearchDone() || !DeliverTo(8) || !Quest->IsSearchDone() ||
                    !GetStageTravelHint().ToString().Contains(TEXT("회송")))
                    return Finish(false,TEXT("only the observer NPC accepts the notebook and reveals the next lead"));
                if (FParse::Param(FCommandLine::Get(),TEXT("RainTrackZeroQA")))
                {
                    if (!Quest->ActorHasTag(TEXT("RainTrackZeroInstalled")))
                        return Finish(false,TEXT("the returned notebook must unlock a playable platform and ending"));
                    At(NearOdd); InteractPressed();
                    At(Quest->TrackEntrance()); InteractPressed();
                    if (!Quest->IsOnTrack(*Member) || GetPawn()!=Member)
                        return Finish(false,TEXT("returned notebook must unlock track zero with the same pawn"));
                    GetWorldTimerManager().ClearTimer(DoorCutTimer);
                    GetWorldTimerManager().ClearTimer(DoorRevealTimer);
                    TravelDestination.Reset();
                    SetViewTarget(Member);
                    if (FParse::Param(FCommandLine::Get(),TEXT("RainTrackArtQA")))
                    {
                        TInlineComponentArray<UInstancedStaticMeshComponent*> Decor(Quest);
                        int32 Count=0;
                        for (const auto* Surface : Decor)
                        {
                            if (!Surface->ComponentHasTag(TEXT("TrackZeroSceneDetail"))) continue;
                            if (!Surface->IsRegistered() || Surface->GetCollisionEnabled()!=ECollisionEnabled::NoCollision)
                                return Finish(false,TEXT("decorative fittings must render without blocking the playable route"));
                            Count+=Surface->GetInstanceCount();
                        }
                        if(Count<120) return Finish(false,TEXT("the platform and carriage need an installed detail pass"));
                        const FVector BoardFloor=Quest->TrackSpot(4);
                        FHitResult PathWall;
                        if (GetWorld()->LineTraceSingleByChannel(PathWall,BoardFloor+FVector(-272,-72,106),
                                BoardFloor+FVector(272,-72,106),ECC_Visibility,
                                FCollisionQueryParams(SCENE_QUERY_STAT(TrackZeroOpenWalkway),false,Member)))
                            return Finish(false,TEXT("platform aisle must remain clear on the way to the door"));
                    }
                    At(Quest->TrackSpot(4)); InteractPressed();
                    if (Quest->IsChapterEnded()) return Finish(false,TEXT("boarding requires a valid signal"));
                    At(Quest->TrackSpot(1)); InteractPressed();
                    if (Quest->IsTrackCleared() || !GetStageTravelHint().ToString().Contains(TEXT("23:58")))
                        return Finish(false,TEXT("the right signal before rewind cannot open the doors"));
                    At(Quest->TrackSpot(0)+FVector(0,105,0));
                    SetControlRotation(FRotator(-3,43,0));
                    FTimerHandle PlatformFrame;
                    GetWorldTimerManager().SetTimer(PlatformFrame,FTimerDelegate::CreateWeakLambda(this,[this,Quest,Member,At,Finish]
                    {
                        if (!Quest->TrackRewound()) return Finish(false,TEXT("clock must rewind during normal gameplay tick"));
                        if (FParse::Param(FCommandLine::Get(),TEXT("RainChapterShot")))
                            FScreenshotRequest::RequestScreenshot(TEXT("Hwagok-Track-Zero"),true,false,false,FIntRect(),true);
                        FTimerHandle Signal;
                        GetWorldTimerManager().SetTimer(Signal,FTimerDelegate::CreateWeakLambda(this,[this,Quest,Member,At,Finish]
                        {
                            At(Quest->TrackSpot(0)); InteractPressed();
                            At(Quest->TrackSpot(2)); InteractPressed();
                            if (Quest->IsTrackCleared() || !GetStageTravelHint().ToString().Contains(TEXT("운행수첩과 다르다")))
                                return Finish(false,TEXT("neither partial signal match opens the gate"));
                            At(Quest->TrackSpot(1)); InteractPressed();
                            if (!Quest->IsTrackCleared() || Quest->IsChapterEnded())
                                return Finish(false,TEXT("correct signal at 23:58 opens the gate but does not board"));
                            At(Quest->TrackSpot(4)); InteractPressed();
                            if (Quest->IsChapterEnded()) return Finish(false,TEXT("moving doors cannot be boarded"));
                            At(Quest->TrackSpot(3)); InteractPressed();
                            if (Quest->IsOnTrack(*Member) || !Quest->IsInside(*Member))
                                return Finish(false,TEXT("platform can return to the passage"));
                            At(Quest->TrackEntrance()); InteractPressed();
                            if (!Quest->IsOnTrack(*Member) || !Quest->IsTrackCleared())
                                return Finish(false,TEXT("reentry preserves solved signal"));
                            At(Quest->TrackSpot(4));
                            FTimerHandle Board;
                            GetWorldTimerManager().SetTimer(Board,FTimerDelegate::CreateWeakLambda(this,[this,Quest,Member,Finish]
                            {
                                InteractPressed();
                                const FVector Cabin=Quest->TrackSpot(5);
                                const FVector Boarded=Member->GetActorLocation();
                                if (!Quest->IsChapterEnded() || GetPawn()!=Member || FVector::Dist2D(Boarded,Cabin)>5 ||
                                    !Quest->Title().ToString().Contains(TEXT("완료")))
                                    return Finish(false,TEXT("explicit F boards the real carriage and completes chapter"));
                                FHitResult Floor;
                                if (!GetWorld()->LineTraceSingleByChannel(Floor,Cabin+FVector(0,0,30),Cabin-FVector(0,0,45),ECC_Visibility))
                                    return Finish(false,TEXT("the boarded carriage must have a solid floor"));
                                InteractPressed();
                                if (!Quest->IsChapterEnded() || FVector::Dist2D(Boarded,Member->GetActorLocation())>5)
                                    return Finish(false,TEXT("repeated F must not replay boarding"));
                                SetControlRotation(FRotator(-4,0,0));
                                FTimerHandle EndFrame;
                                GetWorldTimerManager().SetTimer(EndFrame,FTimerDelegate::CreateWeakLambda(this,[this,Finish]
                                {
                                    if (FParse::Param(FCommandLine::Get(),TEXT("RainChapterShot")))
                                        FScreenshotRequest::RequestScreenshot(TEXT("Hwagok-Chapter-One-Ending"),true,false,false,FIntRect(),true);
                                    FTimerHandle Done;
                                    GetWorldTimerManager().SetTimer(Done,FTimerDelegate::CreateWeakLambda(this,[Finish]
                                    { Finish(true,TEXT("chapter: all three earlier puzzles, clock, wrong signals, door lock, reentry, boarding, solid carriage")); }),.8f,false);
                                }),1.2f,false);
                            }),1.05f,false);
                        }),.4f,false);
                    }),3.5f,false);
                    return;
                }
                if (FParse::Param(FCommandLine::Get(),TEXT("RainSearchShot")))
                {
                    At(NearOdd); InteractPressed();
                    At(Quest->SearchEntrance()); InteractPressed();
                    if (!Quest->IsInSearch(*Member)) return Finish(false,TEXT("completed office should remain accessible"));
                    GetWorldTimerManager().ClearTimer(DoorCutTimer);
                    GetWorldTimerManager().ClearTimer(DoorRevealTimer);
                    TravelDestination.Reset();
                    SetViewTarget(Member);
                    SetControlRotation(FRotator(-3,0,0));
                    FTimerHandle Snap;
                    GetWorldTimerManager().SetTimer(Snap,FTimerDelegate::CreateWeakLambda(this,[this,Finish]
                    {
                        FScreenshotRequest::RequestScreenshot(TEXT("Hwagok-Lost-Property"),true,false,false,FIntRect(),true);
                        FTimerHandle Done;
                        GetWorldTimerManager().SetTimer(Done,FTimerDelegate::CreateWeakLambda(this,[Finish]
                        { Finish(true,TEXT("lost property: evidence, two decoys, retry, reentry, NPC delivery and live screenshot")); }),.8f,false);
                    }),1.6f,false);
                    return;
                }
                return Finish(true,TEXT("lost property: evidence, two decoys, retry, reentry, NPC delivery without fighting"));
            }
            if (FParse::Param(FCommandLine::Get(),TEXT("Rain2358Shot")))
            {
                At(Quest->LoopEntrance());
                InteractPressed();
                At(Quest->LoopSign(1)-FVector(258,0,0));
                SetControlRotation(FRotator(1,0,0));
                GetWorldTimerManager().ClearTimer(DoorCutTimer);
                GetWorldTimerManager().ClearTimer(DoorRevealTimer);
                TravelDestination.Reset();
                SetViewTarget(Member);
                FTimerHandle Snap;
                GetWorldTimerManager().SetTimer(Snap,FTimerDelegate::CreateWeakLambda(this,[this,Finish]
                {
                    const auto* CheckedQuest=ARainExitFourQuest::Find(*GetWorld());
                    const FVector Center=CheckedQuest->LoopSign(1)-FVector(221,0,0);
                    const FVector CameraOffset=PlayerCameraManager->GetCameraLocation()-Center;
                    UE_LOG(LogTemp,Display,TEXT("RAIN_CLOCK_CAMERA position=%s aim=%s pawn=%s"),*CameraOffset.ToString(),*PlayerCameraManager->GetCameraRotation().ToString(),*(GetPawn()->GetActorLocation()-Center).ToString());
                    if (FMath::Abs(CameraOffset.X)>=330. || FMath::Abs(CameraOffset.Y)>=323. ||
                        CameraOffset.Z<0. || CameraOffset.Z>260.)
                    {
                        UE_LOG(LogTemp,Warning,TEXT("RAIN_CLOCK_CAMERA outside the platform: %s"),*CameraOffset.ToString());
                        Finish(false,TEXT("clock loop camera must stay inside the platform"));
                        return;
                    }
                    FHitResult Probe;
                    const FVector Pos=PlayerCameraManager->GetCameraLocation();
                    const bool Blocked=GetWorld()->LineTraceSingleByChannel(Probe,Pos,
                        Pos+PlayerCameraManager->GetCameraRotation().Vector()*850.,ECC_Visibility,FCollisionQueryParams(SCENE_QUERY_STAT(RainClockSight),false,GetPawn()));
                    UE_LOG(LogTemp,Display,TEXT("RAIN_CLOCK_VIEW hit=%d actor=%s position=%s depth=%.1f"),Blocked,
                        *GetNameSafe(Probe.GetActor()),*Probe.ImpactPoint.ToString(),Probe.Distance);
                    FScreenshotRequest::RequestScreenshot(TEXT("Hwagok-2358-Platform"),true,false,false,FIntRect(),true);
                    FTimerHandle Done;
                    GetWorldTimerManager().SetTimer(Done,FTimerDelegate::CreateWeakLambda(this,[Finish]
                    { Finish(true,TEXT("23:58 loop: connects fragment, repeats wrong and timeout, unlocks midnight ticket")); }),.8f,false);
                }),1.5f,false);
                return;
            }
            return Finish(true,TEXT("23:58 loop: connects fragment, repeats wrong and timeout, unlocks midnight ticket"));
        }
        if (FParse::Param(FCommandLine::Get(),TEXT("RainExitFourShot")))
        {
            At(NearOdd);
            InteractPressed();
            if (!Quest->IsInside(*Member)) return Finish(false,TEXT("completed passage must remain accessible"));
            At(Quest->ChamberSpot(47));
            SetControlRotation(FRotator(-2.f,0,0));
            GetWorldTimerManager().ClearTimer(DoorCutTimer);
            GetWorldTimerManager().ClearTimer(DoorRevealTimer);
            TravelDestination.Reset();
            if (PlayerCameraManager) PlayerCameraManager->StopCameraFade();
            SetViewTarget(Member);
            FTimerHandle Snap;
            GetWorldTimerManager().SetTimer(Snap,FTimerDelegate::CreateWeakLambda(this,[this,Finish]
            {
                FScreenshotRequest::RequestScreenshot(TEXT("Hwagok-Exit-Four-Passage"),true,false,false,FIntRect(),true);
                FTimerHandle Done;
                GetWorldTimerManager().SetTimer(Done,FTimerDelegate::CreateWeakLambda(this,[Finish]
                { Finish(true,TEXT("exit four: gate, unique clues, false window, walkable room, reward and return")); }),.8f,false);
            }),1.5f,false);
            return;
        }
        return Finish(true,TEXT("exit four: gate, unique clues, false window, walkable room, reward and return"));
    }
    if (FParse::Param(FCommandLine::Get(),TEXT("RainMenuCapture")))
    {
        GetWorldTimerManager().ClearTimer(DoorCutTimer);
        GetWorldTimerManager().ClearTimer(DoorRevealTimer);
        TravelDestination.Reset();
        SetViewTarget(Member);
        if (PlayerCameraManager)
        {
            PlayerCameraManager->SetManualCameraFade(0.f,FLinearColor::Black,false);
            PlayerCameraManager->StopCameraFade();
        }
        if (!GEngine || !GEngine->GameViewport || !GEngine->GameViewport->Viewport)
            return Finish(false,TEXT("keyboard regression requires an actual game viewport"));
        const auto Escape=[this](EInputEvent Event) {
            InputKey(FInputKeyEventArgs(GEngine->GameViewport->Viewport,FInputDeviceId::CreateFromInternalId(0),
                EKeys::Escape,Event,FPlatformTime::Cycles64()));
        };
        // World timers stop with the world. Inject Escape from a ticker that also runs while paused.
        const TWeakObjectPtr<ARainPlayController> WeakSelf(this);
        const TWeakObjectPtr<APawn> WeakMember(Member);
        FTSTicker::GetCoreTicker().AddTicker(TEXT("RainMenuPauseQA"),0.f,
            [WeakSelf,WeakMember,Escape,Finish,Step=0,Elapsed=0.f,PausedAt=0.0](float Delta) mutable
        {
            auto* PC=WeakSelf.Get();
            if (!PC || !WeakMember.IsValid()) { Finish(false,TEXT("menu lost its playable character")); return false; }
            Elapsed+=Delta;
            if (Elapsed<.25f) return true;
            Elapsed=0.f;
            switch (Step++)
            {
            case 0: Escape(IE_Pressed); return true;
            case 1:
                Escape(IE_Released);
                if (PC->GetPlayMode()!=EGamePlayMode::UIMenu || !PC->bShowMouseCursor || PC->GetPawn()!=WeakMember.Get())
                { Finish(false,TEXT("Escape must open the menu without replacing the pawn")); return false; }
                if (!PC->GetWorld()->IsPaused())
                { Finish(false,TEXT("world still runs while the Escape menu is open")); return false; }
                PausedAt=PC->GetWorld()->GetTimeSeconds();
                FScreenshotRequest::RequestScreenshot(TEXT("Hwagok-Game-Menu"),true,false,false,FIntRect(),true);
                return true;
            case 2:
                if (FMath::Abs(PausedAt-PC->GetWorld()->GetTimeSeconds())>KINDA_SMALL_NUMBER)
                { Finish(false,TEXT("puzzle and combat timers must not advance behind the menu")); return false; }
                Escape(IE_Pressed);
                return true;
            default:
                Escape(IE_Released);
                Finish(PC->GetPlayMode()==EGamePlayMode::ActionCombat && !PC->bShowMouseCursor &&
                    PC->GetPawn()==WeakMember.Get() && !PC->GetWorld()->IsPaused() &&
                    PC->GetWorld()->GetTimeSeconds()>PausedAt,
                    TEXT("Escape paused game time and resumed the same pawn"));
                return false;
            }
        });
        return;
    }
    if (FParse::Param(FCommandLine::Get(), TEXT("RainFeatureCapture")))
    {
        GetWorldTimerManager().ClearTimer(DoorCutTimer);
        GetWorldTimerManager().ClearTimer(DoorRevealTimer);
        TravelDestination.Reset();
        if (PlayerCameraManager) PlayerCameraManager->StopCameraFade();

        const int32 Markers[] = { INDEX_NONE, 1, 4, 7, 11, 13, 14 };
        const TCHAR* ShotNames[] = { TEXT("Hwagok-01-Entrance"), TEXT("Hwagok-02-Courtyard-West"),
            TEXT("Hwagok-07-Courtyard-Workers"), TEXT("Hwagok-03-Courtyard-Center"), TEXT("Hwagok-04-Courtyard-East"), TEXT("Hwagok-05-Courtyard-Notes"), TEXT("Hwagok-06-Courtyard-Captain") };
        auto CaptureReady=MakeShared<bool>(true);
        for (int32 I=0; I<UE_ARRAY_COUNT(Markers); ++I)
        {
            FTimerHandle Pose;
            const int32 Index=Markers[I];
            const TCHAR* ShotName=ShotNames[I];
            const float Step=.35f+I*3.f;
            GetWorldTimerManager().SetTimer(Pose, FTimerDelegate::CreateWeakLambda(this, [this,Index,CaptureReady]
            {
                auto* Player=Cast<ARainActionCharacter>(GetPawn());
                AActor* Target=Index==INDEX_NONE ? DungeonEntrance.Get() : RainFriends::Find(*GetWorld(),Index);
                if (!Player || !Target || !CourtyardStart) { *CaptureReady=false; return; }
                const FVector Heading=Index==INDEX_NONE
                    ? (Target->GetActorLocation()-CourtyardStart->GetActorLocation()).GetSafeNormal2D()
                    : -Target->GetActorForwardVector().GetSafeNormal2D();
                FVector Stand=Target->GetActorLocation()-Heading*(Index==INDEX_NONE ? 122. : Index==11 ? 78. : 112.);
                Stand.Z=CourtyardStart->GetActorLocation().Z;
                Player->SetActorHiddenInGame(Index!=INDEX_NONE);
                Player->SetActorLocationAndRotation(Stand,Heading.Rotation(),false,nullptr,ETeleportType::ResetPhysics);
                Player->GetCharacterMovement()->StopMovementImmediately();
                SetControlRotation(FRotator(Index==INDEX_NONE?2.:-11.,Heading.Rotation().Yaw,0.));
                SetViewTarget(Player);
                if (Index==INDEX_NONE)
                {
                    ActiveFriend=INDEX_NONE;
                    if (!GetStageTravelHint().ToString().Contains(TEXT("화곡역"))) *CaptureReady=false;
                }
                else if (Index>=13)
                {
                    // These portrait positions are near the bookshop portal; frame them without triggering travel.
                    ActiveFriend=INDEX_NONE;
                    FriendLineUntil=0.f;
                }
                else
                {
                    InteractPressed();
                    if (ActiveFriend!=Index || !GetStageTravelHint().ToString().Contains(RainFriends::Line(Index).ToString()))
                    { UE_LOG(LogTemp, Warning, TEXT("RAIN_GALLERY_CAPTURE wrong NPC expected=%d actual=%d"), Index, ActiveFriend); *CaptureReady=false; }
                }
            }),Step,false);
            FTimerHandle ShotTimer;
            GetWorldTimerManager().SetTimer(ShotTimer, FTimerDelegate::CreateWeakLambda(this,[ShotName,CaptureReady]
            {
                if (*CaptureReady) FScreenshotRequest::RequestScreenshot(ShotName,true,false,false,FIntRect(),true);
            }),Step+1.7f,false);
        }
        FTimerHandle Exit;
        GetWorldTimerManager().SetTimer(Exit,FTimerDelegate::CreateWeakLambda(this,[CaptureReady]
        {
            UE_LOG(LogTemp,Display,TEXT("RAIN_RPG_QA result=%s detail=gallery entrance, four NPC interactions and two portraits"),
                *CaptureReady ? TEXT("PASS") : TEXT("FAIL"));
            FPlatformMisc::RequestExitWithStatus(false,*CaptureReady ? 0 : 1);
        }),21.5f,false);
        return;
    }
    if (FParse::Param(FCommandLine::Get(), TEXT("RainFriendCapture")))
    {
        // Photograph this live interaction after the ordinary follow camera settles.
        GetWorldTimerManager().ClearTimer(DoorCutTimer);
        GetWorldTimerManager().ClearTimer(DoorRevealTimer);
        TravelDestination.Reset();
        SetViewTarget(Member);
        const FRotator Aim=(-TowardCenter).Rotation();
        SetControlRotation(FRotator(-11.,Aim.Yaw,0.));
        if (PlayerCameraManager) PlayerCameraManager->StopCameraFade();
        FTimerHandle Shot;
        GetWorldTimerManager().SetTimer(Shot, FTimerDelegate::CreateWeakLambda(this, [this]
        {
            FriendLineUntil=GetWorld()->GetTimeSeconds()+5.f;
            FScreenshotRequest::RequestScreenshot(TEXT("Hwagok-NPC-Names"), true, false, false, FIntRect(), true);
            FTimerHandle Exit;
            GetWorldTimerManager().SetTimer(Exit, FTimerDelegate::CreateWeakLambda(this, []
            {
                UE_LOG(LogTemp, Display, TEXT("RAIN_RPG_QA result=PASS detail=friend conversation screenshot"));
                FPlatformMisc::RequestExitWithStatus(false, 0);
            }), 1.2f, false);
        }), 1.6f, false);
        return;
    }
    return Finish(true, TEXT("solo protagonist, fifteen distinct NPCs, talk, cafe resume and camera recovery"));
}
#endif
