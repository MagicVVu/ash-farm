#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "FarmVRRig.h"
#include "FarmPlayerController.h"
#include "Camera/CameraComponent.h"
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
    FHitResult Hit;
    FTransform Pose;
    TestFalse(TEXT("Untracked pointer cannot select"),PC->TraceFarmActor(Hit));
    TestFalse(TEXT("Untracked controller cannot fire"),PC->GetVRWeaponPose(Pose));
    PC->FarmExplore();
    PC->FarmFirstPerson();
    PC->ToggleJetpack();
    TestTrue(TEXT("Desktop camera actions cannot interrupt VR"),PC->IsFarmVR() && !PC->IsJetpackActive());
    TestTrue(TEXT("One frame of stereo loss keeps the session"),Rig->Step(.01f));
    Rig->StereoLostAt = FPlatformTime::Seconds() - 4.;
    TestFalse(TEXT("Persistent stereo loss requests desktop recovery"),Rig->Step(.01f));
    PC->StopVR();
    TestTrue(TEXT("Desktop camera restored"),Desktop->IsActive() && Desktop->GetRelativeTransform().Equals(Original));
    TestTrue(TEXT("Movement restored"),Move->MaxWalkSpeed==Speed && Move->bConstrainToPlane==Plane &&
        Move->bOrientRotationToMovement==Orient);
    TestTrue(TEXT("Mesh visibility restored"),Body->GetMesh()->bOwnerNoSee==OwnerHidden);
    TestNull(TEXT("Hands removed"),Body->FindComponentByClass<UMotionControllerComponent>());
    PC->FarmFirstPerson();
    TestTrue(TEXT("Desktop F still works"),PC->IsFirstPerson() && !PC->IsFarmVR());
    PC->FarmFirstPerson();
    TestFalse(TEXT("Desktop F returns to management"),PC->Exploring());
    return true;
}
#endif
