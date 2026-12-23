#include "FarmPlayerController.h"
#include "AshFarmFoley.h"

#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "ExpeditionLoadout.h"
#include "FarmInteractable.h"
#include "FarmTerminal.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GreylineRover.h"
#include "Kismet/GameplayStatics.h"

namespace GreylineVault
{
    // Rise while still on the near side, transfer above the coping, then settle.
    // The survey and the live movement use exactly the same three spans.
    FVector Sample(FVector From, FVector To, double Crest, float T)
    {
        if (T<.35f)
            return FVector(From.X,From.Y,FMath::Lerp(From.Z,Crest,FMath::SmoothStep(0.f,.35f,T)));
        if (T>.72f)
            return FVector(To.X,To.Y,FMath::Lerp(Crest,To.Z,FMath::SmoothStep(.72f,1.f,T)));
        FVector P=FMath::Lerp(From,To,FMath::SmoothStep(.35f,.72f,T));
        P.Z=Crest;
        return P;
    }
}

bool AFarmPlayerController::SurveyWall(FVector& Landing, float& Crest) const
{
    const auto* Visitor=Cast<ACharacter>(GetPawn());
    if (!Visitor || !CanTravel() || bJetpackActive || !WalkingMovement->IsMovingOnGround()
        || WalkingMovement->IsCrouching() || WalkingMovement->bWantsToCrouch
        || HealTime>0.f || ReachTime>0.f || bTriggerHeld) return false;
    const auto* Kit=GetExpeditionLoadout();
    if (Kit && Kit->IsReloading()) return false;
    const auto* Shape=Visitor->GetCapsuleComponent();
    const double H=Shape->GetScaledCapsuleHalfHeight();
    const double R=Shape->GetScaledCapsuleRadius();
    const FVector Start=Visitor->GetActorLocation();
    const FVector Forward=ExploreArm->GetForwardVector().GetSafeNormal2D();
    const FVector Feet=Start-FVector(0,0,H);
    const auto* World=GetWorld();
    FCollisionQueryParams Query(SCENE_QUERY_STAT(TraverseWall),false,Visitor);
    const ECollisionChannel Channel=Shape->GetCollisionObjectType();
    auto Trace=[&](FHitResult& Hit,FVector A,FVector B)
    {
        return World->LineTraceSingleByChannel(Hit,A,B,Channel,Query) && !Hit.bStartPenetrating;
    };
    FHitResult Face;
    const FVector Probe=Feet+FVector(0,0,50);
    if (!Trace(Face,Probe,Probe+Forward*(R+92.)) || Face.Distance<R-4.
        || FMath::Abs(Face.ImpactNormal.Z)>.29 || -FVector::DotProduct(Face.ImpactNormal,Forward)<.82)
        return false;
    auto* Barrier=Face.GetActor();
    if (!IsValid(Barrier) || Barrier->IsA<APawn>() || Barrier->IsA<AGreylineRover>()
        || Barrier->GetClass()->ImplementsInterface(UFarmInteractable::StaticClass())
        || Face.GetComponent()->IsSimulatingPhysics()) return false;

    // Reject a high wall even if a beam or a shelf overhangs its face.
    const FVector Edge=Feet+Forward*(Face.Distance+8.);
    FHitResult Cap;
    if (!Trace(Cap,Edge+FVector(0,0,182),Edge+FVector(0,0,45)) ||
        Cap.GetActor()!=Barrier || !WalkingMovement->IsWalkable(Cap)) return false;
    const double Rise=Cap.ImpactPoint.Z-Feet.Z;
    if (Rise<53. || Rise>173.) return false;
    Crest=Cap.ImpactPoint.Z+H+13.;

    // Prefer crossing a thin parapet. For a deep ledge, require a walkable top
    // under both feet. Never pull the player across a drop or a second barrier.
    FHitResult Floor;
    auto FloorAt=[&](double Beyond)
    {
        const FVector Site=Feet+Forward*(Face.Distance+Beyond);
        return Trace(Floor,Site+FVector(0,0,Rise+10.),Site-FVector(0,0,92))
            && WalkingMovement->IsWalkable(Floor) && Floor.GetActor()
            && !Floor.GetActor()->IsA<APawn>() && !Floor.GetActor()->IsA<AGreylineRover>()
            && !Floor.GetComponent()->IsSimulatingPhysics();
    };
    const FCollisionShape Body=FCollisionShape::MakeCapsule(R,H);
    auto ClearRoute=[&]()
    {
        Landing=Floor.ImpactPoint+FVector(0,0,H+3.);
        FVector Last=Start;
        for (float Time : {.35f,.72f,1.f})
        {
            const FVector Next=GreylineVault::Sample(Start,Landing,Crest,Time);
            if (World->SweepTestByChannel(Last,Next,FQuat::Identity,Channel,Body,Query)) return false;
            Last=Next;
        }
        return true;
    };
    if (FloorAt(145.) && Floor.ImpactPoint.Z<=Feet.Z+40. && ClearRoute()) return true;

    // At a deep crate the far descent may clip its trailing edge. Only mantle
    // if this same object supports the full footprint on its walkable top.
    const double Center=R+22.;
    for (double Beyond : {Center-R, Center+R, Center})
    {
        if (!FloorAt(Beyond) || Floor.GetComponent()!=Cap.GetComponent() || Floor.Item!=Cap.Item
            || FMath::Abs(Floor.ImpactPoint.Z-Cap.ImpactPoint.Z)>8.) return false;
    }
    return ClearRoute();
}

