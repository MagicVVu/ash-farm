#include "FarmPlayerController.h"
#include "CitySupplyArt.h"
#include "FieldPack.h"
#include "FarmVRRig.h"
#include "GreylineRover.h"
#include "FieldWeaponInfo.h"
#include "Engine/GameViewportClient.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SBox.h"

#include "Camera/CameraComponent.h"
#include "CharacterAppearanceComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "ExpeditionLoadout.h"
#include "FarmTerminal.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/HUD.h"
#include "Kismet/GameplayStatics.h"

namespace FieldView
{
    // Keep the horizon and the weapon projection independent. All sight sockets
    // still travel to the optical axis, regardless of the relaxed carry pose.
    constexpr float WalkFov = 94.f;
    constexpr float HandFov = 88.f;
    enum EPart { Knife, Rifle, Rocket, Laser, Eagle, Grip, Support, Left, Right, RestL, RestR,
        Flash, Mag, Round, Cell, EagleMag, Count };
    constexpr const TCHAR* Parts[]={TEXT("GripR"),TEXT("SupportL"),TEXT("OpenL"),TEXT("OpenR"),
        TEXT("RestL"),TEXT("RestR"),TEXT("Flash"),TEXT("Mag"),TEXT("RocketRound"),TEXT("Cell"),TEXT("EagleMag")};
    static_assert(FieldWeapons::Count==Grip && UE_ARRAY_COUNT(Parts)+Grip==Count);
    const FVector Hip[]={{39,19,-17},{39,17,-23},{42,22,-26},{40,18,-26},{42,15,-16}};
    constexpr float Zoom[]={WalkFov,64.f,56.f,61.f,70.f};
    FTransform RestPose(double Side)
    {
        return FTransform(FRotator(-4,-22*Side,17*Side),FVector(35,20*Side,-23));
    }
    float Bell(float T)
    {
        const float S=FMath::Sin(PI*FMath::Clamp(T,0.f,1.f));
        return S*S;
    }
}

void AFarmPlayerController::AdvanceGesture(const UExpeditionLoadoutComponent& Kit, float Dt)
{
    Gesture.Advance(Dt);
    const FName Vehicle = IsDriving() ? Rover->GetVehicleType() : bJetpackActive ? FName("Jetpack") : NAME_None;
    if (HandVehicle!=Vehicle)
    {
        Gesture.Travel(Vehicle.IsNone() ? HandVehicle : Vehicle,!Vehicle.IsNone());
        HandVehicle=Vehicle;
    }
    if (Consumption!=Kit.GetConsumedSerial())
    {
        Consumption=Kit.GetConsumedSerial();
        if (Vehicle.IsNone()) Gesture.Consume(Kit.GetLastConsumed());
    }
    if (Kit.IsDowned()) Gesture={};
}

bool AFarmPlayerController::IsIncapacitated() const
{
    const auto* Kit=GetExpeditionLoadout();
    return Kit && Kit->IsDowned();
}

bool AFarmPlayerController::HasFieldControl() const
{
    return Exploring() && !IsDriving() && !bJetpackActive && !bKitMenu && !bBuildMode && !IsVaulting()
        && (!Terminal || Terminal->GetPage().IsNone()) && !IsIncapacitated();
}

void AFarmPlayerController::StopFire()
{
    bTriggerHeld=bVehicleTriggerHeld=false;
}

void AFarmPlayerController::StopAim()
{
    if (!bAiming) return;
    bAiming=false;
    SyncFirstPersonInput();
}

void AFarmPlayerController::ResetShoulderAim()
{
    if (!bFirstPerson && AimAlpha>0.f)
    {
        if (ExploreArm.IsValid()) ExploreArm->TargetArmLength=ShoulderDistance;
        if (ExploreCamera.IsValid()) ExploreCamera->SetFieldOfView(ShoulderBaseFov);
        AimAlpha=0.f;
    }
}

void AFarmPlayerController::PressKit()
{
    // A middle-button drag still orbits in shoulder view. A tap opens the kit.
    bKitClick=!bKitMenu && !bFirstPerson && HasFieldControl();
    if (!bKitClick) ToggleKit();
}

