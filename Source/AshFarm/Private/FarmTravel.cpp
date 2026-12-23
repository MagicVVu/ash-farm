#include "FarmPlayerController.h"
#include "AshFarmFoley.h"

#include "Camera/CameraComponent.h"
#include "CharacterAppearanceComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "FarmTerminal.h"
#include "FarmVRRig.h"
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
    constexpr float VRCruiseMps[] = {2.5f,4.2f,7.f,11.f,16.f};
    static_assert(UE_ARRAY_COUNT(VRCruiseMps)==UE_ARRAY_COUNT(CruiseMps));
    constexpr float VRClimbCmPerSec = 200.f;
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
    StandingHalfHeight = Visitor->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    WalkingMovement->GetNavAgentPropertiesRef().bCanCrouch = true;
    WalkingMovement->SetCrouchedHalfHeight(65.f);
    WalkingMovement->MaxWalkSpeedCrouched = 155.f;
    Visitor->OnCharacterMovementUpdated.AddUniqueDynamic(this, &AFarmPlayerController::UpdateStance);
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
        if (auto* Visitor = Cast<ACharacter>(WalkingMovement->GetOwner()))
        {
            Visitor->OnCharacterMovementUpdated.RemoveDynamic(this, &AFarmPlayerController::UpdateStance);
            Visitor->UnCrouch();
            if (auto* Appearance=Visitor->FindComponentByClass<UCharacterAppearanceComponent>())
                Appearance->SetCrouchPose(false,0.f);
        }
        WalkingMovement->MaxWalkSpeed = SavedWalkSpeed;
        // Returning to overhead during an unpowered fall must not suspend gravity.
        if (bSavedConstrainToPlane && WalkingMovement->IsFalling())
            PendingPlaneRestore = WalkingMovement;
        else WalkingMovement->SetPlaneConstraintEnabled(bSavedConstrainToPlane);
    }
    WalkingMovement.Reset();
    CrouchProgress = StepOffsetZ = 0.f;
    bStaggered = false;
    bSprinting = bSprintRequested = bAscendRequested = bDescendRequested = false;
}

