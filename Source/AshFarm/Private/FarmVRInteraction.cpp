#include "FarmVRRig.h"
#include "FarmPlayerController.h"
#include "FarmVRPanel.h"
#include "AshFarmWarehouse.h"
#include "CitySupplies.h"
#include "FarmGlazing.h"
#include "FarmGate.h"
#include "FarmInteractable.h"
#include "GreylineConsole.h"
#include "HandPump.h"
#include "PlantBed.h"
#include "PlantBase.h"
#include "TradeStation.h"
#include "NightWatch.h"
#include "ExpeditionLoadout.h"
#include "FarmBuildingSubsystem.h"
#include "SeedLab.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/StaticMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "MotionControllerComponent.h"

namespace FarmVR
{
    constexpr double Reach = 450.; // Same inspection range as desktop first person.
    bool IntactPane(UWorld* World, const FVector& From, const FVector& To, FHitResult& Hit)
    {
        auto* Windows = World->GetSubsystem<UFarmWindowSystem>();
        return Windows && Windows->Intercept(From, To, Hit, true);
    }

    bool TraceFromHand(ACharacter& Player, const FVector& From, const FVector& Direction, FHitResult& Hit)
    {
        const FVector To = From + Direction*Reach;
        const bool bHit = Player.GetWorld()->LineTraceSingleByChannel(Hit, From, To,
            ECC_Visibility, FCollisionQueryParams(SCENE_QUERY_STAT(FarmVRTarget), true, &Player));
        if (IntactPane(Player.GetWorld(), From, To, Hit)) return false;
        return bHit;
    }
}

bool UFarmVRRig::CanPoint() const
{
    return bFocused && !bTouchingWall && !bOpen && PC && !PC->IsIncapacitated();
}

bool UFarmVRRig::IsHandClear(const FVector& Hand) const
{
    FHitResult Glass;
    const FVector Eye = Eyes->GetComponentLocation();
    return !GetWorld()->LineTraceTestByChannel(Eye, Hand, ECC_Visibility,
        FCollisionQueryParams(SCENE_QUERY_STAT(FarmVRHand), true, Player.Get())) &&
        !FarmVR::IntactPane(GetWorld(), Eye, Hand, Glass);
}

bool UFarmVRRig::Trace(FHitResult& Hit) const
{
    Hit = FHitResult();
    if (!CanPoint() || !Aim->IsTracked() || !Right->IsTracked() || bSeatedDriver || PC->IsJetpackActive()) return false;
    const FVector From = Aim->GetComponentLocation();
    if (!IsHandClear(From)) return false;
    return FarmVR::TraceFromHand(*Player, From, Aim->GetForwardVector(), Hit);
}

void UFarmVRRig::ReleasePointer()
{
    if (Pointer && bPressedWidget) Pointer->ReleasePointerKey(EKeys::LeftMouseButton);
    bPressedWidget = false;
}

void UFarmVRRig::SetPanel(bool bNewOpen)
{
    if (!Panel || !Screen || bOpen == bNewOpen) return;
    ReleasePointer();
    Pointer->MoveToHit(FHitResult());
    bOpen = bNewOpen;
    bSighted = false;
    SightProgress = 0.f;
    bShowVitals = false;
    if (Vitals) Vitals->SetVisibility(false);
    bRequireRelease = true;
    bWeaponDrawn = false;
    Screen->SetVisibility(bOpen);
    if (!bOpen)
    {
        if (FadeTime > 0.f && !bTouchingWall && PC->PlayerCameraManager)
            PC->PlayerCameraManager->StopCameraFade();
        FadeTime = 0.f;
        Panel->ClearContext();
        PC->SelectFarmActor(nullptr);
        bHasTarget = false;
        return;
    }

    Player->GetCharacterMovement()->StopMovementImmediately();
    const FVector Eye = Eyes->GetComponentLocation();
    // Test the footprint, including the corners. Near a wall prefer the same
    // apparent size at shorter range, then move the panel to the clear side.
    bool bPlaced = false;
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(FarmVRScreen), false, Player.Get());
    // At the counter leave the medic visible beside the panel.
    const bool bClinic = Panel->VisitingClinic();
    for (double Angle : {bClinic ? 32. : 0., -38., bClinic ? 0. : 38., -72., 72.})
    {
        const FRotator Yaw(0, Eyes->GetComponentRotation().Yaw + Angle, 0);
        for (double Scale : {1., .82, .65})
        {
            const FVector Center = Eye + (Yaw.Vector()*94. - FVector(0,0,15))*Scale;
            const FRotator Facing = (Eye-Center).Rotation();
            FHitResult Glass;
            if (GetWorld()->LineTraceTestByChannel(Eye, Center, ECC_Visibility, Query) ||
                FarmVR::IntactPane(GetWorld(), Eye, Center, Glass) ||
                GetWorld()->OverlapBlockingTestByChannel(Center, Facing.Quaternion(), ECC_Visibility,
                    FCollisionShape::MakeBox(FVector(1,40,27)*Scale), Query)) continue;
            Screen->SetWorldLocationAndRotation(Center, Facing);
            Screen->SetWorldScale3D(FVector(.1*Scale));
            bPlaced = true;
            break;
        }
        if (bPlaced) break;
    }
    if (!bPlaced)
    {
        SetPanel(false);
        return;
    }
    Panel->RefreshPanel(PC);
    Screen->RequestRedraw();
    RefreshIn = .12f;
}