void AFarmPlayerController::ReleaseKit()
{
    if (bKitClick) ToggleKit();
    bKitClick=false;
}

void AFarmPlayerController::ToggleKit()
{
    if (bKitMenu) { CloseKit(); return; }
    if (IsDriving() || IsFarmVR() || IsIncapacitated() || IsVaulting() || bJetpackActive || bBuildMode) return;
    auto* Viewport=GetWorld()->GetGameViewport();
    if (!Viewport || !GetExpeditionLoadout()) return;
    if (Terminal && !Terminal->GetPage().IsNone())
    {
        Terminal->Command("Close");
        if (!Terminal->GetPage().IsNone()) return;
    }
    StopFire();
    StopAim();
    bKitMenu=true;
    if (Terminal) Terminal->SetVisibility(ESlateVisibility::Collapsed);
    PackWidget=SNew(SBox).Padding(32)
    [
        SNew(SScaleBox).Stretch(EStretch::ScaleToFit)
        [
            SNew(SBox).WidthOverride(800).HeightOverride(540)[FieldPack::Build(this,false)]
        ]
    ];
    Viewport->AddViewportWidgetContent(PackWidget.ToSharedRef(),100);
    SyncFirstPersonInput();
}

void AFarmPlayerController::CloseKit()
{
    if (!bKitMenu) return;
    bKitMenu=false;
    if (PackWidget)
    {
        if (auto* Viewport=GetWorld()->GetGameViewport()) Viewport->RemoveViewportWidgetContent(PackWidget.ToSharedRef());
        PackWidget.Reset();
    }
    if (Terminal) Terminal->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    SyncFirstPersonInput();
}

void AFarmPlayerController::OpenPackBuild()
{
    if (VRRig) { VRRig->ShowConstruction(); return; }
    if (!bKitMenu || !Terminal) return;
    CloseKit();
    Terminal->Command("Build");
}

void AFarmPlayerController::StartReach()
{
    StopFire();
    StopAim();
    ReachTime=.49f;
    NextAimCheck=0;
}

void AFarmPlayerController::ChooseSlot(int32 Slot)
{
    CloseKit();
    auto* Loadout=GetExpeditionLoadout();
    const bool CanHandleFood=Loadout && Loadout->GetHeldCount()>0 && !IsVaulting() &&
        !IsDriving() && !bJetpackActive && !bBuildMode && (!Terminal || !Terminal->Modal());
    if ((!HasFieldControl() && !CanHandleFood) || HealTime>0.f || Slot<0 || Slot>1) return;
    StopFire();
    StopAim();
    if (auto* Kit=GetExpeditionLoadout())
    {
        const bool Holding=Kit->GetHeldCount()>0;
        if (!Kit->PressSlot(Slot))
        {
            if (Terminal) Terminal->Notify(Holding ? TEXT("Pack full") : TEXT("Cannot draw a weapon right now"));
        }
        else if (Holding)
        {
            StartReach();
            if (Terminal && Terminal->GetPage()=="Inspect") Terminal->Refresh();
        }
    }
}

void AFarmPlayerController::ReloadWeapon()
{
    CloseKit();
    auto* Kit=GetExpeditionLoadout();
    if (!Kit || !HasFieldControl() || HealTime>0.f || !Kit->Reload()) return;
    StopFire();
    StopAim();
}

void AFarmPlayerController::HealPlayer()
{
    CloseKit();
    auto* Kit=GetExpeditionLoadout();
    if (!Kit || !HasFieldControl() || HealTime>0.f) return;
    if (!Kit->UseMedkit())
    {
        if (Terminal) Terminal->Notify(Kit->GetHealth()>=100.f ? TEXT("Health full") :
            Kit->IsReloading() ? TEXT("Finish reloading first") : TEXT("No medkits"));
        return;
    }
    StopFire();
    StopAim();
    ReachTime=0.f;
    HealTime=.95f;
}

