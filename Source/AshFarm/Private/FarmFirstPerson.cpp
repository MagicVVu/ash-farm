#include "FarmPlayerController.h"
#include "CitySupplyArt.h"
#include "FieldPack.h"
#include "FarmVRRig.h"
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
    enum EPart { Knife, Rifle, Rocket, Laser, Grip, Support, Left, Right, Flash, Mag, Count };
    constexpr const TCHAR* Names[]={TEXT("Knife"),TEXT("Rifle"),TEXT("Rocket"),TEXT("Laser"),
        TEXT("GripR"),TEXT("SupportL"),TEXT("OpenL"),TEXT("OpenR"),TEXT("Flash"),TEXT("Mag")};
    static_assert(UE_ARRAY_COUNT(Names)==Count);
    struct FMount
    {
        FVector Hip, Sight, Muzzle;
        float SupportX, Kick;
    };
    // Hand, sight and muzzle sockets are measured from the weapon grip in cm.
    const FMount Mounts[]={
        {{39,19,-17},{39,19,-17},{0,0,0},0,0},
        {{39,17,-23},{0,0,17},{65,0,10},27,1},
        {{42,22,-26},{0,-11,16},{58,0,14},30,2.1f},
        {{40,18,-26},{0,0,20},{61,0,11},28,.43f}
    };
    float Bell(float T)
    {
        const float S=FMath::Sin(PI*FMath::Clamp(T,0.f,1.f));
        return S*S;
    }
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
    DrawnWeapon=INDEX_NONE;
    if (ViewParts.Num()==Count && IsValid(ViewParts[0]) && ViewParts[0]->GetOwner()==GetPawn()) return;
    ViewParts.Reset();
    for (const TCHAR* Name : Names)
    {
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
    DrawnWeapon=INDEX_NONE;
    StepOffsetZ=0.f;
    SightProgress=AimAlpha=ShotTime=Stride=Run=AirLift=0.f;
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
    if (DrawnWeapon!=INDEX_NONE) StowHands();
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
    if (Kit->IsHolstered() || Kit->IsReloading() || Kit->GetWeapon()==EFieldWeapon::Knife) StopAim();
    Kit->SetWeaponHidden(bFirstPerson || IsDriving() || bJetpackActive || IsVaulting());
    Dt/=FMath::Max(.01f,UGameplayStatics::GetGlobalTimeDilation(this));
    HealTime=FMath::Max(0.f,HealTime-Dt);
    ReachTime=FMath::Max(0.f,ReachTime-Dt);
    auto* Camera=ExploreCamera.Get();
    if (!Camera) return;
    if (bLandingOffset) Camera->ClearAdditiveOffset();
    bLandingOffset=Kit->IsStaggered() && !bFirstPerson && !IsDriving() && !bJetpackActive;
    if (bLandingOffset)
        Camera->AddAdditiveOffset(FTransform(FRotator(-Kit->LandingKick(),0,0)),0.f);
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
        if (DrawnWeapon!=INDEX_NONE) StowHands();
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
    if (Kit->IsHolstered())
    {
        if (DrawnWeapon!=INDEX_NONE) StowHands();
        Camera->SetFieldOfView(WalkFov);
        Camera->SetFirstPersonFieldOfView(HandFov);
        const bool Holding=Kit->GetHeldCount()>0;
        const float Reach=Bell(ReachTime/.49f);
        ViewParts[Left]->SetVisibility(true);
        ViewParts[Left]->SetRelativeLocationAndRotation(FVector(34+Reach*15,-18+Reach*8,-22+Reach*13),FRotator(15,11,-17));
        ViewParts[Right]->SetVisibility(!Holding);
        ViewParts[Right]->SetRelativeLocationAndRotation(FVector(34,18,-22),FRotator(15,-11,17));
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
    const int32 Slot=static_cast<int32>(Kit->GetWeapon());
    const FMount& Mount=Mounts[Slot];
    if (DrawnWeapon!=Slot)
    {
        DrawnWeapon=Slot;
        FlightSpeedAlpha=FlightBrace=0.f;
        PriorLook=Camera->GetComponentRotation();
        DrawTime=.32f;
        ShotTime=0.f;
    }
    DrawTime=FMath::Max(0.f,DrawTime-Dt);
    ShotTime=FMath::Max(0.f,ShotTime-Dt);
    if (ShotNumber!=Kit->GetShotSerial()) { ShotTime=.44f; ShotNumber=Kit->GetShotSerial(); }
    const float Age=.44f-ShotTime;
    const bool Blade=Slot==Knife;
    const bool Aim=bAiming && !Blade && !Kit->IsReloading() && HealTime<=0.f && ReachTime<=0.f && DrawTime<=.08f;
    SightProgress=FMath::Clamp(SightProgress+(Aim ? Dt/.22f : -Dt/.18f),0.f,1.f);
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
    Camera->SetFieldOfView(FMath::Lerp(WalkFov+Run*3.f,Slot==Rocket?56.f:64.f,AimAlpha));
    Camera->SetFirstPersonFieldOfView(FMath::Lerp(HandFov,72.f,AimAlpha));
    const float Draw=FMath::Square(DrawTime/.32f);
    const float Reach=Bell(ReachTime/.49f);
    const float Healing=Bell(HealTime/.95f);
    const float Reload=Kit->GetReloadProgress();
    const float Tilt=Bell(Reload);
    const float Kick=ShotTime>0.f ? FMath::Exp(-Age*17.f)*Mount.Kick : 0.f;
    const float Slash=Blade ? Bell(FMath::Pow(Age/.44f,.67f)) : 0.f;
    FVector Pos=FMath::Lerp(Mount.Hip,FVector(34,-Mount.Sight.Y,-Mount.Sight.Z),AimAlpha);
    Pos+=FVector(-Kick*2.7+Slash*16.,(Swing-ViewLag.X*1.25+Run*2.)*Free+Reach*6.-Slash*24.,
        (Lift-ViewLag.Y-Run*2.)*Free-Draw*24.-Reach*12.-Healing*30.+Tilt*3.+Slash*5.);
    FRotator Rot((Blade?-38. : 2.)*Free+Kick*3.1-Run*Free*8.-Draw*22.-Slash*39.+Tilt*10.,
        (Blade?-22. : -6.)*Free-Slash*28.-Tilt*15.,
        ((Blade?2. : 1.)+ViewLag.X*2.+Swing*1.2)*Free+Tilt*33.+Slash*61.-Draw*22.);
    const FTransform GripPose(Rot,Pos);
    bool Show[Count]{};
    auto Pose=[this,&Show](int32 I,const FTransform& Transform)
    {
        Show[I]=true;
        ViewParts[I]->SetRelativeTransform(Transform);
    };
    auto Socket=[&](FVector Point) { return FTransform(Rot,GripPose.TransformPosition(Point)); };
    if (Healing<.63f)
    {
        Pose(Slot,GripPose);
        Pose(Grip,GripPose);
        if (Slot==Rifle) Pose(Mag,Socket(FVector(13,0,-.5f-25.f*Bell((Reload-.18f)/.62f))));
        if (!Blade && Age<.062f) Pose(Flash,Socket(Mount.Muzzle));
    }
    if (Blade || ReachTime>0.f || HealTime>0.f)
    {
        const float Open=FMath::Max(Reach,Healing);
        Pose(Left,FTransform(FRotator(14.*Reach,17.+19.*Healing,-24.*Open),
            FVector(35.+Reach*14.,-19.+Reach*10.+Healing*8.-Swing-ViewLag.X,
                -16.+Reach*8.+Healing*6.+Lift-ViewLag.Y-Draw*14.)));
        if (HealTime>0.f)
            Pose(Right,FTransform(FRotator(-6,-45,37),FVector(37.,17.-Healing*14.,-33.+Healing*21.)));
    }
    else
    {
        // Release the front grip, follow the magazine, then reseat the palm.
        const float Release=FMath::Clamp(Tilt*2.8f,0.f,1.f);
        const FVector Hand=FMath::Lerp(FVector(Mount.SupportX,0,0),FVector(Slot==Rocket?7:13,-2,
            -7.-23.*Bell((Reload-.18f)/.62f)),Release);
        Pose(Support,Socket(Hand));
    }
    for (int32 I=0;I<Count;++I)
        if (ViewParts[I]->IsVisible()!=Show[I]) ViewParts[I]->SetVisibility(Show[I]);
}