void UFarmVRRig::SelectTarget(const FHitResult& Hit)
{
    AActor* Target = Hit.GetActor();
    if (!IsValid(Target) || !Target->GetClass()->ImplementsInterface(UFarmInteractable::StaticClass())) return;
    if (const auto* Lab = Cast<ASeedLab>(Target); Lab && !Lab->CanUse(PC)) return;
    if (auto* Bed=Cast<APlantBed>(Target); Bed && Bed->CurrentPlant && Bed->CurrentPlant->IsMature())
    {
        if (!Bed->HarvestToHand()) HandMessage(TEXT("Use A or B to free your hand"));
        return;
    }
    if (Target->IsA<ATradeStation>() || Target->IsA<AHandPump>() || Target->IsA<APlantBed>() || Target->IsA<AAshFarmWarehouse>()
        || Target->IsA<AFarmGate>() || Target->IsA<ASeedLab>())
    {
        if (Panel && PC->SelectFarmActor(Target))
        {
            SelectionPoint = Hit.ImpactPoint;
            bHasTarget = true;
            SetPanel(true);
        }
    }
    else if (auto* Console = Cast<AGreylineConsole>(Target))
    {
        if (Console->CanUse(PC)) Console->ToggleLights();
    }
    else IFarmInteractable::Execute_OnFarmInteracted(Target, PC);
}

void UFarmVRRig::ShowConstruction()
{
    if (bOpen && Panel && !PC->IsJetpackActive() && !bSeatedDriver) Panel->ShowConstruction();
}

void AFarmPlayerController::OpenPackControls()
{
    if (VRRig && VRRig->bOpen && VRRig->Panel) VRRig->Panel->ShowControls();
}

void UFarmVRRig::BeginPlacement(FName Recipe)
{
    SetPanel(false);
    Placement=Recipe;
    bRequireRelease=true;
}

// A custom plane hit keeps the display out of gameplay collision and gun traces.
FHitResult UFarmVRRig::PanelHit(UWidgetComponent& Display, const FVector& From, const FVector& Ray)
{
    const FVector Normal = Display.GetForwardVector();
    const double Dot = FVector::DotProduct(Ray, Normal);
    if (Dot >= -0.001) return {};
    const double Distance = FVector::DotProduct(Display.GetComponentLocation() - From, Normal)/Dot;
    if (Distance <= 0. || Distance > 200.) return {};
    const FVector Point = From + Ray*Distance;
    FVector2D Pixel;
    if (Display.GetCurrentDrawSize().GetMin() <= 0.) return {};
    Display.GetLocalHitLocation(Point, Pixel);
    const FVector2D Size = Display.GetDrawSize();
    if (Pixel.X < 0 || Pixel.Y < 0 || Pixel.X >= Size.X || Pixel.Y >= Size.Y) return {};
    FHitResult Hit(Display.GetOwner(), &Display, Point, Normal);
    Hit.bBlockingHit = true;
    Hit.TraceStart = From;
    Hit.TraceEnd = Point;
    Hit.Distance = Distance;
    Hit.Location = Hit.ImpactPoint = Point;
    return Hit;
}