void AFarmPlayerController::EnterFieldView()
{
    using namespace FieldView;
    auto* Camera=ExploreCamera.Get();
    if (!Camera || !GetPawn() || !IsLocalPlayerController()) return;
    bPriorFPScale=Camera->bEnableFirstPersonScale;
    bPriorFPFov=Camera->bEnableFirstPersonFieldOfView;
    PriorScale=Camera->FirstPersonScale;
    PriorFov=Camera->FirstPersonFieldOfView;
    PriorWorldFov=Camera->FieldOfView;
    Camera->SetEnableFirstPersonFieldOfView(true);
    Camera->SetEnableFirstPersonScale(true);
    Camera->SetFirstPersonScale(.47f);
    Camera->SetFieldOfView(WalkFov);
    Camera->SetFirstPersonFieldOfView(HandFov);
    PriorLook=Camera->GetComponentRotation();
    if (auto* Kit=GetExpeditionLoadout()) ShotNumber=Kit->GetShotSerial();
    WeaponMotion={};
    Gesture={};
    HandVehicle=NAME_None;
    if (auto* Kit=GetExpeditionLoadout()) Consumption=Kit->GetConsumedSerial();
    if (ViewParts.Num()==Count && IsValid(ViewParts[0]) && ViewParts[0]->GetOwner()==GetPawn()) return;
    ViewParts.Reset();
    for (int32 Index=0; Index<Count; ++Index)
    {
        const TCHAR* Name=Index<Grip ? FieldWeapons::List[Index].Asset : Parts[Index-Grip];
        const FString Id=FString::Printf(TEXT("SM_FP_%s"),Name);
        auto* Piece=NewObject<UStaticMeshComponent>(GetPawn(),FName(*Id));
        Piece->SetupAttachment(Camera);
        Piece->SetMobility(EComponentMobility::Movable);
        Piece->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Game/0_/Combat/Arsenal/%s.%s"),*Id,*Id)));
        Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Piece->SetGenerateOverlapEvents(false);
        Piece->SetCanEverAffectNavigation(false);
        Piece->SetCastShadow(false);
        Piece->SetOnlyOwnerSee(true);
        Piece->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);
        Piece->SetVisibility(false);
        Piece->RegisterComponent();
        ViewParts.Add(Piece);
    }
    HandProvision=NewObject<UStaticMeshComponent>(GetPawn());
    HandProvision->SetupAttachment(ViewParts[Grip]);
    HandProvision->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    HandProvision->SetCanEverAffectNavigation(false);
    HandProvision->SetCastShadow(false);
    HandProvision->SetOnlyOwnerSee(true);
    HandProvision->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);
    HandProvision->SetVisibility(false);
    HandProvision->RegisterComponent();
}

void AFarmPlayerController::StowHands()
{
    if (HandProvision) HandProvision->SetVisibility(false);
    for (const auto& Part : ViewParts)
        if (IsValid(Part) && Part->IsVisible()) Part->SetVisibility(false);
    WeaponMotion={};
    StepOffsetZ=0.f;
    SightProgress=AimAlpha=Stride=Run=AirLift=0.f;
    ViewLag=FVector2D::ZeroVector;
}

void AFarmPlayerController::ExitFieldView()
{
    CloseKit();
    StopFire();
    StopAim();
    StowHands();
    if (auto* Camera=ExploreCamera.Get())
    {
        Camera->SetEnableFirstPersonScale(bPriorFPScale);
        Camera->SetEnableFirstPersonFieldOfView(bPriorFPFov);
        Camera->SetFirstPersonScale(PriorScale);
        Camera->SetFirstPersonFieldOfView(PriorFov);
        Camera->SetFieldOfView(PriorWorldFov);
    }
}

