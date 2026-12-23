#include "FarmPlayerController.h"

#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "FarmTerminal.h"
#include "ExpeditionLoadout.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GreylineJetpack.h"
#include "Kismet/GameplayStatics.h"

namespace FarmTravel
{
    constexpr float CruiseMps[] = {8.f,16.f,30.f,55.f,90.f};
    constexpr float CeilingCm = 35000.f;
}

bool AFarmPlayerController::CanTravel() const
{
    return WalkingMovement.IsValid() && WalkingMovement->GetOwner()==GetPawn()
        && ExploreArm.IsValid() && !IsDriving() && !bBuildMode && !bKitMenu && !IsIncapacitated() && !IsVaulting()
        && (!Terminal || Terminal->GetPage().IsNone());
}

void AFarmPlayerController::BeginTravel()
{
    auto* Visitor = Cast<ACharacter>(GetPawn());
    if (!Visitor) return;
    WalkingMovement = Visitor->GetCharacterMovement();
    SavedWalkSpeed = WalkingMovement->MaxWalkSpeed;
    // The top-down template enables a plane constraint. Release it for the
    // whole excursion so ordinary jumps and unpowered descents stay physical.
    bSavedConstrainToPlane = WalkingMovement->bConstrainToPlane || PendingPlaneRestore==WalkingMovement;
    if (PendingPlaneRestore==WalkingMovement) PendingPlaneRestore.Reset();
    WalkingMovement->SetPlaneConstraintEnabled(false);
}

void AFarmPlayerController::ApplyTravelView()
{
    if (Jetpack.IsValid()) Jetpack->SetFirstPerson(bFirstPerson);
    if (!WalkingMovement.IsValid()) return;
    const float Walk = bFirstPerson ? FMath::Min(SavedWalkSpeed,320.f) : SavedWalkSpeed;
    WalkingMovement->MaxWalkSpeed = bStaggered ? Walk * .52f :
        bSprinting && !bJetpackActive ? FMath::Max(Walk,900.f) : Walk;
}

void AFarmPlayerController::RemoveJetpack()
{
    if (Jetpack.IsValid()) Jetpack->Destroy();
    Jetpack.Reset();
}

void AFarmPlayerController::EndTravel()
{
    EndVault();
    if (bJetpackActive) StopFlight(false);
    RemoveJetpack();
    StopJump();
    if (WalkingMovement.IsValid())
    {
        WalkingMovement->MaxWalkSpeed = SavedWalkSpeed;
        // Returning to overhead during an unpowered fall must not suspend gravity.
        if (bSavedConstrainToPlane && WalkingMovement->IsFalling())
            PendingPlaneRestore = WalkingMovement;
        else WalkingMovement->SetPlaneConstraintEnabled(bSavedConstrainToPlane);
    }
    WalkingMovement.Reset();
    bStaggered = false;
    bSprinting = bSprintRequested = bAscendRequested = bDescendRequested = false;
}

void AFarmPlayerController::HandleJump()
{
    if (!CanTravel() || bJetpackActive || !WalkingMovement->IsMovingOnGround()) return;
    bMovingToDestination = false;
    const FVector Forward=ExploreArm->GetForwardVector().GetSafeNormal2D();
    if ((IsInputKeyDown(EKeys::W) || FVector::DotProduct(GetPawn()->GetLastMovementInputVector(),Forward)>.4) && TryVault())
        return;
    if (auto* Visitor = Cast<ACharacter>(GetPawn()); Visitor && Visitor->CanJump())
    {
        Visitor->Jump();
        if (auto* Kit = GetExpeditionLoadout()) Kit->ExertForClimb(false);
    }
}

void AFarmPlayerController::StopJump()
{
    if (WalkingMovement.IsValid())
        if (auto* Visitor = Cast<ACharacter>(WalkingMovement->GetOwner())) Visitor->StopJumping();
}

void AFarmPlayerController::HandleSpace()
{
    if (IsDriving()) bBrakeRequested = true;
    else if (bJetpackActive && CanTravel()) bAscendRequested = true;
}

void AFarmPlayerController::HandleSprint()
{
    if (bSprintBlocked || !CanTravel()) return;
    if (!bJetpackActive)
        if (const auto* Kit = GetExpeditionLoadout(); Kit && Kit->IsExhausted()) return;
    StopAim();
    bSprintRequested = true;
}

