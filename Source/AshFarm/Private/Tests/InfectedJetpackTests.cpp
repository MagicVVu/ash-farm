#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "CityInfected.h"
#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "ExpeditionLoadout.h"
#include "FarmPlayerController.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInfectedJetpackTest,"AshFarm.Infected.JetpackDamage",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FInfectedJetpackTest::RunTest(const FString& Parameters)
{
    FTestWorldWrapper Fixture;
    if (!Fixture.CreateTestWorld(EWorldType::Game)) return false;
    UWorld* World=Fixture.GetTestWorld();
    auto* Ground=World->SpawnActor<AActor>();
    auto* Floor=NewObject<UBoxComponent>(Ground);
    Ground->SetRootComponent(Floor);
    Floor->InitBoxExtent(FVector(1500,1500,10));
    Floor->SetCollisionProfileName(TEXT("BlockAllDynamic"));
    Floor->SetWorldLocation(FVector(0,0,-10));
    Floor->RegisterComponent();

    const FVector Spawn(0,0,98);
    auto* Type=LoadClass<ACharacter>(nullptr,TEXT("/Game/TopDown/Blueprints/BP_TopDownCharacter.BP_TopDownCharacter_C"));
    if (!TestNotNull(TEXT("Main character"),Type)) return false;
    auto* Player=World->SpawnActor<ACharacter>(Type,Spawn,FRotator::ZeroRotator);
    auto* PC=World->SpawnActor<AFarmPlayerController>();
    auto* Attacker=World->SpawnActor<ACityInfected>(FVector(125,0,1.5),FRotator::ZeroRotator);
    if (!Player || !PC || !Attacker || !Fixture.BeginPlayInTestWorld()) return false;
    PC->Possess(Player);
    PC->SetViewTarget(Player);
    PC->SetActorTickEnabled(false);
    auto* Move=Player->GetCharacterMovement();
    auto* Kit=PC->GetExpeditionLoadout();
    if (!TestNotNull(TEXT("Loadout installed"),Kit)) return false;
    auto Advance=[&](float Seconds) { Kit->TickComponent(Seconds,LEVELTICK_All,&Kit->PrimaryComponentTick); };
    Move->SetMovementMode(MOVE_Walking);
    const float SavedSpeed=Move->MaxFlySpeed;
    const float SavedBrake=Move->BrakingDecelerationFlying;
    PC->ToggleJetpack();
    for (int32 I=0;I<28;++I)
    {
        PC->Tick(.02f);
        Move->StartNewPhysics(.02f,0);
    }
    if (!TestTrue(TEXT("Hover above spawn"),Move->IsFlying() && Player->GetActorLocation().Z>175.)) return false;
    TestFalse(TEXT("Ordinary damage remains blocked in flight"),Kit->TakeHit(10.f,Attacker));
    TestFalse(TEXT("Only infected qualify"),Kit->TakeInfectedHit(10.f,Ground));
    TestTrue(TEXT("Infected can hurt a hovering player"),Kit->TakeInfectedHit(14.f,Attacker));
    TestTrue(TEXT("Survivor keeps flying"),PC->IsJetpackActive() && Move->IsFlying() && Kit->GetHealth()==86.f);
    TestFalse(TEXT("Flight still disables healing"),Kit->UseMedkit());
    TestFalse(TEXT("Repeated hit protection"),Kit->TakeInfectedHit(100.f,Attacker));
    Advance(.81f);
    TestTrue(TEXT("Lethal hit in flight"),Kit->TakeInfectedHit(100.f,Attacker));
    TestTrue(TEXT("Death stops thrust and motion"),Kit->IsDowned() && !PC->IsJetpackActive() &&
        Move->MovementMode==MOVE_None && Move->Velocity.IsNearlyZero());
    TestTrue(TEXT("Flight tuning restored"),Move->MaxFlySpeed==SavedSpeed && Move->BrakingDecelerationFlying==SavedBrake);
    Advance(3.9f);
    TestFalse(TEXT("Cannot hit downed player"),Kit->TakeInfectedHit(10.f,Attacker));
    Advance(.2f);
    TestTrue(TEXT("Recover at original ground spawn"),Kit->GetHealth()==100.f && !PC->IsJetpackActive() &&
        Move->IsMovingOnGround() && FVector::Dist(Player->GetActorLocation(),Spawn)<8.);
    TestFalse(TEXT("Protected after recovery"),Kit->TakeInfectedHit(10.f,Attacker));
    Advance(3.1f);
    TestTrue(TEXT("Ground hit after protection expires"),Kit->TakeInfectedHit(14.f,Attacker));
    TestFalse(TEXT("All combat sources share the cooldown"),Kit->TakeHit(20.f));
    return true;
}
#endif
