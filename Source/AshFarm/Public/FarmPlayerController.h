#pragma once

#include "CoreMinimal.h"
#include "FarmHandGestures.h"
#include "FarmWeaponMotion.h"
#include "GameFramework/PlayerController.h"
#include "FarmPlayerController.generated.h"

class UInputAction;
class UInputMappingContext;
class AFarmBuilding;
class AGreylineJetpack;
class AGreylineRover;
class USpringArmComponent;
class UCameraComponent;
class UMeshComponent;
class UCharacterMovementComponent;
class APawn;
class UExpeditionLoadoutComponent;

/** Mouse selection and keyboard camera controls for the farm map. */
UCLASS()
class ASHFARM_API AFarmPlayerController : public APlayerController
{
    GENERATED_BODY()

public:
    AFarmPlayerController();
    virtual void BeginPlay() override;
    virtual void OnPossess(APawn* InPawn) override;
    virtual void OnUnPossess() override;
    UFUNCTION(BlueprintPure, Category="Farm|VR")
    bool IsFarmVR() const { return VRRig != nullptr; }
    void PrepareRegion(void (*Install)(AFarmPlayerController&));
    bool ReadingFirstControls() const { return bFirstControls; }
    void AcknowledgeControls();
    void OpenPackControls();
    bool GetVRWeaponPose(FTransform& OutGrip) const;
    UPROPERTY(BlueprintReadOnly, Transient, Category="Farm|UI")
    TObjectPtr<class UFarmTerminal> Terminal;
    bool Exploring() const { return IsFarmVR() || ExploreArm.IsValid() || IsDriving(); }
    void BeginPlacement(bool Delegate=false) { if (!bBuildMode) HandleBuild(); bDelegateBuild=bBuildMode && Delegate; }
    bool bDelegateBuild=false;
    void OpenInventory();
    UFUNCTION(BlueprintCallable,Category="Watch") void BeginSentry(bool Laser);
    // Supplies geometry to the HUD without affecting selection or world traces.
    bool ShelterFootprint(FVector& Base,FVector& Radius,bool& Available) const;
    FString PlacementHint() const { return MountHint; }

    /** Toggle the event readout from the in-game console. */
    UFUNCTION(Exec)
    void FarmHints();

    UFUNCTION(Exec)
    void FarmExplore();

    /** G enters eye-level movement and returns to the preceding farm or shoulder view. */
    UFUNCTION(Exec)
    void FarmFirstPerson();

    UFUNCTION(Exec)
    void FarmBasin();

    UFUNCTION(Exec)
    void FarmTide(int32 Stop=1);

    UPROPERTY(Transient)
    TObjectPtr<class AEclipseBasin> Basin;
    UPROPERTY(Transient)
    TObjectPtr<class ATowerSerpent> TowerSerpent;

    UFUNCTION(BlueprintPure, Category = "Farm|Camera")
    bool IsFirstPerson() const;
    FName InteractionHint() const { return AimHint; }
    const FString& InteractionDetail() const { return AimDetail; }
    UFUNCTION(BlueprintPure, Category = "Farm|Camera")
    bool IsAiming() const;
    UFUNCTION(BlueprintPure, Category = "Farm|Camera")
    bool IsKitOpen() const { return bKitMenu; }
    bool IsIncapacitated() const;
    float AimFraction() const;
    float SightKick() const { return WeaponMotion.Kick(); }
    bool HasFieldControl() const;
    void OpenPackBuild();
#if WITH_EDITOR
    TSharedPtr<SWidget> GetPackWidgetForTest() const { return PackWidget; }
#endif

    void RegisterRover(AGreylineRover* Vehicle);
    UFUNCTION(BlueprintPure, Category = "Farm|Rover")
    AGreylineRover* GetRover() const;
    UFUNCTION(BlueprintPure, Category = "Farm|Rover")
    bool CanEnterRover() const;
    UFUNCTION(BlueprintPure, Category = "Farm|Rover")
    bool IsDriving() const;
    UFUNCTION(BlueprintPure, Category = "Farm|Rover")
    float GetRoverSpeedKmh() const;
    UFUNCTION(BlueprintCallable, Category = "Farm|Rover")
    void ToggleRover();