void AFarmPlayerController::ReleaseSprint()
{
    bSprintBlocked = false;
    bSprintRequested = false;
}

void AFarmPlayerController::HandleDescend()
{
    bDescendRequested = bJetpackActive && CanTravel();
}

float AFarmPlayerController::GetJetpackCruiseMps() const
{
    return FarmTravel::CruiseMps[Gear-1];
}

void AFarmPlayerController::SelectGear(int32 Number)
{
    if (bKitMenu)
    {
        if (Number>=1 && Number<=4) ChooseSlot(Number-1);
        return;
    }
    if (!CanTravel()) return;
    if (!bJetpackActive)
    {
        if (Number>=1 && Number<=4) ChooseSlot(Number-1);
        return;
    }
    Number = FMath::Clamp(Number, 1, int32(UE_ARRAY_COUNT(FarmTravel::CruiseMps)));
    if (Gear==Number) return;
    Gear = Number;
    if (Terminal) Terminal->Refresh();
}

void AFarmPlayerController::ToggleJetpack()
{
    if (IsFarmVR()) return;
    if (IsDriving() || bBuildMode || (Terminal && !Terminal->GetPage().IsNone())) return;
    if (bJetpackActive)
    {
        StopFlight(false);
        return;
    }
    if (!Exploring()) FarmExplore();
    auto* Visitor = Cast<ACharacter>(GetPawn());
    if (!Visitor || !CanTravel()) return;
    auto* Move = WalkingMovement.Get();
    if (!Move->IsMovingOnGround() && !Move->IsFalling()) return;

    if (!Jetpack.IsValid()) Jetpack = AGreylineJetpack::Install(Visitor);
    if (!Jetpack.IsValid()) return;
    StopFire();
    StopAim();
    ResetShoulderAim();
    bMovingToDestination = false;
    ClearSelection();
    AimHint = NAME_None;
    StopJump();
    TakeoffTime = Move->IsMovingOnGround() ? .36f : 0.f;
    SavedFlySpeed = Move->MaxFlySpeed;
    SavedAirBrake = Move->BrakingDecelerationFlying;
    // The walking camera uses an unbounded lag spring. At 90 m/s the
    // character could leave the frame before the boom caught up.
    SavedFlightCameraLagLimit = ExploreArm->CameraLagMaxDistance;
    ExploreArm->CameraLagMaxDistance = SavedFlightCameraLagLimit > 0.f
        ? FMath::Min(SavedFlightCameraLagLimit, 38.f) : 38.f;
    Move->MaxFlySpeed = 12000.f;
    Move->BrakingDecelerationFlying = 0.f;
    Move->StopMovementImmediately();
    Move->SetMovementMode(MOVE_Flying);
    bJetpackActive = true;
    ApplyTravelView();
    Jetpack->SetFlying(true);
    if (Terminal) Terminal->Refresh();
}

void AFarmPlayerController::StopFlight(bool bLanded)
{
    bJetpackActive = bSprinting = bSprintRequested = bAscendRequested = bDescendRequested = false;
    TakeoffTime = HeightAboveGround = 0.f;
    FlightInput = FVector::ZeroVector;
    if (ExploreArm.IsValid()) ExploreArm->CameraLagMaxDistance = SavedFlightCameraLagLimit;
    if (Jetpack.IsValid()) Jetpack->SetFlying(false,bLanded);
    if (auto* Move = WalkingMovement.Get())
    {
        Move->MaxFlySpeed = SavedFlySpeed;
        Move->BrakingDecelerationFlying = SavedAirBrake;
        // No horizontal boost carries over into a jump, fall or free landing.
        Move->StopMovementImmediately();
        Move->SetMovementMode(bLanded ? MOVE_Walking : MOVE_Falling);
    }
    ApplyTravelView();
    if (Terminal) Terminal->Refresh();
}

