#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GreylineRover.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRoverHullTest, "AshFarm.Rover.InfectedDamage",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRoverHullTest::RunTest(const FString& Parameters)
{
    FTestWorldWrapper Fixture;
    if (!Fixture.CreateTestWorld(EWorldType::Game)) return false;
    UWorld* World = Fixture.GetTestWorld();
    auto* Ground = World->SpawnActor<AActor>();
    auto* Floor = NewObject<UBoxComponent>(Ground);
    Ground->SetRootComponent(Floor);
    Floor->InitBoxExtent(FVector(8000,8000,10));
    Floor->SetCollisionProfileName(TEXT("BlockAllDynamic"));
    Floor->SetWorldLocation(FVector(0,0,-10));
    Floor->RegisterComponent();
    auto* Pilot = World->SpawnActor<ACharacter>(FVector(0,600,97),FRotator::ZeroRotator);
    if (!Pilot || !Fixture.BeginPlayInTestWorld()) return false;
    auto* Bike = AGreylineRover::SpawnAt(World, EGreylineDrive::Bike, FVector(0,-2500,0), 0);
    auto* Truck = AGreylineRover::SpawnAt(World, EGreylineDrive::Truck, FVector(-2500,0,0), 0);
    auto* Tank = AGreylineRover::SpawnAt(World, EGreylineDrive::Tank, FVector::ZeroVector, 90);
    auto* Plane = AGreylineRover::SpawnAt(World, EGreylineDrive::VTOL, FVector(0,3500,0), 0);
    if (!TestNotNull(TEXT("Bike"), Bike) || !TestNotNull(TEXT("Truck"), Truck) ||
        !TestNotNull(TEXT("Tank"), Tank) || !TestNotNull(TEXT("VTOL"), Plane)) return false;
    auto Board = [&](AGreylineRover* Vehicle, float Side)
    {
        Pilot->SetActorLocation(Vehicle->GetActorTransform().TransformPosition(FVector(0,Side,97)));
        Pilot->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
        return TestTrue(TEXT("Board vehicle"), Vehicle->Board(Pilot,false));
    };
    auto Wait = [&](int Seconds)
    {
        for (int I=0; I<Seconds*16; ++I) Fixture.TickTestWorld(.0625f);
    };

    TestTrue(TEXT("Rotated hull, not a centre point or sphere"),
        Tank->ClosestHullPoint(FVector(500,600,100)).Equals(FVector(141,232,100),.5));
    TestFalse(TEXT("Empty vehicle cannot be damaged"), Tank->TakeInfectedHit(90.f));
    if (!Board(Bike,129)) return false;
    Bike->TakeInfectedHit(90.f);
    TestEqual(TEXT("Motorcycle disabled"), Bike->GetHullPercent(), 0.f);
    if (!TestTrue(TEXT("Exit disabled bike"), Bike->Dismount())) return false;
    if (!Board(Truck,210)) return false;
    Truck->TakeInfectedHit(90.f);
    TestEqual(TEXT("Truck takes a quarter"), Truck->GetHullPercent(), 75.f);
    if (!TestTrue(TEXT("Exit truck"), Truck->Dismount())) return false;

    if (!Board(Tank,225)) return false;
    TestFalse(TEXT("Negative damage rejected"), Tank->TakeInfectedHit(-10.f));
    Tank->TakeInfectedHit(90.f);
    TestEqual(TEXT("Heavy armour"), Tank->GetHullPercent(), 90.f);
    Tank->SetFlightAndFire(0,true);
    Tank->TakeInfectedHit(2000.f);
    Tank->SetTouchDrive(true,2);
    for (int I=0; I<120; ++I) Tank->Drive(1.f/60.f,0,0,false);
    TestTrue(TEXT("Touch accelerator retains one third speed without nitro"),
        !Tank->IsNitroActive() && FMath::IsNearlyEqual(Tank->SpeedKmh(),17.28f,.1f));
    TestEqual(TEXT("Pending shot cancelled"), Tank->GetShotsFired(), 0);
    Tank->SetTouchDrive(false,2);
    for (int I=0; I<40; ++I) Tank->Drive(1.f/60.f,0,0,true);
    Wait(14);
    Tank->TakeInfectedHit(1.f);
    if (!TestTrue(TEXT("Exit disabled tank"), Tank->Dismount())) return false;
    Wait(14);
    TestEqual(TEXT("Last hit resets delay even at zero"), Tank->GetHullPercent(), 0.f);
    Wait(11);
    TestTrue(TEXT("Parked recovery"), FMath::IsNearlyEqual(Tank->GetHullPercent(),25.f,.1f));
    TestEqual(TEXT("Repairs stop at full hull"), Truck->GetHullPercent(), 100.f);
    if (!Board(Tank,225)) return false;
    Tank->TakeInfectedHit(90.f);
    TestTrue(TEXT("New hit keeps earned repairs"), FMath::IsNearlyEqual(Tank->GetHullPercent(),15.f,.1f));
    Tank->SetFlightAndFire(0,true);
    Tank->Drive(1.f/60.f,0,0,false);
    TestEqual(TEXT("Cannon back online"), Tank->GetShotsFired(), 1);
    if (!TestTrue(TEXT("Exit restored tank"), Tank->Dismount())) return false;

    if (!Board(Plane,350)) return false;
    Plane->TakeInfectedHit(1000.f);
    Plane->SetFlightAndFire(1,true);
    for (int I=0; I<60; ++I) Plane->Drive(1.f/60.f,1,0,false);
    TestTrue(TEXT("Lift retained, horizontal thrust reduced"), Plane->GetHeightMeters()>10.f &&
        FMath::IsNearlyEqual(Plane->SpeedKmh(),79.2f,.1f));
    TestFalse(TEXT("Cannot abandon aircraft in flight"), Plane->Dismount());
    Plane->SetFlightAndFire(-1,true);
    for (int I=0; I<180; ++I) Plane->Drive(1.f/60.f,0,0,true);
    TestEqual(TEXT("Disabled aircraft cannot shoot"), Plane->GetShotsFired(), 0);
    TestTrue(TEXT("Safe landing and exit"), Plane->Dismount());
    return true;
}
#endif
