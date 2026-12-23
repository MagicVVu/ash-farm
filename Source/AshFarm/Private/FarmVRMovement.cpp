#include "FarmVRRig.h"
#include "FarmPlayerController.h"
#include "FarmVRPanel.h"
#include "FarmSeason.h"
#include "ExpeditionLoadout.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HeadMountedDisplayFunctionLibrary.h"
#include "Kismet/GameplayStatics.h"
#include "MotionControllerComponent.h"

FVector2D UFarmVRRig::MoveAxis(FVector2D Stick)
{
    const double Magnitude = Stick.Size();
    constexpr double DeadZone = .18;
    if (Magnitude <= DeadZone) return FVector2D::ZeroVector;
    return Stick/Magnitude * FMath::Min(1., (Magnitude-DeadZone)/(1.-DeadZone));
}

float UFarmVRRig::Snap(float Axis)
{
    if (FMath::Abs(Axis) < .3f) bTurnArmed = true;
    if (!bTurnArmed || FMath::Abs(Axis) < .72f) return 0.f;
    bTurnArmed = false;
    return Axis > 0.f ? 30.f : -30.f;
}

void UFarmVRRig::Turn(float Degrees)
{
    if (Degrees == 0.f) return;
    // Rotate around the real user, not the centre of their play area.
    const FVector Pivot = Eyes->GetComponentLocation();
    AddWorldRotation(FRotator(0, Degrees, 0));
    AddWorldOffset(Pivot - Eyes->GetComponentLocation());
}

void UFarmVRRig::Walk(FVector2D Stick)
{
    const FVector2D Input = MoveAxis(Stick);
    if (Input.IsNearlyZero()) bMoveArmed = true;
    if (!bMoveArmed || Input.IsNearlyZero()) return;
    const FRotator Yaw(0, Eyes->GetComponentRotation().Yaw, 0);
    Player->AddMovementInput(Yaw.RotateVector(FVector(Input.Y, Input.X, 0)).GetSafeNormal(), Input.Size());
}

void UFarmVRRig::CrouchInput(bool bEnabled, float Squeeze)
{
    auto* Move = Player->GetCharacterMovement();
    if (!bEnabled || Squeeze <= .32f)
    {
        // After a panel or tracking interruption, wait for a neutral grip.
        bCrouchArmed = bEnabled;
        if (Move->bWantsToCrouch) Player->UnCrouch();
    }
    else if (bCrouchArmed && Squeeze >= .60f && Move->IsMovingOnGround())
    {
        bCrouchArmed = false;
        Player->Crouch();
    }
}

void UFarmVRRig::UpdateCrouch(float DeltaSeconds, FVector, FVector)
{
    // Follow the actual capsule after movement. CharacterMovement retries
    // standing on release until there is clearance above the player's head.
    const bool bLow = Player->GetCharacterMovement()->IsCrouching();
    if (!bLow && CrouchBlend <= 0.f) return;
    const float Dt = DeltaSeconds / FMath::Max(.01f, UGameplayStatics::GetGlobalTimeDilation(this));
    CrouchBlend = FMath::Clamp(CrouchBlend + (bLow ? 1.f : -1.f) * Dt / .24f, 0.f, 1.f);
    UpdateOriginHeight();
}

void UFarmVRRig::AlignBody()
{
    const FVector Foot = Player->GetActorLocation();
    const FVector Offset = (Eyes->GetComponentLocation()-Foot) * FVector(1,1,0);
    if (!bCentered || Offset.SizeSquared() > FMath::Square(180.))
    {
        // Initial stage origin and runtime room recenter must never teleport the pawn.
        AddWorldOffset(-Offset);
        bCentered = true;
        return;
    }
    if (Offset.SizeSquared() > 1.)
    {
        // Sweep physical steps, keeping the head still in world space. A wall may
        // stop the capsule. Fade instead of forcing the HMD back through the room.
        Player->AddActorWorldOffset(Offset, true);
        AddWorldOffset(Foot-Player->GetActorLocation());
    }
    const bool bBlocked = FVector::DistSquared2D(Eyes->GetComponentLocation(), Player->GetActorLocation()) >
        FMath::Square(27.);
    if (bBlocked != bTouchingWall && PC->PlayerCameraManager)
    {
        PC->PlayerCameraManager->StartCameraFade(bBlocked ? 0.f : 1.f, bBlocked ? 1.f : 0.f,
            .12f, FLinearColor::Black, false, bBlocked);
    }
    bTouchingWall = bBlocked;
}

