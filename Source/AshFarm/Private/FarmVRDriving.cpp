#include "FarmVRRig.h"
#include "FarmPlayerController.h"
#include "GreylineRover.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "MotionControllerComponent.h"

void UFarmVRRig::ToggleDrive()
{
    if (bOpen || PC->IsIncapacitated() || PC->IsJetpackActive()) return;
    if (bSeatedDriver)
    {
        LeaveSeat(false);
        return;
    }

    auto* Vehicle = PC->BoardableVehicle();
    if (!Vehicle) return;
    // VR owns its crouch independently of the desktop travel component.
    CrouchInput(false, 0.f);
    auto* Move = Player->GetCharacterMovement();
    if (Move->IsCrouching()) Move->UnCrouch();
    if (Move->IsCrouching() || !Vehicle->Board(Player, true)) return;

    PC->RegisterRover(Vehicle);
    PC->RemoveJetpack();
    PC->ClearSelection();
    // Board hides the pawn for the chase camera. The tracked hands and the
    // OpenXR camera live on this pawn, so only hide the third-person meshes.
    HideBody();
    Player->SetActorHiddenInGame(false);
    Player->ConsumeMovementInputVector();
    bSeatedDriver = true;
    SeatedHead = Eyes->GetRelativeLocation();
    SeatedYaw = Eyes->GetRelativeRotation().Yaw;
    bMoveArmed = bTurnArmed = bLiftArmed = bWeaponDrawn = false;
    bRequireRelease = true;
    CrouchBlend = FlashTime = 0.f;
    Drive(0.f, FFarmTouchInput{}, false);
}

void UFarmVRRig::LeaveSeat(bool bForce)
{
    // Knockdown and vehicle destruction can already have dismounted the pawn.
    // Normal exits always require a stopped vehicle and a safe place to stand.
    if (PC->IsDriving() && !PC->Rover->Dismount())
    {
        if (!bForce) return;
        PC->Rover->Dismount(true);
    }
    bSeatedDriver = false;
    bMoveArmed = bTurnArmed = bLiftArmed = false;
    bRequireRelease = true;
    if (!IsValid(Player)) return;
    UpdateOriginHeight();
    // Keep the driver's current gaze but position their feet at the tested exit.
    AddWorldOffset((Player->GetActorLocation() - Eyes->GetComponentLocation()) * FVector(1,1,0));
}

void UFarmVRRig::Drive(float Dt, const FFarmTouchInput& Input, bool bFire)
{
    if (!bSeatedDriver || !PC->IsDriving()) return;
    auto* Vehicle = PC->Rover.Get();
    // A held stick at boarding or after tracking loss cannot move the vehicle.
    const FVector2D Stick = MoveAxis(Input.LeftStick);
    if (!Input.bLeft || bOpen) bMoveArmed = false;
    else if (Stick.IsNearlyZero()) bMoveArmed = true;
    const FVector2D Pedals = bMoveArmed ? Stick : FVector2D::ZeroVector;
    const bool bRight = Input.bRight && !bOpen;
    const bool bAim = bRight && Input.bAim;
    float Lift = 0.f;
    if (!bRight) bLiftArmed = false;
    else if (Vehicle->Aircraft())
    {
        const float Axis = float(Input.RightStick.Y);
        if (FMath::Abs(Axis) < .18f) bLiftArmed = true;
        if (bLiftArmed) Lift = float(MoveAxis({0.,Axis}).Y);
    }

    FMinimalViewInfo Cab;
    if (bAim && Vehicle->Armed())
    {
        // Use the right Touch aim direction with the same turret limits and
        // muzzle obstruction checks as the desktop gunner.
        Vehicle->CalcCamera(0.f, Cab);
        const auto Chassis = Vehicle->GetActorQuat();
        const FRotator Sight = Chassis.UnrotateVector(Cab.Rotation.Vector()).Rotation();
        const FRotator Desired = Chassis.UnrotateVector(Aim->GetForwardVector()).Rotation();
        const FRotator Delta = (Desired - Sight).GetNormalized();
        Vehicle->LookAround(float(Delta.Yaw), float(Delta.Pitch));
    }
    Vehicle->SetFlightAndFire(Lift, bFire && bAim && !bRequireRelease);
    const float Seconds = Dt / FMath::Max(.01f, UGameplayStatics::GetGlobalTimeDilation(this));
    Vehicle->Drive(Seconds, float(Pedals.Y), float(Pedals.X), FMath::IsNearlyZero(Pedals.Y));

    // Derive eye position from the same cab socket as desktop for every model.
    // Keep the horizon level, preserving all tracked head and controller motion.
    Vehicle->CalcCamera(0.f, Cab);
    const FRotator Facing(0., Vehicle->GetActorRotation().Yaw - SeatedYaw, 0.);
    SetWorldLocationAndRotation(Cab.Location - Facing.RotateVector(SeatedHead), Facing);
}
