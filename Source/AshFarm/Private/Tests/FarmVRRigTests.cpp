#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "FarmVRRig.h"
#include "FarmPlayerController.h"
#include "ExpeditionCache.h"
#include "ExpeditionLoadout.h"
#include "GreylineRover.h"
#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "MotionControllerComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFarmVRRigTest, "AshFarm.VR.PawnAndControls",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFarmVRRigTest::RunTest(const FString& Parameters)
{
    FTestWorldWrapper Fixture;
    if (!Fixture.CreateTestWorld(EWorldType::Game)) return false;
    auto* World = Fixture.GetTestWorld();
    auto Block = [World](double Z)
    {
        auto* Owner = World->SpawnActor<AActor>();
        auto* Box = NewObject<UBoxComponent>(Owner);
        Owner->SetRootComponent(Box);
        Box->InitBoxExtent(FVector(1000,1000,10));
        Box->SetCollisionProfileName(TEXT("BlockAllDynamic"));
        Box->SetWorldLocation(FVector(0,0,Z));
        Box->RegisterComponent();
        return Box;
    };
    Block(-10.);
    auto* Type = LoadClass<ACharacter>(nullptr, TEXT("/Game/TopDown/Blueprints/BP_TopDownCharacter.BP_TopDownCharacter_C"));
    if (!Type) return false;
    auto* Body = World->SpawnActor<ACharacter>(Type, FVector(0,0,100), FRotator::ZeroRotator);
    auto* PC = World->SpawnActor<AFarmPlayerController>();
    if (!Body || !PC || !Fixture.BeginPlayInTestWorld()) return false;
    PC->Possess(Body);
    auto* Move = Body->GetCharacterMovement();
    auto* Desktop = Body->FindComponentByClass<UCameraComponent>();
    if (!TestNotNull(TEXT("Original camera"),Desktop)) return false;
    const auto Original = Desktop->GetRelativeTransform();
    const float Speed = Move->MaxWalkSpeed;
    const float LowSpeed = Move->MaxWalkSpeedCrouched;
    const float LowHeight = Move->GetCrouchedHalfHeight();
    const bool CouldCrouch = Move->GetNavAgentPropertiesRef().bCanCrouch;
    const bool Plane = Move->bConstrainToPlane;
    const bool Orient = Move->bOrientRotationToMovement;
    const bool OwnerHidden = Body->GetMesh()->bOwnerNoSee;
    TestFalse(TEXT("No XR viewport cannot take over"),PC->TryStartVR());
    TestFalse(TEXT("Farm mode at spawn"),PC->Exploring());
    TestNull(TEXT("Desktop has no Touch components"),Body->FindComponentByClass<UMotionControllerComponent>());

    // Exercise the real component lifecycle in a test world. No fake HMD or input provider.
    auto* Rig = NewObject<UFarmVRRig>(Body);
    PC->VRRig = Rig;
    Rig->Start(*PC,*Body);
    TestTrue(TEXT("VR reports field mode"),PC->Exploring() && PC->IsFirstPerson());
    TestFalse(TEXT("Old camera deactivated"),Desktop->IsActive());
    TestTrue(TEXT("Camera uses tracking"),Rig->Eyes->IsActive() && Rig->Eyes->bLockToHmd);
    TestTrue(TEXT("Floor origin"),FMath::IsNearlyEqual(Rig->GetRelativeLocation().Z,
        -double(Body->GetCapsuleComponent()->GetScaledCapsuleHalfHeight())));
    TestTrue(TEXT("Both hands idle in a relaxed grip"),
        Rig->LeftHand->GetStaticMesh() && Rig->LeftHand->GetStaticMesh()->GetFName()=="SM_FP_RestL" &&
        Rig->RightHand->GetStaticMesh() && Rig->RightHand->GetStaticMesh()->GetFName()=="SM_FP_RestR");
    TestTrue(TEXT("OpenXR pose sources"),Rig->Left->MotionSource=="LeftGrip" &&
        Rig->Right->MotionSource=="RightGrip" && Rig->Aim->MotionSource=="RightAim");
    const auto LeftRest=Rig->LeftHand->GetRelativeTransform();
    const auto RightRest=Rig->RightHand->GetRelativeTransform();
    TestTrue(TEXT("Relaxed knuckles hang below both grips"),
        LeftRest.TransformPosition(FVector(9,0,0)).Z < -2. &&
        RightRest.TransformPosition(FVector(9,0,0)).Z < -2.);
    TestTrue(TEXT("Cuffs sit outside the palms"),LeftRest.GetLocation().Y<0 && RightRest.GetLocation().Y>0);
    Rig->Left->SetRelativeRotation(FRotator(-24,32,-49));
    Rig->Right->SetRelativeRotation(FRotator(23,-14,61));
    Rig->UpdateHands(true,true);
    TestTrue(TEXT("Wrist rotation follows each grip independently"),
        Rig->LeftHand->GetRelativeTransform().Equals(LeftRest,.001) &&
        Rig->RightHand->GetRelativeTransform().Equals(RightRest,.001));
    Rig->Left->SetRelativeRotation(FRotator::ZeroRotator);
    Rig->Right->SetRelativeRotation(FRotator::ZeroRotator);
    TestTrue(TEXT("World body hidden"),bool(Body->GetMesh()->bOwnerNoSee));
    TestFalse(TEXT("Standing VR releases movement plane"),bool(Move->bConstrainToPlane));
    Rig->Eyes->SetRelativeLocation(FVector(22,-12,166));
    const FVector Pivot = Rig->Eyes->GetComponentLocation();
    Rig->Turn(Rig->Snap(.9f));
    TestTrue(TEXT("Head stays put during snap"),Rig->Eyes->GetComponentLocation().Equals(Pivot,.01));
    TestTrue(TEXT("30 degree snap"),FMath::IsNearlyEqual(Rig->GetComponentRotation().Yaw,30.,.001));
    TestEqual(TEXT("Held stick cannot spin"),Rig->Snap(.99f),0.f);
    Rig->Snap(.15f);
    TestEqual(TEXT("Neutral rearms opposite direction"),Rig->Snap(-1.f),-30.f);
    TestTrue(TEXT("Dead zone"),Rig->MoveAxis({.1,.1}).IsZero());
    TestTrue(TEXT("No diagonal speed boost"),FMath::IsNearlyEqual(Rig->MoveAxis({1,1}).Size(),1.));
    Rig->Walk(FVector2D::ZeroVector);
    Rig->Walk(FVector2D(0,1));
    TestTrue(TEXT("Movement follows flat headset yaw"),Body->ConsumeMovementInputVector().Equals(
        FRotator(0,30,0).Vector(),.01));
    Move->SetMovementMode(MOVE_Walking);
    Move->bCrouchMaintainsBaseLocation = true;
    // Native capsule changes still move the tracking origin independently of Touch.
    Body->Crouch();
    const auto AdvancePose = [Body]()
    {
        Body->OnCharacterMovementUpdated.Broadcast(.25f, Body->GetActorLocation(), FVector::ZeroVector);
    };
    const FVector GripOffset = Rig->Left->GetComponentLocation() - Rig->Eyes->GetComponentLocation();
    Move->Crouch();
    AdvancePose();
    TestTrue(TEXT("Native crouch uses a low collision capsule and slower movement"),Move->IsCrouching() &&
        Body->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()==65.f && Move->MaxWalkSpeedCrouched==155.f);
    TestTrue(TEXT("The eyes descend without drifting"),Rig->Eyes->GetComponentLocation().Equals(Pivot-FVector(0,0,54),.1));
    TestTrue(TEXT("The grip follows the eyes"),(Rig->Left->GetComponentLocation() -
        Rig->Eyes->GetComponentLocation()).Equals(GripOffset,.01));
    Rig->Eyes->SetRelativeLocation(FVector(22,-12,102));
    AdvancePose();
    TestTrue(TEXT("Physical crouching avoids a second drop"),FMath::IsNearlyEqual(Rig->GetRelativeLocation().Z,-65.,.01));
    Rig->Eyes->SetRelativeLocation(FVector(22,-12,166));
    auto* Roof = Block(160.);
    Body->UnCrouch();
    Move->UnCrouch();
    AdvancePose();
    TestTrue(TEXT("Low overhead blocks the eyes and capsule from rising"),Move->IsCrouching() &&
        Rig->Eyes->GetComponentLocation().Equals(Pivot-FVector(0,0,54),.1));
    Roof->SetWorldLocation(FVector(0,0,500));
    Move->UnCrouch();
    AdvancePose();
    TestTrue(TEXT("The eyes rise after clearance"),!Move->IsCrouching() && Rig->Eyes->GetComponentLocation().Equals(Pivot,.1));
    FHitResult Hit;
    FTransform Pose;
    TestFalse(TEXT("Untracked pointer cannot select"),PC->TraceFarmActor(Hit));
    TestFalse(TEXT("Untracked controller cannot fire"),PC->GetVRWeaponPose(Pose));
    PC->FarmExplore();
    PC->FarmFirstPerson();
    PC->ToggleJetpack();
    TestTrue(TEXT("Desktop camera actions cannot interrupt VR"),PC->IsFarmVR() && !PC->IsJetpackActive());

    // Feed the same frame handler as OpenXR. Real weapon fire still requires
    // hardware tracking, even when a simulated aim hits an interactive object.
    auto* Kit = PC->EnsureLoadout(Body);
    if (!TestNotNull(TEXT("VR loadout"), Kit)) return false;
    Rig->bFocused = true;
    FFarmTouchInput Touch;
    Touch.bRight = Touch.bLeft = Touch.bAim = true;
    const auto Frame = [&]() { Rig->HandleTouch(1.f / 60.f, Touch, false); };
    auto* Cache = World->SpawnActor<AExpeditionCache>(FVector(170,0,0), FRotator::ZeroRotator);
    FCombatLootEntry Loot;
    Loot.Kind = ECombatLootKind::Weapon;
    Loot.ResourceId = TEXT("Weapon_Rifle");
    FCombatLootEntry Rounds;
    Rounds.Kind = ECombatLootKind::Ammunition;
    Rounds.ResourceId = TEXT("Ammo_556");
    Rounds.Quantity = 12;
    Cache->Configure(TEXT("VRCache"), {Loot, Rounds});
    const FVector Hand = Rig->Eyes->GetComponentLocation() + FVector(26,0,-8);
    Rig->Aim->SetWorldLocationAndRotation(Hand,(Cache->FindComponentByClass<UBoxComponent>()->GetComponentLocation()-Hand).Rotation());
    Rig->bWeaponDrawn = true;
    Frame();
    TestTrue(TEXT("A pickup shows the pointer without stowing manually"),Rig->Beam->IsVisible() && !Rig->bWeaponDrawn);
    Touch.Trigger = .91f;
    Frame();
    TestTrue(TEXT("Trigger takes ammo and clears duplicate rifle"),Cache->bCollected && Kit->GetAmmo()==102);
    Frame();
    TestTrue(TEXT("Disappearing pickup cannot turn into a held shot"),Rig->bRequireRelease && !Rig->bWeaponDrawn && Kit->IsHolstered());
    Touch.Trigger = 0.f;
    Frame();
    TestFalse(TEXT("Release readies the weapon"),Rig->bRequireRelease);
    Touch.B = true;
    Frame();
    Touch.B = false;
    Frame();
    TestTrue(TEXT("B draws starter launcher"),!Kit->IsHolstered() && Kit->GetWeapon()==EFieldWeapon::Launcher);
    Touch.Trigger = .85f;
    Frame();
    TestTrue(TEXT("Trigger away from a target needs no grip"),Rig->bWeaponDrawn && Rig->bTrigger && !Rig->bRequireRelease);
    Touch.bAim = false;
    Frame();
    Touch.bAim = true;
    Frame();
    TestTrue(TEXT("Lost aim requires a fresh squeeze"),Rig->bRequireRelease);
    Touch.Trigger = 0.f;
    Touch.bAim = false;
    TestTrue(TEXT("Equip B in backpack"),Kit->AssignSlot(1,EFieldWeapon::Rifle));
    TestTrue(TEXT("Equip A in backpack"),Kit->AssignSlot(0,EFieldWeapon::Laser));
    Touch.A = true;
    Frame();
    TestTrue(TEXT("A draws assigned weapon with no aim pose"), Kit->GetWeapon()==EFieldWeapon::Laser);
    Touch.A = false;
    Touch.B = true;
    Frame();
    TestTrue(TEXT("B draws its assigned rifle"),Kit->GetWeapon()==EFieldWeapon::Rifle);
    Touch.B = false;

    Touch.B=true;
    Frame();
    TestTrue(TEXT("Second B stows weapon"),Kit->IsHolstered() && !Kit->Fire());
    Touch.B=false;
    Touch.A=true;
    Frame();
    TestTrue(TEXT("A draws laser"), !Kit->IsHolstered() && Kit->GetWeapon()==EFieldWeapon::Laser);
    TestTrue(TEXT("Food stows laser"), Kit->TakeInHand("Food_Bread",2) && Kit->IsHolstered());
    Frame();
    TestTrue(TEXT("A eats one"),Kit->GetHeldCount()==1 && Kit->IsHolstered());
    TestTrue(TEXT("The consumed portion is still visible during the motion"),
        PC->Gesture.Provision()=="Food_Bread" && Rig->Provision->IsVisible());
    Touch.A=false;
    Touch.B=true;
    Frame();
    TestTrue(TEXT("B stores remaining food"), !Kit->GetHeldCount() && Kit->IsHolstered() &&
        Kit->GetCarryQuantity("Food_Bread")==3);
    TestTrue(TEXT("Packing cancels the food pose"),!PC->Gesture.Active() && !Rig->Provision->IsVisible());
    Touch.B=false;
    const float WalkingSpeed = Move->MaxWalkSpeed;
    Touch.LeftStick.Y = 1.;
    Touch.LeftTrigger = .9f;
    Frame();
    TestTrue(TEXT("Left trigger sprints while walking"),PC->IsSprinting() && Move->MaxWalkSpeed>WalkingSpeed);
    Touch.LeftTrigger = 0.f;
    Frame();
    TestTrue(TEXT("Release restores walking"),!PC->IsSprinting() && Move->MaxWalkSpeed==WalkingSpeed);
    Touch.LeftTrigger = .9f;
    Frame();
    Touch.LeftGrip = .9f;
    Frame();
    TestTrue(TEXT("Left grip shows vitals during sprint without crouching"),
        Rig->bShowVitals && PC->IsSprinting() && !Move->bWantsToCrouch && !Move->IsCrouching());
    Touch.LeftGrip = .45f;
    Frame();
    TestTrue(TEXT("Vitals persist through the grip hysteresis band"),Rig->bShowVitals);
    Touch.LeftGrip = 0.f;
    Frame();
    TestTrue(TEXT("Grip release hides vitals and keeps sprint"),!Rig->bShowVitals && PC->IsSprinting());
    Touch.LeftGrip = .9f;
    Frame();
    Rig->bFocused = false;
    Rig->HandleTouch(.01f, FFarmTouchInput{}, false);
    TestTrue(TEXT("Focus loss clears sprint and vitals"),
        !Rig->bShowVitals && !PC->IsSprinting() && Move->MaxWalkSpeed==WalkingSpeed);
    Rig->bFocused = true;
    Touch.LeftStick.Y = 0.;
    Frame();
    Touch.LeftStick.Y = 1.;
    Frame();
    TestFalse(TEXT("Held inputs cannot restart sprint or vitals after focus loss"),
        PC->IsSprinting() || Rig->bShowVitals);
    Touch.LeftStick.Y = 0.;
    Touch.LeftGrip = Touch.LeftTrigger = 0.f;
    Frame();
    Body->ConsumeMovementInputVector();

#if WITH_EDITOR
    // Supply both tracked poses to the real input path. Advance the kit as
    // well as the rig so shot cadence and magazine changes run in game time.
    Rig->bProbeHandTracked = true;
    Touch.bAim = true;
    const FTransform Eye = Rig->Eyes->GetComponentTransform();
    const FRotator LowReady = Eye.Rotator() + FRotator(-15,8,0);
    Rig->Right->SetWorldLocationAndRotation(Eye.TransformPosition(FVector(40,17,-24)),LowReady);
    Rig->Aim->SetWorldTransform(Rig->Right->GetComponentTransform());
    const auto RunFrames = [&](int32 Frames)
    {
        for (int32 I=0; I<Frames; ++I)
        {
            Kit->TickComponent(1.f/60.f, LEVELTICK_All, &Kit->PrimaryComponentTick);
            Frame();
        }
    };
    for (const auto Weapon : {EFieldWeapon::Rifle, EFieldWeapon::Launcher,
        EFieldWeapon::Laser, EFieldWeapon::DesertEagle})
    {
        if (!TestTrue(TEXT("Equip simulated Touch weapon"),Kit->Equip(Weapon))) return false;
        const FString Gun = Kit->GetWeaponName();
        const auto& Profile = FFarmWeaponMotion::Profile(Weapon);
        RunFrames(60);
        Touch.RightGrip = .9f;
        Frame();
        TestTrue(Gun + TEXT(" starts lifting without opening the pack"),
            !Rig->bOpen && Rig->Sighted() && Rig->SightAlpha()>0.f && Rig->SightAlpha()<1.f);
        RunFrames(24);
        Touch.RightGrip = 0.f;
        Frame();
        TestTrue(Gun + TEXT(" one squeeze stays sighted on release"),
            PC->IsAiming() && Rig->SightAlpha()==1.f && !Rig->Beam->IsVisible());
        const int32 Slot = int32(Weapon);
        if (!TestTrue(Gun + TEXT(" has sight and reload slots"),
            Rig->Reticles.IsValidIndex(Slot) && Rig->Payloads.IsValidIndex(Slot))) return false;
        auto* Lens = Rig->Reticles[Slot].Get();
        if (!TestNotNull(Gun + TEXT(" optic"),Lens)) return false;
        const FVector Centre = Eye.TransformPosition(FVector(Profile.EyeRelief + Profile.Sight.X,0,0));
        TestTrue(Gun + TEXT(" reticle aligns with the eye and weapon"),
            Lens->IsVisible() && Lens->GetComponentLocation().Equals(Centre,.01) &&
            PC->GetVRWeaponPose(Pose) && Pose.TransformPosition(Profile.Sight).Equals(Centre,.01));

        Touch.RightGrip = .9f;
        RunFrames(24);
        TestTrue(Gun + TEXT(" second squeeze lowers sights"),!Rig->Sighted() && !Rig->bOpen &&
            Rig->SightAlpha()==0.f && !Lens->IsVisible());
        Touch.RightGrip = 0.f;
        Frame();
        Touch.RightGrip = .9f;
        RunFrames(24);
        Touch.RightGrip = 0.f;
        const int32 Before = Kit->GetShotSerial();
        Touch.Trigger = .95f;
        Frame();
        TestTrue(Gun + TEXT(" shot kicks the optic and starts a pulse"),
            Kit->GetShotSerial()==Before+1 && Rig->Motion.Kick()>0.f && Rig->HapticTime>0.f &&
            !Lens->GetComponentLocation().Equals(Centre,.01));
        TestTrue(Gun + TEXT(" recoil leaves the headset and shot axis stable"),
            Rig->Eyes->GetComponentTransform().Equals(Eye,.001) && PC->GetVRWeaponPose(Pose) &&
            Pose.TransformPosition(Profile.Sight).Equals(Centre,.01));
        const auto CheckReload = [&]()
        {
            for (int32 I=0; I<100 && Kit->IsReloading() && Kit->GetServiceProgress()<.44f; ++I)
                RunFrames(1);
            auto* Part = Rig->Payloads[Slot].Get();
            TestTrue(Gun + TEXT(" left hand works the correct magazine, round or cell"),
                Kit->IsReloading() && !Rig->Sighted() && Rig->Support->IsVisible() &&
                Part && Part->GetStaticMesh() && Part->IsVisible() &&
                FVector::Dist(Part->GetComponentLocation(),Rig->Support->GetComponentLocation())<12.);
        };
        if (Weapon == EFieldWeapon::Rifle)
        {
            for (int32 I=0; I<300 && !Kit->IsReloading(); ++I) RunFrames(1);
            TestTrue(TEXT("Held carbine fires all 30 and starts reloading"),
                Kit->GetShotSerial()==Before+30 && Kit->GetMagazine()==0 && Kit->IsReloading() && !Rig->Sighted());
            CheckReload();
            for (int32 I=0; I<120 && Kit->GetShotSerial()==Before+30; ++I) RunFrames(1);
            TestTrue(TEXT("Held carbine resumes after the reload"),
                Kit->GetShotSerial()==Before+31 && Kit->GetMagazine()==29 && !Kit->IsReloading());
        }
        else if (Weapon == EFieldWeapon::DesertEagle)
        {
            RunFrames(36);
            TestEqual(TEXT("Holding Desert Eagle past cooldown fires only once"), Kit->GetShotSerial(), Before+1);
            Touch.Trigger = 0.f;
            Frame();
            Touch.Trigger = .95f;
            Frame();
            TestEqual(TEXT("Fresh pistol press fires again"), Kit->GetShotSerial(), Before+2);
        }
        else if (Weapon == EFieldWeapon::Laser)
        {
            RunFrames(9);
            TestTrue(TEXT("Laser repeats while held"),Kit->GetShotSerial()>Before+1);
        }
        const int32 Released = Kit->GetShotSerial();
        Touch.Trigger = 0.f;
        Touch.Reload = true;
        Frame();
        Touch.Reload = false;
        if (Weapon != EFieldWeapon::Rifle) CheckReload();
        for (int32 I=0; I<150 && Kit->IsReloading(); ++I) RunFrames(1);
        TestTrue(Gun + TEXT(" right stick reloads or vents"),
            !Kit->IsReloading() && Kit->GetMagazine()==Kit->GetCapacity() && Kit->GetHeat()==0.f);
        RunFrames(30);
        TestTrue(Gun + TEXT(" release stops firing and feedback settles"),
            Kit->GetShotSerial()==Released && Rig->HapticTime==0.f && Rig->Motion.Kick()==0.f);
        Touch.RightGrip = .9f;
        RunFrames(24);
        TestTrue(Gun + TEXT(" can sight again"), Rig->Sighted() && Lens->IsVisible());
        Touch.RightGrip = 0.f;
        Touch.bAim = false;
        Frame();
        TestTrue(Gun + TEXT(" tracking loss clears sights"),!Rig->Sighted() && !Lens->IsVisible());
        Touch.bAim = true;
    }
    TestTrue(TEXT("Equip knife"),Kit->Equip(EFieldWeapon::Knife));
    RunFrames(24);
    Touch.RightGrip = .9f;
    Frame();
    TestTrue(TEXT("Knife cannot aim"),!Rig->Sighted() && Rig->SightAlpha()==0.f);
    Touch.RightGrip = 0.f;
    Rig->bProbeHandTracked = false;
    Frame();
#endif

    // A squeeze that spans takeoff must not shift or accelerate the jetpack.
    Touch.LeftGrip = Touch.LeftTrigger = .9f;
    Touch.Y = true;
    Frame();
    TestTrue(TEXT("Y launches without leaving VR"), PC->IsJetpackActive() && Move->IsFlying() && Move->Velocity.Z>0.);
    TestTrue(TEXT("Takeoff starts the harness gesture"),PC->Gesture.Active() && PC->HandVehicle=="Jetpack");
    Touch.Y = false;
    Frame();
    TestTrue(TEXT("Takeoff requires fresh left controls"),PC->GetJetpackGear()==2 && Move->Velocity.Size2D()<.01);
    Touch.LeftGrip = Touch.LeftTrigger = 0.f;
    Frame();
    for (const int32 Expected : {3,4,5,1,2})
    {
        const float Before = PC->GetJetpackCruiseMps();
        Touch.LeftGrip = .9f;
        Frame();
        TestEqual(TEXT("Grip cycles the five flight gears"),PC->GetJetpackGear(),Expected);
        const float After = PC->GetJetpackCruiseMps();
        TestTrue(TEXT("Flight gear changes cruise speed"),Expected==1 ? After<Before : After>Before);
        for (int I=0; I<6; ++I) Frame();
        TestEqual(TEXT("Holding the grip cannot shift twice"),PC->GetJetpackGear(),Expected);
        Touch.LeftGrip = 0.f;
        Frame();
    }
    Touch.LeftTrigger = .9f;
    Frame();
    TestTrue(TEXT("Trigger flies forward with a centred stick"),
        FVector::DotProduct(Move->Velocity.GetSafeNormal2D(),Rig->Eyes->GetForwardVector().GetSafeNormal2D())>.99);
    Touch.LeftTrigger = 0.f;
    Touch.LeftStick.Y = Touch.RightStick.Y = 1.;
    Frame();
    TestTrue(TEXT("Flight translates and climbs"),Move->Velocity.Size2D()>0. && Move->Velocity.Z>0.);
    Rig->bFocused = false;
    Rig->HandleTouch(.01f, FFarmTouchInput{}, false);
    TestTrue(TEXT("Focus loss hovers"),Move->Velocity.IsNearlyZero());
    Rig->bFocused = true;
    Frame();
    TestTrue(TEXT("Flight requires neutral after focus loss"),Move->Velocity.IsNearlyZero());
    Touch.LeftStick.Y = Touch.RightStick.Y = 0.;
    Touch.Y = true;
    Frame();
    TestTrue(TEXT("Y stops thrust"),!PC->IsJetpackActive() && Move->IsFalling());
    Move->SetMovementMode(MOVE_Walking);
    Touch.Y = false;
    auto* Truck = AGreylineRover::SpawnAt(World, EGreylineDrive::Truck, FVector(0,200,0), 0.f);
    if (!TestNotNull(TEXT("VR vehicle"), Truck)) return false;
    PC->RegisterRover(Truck);
    PC->SetViewTarget(Body);
    Touch.LeftTrigger = Touch.LeftGrip = .9f;
    Touch.X = true;
    Frame();
    TestTrue(TEXT("X boards without replacing the tracked camera"), PC->IsDriving() && Truck->InCabin() &&
        PC->GetViewTarget()==Body && Rig->Eyes->IsActive() && !Body->IsHidden());
    TestTrue(TEXT("X starts truck entry"),PC->Gesture.Active() && PC->HandVehicle=="Truck");
    Touch.X = false;
    Frame();
    TestTrue(TEXT("Boarding ignores pre-held controls"),!Truck->IsNitroActive() && Truck->SpeedKmh()==0.f &&
        FVector::DotProduct(Rig->Eyes->GetForwardVector(),Truck->GetActorForwardVector())>.99);
    Touch.LeftGrip = Touch.LeftTrigger = 0.f;
    Frame();
    const FTransform ForwardView = Rig->Eyes->GetComponentTransform();
    Touch.LeftGrip = .9f;
    Frame();
    Frame();
    TestTrue(TEXT("Holding the grip looks behind the truck"),
        FVector::DotProduct(Rig->Eyes->GetForwardVector(),Truck->GetActorForwardVector())<-.99 &&
        Truck->GetActorTransform().InverseTransformPosition(Rig->Eyes->GetComponentLocation()).X < -200.);
    Touch.LeftGrip = 0.f;
    Frame();
    TestTrue(TEXT("Grip release restores the cab view"),Rig->Eyes->GetComponentTransform().Equals(ForwardView,.01));
    Touch.LeftStick.Y = 1.;
    for (int I = 0; I < 30; ++I) Frame();
    TestTrue(TEXT("Left stick drives"),Truck->SpeedKmh()>0.f);
    const float NormalSpeed = Truck->SpeedKmh();
    Touch.LeftStick.Y = 0.;
    Touch.LeftTrigger = .9f;
    for (int I=0; I<6; ++I) Frame();
    TestTrue(TEXT("Trigger engages nitro even with a centred stick"),
        Truck->IsNitroActive() && Truck->SpeedKmh()>NormalSpeed);
    Touch.LeftTrigger = 0.f;
    Touch.LeftStick.Y = 1.;
    Frame();
    TestFalse(TEXT("Release cuts nitro"),Truck->IsNitroActive());
    Touch.X = true;
    Frame();
    TestTrue(TEXT("Cannot exit at speed"),PC->IsDriving());
    Touch.X = false;
    Touch.LeftStick.Y = 0.;
    for (int I = 0; I < 60; ++I) Frame();
    Touch.X = true;
    Frame();
    TestTrue(TEXT("X dismounts and restores walking"), !PC->IsDriving() && !Rig->bSeatedDriver &&
        Body->GetActorEnableCollision() && Move->IsMovingOnGround() && Rig->Eyes->IsActive());
    TestTrue(TEXT("Safe exit starts the dismount gesture"),PC->Gesture.Active() && PC->HandVehicle.IsNone());
    TestTrue(TEXT("One frame of stereo loss keeps the session"),Rig->Step(.01f, false));
    Rig->StereoLostAt = FPlatformTime::Seconds() - 4.;
    TestTrue(TEXT("Standalone suspension keeps the rig"),Rig->Step(.01f, true));
    TestFalse(TEXT("Suspended controllers cannot point"),Rig->CanPoint());
    Rig->StereoLostAt = FPlatformTime::Seconds() - 4.;
    TestFalse(TEXT("Persistent stereo loss requests desktop recovery"),Rig->Step(.01f, false));
    PC->StopVR();
    TestTrue(TEXT("Desktop camera restored"),Desktop->IsActive() && Desktop->GetRelativeTransform().Equals(Original));
    TestTrue(TEXT("Movement restored"),Move->MaxWalkSpeed==Speed && Move->bConstrainToPlane==Plane &&
        Move->bOrientRotationToMovement==Orient);
    TestTrue(TEXT("Desktop crouch settings restored"),Move->MaxWalkSpeedCrouched==LowSpeed &&
        Move->GetCrouchedHalfHeight()==LowHeight && Move->GetNavAgentPropertiesRef().bCanCrouch==CouldCrouch);
    TestTrue(TEXT("Mesh visibility restored"),Body->GetMesh()->bOwnerNoSee==OwnerHidden);
    TestNull(TEXT("Hands removed"),Body->FindComponentByClass<UMotionControllerComponent>());
    PC->FarmFirstPerson();
    TestTrue(TEXT("Desktop G still works"),PC->IsFirstPerson() && !PC->IsFarmVR());
    PC->FarmFirstPerson();
    TestFalse(TEXT("Desktop G returns to management"),PC->Exploring());
    return true;
}
#endif