    UFUNCTION(BlueprintPure, Category = "Farm|Movement")
    bool IsJetpackActive() const { return bJetpackActive; }
    UFUNCTION(BlueprintPure, Category = "Farm|Movement")
    bool IsSprinting() const { return bSprinting; }
    UFUNCTION(BlueprintPure, Category = "Farm|Movement")
    bool IsVaulting() const { return VaultDuration>0.f; }
    UFUNCTION(BlueprintPure, Category = "Farm|Movement")
    bool CanVault() const;
    UFUNCTION(BlueprintCallable, Category = "Farm|Movement")
    bool TryVault();
    UFUNCTION(BlueprintPure, Category = "Farm|Movement")
    float GetJetpackAltitudeMeters() const { return HeightAboveGround * .01f; }
    UFUNCTION(BlueprintPure, Category = "Farm|Movement")
    int32 GetJetpackGear() const { return Gear; }
    UFUNCTION(BlueprintPure, Category = "Farm|Movement")
    float GetJetpackCruiseMps() const;
    UFUNCTION(BlueprintCallable, Category = "Farm|Movement")
    void ToggleJetpack();

    /** Called at page transitions so paused season dialogs can release the cursor immediately. */
    void SyncFirstPersonInput();

    /** Exercise the same disaster lifecycle as the automatic schedule. */
    UFUNCTION(Exec)
    void FarmDisaster(FName Type, int32 Minutes=120);

    UFUNCTION(BlueprintCallable, Category = "Farm|Interaction")
    bool SelectFarmActor(AActor* Actor);

    UFUNCTION(BlueprintCallable, Category = "Farm|Interaction")
    bool InteractWithSelected();

    UFUNCTION(BlueprintPure, Category = "Farm|Interaction")
    AActor* GetSelectedFarmActor() const;

    UFUNCTION(BlueprintCallable, Category = "Farm|Interaction")
    bool TraceFarmActor(FHitResult& Hit) const;

    UFUNCTION(BlueprintCallable, Category = "Farm|Movement")
    bool SetFarmDestination(FVector Destination);

    UFUNCTION(BlueprintCallable,Category="Expedition|Combat")
    bool FireExpeditionRifle();
    UFUNCTION(BlueprintCallable,Category="Expedition|Combat")
    bool DepositExpeditionPack(FName ResourceId);
    UFUNCTION(Exec)
    void CombatProbe();
    UFUNCTION(Exec)
    void FarmCharacter(FName Look);
    UFUNCTION(Exec)
    void FarmMask();
    UFUNCTION(BlueprintPure,Category="Expedition|Combat")
    UExpeditionLoadoutComponent* GetExpeditionLoadout() const;
    void PrepareForKnockdown();

    UFUNCTION(BlueprintCallable, Category = "Farm|Building")
    AFarmBuilding* BuildAt(FVector Location, FName RecipeId);

    UFUNCTION(BlueprintCallable, Category = "Farm|Building")
    bool UpgradeSelectedBed();

