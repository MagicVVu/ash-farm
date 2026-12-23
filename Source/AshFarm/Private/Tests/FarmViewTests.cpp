#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "FarmPlayerController.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFarmViewRoundTrip, "AshFarm.Camera.FirstPersonRoundTrip",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFarmViewRoundTrip::RunTest(const FString& Parameters)
{
    FTestWorldWrapper Fixture;
    if (!Fixture.CreateTestWorld(EWorldType::Game)) return false;
    UWorld* World = Fixture.GetTestWorld();
    UClass* Type = LoadClass<ACharacter>(nullptr, TEXT("/Game/TopDown/Blueprints/BP_TopDownCharacter.BP_TopDownCharacter_C"));
    if (!TestNotNull(TEXT("Main character Blueprint"), Type)) return false;
    auto* Visitor = World->SpawnActor<ACharacter>(Type, FVector(0, 0, 100), FRotator::ZeroRotator);
    auto* PC = World->SpawnActor<AFarmPlayerController>();
    if (!Visitor || !PC || !Fixture.BeginPlayInTestWorld()) return false;
    PC->Possess(Visitor);
    auto* Arm = Visitor->FindComponentByClass<USpringArmComponent>();
    auto* Camera = Visitor->FindComponentByClass<UCameraComponent>();
    if (!TestNotNull(TEXT("Arm"), Arm) || !TestNotNull(TEXT("Camera"), Camera)) return false;
    const auto Original = Arm->GetRelativeTransform();
    const float Distance = Arm->TargetArmLength;
    const float Fov = Camera->FieldOfView;
    const float Speed = Visitor->GetCharacterMovement()->MaxWalkSpeed;
    const auto OriginalBody = Visitor->GetMesh()->FirstPersonPrimitiveType;

    PC->FarmFirstPerson();
    TestTrue(TEXT("G enters first person directly"), PC->IsFirstPerson() && PC->Exploring());
    TestFalse(TEXT("Mouse controls look"), PC->bShowMouseCursor);
    TestTrue(TEXT("Eye inside player capsule"), Arm->TargetArmLength == 0.f &&
        Arm->SocketOffset.IsZero() && Arm->TargetOffset.Equals(FVector(0, 0, 68)));
    TestTrue(TEXT("Character cannot obscure its own camera"),
        Visitor->GetMesh()->FirstPersonPrimitiveType == EFirstPersonPrimitiveType::WorldSpaceRepresentation);

    // The headless test world has no cursor. Only the camera ray can hit this control.
    PC->SetViewTarget(Visitor);
    FVector Eye;
    FRotator Look;
    PC->GetPlayerViewPoint(Eye, Look);
    auto* Panel = World->SpawnActor<AActor>();
    auto* Target = NewObject<UBoxComponent>(Panel);
    Panel->SetRootComponent(Target);
    Target->InitBoxExtent(FVector(12.));
    Target->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Target->SetCollisionResponseToAllChannels(ECR_Ignore);
    Target->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
    Target->SetWorldLocation(Eye + Look.Vector() * 250.);
    Target->RegisterComponent();
    FHitResult Hit;
    TestTrue(TEXT("Close control hit through center"), PC->TraceFarmActor(Hit) && Hit.GetActor() == Panel);
    Target->SetWorldLocation(Eye + Look.Vector() * 600.);
    TestFalse(TEXT("Distant control out of reach"), PC->TraceFarmActor(Hit));

    PC->FarmFirstPerson();
    TestTrue(TEXT("G returns to management"), !PC->IsFirstPerson() && !PC->Exploring() && PC->bShowMouseCursor);
    TestTrue(TEXT("Restore overhead transform"), Original.Equals(Arm->GetRelativeTransform()));
    TestEqual(TEXT("Restore overhead zoom"), Arm->TargetArmLength, Distance);
    TestEqual(TEXT("Restore FOV"), Camera->FieldOfView, Fov);
    TestEqual(TEXT("Restore walking speed"), Visitor->GetCharacterMovement()->MaxWalkSpeed, Speed);
    TestTrue(TEXT("Restore body visibility"), Visitor->GetMesh()->FirstPersonPrimitiveType == OriginalBody);

    PC->FarmExplore();
    Arm->TargetArmLength = 225.f;
    PC->FarmFirstPerson();
    Arm->SetWorldRotation(FRotator(-20., 73., 0.));
    PC->FarmFirstPerson();
    TestTrue(TEXT("G resumes previous shoulder view"), !PC->IsFirstPerson() && PC->Exploring());
    TestEqual(TEXT("Keep custom shoulder zoom"), Arm->TargetArmLength, 225.f);
    TestTrue(TEXT("Retain view direction"), Arm->GetComponentRotation().Equals(FRotator(-20., 73., 0.)));
    PC->FarmFirstPerson();
    PC->FarmExplore();
    TestTrue(TEXT("V moves from eye to shoulder"), !PC->IsFirstPerson() && PC->Exploring() && Arm->bDoCollisionTest);
    PC->FarmExplore();
    TestTrue(TEXT("V returns home"), !PC->Exploring() && Original.Equals(Arm->GetRelativeTransform()));
    return true;
}

#endif