bool UFarmVRRig::Step(float Dt, bool bStereoOnly)
{
    if (!IsValid(Player) || !PC) return false;
    // Main installs the farm after BeginPlay. Scan after the world starts.
    if (!bSignsReady && GetWorld()->HasBegunPlay()) InstallStationSigns();
    // A standalone Quest may suspend stereo while asleep. Keep the rig and
    // let the focus checks below disarm controls until tracking resumes.
    const bool bStereo = StereoActive(*PC);
    if (bStereo || bStereoOnly) StereoLostAt = -1.;
    else if (StereoLostAt < 0.) StereoLostAt = FPlatformTime::Seconds();
    else if (FPlatformTime::Seconds() - StereoLostAt >= 3.) return false;
    BodyScan -= Dt;
    if (BodyScan <= 0.f)
    {
        HideBody();
        UpdateOriginHeight();
        BodyScan = .5f;
    }
    bool bUsesFocus = false, bHasFocus = false;
    UHeadMountedDisplayFunctionLibrary::GetVRFocusState(bUsesFocus, bHasFocus);
    const auto* Season = GetWorld()->GetGameState<AFarmSeason>();
    const bool bFinished = Season && !Season->Result.IsNone();
    bFocused = (!bUsesFocus || bHasFocus) && bStereo &&
        UHeadMountedDisplayFunctionLibrary::HasValidTrackingPosition() && (bFinished || !PC->IsIncapacitated());
    if (bFocused && !bFinished) AlignBody();
    const bool bControls = bFocused && !bTouchingWall;
    const bool bLeft = bControls && Left->IsTracked();
    const bool bRight = bControls && Right->IsTracked() && Aim->IsTracked();
    if (!bControls)
    {
        SetPanel(false);
        bTurnArmed = bMoveArmed = false;
    }

    // UE 5.8 OpenXR registers native Touch keys before PIE. The farm's desktop
    // mapping context is local to the flat viewport and remains unmodified.
    const float Trigger = PC->GetInputAnalogKeyState(EKeys::OculusTouch_Right_Trigger_Axis);
    const bool bWasDown = bTrigger;
    bTrigger = bRight && Trigger >= (bTrigger ? .30f : .65f);
    if (!bRight || PC->WasInputKeyJustPressed(EKeys::OculusTouch_Right_B_Click))
    {
        SetPanel(false);
        bRequireRelease = true;
    }
    else if (PC->WasInputKeyJustPressed(EKeys::OculusTouch_Right_A_Click))
        SetPanel(!bOpen);

    if (bFinished && bRight && !bResultShown)
    {
        SetPanel(false);
        SetPanel(true);
        bResultShown = bOpen;
    }
    CrouchInput(bLeft && !bOpen && !bFinished, PC->GetInputAnalogKeyState(EKeys::OculusTouch_Left_Grip_Axis));
    if (bOpen)
    {
        bMoveArmed = bTurnArmed = false;
        if (Panel->TravelRequested())
        {
            AdvanceTransfer(Dt);
            return true;
        }
        RefreshIn -= Dt;
        if (RefreshIn <= 0.f)
        {
            if (!Panel->StillInRange(Player))
            {
                SetPanel(false);
                return true;
            }
            Panel->RefreshPanel(PC);
            RefreshIn = .12f;
        }
    }
    else if (!bFinished)
    {
        if (bRight) Turn(Snap(PC->GetInputAnalogKeyState(EKeys::OculusTouch_Right_Thumbstick_X)));
        else bTurnArmed = false;
        if (bLeft)
            Walk(FVector2D(PC->GetInputAnalogKeyState(EKeys::OculusTouch_Left_Thumbstick_X),
                PC->GetInputAnalogKeyState(EKeys::OculusTouch_Left_Thumbstick_Y)));
        else bMoveArmed = false;
    }

    auto* Kit = PC->GetExpeditionLoadout();
    const bool bDraw = bRight && !bOpen && !bFinished && Kit &&
        PC->GetInputAnalogKeyState(EKeys::OculusTouch_Right_Grip_Axis) >= (bWeaponDrawn ? .32f : .60f);
    if (bDraw != bWeaponDrawn) bRequireRelease = true;
    bWeaponDrawn = bDraw;
    if (bLeft && Kit && !bOpen && !bFinished)
    {
        if (PC->WasInputKeyJustPressed(EKeys::OculusTouch_Left_X_Click) && Kit->Cycle(1))
            bRequireRelease = true;
        if (PC->WasInputKeyJustPressed(EKeys::OculusTouch_Left_Y_Click) && Kit->Reload())
            bRequireRelease = true;
    }
    if (bRight && Trigger < .30f) bRequireRelease = false;
    const bool bPressed = bTrigger && !bWasDown && !bRequireRelease;
    FlashTime = FMath::Max(0.f, FlashTime - Dt);
    if (bWeaponDrawn && bTrigger && !bRequireRelease)
    {
        const auto Slot = Kit->GetWeapon();
        const bool bRepeat = Slot == EFieldWeapon::Rifle || Slot == EFieldWeapon::Laser;
        if ((bPressed || bRepeat) && Kit->Fire()) FlashTime = .05f;
    }
    UpdateRay(bRight && (!bFinished || bOpen), bPressed, !bTrigger);
    UpdateHands(bLeft, bRight);
    return true;
}