    virtual void Tick(float DeltaSeconds) override;

protected:
    virtual void SetupInputComponent() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
    friend class UFarmVRRig;
    friend class FFarmVRRigTest;
    friend struct FFarmVRStationProbe;
    TSharedPtr<class SFarmInjury> Injury;
    UPROPERTY(Transient)
    TObjectPtr<class UWidgetComponent> InjuryPanel;
    void TickInjury();
    void RemoveInjury();
    TSharedPtr<class SFarmArrival> Arrival;
    UPROPERTY(Transient)
    TObjectPtr<class UWidgetComponent> ArrivalPanel;
    UPROPERTY(Transient)
    TArray<TObjectPtr<class UStaticMesh>> WarmSupplies;
    void StartArrival();
    bool TickArrival();
    void RemoveArrival();
    void OfferControls();
    bool bFirstControls = false;
    UPROPERTY(Transient)
    TObjectPtr<class UFarmVRRig> VRRig;
    bool bAwaitingStereo = false;
    bool bStereoOnly = false;
    bool TryStartVR();
    void StopVR();
    void CreateDesktopTerminal();
    UExpeditionLoadoutComponent* EnsureLoadout(APawn* Pawn) const;
    void EnterFieldView();
    void ExitFieldView();
    void TickFieldView(float Dt);
    void StopFire();
    void StopAim();
    void ResetShoulderAim();
    void TickFlightHands(float Dt);
    void PressKit();
    void ReleaseKit();
    void ToggleKit();
    void CloseKit();
    void ChooseSlot(int32 Slot);
    void ReloadWeapon();
    void HealPlayer();
    bool UseFieldTarget(bool bSecondary);
    void StartReach();
    void StowHands();
    UPROPERTY(Transient)
    TArray<TObjectPtr<class UStaticMeshComponent>> ViewParts;
    TSharedPtr<class SWidget> PackWidget;
    UPROPERTY(Transient) TObjectPtr<class UStaticMeshComponent> HandProvision;
    bool bKitMenu = false;
    bool bTriggerHeld = false;
    bool bAiming = false;
    bool bKitClick = false;
    bool bFieldViewOffset = false;
    bool bVehicleTriggerHeld = false;
    bool bVehicleShot = false;
    float FlightSpeedAlpha = 0.f;
    float FlightBrace = 0.f;
    float ShoulderBaseFov = 90.f;
    bool bPriorFPScale = false;
    bool bPriorFPFov = false;
    float PriorScale = 1.f;
    float PriorFov = 90.f;
    float PriorWorldFov = 90.f;
    static constexpr double EyeOffsetZ = 68.;
    static constexpr double ShoulderOffsetZ = 96.;
    float StepOffsetZ = 0.f;
    float CrouchProgress = 0.f;
    float StandingHalfHeight = 0.f;
    float SightProgress = 0.f;
    float AimAlpha = 0.f;
    float ReachTime = 0.f;
    float HealTime = 0.f;
    FFarmWeaponMotion WeaponMotion;
    FFarmHandGesture Gesture;
    FName HandVehicle;
    int32 Consumption = 0;
    void AdvanceGesture(const UExpeditionLoadoutComponent& Kit, float Dt);
    float StepAngle = 0.f;
    float Stride = 0.f;
    float Run = 0.f;
    float AirLift = 0.f;
    int32 ShotNumber = 0;
    FVector2D ViewLag = FVector2D::ZeroVector;
    FRotator PriorLook = FRotator::ZeroRotator;
    TWeakObjectPtr<AGreylineRover> Rover;
    FVector2D DriveInput = FVector2D::ZeroVector;
    double NextRoverCheck = 0.;
    TWeakObjectPtr<AGreylineRover> PromptVehicle;
    AGreylineRover* BoardableVehicle() const;
    bool bBrakeRequested = false;
    void HandleSpace();
    void UpdateRover(float DeltaSeconds);

    TWeakObjectPtr<AGreylineJetpack> Jetpack;
    TWeakObjectPtr<UCharacterMovementComponent> PendingPlaneRestore;
    FVector FlightInput = FVector::ZeroVector;
    float HeightAboveGround = 0.f;
    float TakeoffTime = 0.f;
    float SavedFlySpeed = 0.f;
    float SavedAirBrake = 0.f;
    float SavedFlightCameraLagLimit = 0.f;
    bool bSavedConstrainToPlane = false;
    bool bJetpackActive = false;
    bool bSprinting = false;
    bool bSprintRequested = false;
    bool bSprintBlocked = false;
    bool bStaggered = false;
    bool bAscendRequested = false;
    bool bDescendRequested = false;
    int32 Gear = 2;
    bool CanTravel() const;
    bool SurveyWall(FVector& Landing, float& Crest) const;
    void UpdateVault(float Dt);
    void EndVault();
    FVector VaultFrom = FVector::ZeroVector;
    FVector VaultTo = FVector::ZeroVector;
    float VaultCrest = 0.f;
    float VaultDuration = 0.f;
    float VaultPhase = 0.f;
    void HandleJump();
    void StopJump();
    void HandleSprint();
    void ReleaseSprint();
    void BeginCrouch();
    void ReleaseCrouch();
    bool StandForTravel();
    UFUNCTION()
    void UpdateStance(float DeltaSeconds, FVector OldLocation, FVector OldVelocity);
    void HandleDescend();
    void SelectGear(int32 Number);
    void BeginTravel();
    void EndTravel();
    void ApplyTravelView();
    void UpdateTravel(float DeltaSeconds);
    void Fly(float DeltaSeconds, float Vertical);
    void StartFlight(class ACharacter* Visitor);
    void StopFlight(bool bLanded);
    void RemoveJetpack();

