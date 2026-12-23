#include "FarmVRRig.h"
#include "FarmPlayerController.h"
#include "FarmVRPanel.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/TextRenderComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Materials/MaterialInterface.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"

void UFarmVRRig::InstallStationSigns()
{
    if (bSignsReady) return;
    bSignsReady = true;
    for (TActorIterator<AActor> It(GetWorld()); It; ++It)
    {
        if (It->ActorHasTag("FarmClinic"))
        {
            // east.py bakes the keyboard prompt into the counter. Cover just
            // that strip in VR, leaving the TRIAGE sign and Joy's face clear.
            auto* Plate = NewObject<UStaticMeshComponent>(*It);
            Plate->SetupAttachment(It->GetRootComponent());
            Plate->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube")));
            Plate->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/0_/Farmstead/M_onyx.M_onyx")));
            Plate->SetRelativeLocation(FVector(-105,0,53));
            Plate->SetRelativeScale3D(FVector(.03,2.38,.36));
            Plate->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Plate->SetGenerateOverlapEvents(false);
            Plate->SetCanEverAffectNavigation(false);
            Plate->SetCastShadow(false);
            Plate->RegisterComponent();
            ClinicPlate = Plate;
            auto* Sign = NewObject<UTextRenderComponent>(*It);
            Sign->SetupAttachment(It->GetRootComponent());
            Sign->SetRelativeLocationAndRotation(FVector(-107,0,53),FRotator(0,180,0));
            Sign->SetHorizontalAlignment(EHTA_Center);
            Sign->SetVerticalAlignment(EVRTA_TextCenter);
            Sign->SetWorldSize(15.f);
            Sign->SetTextRenderColor(FColor(147,218,218));
            Sign->SetText(FText::FromString(TEXT("JOY   /   TRIGGER FOR CARE")));
            Sign->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Sign->SetCanEverAffectNavigation(false);
            Sign->SetCastShadow(false);
            Sign->SetCullDistance(1400.f);
            Sign->RegisterComponent();
            ClinicSign = Sign;
        }
        if (!It->ActorHasTag("EastLift") && !It->ActorHasTag("KeepUp") && !It->ActorHasTag("KeepDown")) continue;
        auto* Sign = It->FindComponentByClass<UTextRenderComponent>();
        if (!Sign || !Sign->ComponentHasTag("FarmLiftSign")) continue;
        LiftSigns.Add(Sign, Sign->Text);
        Sign->SetText(FText::FromString(It->ActorHasTag("EastLift") ? TEXT("TRIGGER / FLOOR") :
            It->ActorHasTag("KeepUp") ? TEXT("TRIGGER / UP") : TEXT("TRIGGER / DOWN")));
    }
}

void UFarmVRRig::RestoreStationSigns()
{
    for (const auto& Pair : LiftSigns)
        if (Pair.Key.IsValid()) Pair.Key->SetText(Pair.Value);
    LiftSigns.Reset();
    if (ClinicSign.IsValid()) ClinicSign->DestroyComponent();
    ClinicSign.Reset();
    if (ClinicPlate.IsValid()) ClinicPlate->DestroyComponent();
    ClinicPlate.Reset();
    bSignsReady = false;
}

bool UFarmVRRig::OpenStation()
{
    if (!Panel || bOpen || !CanPoint() || bWeaponDrawn || !Panel->BeginVisit(Player)) return false;
    PC->SelectFarmActor(nullptr);
    SetPanel(true);
    return true;
}

void UFarmVRRig::AdvanceTransfer(float Dt)
{
    // Do not move the camera from inside Slate's button handler. The pending
    // request belongs to this panel and is discarded on focus loss or cancel.
    constexpr float FadeSeconds = .14f;
    if (FadeTime <= 0.f)
    {
        ReleasePointer();
        Beam->SetVisibility(false);
        Tip->SetVisibility(false);
        FadeTime = FadeSeconds;
        if (PC->PlayerCameraManager)
            PC->PlayerCameraManager->StartCameraFade(0.f,1.f,FadeSeconds,FLinearColor::Black,false,true);
        return;
    }
    FadeTime -= Dt;
    if (FadeTime > 0.f) return;
    if (Panel->TravelToFloor(Player))
    {
        Player->ConsumeMovementInputVector();
        bMoveArmed = bTurnArmed = false;
        bCentered = false;
        SetPanel(false);
    }
    else if (!Panel->StillInRange(Player)) SetPanel(false);
    else Panel->RefreshPanel(PC);
    if (PC->PlayerCameraManager)
        PC->PlayerCameraManager->StartCameraFade(1.f,0.f,.2f,FLinearColor::Black,false,false);
}
