#include "FarmVRRig.h"
#include "CitySupplyArt.h"
#include "CitySupplies.h"
#include "FarmPlayerController.h"
#include "FarmVRPanel.h"
#include "FarmVRWeapon.h"
#include "ExpeditionLoadout.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HeadMountedDisplayFunctionLibrary.h"
#include "Materials/MaterialInterface.h"
#include "MotionControllerComponent.h"

void UFarmVRRig::Start(AFarmPlayerController& Controller, ACharacter& Body)
{
    PC = &Controller;
    Player = &Body;
    DesktopGear = PC->Gear;
    PC->Gear = 2;
    auto* Move = Body.GetCharacterMovement();
    bPlane = Move->bConstrainToPlane;
    bOrientToMovement = Move->bOrientRotationToMovement;
    Move->bOrientRotationToMovement = false;
    PreviousSpeed = Move->MaxWalkSpeed;
    Move->SetPlaneConstraintEnabled(false);
    Move->MaxWalkSpeed = FMath::Min(PreviousSpeed, 185.f);
    bCouldCrouch = Move->GetNavAgentPropertiesRef().bCanCrouch;
    PreviousCrouchSpeed = Move->MaxWalkSpeedCrouched;
    PreviousCrouchHeight = Move->GetCrouchedHalfHeight();
    Move->GetNavAgentPropertiesRef().bCanCrouch = true;
    Move->SetCrouchedHalfHeight(65.f);
    Move->MaxWalkSpeedCrouched = 155.f;
    Body.OnCharacterMovementUpdated.AddUniqueDynamic(this, &UFarmVRRig::UpdateCrouch);
    DesktopCamera = Body.FindComponentByClass<UCameraComponent>();
    if (DesktopCamera.IsValid()) DesktopCamera->Deactivate();

    SetupAttachment(Body.GetRootComponent());
    // The top-down pawn faces its direction of travel. Strafing must never rotate the HMD.
    SetUsingAbsoluteRotation(true);
    SetRelativeRotation(FRotator(0, Body.GetActorRotation().Yaw, 0));
    RegisterComponent();
    if (StereoActive(Controller))
        UHeadMountedDisplayFunctionLibrary::SetTrackingOrigin(EHMDTrackingOrigin::LocalFloor);
    UpdateOriginHeight();
    Eyes = NewObject<UCameraComponent>(&Body);
    Eyes->bLockToHmd = true;
    Eyes->bUsePawnControlRotation = false;
    Eyes->PostProcessSettings.bOverride_MotionBlurAmount = true;
    Eyes->PostProcessSettings.MotionBlurAmount = 0.f;
    Eyes->PostProcessSettings.bOverride_SceneFringeIntensity = true;
    Eyes->PostProcessSettings.SceneFringeIntensity = 0.f;
    Eyes->SetupAttachment(this);
    Eyes->RegisterComponent();
    Eyes->Activate();
    GearLabel = NewObject<UTextRenderComponent>(&Body);
    GearLabel->SetupAttachment(Eyes);
    GearLabel->SetRelativeLocationAndRotation(FVector(95,0,-23),FRotator(14,180,0));
    GearLabel->SetHorizontalAlignment(EHTA_Center);
    GearLabel->SetVerticalAlignment(EVRTA_TextCenter);
    GearLabel->SetWorldSize(4.4f);
    GearLabel->SetTextRenderColor(FColor(183,245,245));
    GearLabel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    GearLabel->SetCanEverAffectNavigation(false);
    GearLabel->SetCastShadow(false);
    GearLabel->SetOnlyOwnerSee(true);
    GearLabel->SetVisibility(false);
    GearLabel->RegisterComponent();
    HandLabel=NewObject<UTextRenderComponent>(&Body);
    HandLabel->SetupAttachment(Eyes);
    HandLabel->SetRelativeLocationAndRotation(FVector(90,0,-27),FRotator(16,180,0));
    HandLabel->SetHorizontalAlignment(EHTA_Center);
    HandLabel->SetVerticalAlignment(EVRTA_TextCenter);
    HandLabel->SetWorldSize(2.9f);
    HandLabel->SetTextRenderColor(FColor(248,232,190));
    HandLabel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    HandLabel->SetCanEverAffectNavigation(false);
    HandLabel->SetCastShadow(false);
    HandLabel->SetOnlyOwnerSee(true);
    HandLabel->SetVisibility(false);
    HandLabel->RegisterComponent();
    HideBody();
    BuildHands();
    if (PC->GetLocalPlayer()) BuildPanel();
}

void UFarmVRRig::UpdateOriginHeight()
{
    // OpenXR may supply eye-relative Local when neither floor space is available.
    const bool bSeated = StereoActive(*PC) &&
        UHeadMountedDisplayFunctionLibrary::GetTrackingOrigin() == EHMDTrackingOrigin::Local;
    FVector Offset = GetRelativeLocation();
    const double OriginZ = bSeated ? 164. : 0.;
    // Only add the drop still needed above a physical crouch. Move the entire
    // tracking space together so neither grip nor the aim ray slips at the wrist.
    const double Height = OriginZ + (Eyes ? Eyes->GetRelativeLocation().Z : 0.);
    const double Drop = FMath::Clamp(Height - 110., 0., 54.);
    Offset.Z = OriginZ - Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()
        - Drop * FMath::SmoothStep(0.f, 1.f, CrouchBlend);
    SetRelativeLocation(Offset);
}