bool AFarmPlayerController::CanVault() const
{
    FVector Landing;
    float Crest;
    return SurveyWall(Landing,Crest);
}

bool AFarmPlayerController::TryVault()
{
    if (!SurveyWall(VaultTo,VaultCrest)) return false;
    if (auto* Kit=GetExpeditionLoadout()) Kit->ExertForClimb(true);
    VaultFrom=GetPawn()->GetActorLocation();
    VaultDuration=FMath::Clamp(.48f+float(VaultCrest-VaultFrom.Z)*.002f,.58f,.87f);
    VaultPhase=0.f;
    bMovingToDestination=false;
    bSprintRequested=false;
    StopJump();
    StopAim();
    ResetShoulderAim();
    StopFire();
    AimHint=NAME_None;
    GetPawn()->ConsumeMovementInputVector();
    WalkingMovement->StopMovementImmediately();
    WalkingMovement->SetMovementMode(MOVE_Flying);
    return true;
}

void AFarmPlayerController::UpdateVault(float Dt)
{
    if (!WalkingMovement.IsValid() || !GetPawn() || WalkingMovement->GetOwner()!=GetPawn() ||
        !WalkingMovement->IsFlying() || IsIncapacitated() || (Terminal && !Terminal->GetPage().IsNone()))
    {
        EndVault();
        return;
    }
    GetPawn()->ConsumeMovementInputVector();
    WalkingMovement->StopMovementImmediately();
    const float Advance=Dt/(VaultDuration*FMath::Max(.01f,UGameplayStatics::GetGlobalTimeDilation(this)));
    const float Finish=FMath::Min(1.f,VaultPhase+Advance);
    // Hit both corners even at low frame rates. Every move is a real sweep,
    // so doors or other bodies entering the path can interrupt the climb.
    for (float Cut : {.35f,.72f,1.f})
    {
        if (VaultPhase>=Cut) continue;
        const float Previous=VaultPhase;
        VaultPhase=FMath::Min(Cut,Finish);
        FHitResult Hit;
        const FVector Point=GreylineVault::Sample(VaultFrom,VaultTo,VaultCrest,VaultPhase);
        GetPawn()->SetActorLocation(Point,true,&Hit,ETeleportType::None);
        if (Hit.bBlockingHit || !GetPawn()->GetActorLocation().Equals(Point,1.)) { EndVault(); return; }
        if (Previous < .35f && VaultPhase >= .35f)
            UAshFarmFoley::Play(this,"VaultPush",.48f);
        if (VaultPhase>=Finish) break;
    }
    if (VaultPhase>=1.f)
    {
        // The final sweep leaves only 3 cm for CharacterMovement to settle.
        UAshFarmFoley::Play(this,"VaultLand",.45f);
        EndVault();
    }
}

void AFarmPlayerController::EndVault()
{
    if (!IsVaulting()) return;
    VaultDuration=VaultPhase=0.f;
    NextAimCheck=0;
    if (WalkingMovement.IsValid() && WalkingMovement->IsFlying())
    {
        WalkingMovement->StopMovementImmediately();
        WalkingMovement->SetMovementMode(MOVE_Falling);
    }
    StowHands();
}
