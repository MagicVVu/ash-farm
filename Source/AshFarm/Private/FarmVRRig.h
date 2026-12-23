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
    void UpdateRay(bool bTracked, bool bPressed, bool bReleased);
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
    UPROPERTY() TObjectPtr<UMotionControllerComponent> Left;
    UPROPERTY() TObjectPtr<UMotionControllerComponent> Right;
    UPROPERTY() TObjectPtr<UMotionControllerComponent> Aim;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> LeftHand;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> RightHand;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Grip;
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
    bool bTurnArmed = true;
    bool bTrigger = false;
    bool bRequireRelease = true;
    bool bWeaponDrawn = false;
    bool bPressedWidget = false;
    bool bOpen = false;
    bool bFocused = false;
    bool bCentered = false;
    bool bTouchingWall = false;
    bool bHasTarget = false;
    bool bResultShown = false;
    double StereoLostAt = -1.;
};
