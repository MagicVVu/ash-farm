#include "FarmVRRig.h"
#include "FarmPlayerController.h"
#include "FarmVRPanel.h"
#include "FarmSeason.h"
#include "ExpeditionLoadout.h"
#include "GreylineRover.h"
#include "Components/TextRenderComponent.h"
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

void UFarmVRRig::HapticPulse(float Strength, float Duration)
{
    if (Duration <= 0.f) return;
    HapticTime = Duration;
    if (PC->GetLocalPlayer()) PC->SetHapticsByValue(.65f, Strength, EControllerHand::Right);
}

void UFarmVRRig::AdvanceHaptics(float Dt, bool bTracked)
{
    if (HapticTime <= 0.f) return;
    HapticTime = bTracked ? FMath::Max(0.f, HapticTime-Dt) : 0.f;
    if (!HapticTime && PC && PC->GetLocalPlayer())
        PC->SetHapticsByValue(0.f, 0.f, EControllerHand::Right);
}

void UFarmVRRig::UpdateSight(bool bAim, float Dt)
{
    const auto* Kit = PC->GetExpeditionLoadout();
    if (!bAim || !CanPoint() || !Kit || Kit->IsHolstered() || Kit->GetWeapon()!=SightWeapon ||
        bSeatedDriver || PC->IsJetpackActive() || !Placement.IsNone())
    {
        bSighted = false;
        SightProgress = 0.f;
        return;
    }
    if (Kit->IsReloading() || (SightWeapon==EFieldWeapon::Laser && Kit->IsOverheated())) bSighted = false;
    const float Time = FFarmWeaponMotion::Profile(SightWeapon).AimSeconds;
    if (Time > 0.f) SightProgress = FMath::Clamp(SightProgress + (bSighted ? Dt : -1.3f*Dt)/Time,0.f,1.f);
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
    if (bSeatedDriver && !PC->IsDriving()) LeaveSeat(false);
    BodyScan -= Dt;
    if (BodyScan <= 0.f)
    {
        HideBody();
        if (!bSeatedDriver) UpdateOriginHeight();
        BodyScan = .5f;
    }
    bool bUsesFocus = false, bHasFocus = false;
    UHeadMountedDisplayFunctionLibrary::GetVRFocusState(bUsesFocus, bHasFocus);
    const auto* Season = GetWorld()->GetGameState<AFarmSeason>();
    const bool bFinished = Season && !Season->Result.IsNone();
    bFocused = (!bUsesFocus || bHasFocus) && bStereo &&
        UHeadMountedDisplayFunctionLibrary::HasValidTrackingPosition() && (bFinished || !PC->IsIncapacitated());
    if (bFocused && !bFinished && !bSeatedDriver) AlignBody();
    const bool bControls = bFocused && !bTouchingWall;
    FFarmTouchInput Input;
    if (bControls)
    {
        // The buttons still work when the controller is below the headset's
        // tracking volume. Only pointing and firing need a valid aim pose.
        Input.bLeft = Left->IsTracked();
        Input.bRight = Right->IsTracked();
        Input.bAim = Input.bRight && Aim->IsTracked();
        Input.LeftStick = {PC->GetInputAnalogKeyState(EKeys::OculusTouch_Left_Thumbstick_X),
            PC->GetInputAnalogKeyState(EKeys::OculusTouch_Left_Thumbstick_Y)};
        Input.RightStick = {PC->GetInputAnalogKeyState(EKeys::OculusTouch_Right_Thumbstick_X),
            PC->GetInputAnalogKeyState(EKeys::OculusTouch_Right_Thumbstick_Y)};
        Input.LeftGrip = PC->GetInputAnalogKeyState(EKeys::OculusTouch_Left_Grip_Axis);
        Input.LeftTrigger = PC->GetInputAnalogKeyState(EKeys::OculusTouch_Left_Trigger_Axis);
        Input.RightGrip = PC->GetInputAnalogKeyState(EKeys::OculusTouch_Right_Grip_Axis);
        Input.Trigger = PC->GetInputAnalogKeyState(EKeys::OculusTouch_Right_Trigger_Axis);
        Input.X = PC->WasInputKeyJustPressed(EKeys::OculusTouch_Left_X_Click);
        Input.Y = PC->WasInputKeyJustPressed(EKeys::OculusTouch_Left_Y_Click);
        Input.A = PC->WasInputKeyJustPressed(EKeys::OculusTouch_Right_A_Click);
        Input.B = PC->WasInputKeyJustPressed(EKeys::OculusTouch_Right_B_Click);
        Input.Reload = PC->WasInputKeyJustPressed(EKeys::OculusTouch_Right_Thumbstick_Click);
    }
    HandleTouch(Dt, Input, bFinished);
    return true;
}