    void RestoreFarmView();
    void SetShoulderView(float Distance);
    void LeaveFirstPerson();
    void UpdateExploreView(float DeltaSeconds);
    TWeakObjectPtr<USpringArmComponent> ExploreArm;
    TWeakObjectPtr<UCameraComponent> ExploreCamera;
    FRotator SavedArmRotation = FRotator::ZeroRotator;
    FVector SavedTargetOffset = FVector::ZeroVector;
    FVector SavedSocketOffset = FVector::ZeroVector;
    float SavedFov = 0.f;
    float SavedArmLength = 0.f;
    bool bSavedCollisionTest = false;
    bool bSavedAbsoluteRotation = false;
    bool bSavedUsePawnRotation = false;
    bool bFirstPerson = false;
    FName AimHint;
    FString AimDetail;
    double NextAimCheck = 0.;
    bool bReturnToShoulder = false;
    bool bLookingWithMouse = false;
    bool bSavedCameraLag = false;
    bool bSavedRotationLag = false;
    float ShoulderDistance = 325.f;
    float SavedWalkSpeed = 0.f;
    TWeakObjectPtr<UCharacterMovementComponent> WalkingMovement;

    TArray<TWeakObjectPtr<UMeshComponent>> WorldMeshes;

    TWeakObjectPtr<AActor> SelectedActor;
    FVector MoveDestination = FVector::ZeroVector;
    bool bMovingToDestination = false;
    bool bBuildMode = false;
    bool bBuildPreviewValid = false;
    FVector PreviewExtent = FVector::ZeroVector;
    FVector BuildPreviewLocation = FVector::ZeroVector;
    FName BuildRecipeId = NAME_None;

    UPROPERTY(Transient)
    TObjectPtr<UInputMappingContext> FarmMapping;

    UPROPERTY(Transient)
    TObjectPtr<UInputAction> SelectAction;
    UPROPERTY(Transient)
    TObjectPtr<UInputAction> InteractAction;
    UPROPERTY(Transient)
    TObjectPtr<UInputAction> ContextAction;
    UPROPERTY(Transient)
    TObjectPtr<UInputAction> PanForwardAction;
    UPROPERTY(Transient)
    TObjectPtr<UInputAction> PanBackwardAction;
    UPROPERTY(Transient)
    TObjectPtr<UInputAction> PanLeftAction;
    UPROPERTY(Transient)
    TObjectPtr<UInputAction> PanRightAction;
    UPROPERTY(Transient)
    TObjectPtr<UInputAction> ZoomInAction;
    UPROPERTY(Transient)
    TObjectPtr<UInputAction> ZoomOutAction;
    UPROPERTY(Transient)
    TObjectPtr<UInputAction> BuildAction;
    UPROPERTY(Transient)
    TObjectPtr<UInputAction> UpgradeAction;
    UPROPERTY(Transient)
    TObjectPtr<UInputAction> CancelBuildAction;
    UPROPERTY(Transient)
    TObjectPtr<UInputAction> ExploreAction;

    void HandleSelect();
    void HandleContext();
    void HandleInteract();
    void HandleBuild();
    void CycleSentry();
    UPROPERTY(Transient) TObjectPtr<class AWatchGun> MountGhost;
    FString MountHint;
    void HandleUpgrade();
    void HandleCancelBuild();
    void UpdateBuildPreview();
    void CancelBuildMode();
    void PanForward();
    void PanBackward();
    void PanLeft();
    void PanRight();
    void ZoomIn();
    void ZoomOut();
    void Pan(const FVector& Direction);
    void Zoom(float Delta);
    void ClearSelection();
};