void AFarmPlayerController::UpdateTravel(float DeltaSeconds)
{
    const bool bControl = CanTravel();
    const auto* Kit = GetExpeditionLoadout();
    const bool bLanding = !bJetpackActive && Kit && Kit->IsStaggered();
    const bool bFast = bControl && bSprintRequested && !bAiming && !bLanding &&
        (bJetpackActive || !Kit || !Kit->IsExhausted());
    if (bFast!=bSprinting || bLanding!=bStaggered)
    {
        bStaggered = bLanding;
        bSprinting = bFast;
        ApplyTravelView();
        if (Terminal) Terminal->Refresh();
    }
    if (bJetpackActive)
    {
        if (!bControl)
        {
            FlightInput = FVector::ZeroVector;
            TakeoffTime = 0.f;
            WalkingMovement->StopMovementImmediately();
        }
        Fly(DeltaSeconds, bControl ? float(int32(bAscendRequested)-int32(bDescendRequested)) : 0.f);
    }
    FlightInput = FVector::ZeroVector;
    bSprintRequested = bAscendRequested = bDescendRequested = false;
}

void AFarmPlayerController::Fly(float DeltaSeconds, float Vertical)
{
    auto* Visitor = CastChecked<ACharacter>(GetPawn());
    auto* Move = WalkingMovement.Get();
    const auto* Capsule = Visitor->GetCapsuleComponent();
    const FVector Centre = Visitor->GetActorLocation();
    const float Scale = FMath::Max(.01f, UGameplayStatics::GetGlobalTimeDilation(GetWorld()));
    const float Dt = DeltaSeconds / Scale;
    Visitor->ConsumeMovementInputVector();
    if (!Jetpack.IsValid() || !Move->IsFlying())
    {
        StopFlight(false);
        return;
    }

    // Read actual clearance below the capsule, including bridge decks and
    // roofs. Crossing a roof edge only changes the gauge, never the position.
    FHitResult Floor;
    FCollisionQueryParams GroundQuery(SCENE_QUERY_STAT(JetpackAltitude), false, Visitor);
    GroundQuery.AddIgnoredActor(Jetpack.Get());
    const bool bGround = GetWorld()->LineTraceSingleByChannel(Floor,Centre,Centre-FVector(0,0,120000),ECC_Pawn,GroundQuery);
    const double FeetZ = Centre.Z - Capsule->GetScaledCapsuleHalfHeight();
    HeightAboveGround = float(FMath::Max(0., FeetZ - (bGround ? Floor.ImpactPoint.Z : 0.)));
    if (Vertical!=0.f) TakeoffTime = 0.f;
    float Climb = Vertical * 1350.f;
    if (TakeoffTime>0.f)
    {
        Climb = 300.f * FMath::Min(1.f, TakeoffTime / FMath::Max(Dt,.001f));
        TakeoffTime = FMath::Max(0.f, TakeoffTime-Dt);
    }
    if (Climb>0.f)
    {
        const float Remaining = FMath::Max(0.f,FarmTravel::CeilingCm-HeightAboveGround);
        Climb = FMath::Min(Climb, Remaining / FMath::Max(Dt,.001f));
    }
    if (Climb<0.f && bGround && Move->IsWalkable(Floor))
    {
        const float Slope = Capsule->GetScaledCapsuleRadius() * (1.f/float(Floor.ImpactNormal.Z)-1.f);
        const float Gap = HeightAboveGround - Slope;
        if (Gap<=6.f)
        {
            StopFlight(true);
            return;
        }
        Climb = FMath::Max(Climb, -FMath::Max(100.f, Gap*5.f));
    }

    // Keep separate horizontal and vertical demand. CharacterMovement's
    // flying mode performs the normal capsule sweep and slide on each tick.
    const FVector Direction = FlightInput.GetSafeNormal2D();
    const float Cruise = GetJetpackCruiseMps() * 100.f * (bSprinting ? 1.25f : 1.f);
    FVector Horizontal = Move->Velocity * Scale;
    Horizontal.Z = 0.;
    const float Acceleration = Direction.IsZero() ? 82000.f : 31500.f;
    Horizontal = FMath::VInterpConstantTo(Horizontal, Direction * Cruise, Dt, Acceleration);
    Move->Velocity = (Horizontal + FVector(0,0,Climb)) / Scale;
    if (!Direction.IsZero())
    {
        const FRotator Face(0,Direction.Rotation().Yaw,0);
        Visitor->SetActorRotation(FMath::RInterpTo(Visitor->GetActorRotation(), Face, Dt, 12.f));
    }
    Jetpack->SetThrust(Climb/1350.f, bSprinting && !Direction.IsZero());
}
