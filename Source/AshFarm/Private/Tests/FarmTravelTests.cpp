#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "FarmPlayerController.h"
#include "ExpeditionLoadout.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFarmFallDamageTest, "AshFarm.Travel.ImpactCurve",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFarmFallDamageTest::RunTest(const FString& Parameters)
{
    struct FCase { float HeightCm, Expected; };
    const FCase Cases[]={{0,0},{120,0},{300,0},{500,16.67f},{800,41.67f},{1200,75},{1500,100},{3200,100}};
    for (const float Gravity : {490.f,980.f})
    {
        for (const auto& Row : Cases)
        {
            const float Speed=FMath::Sqrt(2.f*Gravity*Row.HeightCm);
            const float Damage=UExpeditionLoadoutComponent::FallDamage(Speed,-Gravity);
            TestTrue(FString::Printf(TEXT("%.0f cm drop at %.0f cm/s^2"),Row.HeightCm,Gravity),
                FMath::IsNearlyEqual(Damage,Row.Expected,.01f));
        }
    }
    TestEqual(TEXT("Upward motion has no impact"),UExpeditionLoadoutComponent::FallDamage(-2000,-980),0.f);
    TestEqual(TEXT("No division in zero gravity"),UExpeditionLoadoutComponent::FallDamage(2000,0),0.f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFarmTravelTest, "AshFarm.Travel.JetpackRoundTrip",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFarmTravelTest::RunTest(const FString& Parameters)
{
    FTestWorldWrapper Fixture;
    if (!Fixture.CreateTestWorld(EWorldType::Game)) return false;
    UWorld* World = Fixture.GetTestWorld();
    auto* Ground = World->SpawnActor<AActor>();
    auto* Box = NewObject<UBoxComponent>(Ground);
    Ground->SetRootComponent(Box);
    Box->InitBoxExtent(FVector(1500,1500,10));
    Box->SetCollisionProfileName(TEXT("BlockAllDynamic"));
    Box->SetWorldLocation(FVector(0,0,-10));
    Box->RegisterComponent();

    auto* Type = LoadClass<ACharacter>(nullptr,TEXT("/Game/TopDown/Blueprints/BP_TopDownCharacter.BP_TopDownCharacter_C"));
    if (!TestNotNull(TEXT("Main character"), Type)) return false;
    auto* Visitor = World->SpawnActor<ACharacter>(Type,FVector(0,0,98),FRotator::ZeroRotator);
    auto* PC = World->SpawnActor<AFarmPlayerController>();
    if (!Visitor || !PC || !Fixture.BeginPlayInTestWorld()) return false;
    PC->Possess(Visitor);
    PC->SetViewTarget(Visitor);
    // A controller without a LocalPlayer is not locally controlled, so the
    // component tick skips ControlledCharacterMove. Step the real flying and
    // falling solvers explicitly after the controller, once per time step.
    PC->SetActorTickEnabled(false);
    auto* Move = Visitor->GetCharacterMovement();
    auto Advance = [&](int Count)
    {
        for (int i=0; i<Count; ++i)
        {
            PC->Tick(.02f);
            Move->StartNewPhysics(.02f,0);
        }
    };
    Move->SetPlaneConstraintNormal(FVector::UpVector);
    Move->SetPlaneConstraintEnabled(true);
    Move->SetMovementMode(MOVE_Walking);
    const float Walk = Move->MaxWalkSpeed;
    const float Fly = Move->MaxFlySpeed;
    const float Brake = Move->BrakingDecelerationFlying;
    PC->ToggleJetpack();
    if (!TestTrue(TEXT("J enters exploration and enables collision-aware flight"),
        PC->Exploring() && PC->IsJetpackActive() && Move->IsFlying() && Visitor->GetActorEnableCollision())) return false;
    TestTrue(TEXT("Default second gear"), PC->GetJetpackGear()==2 && PC->GetJetpackCruiseMps()==16.f);
    TestFalse(TEXT("Click travel blocked while flying"), PC->SetFarmDestination(FVector(300,0,0)));
    Advance(28);
    const double Hover = Visitor->GetActorLocation().Z;
    TestTrue(TEXT("Hover above floor"), Hover>175. && Hover<220. && PC->GetJetpackAltitudeMeters()>.75f);
    PC->FarmFirstPerson();
    TestTrue(TEXT("Eye view remains airborne"), PC->IsFirstPerson() && PC->IsJetpackActive());
    PC->FarmFirstPerson();
    Advance(10);
    TestTrue(TEXT("Stable hover after camera changes"), FMath::Abs(Visitor->GetActorLocation().Z-Hover)<2.);
    PC->FarmExplore();
    TestTrue(TEXT("V cannot silently cut thrust"), PC->Exploring() && PC->IsJetpackActive() && Move->IsFlying());
    PC->ToggleJetpack();
    TestTrue(TEXT("J cuts thrust and releases gravity"), !PC->IsJetpackActive() && Move->IsFalling());
    PC->FarmExplore();
    TestTrue(TEXT("Exit while falling keeps gravity"), !PC->Exploring() && !PC->IsJetpackActive() &&
        Move->IsFalling() && !Move->bConstrainToPlane);
    Advance(6);
    TestTrue(TEXT("Gravity lowers the capsule"), Visitor->GetActorLocation().Z<Hover-2.);
    Advance(40);
    TestTrue(TEXT("Landing restores top-down plane"), Move->IsMovingOnGround() && Move->bConstrainToPlane);
    TestTrue(TEXT("Original movement restored"), Move->MaxWalkSpeed==Walk &&
        Move->MaxFlySpeed==Fly && Move->BrakingDecelerationFlying==Brake);

    auto* Kit=PC->GetExpeditionLoadout();
    if (!TestNotNull(TEXT("Loadout attached"),Kit)) return false;
    TestEqual(TEXT("Ordinary landing is safe"),Kit->GetHealth(),100.f);
    PC->FarmExplore();
    const FVector Standing=Visitor->GetActorLocation();
    const auto BeginFall=[&](float Height)
    {
        Visitor->SetActorLocation(Standing+FVector(0,0,Height),false,nullptr,ETeleportType::TeleportPhysics);
        Move->StopMovementImmediately();
        Move->SetMovementMode(MOVE_Falling);
    };
    BeginFall(2100.f);
    Advance(45);
    TestTrue(TEXT("Falling at speed"),Move->Velocity.Z < -600.);
    PC->ToggleJetpack();
    Advance(8);
    TestTrue(TEXT("Midair ignition arrests the fall"),Move->IsFlying() && FMath::Abs(Move->Velocity.Z)<1.);
    Visitor->SetActorLocation(Standing+FVector(0,0,110),false,nullptr,ETeleportType::TeleportPhysics);
    PC->ToggleJetpack();
    Advance(40);
    TestTrue(TEXT("Rescue leaves no stored impact"),Move->IsMovingOnGround() && Kit->GetHealth()==100.f);

    BeginFall(500.f);
    Advance(65);
    TestTrue(TEXT("Five metre landing damages once"),Move->IsMovingOnGround() &&
        FMath::IsNearlyEqual(Kit->GetHealth(),83.33f,3.f) && Kit->IsStaggered() && Move->MaxWalkSpeed<Walk);
    Kit->TickComponent(.61f,LEVELTICK_All,&Kit->PrimaryComponentTick);
    Advance(2);
    TestTrue(TEXT("Full pace returns"),!Kit->IsStaggered() && Move->MaxWalkSpeed==Walk);
    const float Previous=Kit->GetHealth();
    BeginFall(800.f);
    Advance(80);
    TestTrue(TEXT("Eight metre landing uses actual speed"),FMath::IsNearlyEqual(Previous-Kit->GetHealth(),41.67f,3.f));
    BeginFall(1900.f);
    Advance(110);
    TestTrue(TEXT("Fatal impact disables movement"),Kit->IsDowned() && Move->MovementMode==MOVE_None);
    return true;
}

#endif