void UFarmVRRig::LeftControls(float Dt, const FFarmTouchInput& Input, bool bEnabled)
{
    const ETravel Mode = !bEnabled ? ETravel::Inactive :
        bSeatedDriver ? (PC->Rover->Aircraft() ? ETravel::Aircraft : ETravel::Ground) :
        PC->IsJetpackActive() ? ETravel::Jetpack : ETravel::Foot;
    const bool bFlying = Mode==ETravel::Jetpack || Mode==ETravel::Aircraft;
    const bool bChanged = Mode!=LeftMode;
    if (bChanged)
    {
        // A press belongs to just one mode, even across a panel or tracking loss.
        bAccelerateArmed = bAccelerate = bSideArmed = bRearView = bShowVitals = false;
        LeftMode = Mode;
    }
    bool bShift = false;
    if (bEnabled)
    {
        if (Input.LeftTrigger <= .30f)
        {
            bAccelerateArmed = true;
            bAccelerate = false;
        }
        else if (bAccelerateArmed && Input.LeftTrigger >= .65f) bAccelerate = true;
        if (Input.LeftGrip <= .32f)
        {
            bSideArmed = true;
            bRearView = bShowVitals = false;
        }
        else if (bSideArmed && Input.LeftGrip >= .60f)
        {
            bSideArmed = false;
            bRearView = Mode==ETravel::Ground;
            bShowVitals = Mode==ETravel::Foot;
            bShift = bFlying;
        }
    }
    if (bShift) PC->Gear = PC->Gear % 5 + 1;
    if (bFlying && (bChanged || bShift))
    {
        GearLabel->SetText(FText::FromString(FString::Printf(TEXT("GEAR  %d / 5"), PC->Gear)));
        GearTime = 1.4f;
    }
    else GearTime = bFlying ? FMath::Max(0.f, GearTime-Dt) : 0.f;
    if (GearLabel->IsVisible() != (GearTime>0.f)) GearLabel->SetVisibility(GearTime>0.f,true);

    auto* Move = Player->GetCharacterMovement();
    const auto* Kit = PC->GetExpeditionLoadout();
    PC->bSprinting = Mode==ETravel::Foot && bAccelerate && bMoveArmed &&
        !MoveAxis(Input.LeftStick).IsNearlyZero() && Move->IsMovingOnGround() &&
        !Move->bWantsToCrouch && !Move->IsCrouching() && (!Kit || (!Kit->IsExhausted() && !Kit->IsStaggered()));
    Move->MaxWalkSpeed = PC->bSprinting ? 425.f : FMath::Min(PreviousSpeed,185.f);
}

