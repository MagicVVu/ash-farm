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
    TestTrue(TEXT("Hand meshes loaded"),Rig->LeftHand->GetStaticMesh() && Rig->RightHand->GetStaticMesh());
    TestTrue(TEXT("OpenXR pose sources"),Rig->Left->MotionSource=="LeftGrip" &&
        Rig->Right->MotionSource=="RightGrip" && Rig->Aim->MotionSource=="RightAim");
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
    Rig->CrouchInput(true, 0.f);
    Rig->CrouchInput(true, .8f);
    Rig->CrouchInput(true, .45f);
    TestTrue(TEXT("Left grip holds through the hysteresis band"),bool(Move->bWantsToCrouch));
    const auto AdvancePose = [Body]()
    {
        Body->OnCharacterMovementUpdated.Broadcast(.25f, Body->GetActorLocation(), FVector::ZeroVector);
    };
    const FVector GripOffset = Rig->Left->GetComponentLocation() - Rig->Eyes->GetComponentLocation();
    Move->Crouch();
    AdvancePose();
    TestTrue(TEXT("Grip uses a low collision capsule and slower movement"),Move->IsCrouching() &&
        Body->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()==65.f && Move->MaxWalkSpeedCrouched==155.f);
    TestTrue(TEXT("The eyes descend without drifting"),Rig->Eyes->GetComponentLocation().Equals(Pivot-FVector(0,0,54),.1));
    TestTrue(TEXT("The grip follows the eyes"),(Rig->Left->GetComponentLocation() -
        Rig->Eyes->GetComponentLocation()).Equals(GripOffset,.01));
    Rig->Eyes->SetRelativeLocation(FVector(22,-12,102));
    AdvancePose();
    TestTrue(TEXT("Physical crouching avoids a second drop"),FMath::IsNearlyEqual(Rig->GetRelativeLocation().Z,-65.,.01));
    Rig->Eyes->SetRelativeLocation(FVector(22,-12,166));
    auto* Roof = Block(160.);
    Rig->CrouchInput(true, .1f);
    TestFalse(TEXT("Releasing left grip requests standing"),bool(Move->bWantsToCrouch));
    Move->UnCrouch();
    AdvancePose();
    TestTrue(TEXT("Low overhead blocks the eyes and capsule from rising"),Move->IsCrouching() &&
        Rig->Eyes->GetComponentLocation().Equals(Pivot-FVector(0,0,54),.1));
    Roof->SetWorldLocation(FVector(0,0,500));
    Move->UnCrouch();
    AdvancePose();
    TestTrue(TEXT("The eyes rise after clearance"),!Move->IsCrouching() && Rig->Eyes->GetComponentLocation().Equals(Pivot,.1));
    Rig->CrouchInput(true, .8f);
    Rig->CrouchInput(false, .8f);
    Rig->CrouchInput(true, .8f);
    TestFalse(TEXT("A panel or tracking loss requires a fresh squeeze"),bool(Move->bWantsToCrouch));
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
    Touch.A=false;
    Touch.B=true;
    Frame();
    TestTrue(TEXT("B stores remaining food"), !Kit->GetHeldCount() && Kit->IsHolstered() &&
        Kit->GetCarryQuantity("Food_Bread")==1);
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
    TestTrue(TEXT("Crouch overrides sprint"),Move->bWantsToCrouch && !PC->IsSprinting());
    Touch.LeftGrip = Touch.LeftTrigger = 0.f;
    Frame();
    TestFalse(TEXT("Releasing the grip stops crouching"),bool(Move->bWantsToCrouch));
    Touch.LeftTrigger = .9f;
    Frame();
    TestTrue(TEXT("Fresh trigger sprints again"),PC->IsSprinting());
    Rig->bFocused = false;
    Rig->HandleTouch(.01f, FFarmTouchInput{}, false);
    TestTrue(TEXT("Focus loss cancels sprint"),!PC->IsSprinting() && Move->MaxWalkSpeed==WalkingSpeed);
    Rig->bFocused = true;
    Touch.LeftStick.Y = 0.;
    Frame();
    Touch.LeftStick.Y = 1.;
    Frame();
    TestFalse(TEXT("Held trigger cannot restart sprint after focus loss"),PC->IsSprinting());
    Touch.LeftStick.Y = 0.;
    Touch.LeftTrigger = 0.f;
    Frame();
    Body->ConsumeMovementInputVector();

    // A squeeze that spans takeoff must not shift or accelerate the jetpack.
    Touch.LeftGrip = Touch.LeftTrigger = .9f;
    Touch.Y = true;
    Frame();
    TestTrue(TEXT("Y launches without leaving VR"), PC->IsJetpackActive() && Move->IsFlying() && Move->Velocity.Z>0.);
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