void AFarmPlayerController::HandleJump()
{
    if (!CanTravel() || bJetpackActive || !WalkingMovement->IsMovingOnGround()) return;
    if (WalkingMovement->IsCrouching() || WalkingMovement->bWantsToCrouch) return;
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
    if (WalkingMovement->IsCrouching() || WalkingMovement->bWantsToCrouch) return;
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

void AFarmPlayerController::BeginCrouch()
{
    if (!CanTravel() || bJetpackActive || !WalkingMovement->IsMovingOnGround()) return;
    auto* Visitor = CastChecked<ACharacter>(GetPawn());
    bMovingToDestination = bSprinting = bSprintRequested = false;
    ApplyTravelView();
    Visitor->Crouch();
}

void AFarmPlayerController::ReleaseCrouch()
{
    // CharacterMovement retries the standing capsule each frame under a low roof.
    if (WalkingMovement.IsValid() && WalkingMovement->bWantsToCrouch)
        CastChecked<ACharacter>(WalkingMovement->GetOwner())->UnCrouch();
}

bool AFarmPlayerController::StandForTravel()
{
    ReleaseCrouch();
    if (!WalkingMovement.IsValid() || !WalkingMovement->IsCrouching()) return true;
    // Boarding and takeoff change movement mode immediately. Test clearance
    // before disabling walking or restoring the farm's plane constraint.
    WalkingMovement->UnCrouch();
    if (!WalkingMovement->IsCrouching()) return true;
    if (Terminal) Terminal->Notify(TEXT("Move into the open to stand up"));
    return false;
}

void AFarmPlayerController::UpdateStance(float DeltaSeconds, FVector, FVector)
{
    if (!WalkingMovement.IsValid() || !ExploreArm.IsValid() || IsDriving()) return;
    auto* Visitor = CastChecked<ACharacter>(WalkingMovement->GetOwner());
    const bool Crouched = WalkingMovement->IsCrouching();
    if (Crouched || CrouchProgress>0.f)
    {
        if (auto* Appearance=Visitor->FindComponentByClass<UCharacterAppearanceComponent>())
            Appearance->SetCrouchPose(Crouched,float(Visitor->GetVelocity().Size2D()));
    }
    // The capsule changes height in a single movement update. Cancel that
    // displacement before blending the eye from 164 cm to 110 cm above ground.
    const float Dt=DeltaSeconds/FMath::Max(.01f,UGameplayStatics::GetGlobalTimeDilation(this));
    CrouchProgress=FMath::Clamp(CrouchProgress+(Crouched ? 1.f : -1.f)*Dt/.21f,0.f,1.f);
    const float Shift=StandingHalfHeight-Visitor->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    const double Base=bFirstPerson ? EyeOffsetZ+StepOffsetZ : ShoulderOffsetZ;
    ExploreArm->TargetOffset.Z=Base+Shift-54.f*FMath::SmoothStep(0.f,1.f,CrouchProgress);
}

void AFarmPlayerController::HandleDescend()
{
    bDescendRequested = bJetpackActive && CanTravel();
}

float AFarmPlayerController::GetJetpackCruiseMps() const
{
    return IsFarmVR() ? FarmTravel::VRCruiseMps[Gear-1] : FarmTravel::CruiseMps[Gear-1];
}

void AFarmPlayerController::SelectGear(int32 Number)
{
    auto* Kit=GetExpeditionLoadout();
    if (bKitMenu || (Kit && Kit->GetHeldCount()>0 && !bJetpackActive && !IsDriving()))
    {
        if (Number>=1 && Number<=2) ChooseSlot(Number-1);
        return;
    }
    if (!CanTravel()) return;
    if (!bJetpackActive)
    {
        if (Number>=1 && Number<=2) ChooseSlot(Number-1);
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
    if (!WalkingMovement->IsMovingOnGround() && !WalkingMovement->IsFalling()) return;
    if (StandForTravel()) StartFlight(Visitor);
}

void UFarmVRRig::ToggleFlight()
{
    if (PC->IsJetpackActive())
    {
        PC->StopFlight(false);
    }
    else
    {
        if (bOpen || PC->GetPawn() != Player.Get() || !PC->HasFieldControl()) return;
        auto* Move = Player->GetCharacterMovement();
        if (!Move->IsMovingOnGround() && !Move->IsFalling()) return;
        CrouchInput(false, 0.f);
        if (Move->IsCrouching())
        {
            Move->UnCrouch();
            if (Move->IsCrouching()) return;
            UpdateOriginHeight();
        }
        PC->StartFlight(Player);
        if (!PC->IsJetpackActive()) return;
        PC->Gear = 2;
    }
    bMoveArmed = bLiftArmed = false;
    bRequireRelease = true;
}

void AFarmPlayerController::StartFlight(ACharacter* Visitor)
{
    if (!Jetpack.IsValid()) Jetpack = AGreylineJetpack::Install(Visitor);
    if (!Jetpack.IsValid()) return;
    auto* Move = Visitor->GetCharacterMovement();
    StopFire();
    StopAim();
    ResetShoulderAim();
    bMovingToDestination = false;
    ClearSelection();
    AimHint = NAME_None;
    StopJump();
    const bool bVR = IsFarmVR();
    TakeoffTime = Move->IsMovingOnGround() ? (bVR ? .5f : .36f) : 0.f;
    SavedFlySpeed = Move->MaxFlySpeed;
    SavedAirBrake = Move->BrakingDecelerationFlying;
    if (bVR)
    {
        // The rig owns walking and eye height. Only borrow its capsule in flight.
        WalkingMovement = Move;
        Jetpack->SetFirstPerson(true);
    }
    else
    {
        // At 90 m/s the desktop character could outrun the camera boom.
        SavedFlightCameraLagLimit = ExploreArm->CameraLagMaxDistance;
        ExploreArm->CameraLagMaxDistance = SavedFlightCameraLagLimit > 0.f
            ? FMath::Min(SavedFlightCameraLagLimit, 38.f) : 38.f;
    }
    Move->MaxFlySpeed = 12000.f;
    Move->BrakingDecelerationFlying = 0.f;
    Move->StopMovementImmediately();
    Move->SetMovementMode(MOVE_Flying);
    bJetpackActive = true;
    if (!bVR) ApplyTravelView();
    Jetpack->SetFlying(true);
    UAshFarmFoley::Play(this,"JetStart",.48f);
    if (Terminal) Terminal->Refresh();
}

void AFarmPlayerController::StopFlight(bool bLanded)
{
    if (bJetpackActive && !IsIncapacitated())
    {
        UAshFarmFoley::Play(this,"JetStop",.34f);
        if (bLanded) UAshFarmFoley::Play(this,"LandLight",.29f);
    }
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
    if (IsFarmVR())
    {
        WalkingMovement.Reset();
        RemoveJetpack();
    }
    else ApplyTravelView();
    if (Terminal) Terminal->Refresh();
}

void UFarmVRRig::Fly(float Dt, FVector2D Stick, float Height)
{
    if (!PC->IsJetpackActive()) return;
    auto* Move = PC->WalkingMovement.Get();
    if (!Move || Move->GetOwner() != Player.Get() || PC->GetPawn() != Player.Get() || PC->IsIncapacitated())
    {
        PC->StopFlight(false);
        return;
    }
    if (!bFocused || bTouchingWall || bOpen)
    {
        // On focus loss, cancel the launch pulse and hover until sticks recenter.
        PC->TakeoffTime = 0.f;
        Move->StopMovementImmediately();
        bMoveArmed = bLiftArmed = false;
        return;
    }
    const FVector2D Input = MoveAxis(Stick);
    if (Input.IsNearlyZero()) bMoveArmed = true;
    if (FMath::Abs(Height) < .22f) bLiftArmed = true;
    const FRotator Yaw(0, Eyes->GetComponentRotation().Yaw, 0);
    const bool bForward = bMoveArmed && bAccelerate && Input.Y>=-.18;
    // The trigger supplies forward thrust even with the stick centred.
    // Keep lateral steering and let a deliberate pull back cancel the boost.
    const FVector Demand = bForward ? FVector(1.,Input.X,0.).GetSafeNormal()*1.5 :
        FVector(Input.Y, Input.X, 0);
    PC->FlightInput = bMoveArmed ? Yaw.RotateVector(Demand) : FVector::ZeroVector;
    const float Lift = FMath::Sign(Height) * FMath::Clamp((FMath::Abs(Height) - .30f) / .70f, 0.f, 1.f);
    PC->Fly(Dt, bLiftArmed ? Lift : 0.f);
    PC->FlightInput = FVector::ZeroVector;
}

void AFarmPlayerController::UpdateTravel(float DeltaSeconds)
{
    const bool bControl = CanTravel();
    const auto* Kit = GetExpeditionLoadout();
    const bool bLanding = !bJetpackActive && Kit && Kit->IsStaggered();
    const bool bFast = bControl && bSprintRequested && !bAiming && !bLanding &&
        !WalkingMovement->IsCrouching() && !WalkingMovement->bWantsToCrouch &&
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
    const bool bVR = IsFarmVR();
    const float ClimbSpeed = bVR ? FarmTravel::VRClimbCmPerSec : 1350.f;
    float Climb = Vertical * ClimbSpeed;
    if (TakeoffTime>0.f)
    {
        Climb = (bVR ? 150.f : 300.f) * FMath::Min(1.f, TakeoffTime / FMath::Max(Dt,.001f));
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
    const float Demand = bVR ? float(FlightInput.Size2D()) : (bSprinting ? 1.25f : 1.f);
    const float Cruise = GetJetpackCruiseMps() * 100.f * Demand;
    FVector Horizontal = Move->Velocity * Scale;
    Horizontal.Z = 0.;
    const float Acceleration = bVR ? (Direction.IsZero() ? 3200.f : Demand>1.f ? 2000.f : 1050.f) :
        (Direction.IsZero() ? 82000.f : 31500.f);
    Horizontal = FMath::VInterpConstantTo(Horizontal, Direction * Cruise, Dt, Acceleration);
    Move->Velocity = (Horizontal + FVector(0,0,Climb)) / Scale;
    // Rotating the parent capsule would orbit an off-centre headset.
    if (!bVR && !Direction.IsZero())
    {
        const FRotator Face(0,Direction.Rotation().Yaw,0);
        Visitor->SetActorRotation(FMath::RInterpTo(Visitor->GetActorRotation(), Face, Dt, 12.f));
    }
    Jetpack->SetThrust(Climb/ClimbSpeed, (bVR ? Demand>1.f : bSprinting) && !Direction.IsZero());
}
