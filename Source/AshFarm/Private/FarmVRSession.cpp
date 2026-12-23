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
    return World && GEngine && GEngine->XRSystem.IsValid() && !FParse::Param(Args, TEXT("nohmd"))
        && (World->WorldType == EWorldType::PIE || FParse::Param(Args, TEXT("vr")));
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
    bAwaitingStereo = false;
    if (IsFarmVR()) return true;
    if (IsDriving() || IsVaulting() || bJetpackActive || !StandForTravel()) return false;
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
    UE_LOG(LogTemp, Display, TEXT("AshFarm PCVR active. Touch controls enabled on this player."));
    return true;
}

bool AFarmPlayerController::GetVRWeaponPose(FTransform& OutGrip) const
{
    return VRRig && VRRig->WeaponPose(OutGrip);
}

void AFarmPlayerController::StopVR()
{
    if (!VRRig) return;
    ClearSelection();
    VRRig->Shutdown();
    VRRig = nullptr;
    if (GetLocalPlayer() && FarmMapping && !IsActorBeingDestroyed())
        if (auto* Input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
            Input->AddMappingContext(FarmMapping, 0);
    SetShowMouseCursor(true);
}