bool UFarmVRRig::UpdateRay(bool bTracked, bool bPressed, bool bReleased)
{
    const bool bPoint = bTracked && !bTouchingWall;
    bool bAttack = false;
    const FVector From = Aim->GetComponentLocation();
    const FVector Forward = Aim->GetForwardVector();
    FHitResult Hit;
    if (bOpen)
    {
        if (bHasTarget && (!PC->GetSelectedFarmActor() ||
            FVector::DistSquared(Eyes->GetComponentLocation(), SelectionPoint) > FMath::Square(FarmVR::Reach + 110.)))
        {
            SetPanel(false);
            return false;
        }
        if (bPoint)
        {
            // Reject rays outside the panel before tracing for occlusion.
            Hit = PanelHit(*Screen, From, Forward);
            FHitResult Glass;
            if (Hit.bBlockingHit && (!IsHandClear(From) ||
                GetWorld()->LineTraceTestByChannel(From, Hit.ImpactPoint, ECC_Visibility,
                FCollisionQueryParams(SCENE_QUERY_STAT(FarmVRPanelOcclusion), true, Player.Get())) ||
                FarmVR::IntactPane(GetWorld(), From, Hit.ImpactPoint, Glass)))
                Hit = FHitResult();
        }
        Pointer->MoveToHit(Hit);
        if (bReleased || !bPoint) ReleasePointer();
        if (Hit.bBlockingHit && bPressed && !bPressedWidget)
        {
            bPressedWidget = true;
            Pointer->PressPointerKey(EKeys::LeftMouseButton);
        }
    }
    else if (!Placement.IsNone() && bPoint && CanPoint() && IsHandClear(From))
    {
        const FVector End=From+Forward*1250.;
        const bool Ground=GetWorld()->LineTraceSingleByChannel(Hit,From,End,ECC_Visibility,
            FCollisionQueryParams(SCENE_QUERY_STAT(FarmBuildVR),true,Player.Get())) &&
            !FarmVR::IntactPane(GetWorld(),From,End,Hit) && Hit.GetActor() && Hit.ImpactNormal.Z>.93;
        const bool Shelter=Placement=="Shelter";
        const bool Laser=Placement=="WatchBeam";
        auto* Watch=ANightWatch::Find(GetWorld());
        auto* Buildings=GetWorld()->GetSubsystem<UFarmBuildingSubsystem>();
        const bool Clear=Ground && (Shelter
            ? Hit.GetActor()->ActorHasTag("FarmGround") && Buildings && Buildings->CanBuild("Shelter",Hit.ImpactPoint)
            : Watch && FMath::Abs(Hit.ImpactPoint.Z)<30. && Watch->SiteError(Hit.ImpactPoint,Laser).IsEmpty());
        const TCHAR* Label=Shelter?TEXT("Shelter"):Laser?TEXT("Laser"):TEXT("Auto MG");
        HandMessage(FString::Printf(TEXT("%s    %s    Grip: Cancel"),Label,Clear?TEXT("Trigger: Build"):TEXT("Site blocked")));
        if (Clear && bPressed)
        {
            const bool Done=Shelter ? Buildings->Build("Shelter",Hit.ImpactPoint)!=nullptr : Watch->Deploy(Hit.ImpactPoint,Laser);
            if (Done) Placement=NAME_None;
            HandMessage(Done?TEXT("Built"):TEXT("Check site and materials"));
        }
    }
    else if (bSighted && bPoint && CanPoint())
    {
        // When sighted the reticle owns the trigger, even if the lowered
        // controller happens to point at an item, lift or terminal.
        bAttack = true;
    }
    else if (Placement.IsNone() && bPoint && CanPoint() && IsHandClear(From))
    {
        auto* Supplies = GetWorld()->GetSubsystem<UCitySupplies>();
        const FTransform Pose = Aim->GetComponentTransform();
        FString Prompt;
        FVector Contact;
        if (Supplies && Supplies->Focus(*PC, Prompt, bPressed, &Pose, &Contact))
        {
            if (!Prompt.IsEmpty()) HandMessage(Prompt);
            Hit.bBlockingHit = true;
            Hit.Distance = FVector::Dist(From, Contact);
            Hit.Location = Hit.ImpactPoint = Contact;
        }
        else
        {
            // Pads and the clinic use proximity, not a blocking farm actor.
            const bool bHit = FarmVR::TraceFromHand(*Player, From, Forward, Hit);
            const auto* Target = bHit ? Hit.GetActor() : nullptr;
            const bool bInteractive = IsValid(Target) &&
                Target->GetClass()->ImplementsInterface(UFarmInteractable::StaticClass());
            if (bPressed && OpenStation()) Hit = FHitResult();
            else if (bInteractive)
            {
                if (bPressed) SelectTarget(Hit);
            }
            else bAttack = true;
        }
    }

    // Finish dispatching the press before hiding its widget and releasing the pointer.
    if (bOpen && Panel && Panel->ControlsCloseRequested())
    {
        PC->AcknowledgeControls();
        SetPanel(false);
        Hit = FHitResult();
    }
    if (bOpen && Panel && !Panel->PlacementRequest().IsNone()) BeginPlacement(Panel->PlacementRequest());
    const bool bPointer = bPoint && !bAttack;
    Beam->SetVisibility(bPointer);
    Tip->SetVisibility(bPointer && Hit.bBlockingHit);
    if (!bPointer) return bAttack;
    const double Distance = Hit.bBlockingHit ? Hit.Distance : (bOpen ? 110. : 170.);
    Beam->SetWorldTransform(FTransform(Forward.Rotation(),From + Forward*(Distance*.5),
        FVector(Distance*.01,.0014,.0014)));
    if (Hit.bBlockingHit)
    {
        Tip->SetWorldTransform(FTransform(Tip->GetComponentQuat(),Hit.ImpactPoint - Forward*.5,
            FVector(FMath::Clamp(Distance*.00011,.011,.034))));
    }
    return false;
}
