#include "FarmVRRig.h"
#include "FarmPlayerController.h"
#include "FarmTerminal.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EnhancedInputSubsystems.h"
#include "InputMappingContext.h"
#include "GameFramework/Character.h"
#include "IXRTrackingSystem.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

bool UFarmVRRig::MayStart(const AFarmPlayerController& Controller)
{
    const TCHAR* Args = FCommandLine::Get();
    const UWorld* World = Controller.GetWorld();
    if (!World || !GEngine || FParse::Param(Args, TEXT("nohmd"))) return false;
    // Quest launches from its library without -vr. OpenXR may still be starting.
    return PLATFORM_ANDROID || (GEngine->XRSystem.IsValid() &&
        (World->WorldType == EWorldType::PIE || FParse::Param(Args, TEXT("vr"))));
}

bool UFarmVRRig::StereoActive(const AFarmPlayerController& Controller)
{
    UWorld* World = Controller.GetWorld();
    UGameViewportClient* Client = World ? World->GetGameViewport() : nullptr;
    return Client && Client->Viewport && GEngine && GEngine->XRSystem.IsValid()
        && GEngine->IsStereoscopic3D(Client->Viewport)
        && GEngine->XRSystem->IsHeadTrackingAllowedForWorld(*World);
}

bool AFarmPlayerController::TryStartVR()
{
    auto* Body = Cast<ACharacter>(GetPawn());
    if (!Body || !UFarmVRRig::StereoActive(*this)) return false;
    if (!IsFarmVR() && (IsDriving() || IsVaulting() || bJetpackActive || !StandForTravel())) return false;
    bAwaitingStereo = false;
    if (IsFarmVR()) return true;
    CloseKit();
    StopFire();
    StopAim();
    if (bBuildMode) CancelBuildMode();
    if (ExploreArm.IsValid()) RestoreFarmView();
    bMovingToDestination = false;
    ClearSelection();
    if (Terminal)
    {
        Terminal->DeactivateWidget();
        Terminal->RemoveFromParent();
        Terminal = nullptr;
    }
    if (auto* Input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
        if (FarmMapping) Input->RemoveMappingContext(FarmMapping);

    SetInputMode(FInputModeGameOnly());
    SetShowMouseCursor(false);
    SetViewTarget(Body);
    VRRig = NewObject<UFarmVRRig>(Body);
    VRRig->Start(*this, *Body);
    if (bFirstControls) OfferControls();
    UE_LOG(LogTemp, Display, TEXT("AshFarm %s active. Touch controls enabled on this player."),
        bStereoOnly ? TEXT("Quest standalone") : TEXT("PCVR"));
    return true;
}

bool AFarmPlayerController::GetVRWeaponPose(FTransform& OutGrip) const
{
    return VRRig && VRRig->WeaponPose(OutGrip);
}

bool AFarmPlayerController::IsAiming() const
{
    return VRRig ? VRRig->Sighted() : bAiming;
}

float AFarmPlayerController::AimFraction() const
{
    return VRRig ? VRRig->SightAlpha() : AimAlpha;
}

void AFarmPlayerController::StopVR()
{
    if (!VRRig) return;
    RemoveInjury();
    ClearSelection();
    VRRig->Shutdown();
    VRRig = nullptr;
    if (bStereoOnly) return;
    if (GetLocalPlayer() && FarmMapping && !IsActorBeingDestroyed())
        if (auto* Input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
            Input->AddMappingContext(FarmMapping, 0);
    SetShowMouseCursor(true);
}