void UFarmVRRig::HideBody()
{
    // Some appearances and third-person weapons are created after possession.
    TInlineComponentArray<UMeshComponent*> Parts(Player.Get());
    for (auto* Part : Parts)
    {
        if (Part->bOwnerNoSee || Part->IsAttachedTo(this) || Part->ComponentHasTag(TEXT("ExpeditionFX"))) continue;
        Part->SetOwnerNoSee(true);
        Hidden.Add(Part);
    }
}

void UFarmVRRig::Shutdown()
{
    RestoreStationSigns();
    if (PC)
    {
        PC->bSprinting = false;
        PC->Gear = DesktopGear;
    }
    if (!IsValid(Player)) return;
    if (bSeatedDriver) LeaveSeat(true);
    if (PC && PC->IsJetpackActive()) ToggleFlight();
    if (bOpen) SetPanel(false);
    if (bTouchingWall && PC->PlayerCameraManager) PC->PlayerCameraManager->StopCameraFade();
    if (auto* Move = Player->GetCharacterMovement())
    {
        Player->OnCharacterMovementUpdated.RemoveDynamic(this, &UFarmVRRig::UpdateCrouch);
        Player->UnCrouch();
        if (Move->IsCrouching()) Move->UnCrouch();
        Move->GetNavAgentPropertiesRef().bCanCrouch = bCouldCrouch;
        Move->SetCrouchedHalfHeight(PreviousCrouchHeight);
        Move->MaxWalkSpeedCrouched = PreviousCrouchSpeed;
        Move->MaxWalkSpeed = PreviousSpeed;
        Move->bOrientRotationToMovement = bOrientToMovement;
        if (bPlane && Move->IsFalling() && PC) PC->PendingPlaneRestore = Move;
        else Move->SetPlaneConstraintEnabled(bPlane);
    }
    for (auto Part : Hidden)
        if (Part.IsValid()) Part->SetOwnerNoSee(false);
    if (DesktopCamera.IsValid()) DesktopCamera->Activate();
    TArray<USceneComponent*> Parts;
    GetChildrenComponents(true, Parts);
    for (int32 I = Parts.Num() - 1; I >= 0; --I)
        if (IsValid(Parts[I])) Parts[I]->DestroyComponent();
    DestroyComponent();
}

void UFarmVRRig::BuildHands()
{
    auto Track = [this](FName Source)
    {
        auto* Device = NewObject<UMotionControllerComponent>(Player);
        Device->SetupAttachment(this);
        Device->SetTrackingMotionSource(Source);
        Device->SetTickableWhenPaused(true);
        Device->RegisterComponent();
        return Device;
    };
    Left = Track(TEXT("LeftGrip"));
    Right = Track(TEXT("RightGrip"));
    Aim = Track(TEXT("RightAim"));

    auto Mesh = [this](USceneComponent* Parent, const FString& Asset)
    {
        auto* Part = NewObject<UStaticMeshComponent>(Player);
        Part->SetupAttachment(Parent);
        Part->SetMobility(EComponentMobility::Movable);
        Part->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *Asset));
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetGenerateOverlapEvents(false);
        Part->SetCanEverAffectNavigation(false);
        Part->SetCastShadow(false);
        Part->SetOnlyOwnerSee(true);
        Part->SetVisibility(false);
        Part->RegisterComponent();
        return Part;
    };
    auto Item = [&Mesh](USceneComponent* Parent, const TCHAR* Name)
    {
        return Mesh(Parent, FString::Printf(TEXT("/Game/0_/Combat/Arsenal/SM_FP_%s.SM_FP_%s"),Name,Name));
    };
    // Back the digits against bright sky and busy scenery, as on the clinic sign.
    auto* Plate = Mesh(GearLabel, TEXT("/Engine/BasicShapes/Cube.Cube"));
    Plate->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/0_/Farmstead/M_onyx.M_onyx")));
    Plate->SetRelativeLocation(FVector(-.35,0,0));
    Plate->SetRelativeScale3D(FVector(.003,.23,.054));

    auto* Back=Mesh(HandLabel,TEXT("/Engine/BasicShapes/Cube.Cube"));
    Back->SetMaterial(0,Plate->GetMaterial(0));
    Back->SetRelativeLocation(FVector(-.35,0,0));
    Back->SetRelativeScale3D(FVector(.003,.69,.05));

    LeftHand = Item(Left, TEXT("OpenL"));
    RightHand = Item(Right, TEXT("OpenR"));
    for (auto* Hand : {LeftHand.Get(), RightHand.Get()})
        Hand->SetRelativeLocation(FVector(-8,0,0));
    // Keep the gun at the grip position but use the Touch aim orientation.
    Grip = Item(Aim, TEXT("GripR"));
    Provision=Mesh(Grip,TEXT("/Engine/BasicShapes/Cube.Cube"));
    for (const TCHAR* Name : {TEXT("Knife"), TEXT("Rifle"), TEXT("Rocket"), TEXT("Laser")})
        Weapons.Add(Item(Grip, Name));
    Magazine = Item(Grip, TEXT("Mag"));
    Flash = Item(Grip, TEXT("Flash"));

    Beam = Mesh(this, TEXT("/Engine/BasicShapes/Cube.Cube"));
    Tip = Mesh(this, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    Beam->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/0_/Warehouse/Greyline/Materials/M_circuit_cyan.M_circuit_cyan")));
    Tip->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/0_/Warehouse/Greyline/Materials/M_circuit_amber.M_circuit_amber")));
}