void UFarmVRRig::HandleTouch(float Dt, const FFarmTouchInput& Input, bool bFinished)
{
    const bool bControls = bFocused && !bTouchingWall;
    const bool bPlay = bControls && !bFinished;
    auto* Kit = PC->GetExpeditionLoadout();
    const float Seconds = Dt / FMath::Max(.01f, UGameplayStatics::GetGlobalTimeDilation(this));
    AdvanceHaptics(Seconds, bPlay && Input.bAim && !bOpen);
    HandTime=FMath::Max(0.f,HandTime-Dt);
    if (!bPlay) Placement=NAME_None;
    const bool bWasDown = bTrigger;
    bTrigger = Input.bAim && Input.Trigger >= (bTrigger ? .30f : .65f);
    if (!Input.bAim) bRequireRelease = true;
    else if (Input.Trigger < .30f) bRequireRelease = false;
    if (bPlay && !bOpen && PC->ReadingFirstControls() && Panel)
    {
        Panel->ShowControls();
        SetPanel(true);
        // A blocked wall placement must not trap the player. The pack still offers Controls.
        if (!bOpen) PC->bFirstControls = false;
        else UE_LOG(LogTemp, Display, TEXT("AshFarm Touch controls opened"));
    }
    if (!bControls)
    {
        SetPanel(false);
        bTurnArmed = bMoveArmed = bGripArmed = false;
    }
    else if (Input.RightGrip <= .32f) bGripArmed = true;
    else if (Input.RightGrip >= .60f && bGripArmed)
    {
        bGripArmed = false;
        if (!Placement.IsNone())
        {
            Placement=NAME_None;
            bRequireRelease=true;
            HandTime=0;
        }
        else if (bOpen && !bFinished)
        {
            if (Panel->ShowingControls())
            {
                PC->AcknowledgeControls();
                SetPanel(false);
                return;
            }
            SetPanel(false);
        }
        else if (!bSeatedDriver && !bFinished)
        {
            if (!PC->IsJetpackActive() && Kit && !Kit->IsHolstered() && Kit->GetWeapon()!=EFieldWeapon::Knife)
            {
                if (Input.bAim && !Kit->IsReloading())
                {
                    bSighted = !bSighted;
                    if (bSighted)
                    {
                        SightWeapon = Kit->GetWeapon();
                        SightNeutral = Eyes->GetComponentQuat().UnrotateVector(Aim->GetForwardVector()).Rotation();
                    }
                }
            }
            else SetPanel(true);
        }
    }
    if (bFinished && Input.bAim && !bResultShown)
    {
        SetPanel(false);
        SetPanel(true);
        bResultShown = bOpen;
    }
    if (bPlay && !bOpen && Placement.IsNone())
    {
        if (Input.X && !PC->IsJetpackActive()) ToggleDrive();
        else if (Input.Y && !bSeatedDriver) ToggleFlight();
    }
    const bool bFoot = bPlay && !bOpen && !bSeatedDriver && !PC->IsJetpackActive();
    LeftControls(Dt, Input, bPlay && !bOpen && Input.bLeft);
    if (!Input.bLeft || !bPlay || bOpen) bMoveArmed = false;
    if (!Input.bRight || !bPlay || bOpen) bTurnArmed = false;
    if (bSeatedDriver)
    {
        Drive(Dt, bPlay ? Input : FFarmTouchInput{}, bPlay && bTrigger && !bRequireRelease);
    }
    else if (bPlay && !bOpen)
    {
        if (Input.bRight) Turn(Snap(Input.RightStick.X));
        if (Input.bLeft && bFoot) Walk(Input.LeftStick);
    }
    if (PC->IsJetpackActive())
    {
        Fly(Dt, bPlay && Input.bLeft && !bOpen ? Input.LeftStick : FVector2D::ZeroVector,
            bPlay && Input.bRight && !bOpen ? Input.RightStick.Y : 0.f);
        if (!Input.bLeft || !bPlay) bMoveArmed = false;
        if (!Input.bRight || !bPlay) bLiftArmed = false;
    }
    if (bOpen)
    {
        bMoveArmed = bTurnArmed = false;
        if (Panel->ShowingControls() && Input.A != Input.B && !bTrigger)
            Panel->ShowControls(Input.A ? 1 : -1);
        if (Panel->TravelRequested())
        {
            AdvanceTransfer(Dt);
            return;
        }
        RefreshIn -= Dt;
        if (RefreshIn <= 0.f)
        {
            if (!Panel->StillInRange(Player))
            {
                SetPanel(false);
                return;
            }
            Panel->RefreshPanel(PC);
            RefreshIn = .12f;
        }
    }
    if (bFoot && Kit && Placement.IsNone())
    {
        if (Input.A != Input.B)
        {
            bSighted = false;
            PC->Gesture = {};
            const bool WasHolding=Kit->GetHeldCount()>0;
            if (!Kit->PressSlot(Input.A?0:1)) HandMessage(WasHolding?TEXT("Pack full"):TEXT("Choose a weapon in the pack"));
            else if (WasHolding) HandMessage(Input.A?TEXT("Consumed"):TEXT("Stored in backpack"));
            else HandTime=0;
            bRequireRelease=true;
        }
        if (Input.Reload && Kit->Reload()) bRequireRelease = true;
    }
    UpdateSight(bPlay && Input.bAim, Seconds);
    const bool bPressed = bTrigger && !bWasDown && !bRequireRelease;
    // Resolve the hand target before attacking. A pickup may destroy its
    // actor immediately, but that squeeze must never turn into automatic fire.
    const bool bAttack = UpdateRay(Input.bAim && (bFoot || bOpen), bPressed, !bTrigger);
    bWeaponDrawn = bFoot && Kit && !Kit->IsHolstered() && bAttack && Placement.IsNone();
    if (Kit) PC->AdvanceGesture(*Kit, Seconds);
    if (!bPlay) PC->Gesture = {};
    if (!bFoot || !Input.bAim || bOpen || !Placement.IsNone() || PC->Gesture.Active()) Motion = {};
    else Motion.Advance(Kit && !Kit->IsHolstered() ? int32(Kit->GetWeapon()) : INDEX_NONE, Seconds);
    if (bTrigger && !bAttack && !bSeatedDriver) bRequireRelease = true;
    if (bWeaponDrawn && bTrigger && !bRequireRelease)
    {
        const auto Slot = Kit->GetWeapon();
        const bool bRepeat = Slot == EFieldWeapon::Rifle || Slot == EFieldWeapon::Laser;
        if ((bPressed || bRepeat) && Kit->Fire(nullptr,!bPressed))
        {
            PC->Gesture = {};
            Motion.Fired(Slot);
            const auto& Gun = FFarmWeaponMotion::Profile(Slot);
            HapticPulse(Gun.Vibration, Gun.Pulse);
        }
        if (Kit->IsReloading() || (Slot==EFieldWeapon::Laser && Kit->IsOverheated())) bSighted = false;
    }
    UpdateVitals(Seconds);
    UpdateHands(Input.bLeft, Input.bRight);
}