void AFarmPlayerController::TickFlightHands(float Dt)
{
    using namespace FieldView;
    if (WeaponMotion.Visible!=INDEX_NONE || !ViewParts[Left]->IsVisible()) StowHands();
    const auto* Pilot=GetPawn()->FindComponentByClass<UCharacterAppearanceComponent>();
    const float Bank=Pilot ? Pilot->FlightBank() : 0.f;
    const FVector Velocity=GetPawn()->GetVelocity()*UGameplayStatics::GetGlobalTimeDilation(this);
    const float Vertical=FMath::Clamp(float(Velocity.Z/1350.),-1.f,1.f);
    const float Speed=FMath::Clamp(float(Velocity.Size2D()/11250.),0.f,1.f);
    const float Brace=Vertical<0.f ? 1.f-FMath::SmoothStep(30.f,330.f,HeightAboveGround) : 0.f;
    FlightSpeedAlpha=FMath::FInterpTo(FlightSpeedAlpha,Speed,Dt,7.f);
    FlightBrace=FMath::FInterpTo(FlightBrace,Brace,Dt,12.f);
    ExploreCamera->SetFieldOfView(WalkFov+3.f*FlightSpeedAlpha);
    ExploreCamera->SetFirstPersonFieldOfView(HandFov);
    StepAngle=FMath::Fmod(StepAngle+(3.f+FlightSpeedAlpha*8.f)*Dt,2.f*PI);
    const float Thrust=Bell(TakeoffTime/.36f);
    for (const int32 Hand : {Left,Right})
    {
        const float Side=Hand==Left ? -1.f : 1.f;
        const float Lean=Side*Bank;
        const float Float=FMath::Sin(StepAngle+Side)*.8f;
        const FVector Position(38.+7.*FlightBrace-2.*Lean+Thrust*3.,
            Side*(22.+FlightSpeedAlpha*3.-FlightBrace*5.+Thrust*2.),
            -15.-Vertical*2.-Lean*4.+FlightBrace*4.-3.*FlightSpeedAlpha+Float+Thrust*4.);
        const FRotator Rotation(-6.-12.*FlightSpeedAlpha+13.*FlightBrace,
            -Side*(14.+9.*FlightBrace)-Bank*8.,Side*(28.+FlightSpeedAlpha*20.)-Bank*18.);
        ViewParts[Hand]->SetVisibility(true);
        ViewParts[Hand]->SetRelativeLocationAndRotation(Position,Rotation);
    }
}

