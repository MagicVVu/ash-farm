#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "Components/WidgetInteractionComponent.h"
#include "FarmVRRig.generated.h"

class ACharacter;
class AFarmPlayerController;
class UCameraComponent;
class UMeshComponent;
class UMotionControllerComponent;
class UStaticMeshComponent;
class UWidgetComponent;
class UFarmVRPanel;
class UTextRenderComponent;

// Physical inputs sampled once per frame. Face buttons are press events.
struct FFarmTouchInput
{
    FVector2D LeftStick = FVector2D::ZeroVector;
    FVector2D RightStick = FVector2D::ZeroVector;
    float LeftGrip = 0.f, RightGrip = 0.f, LeftTrigger = 0.f, Trigger = 0.f;
    bool bLeft = false, bRight = false, bAim = false;
    bool X = false, Y = false, A = false, B = false, Reload = false;
};

// Update Slate hover from this frame's aim pose before dispatching a click.
UCLASS()
class UFarmVRPointer final : public UWidgetInteractionComponent
{
    GENERATED_BODY()
public:
    void MoveToHit(const FHitResult& Hit) { SetCustomHitResult(Hit); SimulatePointerMovement(); }
};

/** Floor-relative rig on the existing character. No components are created in a desktop world. */
UCLASS()
class UFarmVRRig final : public USceneComponent
{
    GENERATED_BODY()
public:
    static bool MayStart(const AFarmPlayerController& Controller);
    static bool StereoActive(const AFarmPlayerController& Controller);
    void Start(AFarmPlayerController& Controller, ACharacter& Body);
    // Return false if the rig is invalid or a PC stereo session has ended.
    bool Step(float DeltaSeconds, bool bStereoOnly);
    void Shutdown();
    void ShowConstruction();
    void BeginPlacement(FName Recipe);
    void HandMessage(const FString& Message);
    bool Trace(FHitResult& Hit) const;
    bool WeaponPose(FTransform& OutGrip) const;

private:
    friend class FFarmVRRigTest;
    friend struct FFarmVRStationProbe;
    void InstallStationSigns();
    void RestoreStationSigns();
    bool OpenStation();
    void AdvanceTransfer(float Dt);
    void BuildHands();
    void BuildPanel();
    void UpdateHands(bool bLeft, bool bRight);
    void SetPanel(bool bOpen);
    void SelectTarget(const FHitResult& Hit);
    bool UpdateRay(bool bTracked, bool bPressed, bool bReleased);
    void HandleTouch(float Dt, const FFarmTouchInput& Input, bool bFinished);
    void LeftControls(float Dt, const FFarmTouchInput& Input, bool bEnabled);
    void ToggleDrive();
    void Drive(float Dt, const FFarmTouchInput& Input, bool bFire);
    void LeaveSeat(bool bForce);
    void ToggleFlight();
    void Fly(float Dt, FVector2D Stick, float Height);
    static FHitResult PanelHit(UWidgetComponent& Screen, const FVector& From, const FVector& Ray);
    void ReleasePointer();
    void HideBody();
    void AlignBody();
    void Turn(float Degrees);
    void Walk(FVector2D Stick);
    void CrouchInput(bool bEnabled, float Squeeze);
    UFUNCTION()
    void UpdateCrouch(float DeltaSeconds, FVector OldLocation, FVector OldVelocity);
    void UpdateOriginHeight();
    bool CanPoint() const;
    bool IsHandClear(const FVector& Hand) const;
    float Snap(float Axis);
    static FVector2D MoveAxis(FVector2D Stick);

    UPROPERTY() TObjectPtr<AFarmPlayerController> PC;
    UPROPERTY() TObjectPtr<ACharacter> Player;
    UPROPERTY() TObjectPtr<UCameraComponent> Eyes;
    UPROPERTY() TObjectPtr<UTextRenderComponent> GearLabel;
    UPROPERTY() TObjectPtr<UMotionControllerComponent> Left;
    UPROPERTY() TObjectPtr<UMotionControllerComponent> Right;
    UPROPERTY() TObjectPtr<UMotionControllerComponent> Aim;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> LeftHand;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> RightHand;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Grip;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Provision;
    UPROPERTY() TObjectPtr<UTextRenderComponent> HandLabel;
    FName Placement;
    float HandTime=0.f;
    FString LastMessage;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Magazine;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Flash;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Weapons;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Beam;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Tip;
    UPROPERTY() TObjectPtr<UWidgetComponent> Screen;
    UPROPERTY() TObjectPtr<UFarmVRPanel> Panel;
    UPROPERTY() TObjectPtr<UFarmVRPointer> Pointer;
    TWeakObjectPtr<UCameraComponent> DesktopCamera;
    TMap<TWeakObjectPtr<UTextRenderComponent>, FText> LiftSigns;
    TWeakObjectPtr<UTextRenderComponent> ClinicSign;
    TWeakObjectPtr<UStaticMeshComponent> ClinicPlate;
    bool bSignsReady = false;
    float FadeTime = 0.f;
    TArray<TWeakObjectPtr<UMeshComponent>> Hidden;
    FVector SelectionPoint = FVector::ZeroVector;
    float PreviousSpeed = 0.f;
    float PreviousCrouchSpeed = 0.f;
    float PreviousCrouchHeight = 0.f;
    float CrouchBlend = 0.f;
    float RefreshIn = 0.f;
    float FlashTime = 0.f;
    float BodyScan = 0.f;
    bool bPlane = false;
    bool bCouldCrouch = false;
    bool bCrouchArmed = false;
    bool bOrientToMovement = false;
    bool bMoveArmed = false;
    bool bLiftArmed = false;
    bool bGripArmed = false;
    bool bSeatedDriver = false;
    enum class ETravel : uint8 { Inactive, Foot, Ground, Jetpack, Aircraft };
    ETravel LeftMode = ETravel::Inactive;
    bool bAccelerateArmed = false;
    bool bAccelerate = false;
    bool bSideArmed = false;
    bool bRearView = false;
    float NitroPhase = 0.f;
    float GearTime = 0.f;
    int32 DesktopGear = 2;
    FVector SeatedHead = FVector::ZeroVector;
    double SeatedYaw = 0.;
    bool bTurnArmed = true;
    bool bTrigger = false;
    bool bRequireRelease = true;
    bool bWeaponDrawn = false;
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
    // Only set while the flat PIE probe is supplying a complete right-hand pose.
    bool bProbeHandTracked = false;
#endif
    bool bPressedWidget = false;
    bool bOpen = false;
    bool bFocused = false;
    bool bCentered = false;
    bool bTouchingWall = false;
    bool bHasTarget = false;
    bool bResultShown = false;
    double StereoLostAt = -1.;
};