bool UFarmVRRig::WeaponPose(FTransform& OutGrip) const
{
    if (!bWeaponDrawn || !CanPoint()) return false;
    bool bTracked = Right->IsTracked() && Aim->IsTracked();
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
    bTracked |= bProbeHandTracked;
#endif
    if (!bTracked) return false;
    OutGrip = FTransform(Aim->GetComponentQuat(), Right->GetComponentLocation());
    return true;
}

void UFarmVRRig::HandMessage(const FString& Message)
{
    if (Message!=LastMessage)
    {
        LastMessage=Message;
        HandLabel->SetText(FText::FromString(Message));
    }
    HandTime=1.65f;
}

void UFarmVRRig::UpdateHands(bool bLeft, bool bRight)
{
    const auto* Kit = PC->GetExpeditionLoadout();
    FTransform Pose;
    const bool bArmed = bRight && Kit && WeaponPose(Pose);
    const bool bHolding=bRight && Kit && Kit->GetHeldCount()>0 && CanPoint() && !bSeatedDriver &&
        !PC->IsJetpackActive() && Placement.IsNone();
    if (bHolding)
    {
        CitySupplyArt::InHand(Provision,Kit->GetHeldItem());
        if (const auto* Food=FCitySupplyInfo::FindFood(Kit->GetHeldItem()))
            HandMessage(FString::Printf(TEXT("%s x%d    A  %s    B  Pack"),Food->Label,Kit->GetHeldCount(),
                Food->Id=="Water"?TEXT("Drink"):TEXT("Eat")));
    }
    Provision->SetVisibility(bHolding);
    HandLabel->SetVisibility(HandTime>0.f && CanPoint() && !bSeatedDriver && !PC->IsJetpackActive(),true);
    LeftHand->SetVisibility(bLeft);
    RightHand->SetVisibility(bRight && !bArmed && !bHolding);
    Grip->SetVisibility(bArmed || bHolding);
    if (bArmed || bHolding) Grip->SetWorldLocation(Right->GetComponentLocation());
    const int32 Slot = bArmed ? static_cast<int32>(Kit->GetWeapon()) : INDEX_NONE;
    for (int32 I = 0; I < Weapons.Num(); ++I)
        Weapons[I]->SetVisibility(I == Slot);
    Magazine->SetVisibility(bArmed && Kit->GetWeapon() == EFieldWeapon::Rifle);
    if (Magazine->IsVisible())
        Magazine->SetRelativeLocation(FVector(13,0,-.5 - 24.*FMath::Sin(PI*Kit->GetReloadProgress())));
    Flash->SetVisibility(bArmed && FlashTime > 0.f && Kit->GetWeapon() != EFieldWeapon::Knife);
    if (Flash->IsVisible()) Flash->SetRelativeLocation(FarmVRWeapon::MuzzleOffset(Kit->GetWeapon()));
}

void UFarmVRRig::BuildPanel()
{
    Panel = CreateWidget<UFarmVRPanel>(PC, UFarmVRPanel::StaticClass());
    // The first trigger may be on a lift, before the screen has ever drawn.
    Panel->TakeWidget();
    Screen = NewObject<UWidgetComponent>(Player);
    Screen->SetupAttachment(this);
    Screen->SetWidgetSpace(EWidgetSpace::World);
    Screen->SetDrawSize(FVector2D(800,540));
    Screen->SetPivot(FVector2D(.5,.5));
    Screen->SetWorldScale3D(FVector(.10));
    Screen->SetWindowFocusable(false);
    Screen->SetTickableWhenPaused(true);
    Screen->SetOnlyOwnerSee(true);
    Screen->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Screen->SetGenerateOverlapEvents(false);
    Screen->SetCanEverAffectNavigation(false);
    Screen->SetCastShadow(false);
    Screen->SetVisibility(false);
    Screen->SetWidget(Panel);
    Screen->RegisterComponent();

    Pointer = NewObject<UFarmVRPointer>(Player);
    Pointer->SetupAttachment(Aim);
    Pointer->InteractionSource = EWidgetInteractionSource::Custom;
    Pointer->VirtualUserIndex = 1;
    Pointer->PointerIndex = 1;
    Pointer->RegisterComponent();
    Pointer->SetComponentTickEnabled(false);
}