void AFarmPlayerController::TickFieldView(float Dt)
{
    using namespace FieldView;
    auto* Kit=GetExpeditionLoadout();
    if (!Kit || !IsLocalPlayerController()) return;
    const bool bDown=Kit->IsDowned();
    const bool bMenu=Terminal && !Terminal->GetPage().IsNone();
    if (bDown || bMenu || bJetpackActive || IsDriving()) CloseKit();
    if (bDown)
    {
        bMovingToDestination=false;
        if (bSprinting || bStaggered)
        {
            bSprinting=bStaggered=false;
            ApplyTravelView();
        }
        bSprintRequested=bSprintBlocked=false;
        HealTime=ReachTime=0.f;
        if (bBuildMode) CancelBuildMode();
    }
    if (!HasFieldControl())
    {
        if (!IsDriving() || bMenu || bDown) StopFire();
        StopAim();
    }
    else if (bTriggerHeld && ReachTime<=0.f && HealTime<=0.f) Kit->Fire(nullptr,true);
    // An empty magazine can start reloading inside Fire. Keep the trigger
    // held for automatic weapons but require a new sight command afterwards.
    if (Kit->IsHolstered() || Kit->IsReloading() || Kit->GetWeapon()==EFieldWeapon::Knife ||
        (Kit->GetWeapon()==EFieldWeapon::Laser && Kit->IsOverheated())) StopAim();
    Kit->SetWeaponHidden(bFirstPerson || IsDriving() || bJetpackActive || IsVaulting());
    Dt/=FMath::Max(.01f,UGameplayStatics::GetGlobalTimeDilation(this));
    HealTime=FMath::Max(0.f,HealTime-Dt);
    ReachTime=FMath::Max(0.f,ReachTime-Dt);
    auto* Camera=ExploreCamera.Get();
    if (!Camera) return;
    if (bFieldViewOffset) Camera->ClearAdditiveOffset();
    bFieldViewOffset=false;
    if (bDown && bFirstPerson)
    {
        // Desktop only. Keep the headset pose entirely under tracking control.
        const float Time=Kit->DownDuration-Kit->GetDownedRemaining();
        const float Fall=FMath::SmoothStep(.08f,1.04f,Time);
        const float Tilt=FMath::SmoothStep(.26f,1.13f,Time);
        Camera->AddAdditiveOffset(FTransform(FRotator(-19.f*Fall,0,32.f*Tilt),FVector(0,0,-86.f*Fall)),0.f);
        bFieldViewOffset=true;
    }
    else if (bDown && ExploreArm.IsValid())
    {
        // The ordinary shoulder pivot stays at eye level. Follow the collapsing
        // body without moving the boom through walls or changing the aim input.
        const FVector Body=GetPawn()->GetActorLocation()-FVector(0,0,56);
        const FVector Local=Camera->GetComponentTransform().InverseTransformPosition(Body);
        const float Fall=FMath::SmoothStep(0.f,1.02f,Kit->DownDuration-Kit->GetDownedRemaining());
        Camera->AddAdditiveOffset(FTransform(Local.Rotation()*Fall),0.f);
        bFieldViewOffset=true;
    }
    else if (!bDown && Kit->IsStaggered() && !bFirstPerson && !IsDriving() && !bJetpackActive)
    {
        Camera->AddAdditiveOffset(FTransform(FRotator(-Kit->LandingKick(),0,0)),0.f);
        bFieldViewOffset=true;
    }
    if (!bFirstPerson)
    {
        if (ExploreArm.IsValid() && (bAiming || AimAlpha>0.f))
        {
            AimAlpha=FMath::FInterpTo(AimAlpha,bAiming?1.f:0.f,Dt,16.f);
            ExploreArm->TargetArmLength=FMath::Lerp(ShoulderDistance,145.f,AimAlpha);
            Camera->SetFieldOfView(FMath::Lerp(ShoulderBaseFov,Kit->GetWeapon()==EFieldWeapon::Launcher?56.f:65.f,AimAlpha));
            if (bAiming)
                GetPawn()->SetActorRotation(FRotator(0,ExploreArm->GetComponentRotation().Yaw,0));
        }
        return;
    }
    if (ViewParts.Num()!=Count) return;
    AdvanceGesture(*Kit,Dt);
    if (Kit->GetShotSerial()!=ShotNumber) Gesture={};
    if (Gesture.Active() && !IsDriving() && !IsVaulting() && !bBuildMode && !bKitMenu && !bMenu)
    {
        StowHands();
        Camera->SetFieldOfView(WalkFov);
        Camera->SetFirstPersonFieldOfView(HandFov);
        const auto Hands=Gesture.Sample();
        const bool Eating=!Gesture.Provision().IsNone();
        const auto Present=[this,&Hands](int32 Index,const FTransform& Target,const FTransform& Start)
        {
            FTransform Pose;
            Pose.Blend(Start,Target,Hands.Weight);
            ViewParts[Index]->SetRelativeTransform(Pose);
            ViewParts[Index]->SetVisibility(true);
        };
        Present(RestL,Hands.Left,RestPose(-1));
        Present(Eating?Grip:RestR,Hands.Right,Eating ? FTransform(FRotator(-4,-16,3),FVector(42,16,-13)) :
            RestPose(1));
        if (Eating)
        {
            CitySupplyArt::InHand(HandProvision,Gesture.Provision(),Gesture.BottleOpen());
            HandProvision->SetVisibility(true);
        }
        return;
    }
    if (bDown || IsDriving() || bBuildMode || bKitMenu || (bMenu && ReachTime<=0.f)
        || (GetHUD() && !GetHUD()->bShowHUD) || (Terminal && Terminal->GetVisibility()==ESlateVisibility::Collapsed))
    {
        StowHands();
        Camera->SetFieldOfView(WalkFov);
        Camera->SetFirstPersonFieldOfView(HandFov);
        return;
    }
    if (bJetpackActive)
    {
        TickFlightHands(Dt);
        return;
    }
    if (IsVaulting())
    {
        StowHands();
        Camera->SetFieldOfView(WalkFov);
        Camera->SetFirstPersonFieldOfView(HandFov);
        for (const int32 Hand : {Left,Right})
        {
            const float Side=Hand==Left ? -1.f : 1.f;
            const float Brace=Bell((VaultPhase-(Hand==Left?0.f:.05f))/.85f);
            const float Push=FMath::SmoothStep(.25f,.76f,VaultPhase);
            ViewParts[Hand]->SetVisibility(true);
            ViewParts[Hand]->SetRelativeLocationAndRotation(FVector(37.+Brace*9.-Push*10.,Side*(17.+Push*5.),
                -26.+Brace*18.-Push*7.),FRotator(-9.+Brace*12.-Push*30.,-Side*14.,Side*36.));
        }
        return;
    }
    WeaponMotion.Advance(Kit->IsHolstered() ? INDEX_NONE : int32(Kit->GetWeapon()),Dt);
    if (ShotNumber!=Kit->GetShotSerial())
    {
        ShotNumber=Kit->GetShotSerial();
        if (!Kit->IsHolstered()) WeaponMotion.Fired(Kit->GetWeapon());
    }
    if (WeaponMotion.Visible==INDEX_NONE)
    {
        StowHands();
        PriorLook=Camera->GetComponentRotation();
        Camera->SetFieldOfView(WalkFov);
        Camera->SetFirstPersonFieldOfView(HandFov);
        const bool Holding=Kit->GetHeldCount()>0;
        const float Reach=Bell(ReachTime/.49f);
        auto* Palm=ViewParts[Reach>.12f?Left:RestL].Get();
        Palm->SetVisibility(true);
        FTransform Reaching;
        Reaching.Blend(RestPose(-1),FTransform(FRotator(15,11,-17),FVector(49,-10,-9)),Reach);
        Palm->SetRelativeTransform(Reaching);
        ViewParts[RestR]->SetVisibility(!Holding);
        ViewParts[RestR]->SetRelativeTransform(RestPose(1));
        ViewParts[Grip]->SetVisibility(Holding);
        HandProvision->SetVisibility(Holding);
        if (Holding)
        {
            ViewParts[Grip]->SetRelativeLocationAndRotation(FVector(42+Reach*5,16,-13+Reach*3),FRotator(-4,-16,3));
            CitySupplyArt::InHand(HandProvision,Kit->GetHeldItem());
        }
        return;
    }
    HandProvision->SetVisibility(false);
    const int32 Slot=WeaponMotion.Visible;
    const auto& Mount=FFarmWeaponMotion::Profile(EFieldWeapon(Slot));
    FlightSpeedAlpha=FlightBrace=0.f;
    const bool Blade=Slot==Knife;
    const bool Aim=bAiming && !Blade && !Kit->IsReloading() && HealTime<=0.f && ReachTime<=0.f &&
        !WeaponMotion.bLowering && WeaponMotion.Raised>.72f;
    SightProgress=FMath::Clamp(SightProgress+(Aim ? Dt/Mount.AimSeconds : -Dt/.18f),0.f,1.f);
    AimAlpha=FMath::SmoothStep(0.f,1.f,SightProgress);
    const float Free=1.f-AimAlpha;

    // Turn rate in degrees/sec keeps the same hand inertia across frame rates.
    // Mouse input drives the camera directly, only the carried item trails it.
    const FRotator Look=Camera->GetComponentRotation();
    const FRotator Delta=(Look-PriorLook).GetNormalized();
    PriorLook=Look;
    const FVector2D TurnRate=FVector2D(Delta.Yaw,Delta.Pitch)/FMath::Max(Dt,.001f);
    const FVector2D Turn=(TurnRate/180.).GetClampedToMaxSize(1.);
    const float Response=1.f-FMath::Exp(-12.f*Dt);
    ViewLag=FMath::Lerp(ViewLag,Turn,Response);
    const FVector Velocity=GetPawn()->GetVelocity();
    const bool Grounded=WalkingMovement.IsValid() && WalkingMovement->IsMovingOnGround();
    const float Speed=Grounded ? float(Velocity.Size2D()) : 0.f;
    Stride=FMath::Lerp(Stride,FMath::Min(Speed/320.f,1.f),Response);
    Run=FMath::Lerp(Run,bSprinting ? FMath::SmoothStep(320.f,900.f,Speed) : 0.f,1.f-FMath::Exp(-7.f*Dt));
    AirLift=FMath::Lerp(AirLift,Grounded ? 0.f : FMath::Clamp(float(-Velocity.Z/500.),-1.f,1.f),Response);
    StepAngle=FMath::Fmod(StepAngle+(1.55f+Stride*5.4f+Run*3.6f)*Dt,2.f*PI);
    const float Sway=FMath::Sin(StepAngle);
    const float Step=FMath::Cos(2.f*StepAngle)*Stride;
    const float Swing=Sway*(.11f+Stride*.53f+Run*.46f);
    const float Lift=Sway*.14f*(1.f-Stride)+Step*(.36f+Run*.21f)+AirLift*1.7f;

    // Move the eye and both hands together by less than a centimetre per step.
    // Absorb a hard landing vertically so the player's aim never pitches away.
    StepOffsetZ=-Free*(Step*(.32f+Run*.26f)+Kit->LandingKick()*1.4f);
    Camera->SetFieldOfView(FMath::Lerp(WalkFov+Run*3.f,FieldView::Zoom[Slot],AimAlpha));
    Camera->SetFirstPersonFieldOfView(FMath::Lerp(HandFov,72.f,AimAlpha));
    const float Draw=1.f-WeaponMotion.Raised;
    const float Reach=Bell(ReachTime/.49f);
    const float Healing=Bell(HealTime/.95f);
    const auto Reload=FFarmReload::Sample(EFieldWeapon(Slot),WeaponMotion.bLowering?0.f:Kit->GetServiceProgress());
    FVector Pos=FMath::Lerp(Hip[Slot],FVector(Mount.EyeRelief,-Mount.Sight.Y,-Mount.Sight.Z),AimAlpha);
    Pos+=FVector(0,(Swing-ViewLag.X*1.25+Run*2.)*Free+Reach*6.,
        (Lift-ViewLag.Y-Run*2.)*Free-Reach*12.-Healing*30.);
    const FRotator Rot((Blade?-38. : 2.)*Free-Run*Free*8.,(Blade?-22. : -6.)*Free,
        ((Blade?2. : 1.)+ViewLag.X*2.+Swing*1.2)*Free);
    const FTransform GripPose=WeaponMotion.Offset(AimAlpha)*Reload.Grip*FTransform(Rot,Pos);
    bool Show[Count]{};
    auto Pose=[this,&Show](int32 I,const FTransform& Transform)
    {
        Show[I]=true;
        ViewParts[I]->SetRelativeTransform(Transform);
    };
    if (Healing<.63f)
    {
        Pose(Slot,GripPose);
        Pose(Grip,GripPose);
        if (Reload.bVisible) Pose(Mag+Slot-Rifle,Reload.Payload*GripPose);
        if (!Blade && WeaponMotion.Age<.062f) Pose(Flash,FTransform(Mount.Muzzle)*GripPose);
    }
    if (Blade || (Slot==Eagle && Reload.Reach<=0.f) || ReachTime>0.f || HealTime>0.f)
    {
        const float Open=FMath::Max(Reach,Healing);
        Pose(Open>0.f ? Left : RestL,FTransform(FRotator(14.*Reach,17.+19.*Healing,-24.*Open),
            FVector(35.+Reach*14.,-19.+Reach*10.+Healing*8.-Swing-ViewLag.X,
                -16.+Reach*8.+Healing*6.+Lift-ViewLag.Y-Draw*14.)));
        if (HealTime>0.f)
            Pose(Right,FTransform(FRotator(-6,-45,37),FVector(37.,17.-Healing*14.,-33.+Healing*21.)));
    }
    else
    {
        // Release the front grip, follow the magazine, then reseat the palm.
        const auto Ready=Slot==Eagle ? FTransform(FVector(42,-16,-20)) :
            FTransform(FVector(Mount.SupportX,0,0))*GripPose;
        FTransform Palm;
        Palm.Blend(Ready,Reload.Left*GripPose,Reload.Reach);
        Pose(Support,Palm);
    }
    for (int32 I=0;I<Count;++I)
        if (ViewParts[I]->IsVisible()!=Show[I]) ViewParts[I]->SetVisibility(Show[I]);
}
