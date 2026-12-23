#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "FarmVRRig.h"
#include "FarmPlayerController.h"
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
        Box->InitBoxExtent(FVector(300,300,10));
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
