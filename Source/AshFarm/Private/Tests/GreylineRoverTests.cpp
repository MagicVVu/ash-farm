#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "Camera/CameraTypes.h"
#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "FarmPlayerController.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GreylineRover.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRoverRoundTrip, "AshFarm.Rover.RoundTrip",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRoverRoundTrip::RunTest(const FString& Parameters)
{
    FTestWorldWrapper Fixture;
    if (!Fixture.CreateTestWorld(EWorldType::Game)) return false;
    UWorld* World = Fixture.GetTestWorld();
    auto Obstacle = [World](FVector Centre, FVector Extent)
    {
        auto* Actor = World->SpawnActor<AActor>();
        auto* Box = NewObject<UBoxComponent>(Actor);
        Actor->SetRootComponent(Box);
        Box->InitBoxExtent(Extent);
        Box->SetCollisionProfileName(TEXT("BlockAllDynamic"));
        Box->SetWorldLocation(Centre);
        Box->RegisterComponent();
        return Box;
    };
    // Both front tyre rays meet the 6 cm expansion joint exactly at t=1 s.
    Obstacle(FVector(3816.5,0,-10), FVector(716.5,3000,10));
    Obstacle(FVector(5219.5,0,-10), FVector(680.5,3000,10));
    auto* Wall = Obstacle(FVector(5200,450,150), FVector(10,600,150));
    auto* Type = LoadClass<ACharacter>(nullptr,TEXT("/Game/TopDown/Blueprints/BP_TopDownCharacter.BP_TopDownCharacter_C"));
    if (!TestNotNull(TEXT("Main character"), Type)) return false;
    auto* Visitor = World->SpawnActor<ACharacter>(Type, FVector(4200,650,100), FRotator::ZeroRotator);
    auto* PC = World->SpawnActor<AFarmPlayerController>();
    if (!Visitor || !PC || !Fixture.BeginPlayInTestWorld()) return false;
    PC->Possess(Visitor);
    PC->SetViewTarget(Visitor);
    Visitor->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    auto* Car = AGreylineRover::Install(World);
    if (!TestNotNull(TEXT("Vehicle in bay"), Car)) return false;
    TestTrue(TEXT("Only one vehicle"), Car==AGreylineRover::Install(World));
    PC->RegisterRover(Car);
    if (!TestTrue(TEXT("Access from footpath"), PC->CanEnterRover())) return false;
    PC->ToggleRover();
    TestTrue(TEXT("Drive without changing pawn"), PC->IsDriving() && PC->GetPawn()==Visitor && PC->GetViewTarget()==Car);
    TestTrue(TEXT("Walking collision disabled"), !Visitor->GetActorEnableCollision() && Visitor->IsHidden());
    TestFalse(TEXT("Reject on-foot destination"), PC->SetFarmDestination(FVector::ZeroVector));
    PC->FarmFirstPerson();
    FMinimalViewInfo Camera;
    Car->CalcCamera(0.f, Camera);
    TestTrue(TEXT("Cabin at seat"), PC->IsFirstPerson() && Camera.Location.Equals(FVector(4201,414,150),1.));
    PC->FarmExplore();
    TestFalse(TEXT("Chase view"), PC->IsFirstPerson());
    auto Run = [Car](int Ticks, float Throttle, float Steer=0.f, bool Brake=false)
    {
        for (int i=0; i<Ticks; ++i) Car->Drive(1.f/60.f, Throttle, Steer, Brake);
    };
    Run(60,1.f);
    TestTrue(TEXT("Tyres span a narrow deck joint"), Car->GetActorLocation().X>4419.);
    TestTrue(TEXT("Accelerate"), Car->GetActorLocation().X > 4400 && PC->GetRoverSpeedKmh()>14.f);
    PC->ToggleRover();
    TestTrue(TEXT("Stay inside while moving"), PC->IsDriving());
    Run(120,1.f);
    const double Stop = Car->GetActorLocation().X;
    TestTrue(TEXT("Sweep stops at thin wall"), Stop>4970 && Stop<=5008.1 && Car->SpeedKmh()==0.f);
    Run(45,-1.f);
    TestTrue(TEXT("Reverse away from wall"), PC->GetRoverSpeedKmh()<0.f && Car->GetActorLocation().X<Stop-100);
    Run(20,0.f,0.f,true);
    TestEqual(TEXT("Brake stops completely"), Car->SpeedKmh(),0.f);
    Wall->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Run(180,1.f);
    TestTrue(TEXT("Stop before front tyres leave the road"), Car->GetActorLocation().X>5750 && Car->GetActorLocation().X<=5784.1 && Car->SpeedKmh()==0.f);
    Run(60,-1.f,1.f);
    TestTrue(TEXT("Reverse steering"), Car->GetActorRotation().Yaw < -10.);
    Run(30,0.f,0.f,true);
    TestTrue(TEXT("Player follows car"), FVector::Dist(Car->GetActorLocation(),Visitor->GetActorLocation())<105.);
    PC->ToggleRover();
    TestTrue(TEXT("Return to farm"), !PC->IsDriving() && PC->GetViewTarget()==Visitor && !PC->Exploring() && PC->bShowMouseCursor);
    TestTrue(TEXT("Resume walking"), Visitor->GetCharacterMovement()->IsMovingOnGround() &&
        Visitor->GetActorEnableCollision() && !Visitor->IsHidden() && PC->CanEnterRover());
    PC->FarmFirstPerson();
    PC->ToggleRover();
    TestTrue(TEXT("Enter cabin from eye view"), PC->IsDriving() && PC->IsFirstPerson());
    PC->FarmExplore();
    PC->ToggleRover();
    TestTrue(TEXT("Return to eye view"), !PC->IsDriving() && PC->IsFirstPerson() && !PC->bShowMouseCursor);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRoverGradeTest, "AshFarm.Rover.BasinGrade",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRoverGradeTest::RunTest(const FString& Parameters)
{
    FTestWorldWrapper Fixture;
    if (!Fixture.CreateTestWorld(EWorldType::Game)) return false;
    UWorld* World = Fixture.GetTestWorld();
    const FVector Bay(4200,450,0);
    const FRotator Grade(34.7,0,0);
    auto Solid = [&](FVector Centre, FVector Extent)
    {
        auto* Owner = World->SpawnActor<AActor>();
        auto* Part = NewObject<UBoxComponent>(Owner);
        Owner->SetRootComponent(Part);
        Part->InitBoxExtent(Extent);
        Part->SetCollisionProfileName(TEXT("BlockAllDynamic"));
        Part->SetWorldLocationAndRotation(Centre,Grade);
        Part->RegisterComponent();
    };
    Solid(Bay + Grade.RotateVector(FVector(0,0,-10)),FVector(6000,1000,10));
    auto* Visitor = World->SpawnActor<ACharacter>(Bay+FVector(0,200,109),FRotator::ZeroRotator);
    if (!Visitor || !Fixture.BeginPlayInTestWorld()) return false;
    Visitor->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    auto* Car = AGreylineRover::Install(World);
    if (!TestNotNull(TEXT("Vehicle fits old basin maximum grade"),Car) ||
        !TestTrue(TEXT("Board on slope"),Car->Board(Visitor,false))) return false;
    for (int i=0;i<150;++i) Car->Drive(1.f/60.f,1,0,false);
    for (int i=0;i<60;++i) Car->Drive(1.f/60.f,0,0,true);
    TestTrue(TEXT("Climb and stop with contact"),Car->GetActorLocation().Z>850. && Car->SpeedKmh()==0.f &&
        FMath::Abs(Car->GetActorRotation().Pitch-Grade.Pitch)<.1);
    for (int Side : {-1,1})
        Solid(Car->GetActorTransform().TransformPosition(FVector(0,Side*185,113)),FVector(175,25,115));
    const FVector Stopped = Car->GetActorLocation();
    if (!TestTrue(TEXT("Exit on the inclined road when side exits blocked"),Car->Dismount())) return false;
    TestTrue(TEXT("Exit used end of vehicle"),FMath::Abs(Visitor->GetActorLocation().X-Stopped.X)>225.);
    TestTrue(TEXT("Safe exit stays within boarding range"),Car->CanBoard(Visitor));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRoverTouchTest, "AshFarm.Rover.TouchDrive",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRoverTouchTest::RunTest(const FString& Parameters)
{
    FTestWorldWrapper Fixture;
    if (!Fixture.CreateTestWorld(EWorldType::Game)) return false;
    auto* World=Fixture.GetTestWorld();
    auto* Ground=World->SpawnActor<AActor>();
    auto* Runway=NewObject<UBoxComponent>(Ground);
    Ground->SetRootComponent(Runway);
    Runway->InitBoxExtent(FVector(150000,20000,10));
    Runway->SetCollisionProfileName(TEXT("BlockAllDynamic"));
    Runway->SetWorldLocation(FVector(100000,0,-10));
    Runway->RegisterComponent();
    auto* Pilot=World->SpawnActor<ACharacter>(FVector(0,220,100),FRotator::ZeroRotator);
    if (!Pilot || !Fixture.BeginPlayInTestWorld()) return false;
    auto Board=[&](AGreylineRover* Vehicle)
    {
        if (!Vehicle) return false;
        Pilot->SetActorLocation(Vehicle->GetActorLocation()+FVector(0,Vehicle->Aircraft()?350:220,100));
        Pilot->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
        return Vehicle->Board(Pilot,true);
    };
    auto Run=[](AGreylineRover* Vehicle,int Frames,float Forward)
    {
        // Use the same automatic brake as the Touch stick, even during boost.
        for (int I=0;I<Frames;++I) Vehicle->Drive(.2f,Forward,0.f,Forward==0.f);
    };
    auto* Truck=AGreylineRover::SpawnAt(World,EGreylineDrive::Truck,FVector::ZeroVector,0);
    if (!TestTrue(TEXT("Board truck"),Board(Truck))) return false;
    Run(Truck,20,1);
    const float Cruise=Truck->SpeedKmh();
    Truck->Drive(.2f,1,1,false);
    const double NormalTurn=Truck->GetActorRotation().Yaw;
    Truck->SetTouchDrive(true,2);
    Run(Truck,6,0);
    TestTrue(TEXT("Nitro overrides centred stick"),Truck->IsNitroActive() && Truck->SpeedKmh()>1.65f*Cruise);
    const double BeforeTurn=Truck->GetActorRotation().Yaw;
    Truck->Drive(.2f,-.05f,1,false);
    const double BoostTurn=Truck->GetActorRotation().Yaw-BeforeTurn;
    TestTrue(TEXT("Small stick drift while steering keeps reduced lock"),Truck->IsNitroActive() &&
        BoostTurn>0 && BoostTurn<.8*NormalTurn);
    Truck->SetTouchDrive(false,2);
    Run(Truck,5,1);
    TestTrue(TEXT("Release returns to cruise"),!Truck->IsNitroActive() && FMath::IsNearlyEqual(Cruise,Truck->SpeedKmh()));
    Truck->SetTouchDrive(true,2);
    Run(Truck,12,-1);
    TestTrue(TEXT("Pulling back overrides nitro"),Truck->SpeedKmh()<0 && !Truck->IsNitroActive());
    Run(Truck,8,0);
    TestTrue(TEXT("Trigger alone moves forward"),Truck->IsNitroActive());
    if (!Truck->Dismount(true) || !Board(Truck)) return false;
    Run(Truck,1,0);
    TestTrue(TEXT("Reboarding clears nitro"),!Truck->IsNitroActive() && Truck->SpeedKmh()==0);
    Truck->Dismount(true);

    auto* Plane=AGreylineRover::SpawnAt(World,EGreylineDrive::VTOL,FVector(0,-8000,0),0);
    if (!TestTrue(TEXT("Board aircraft"),Board(Plane))) return false;
    Plane->SetTouchDrive(true,5);
    Run(Plane,1,0);
    TestEqual(TEXT("Trigger leaves landing lock engaged"),Plane->SpeedKmh(),0.f);
    Plane->SetTouchDrive(false,2);
    Plane->SetFlightAndFire(1,false);
    Run(Plane,5,0);
    Plane->SetFlightAndFire(0,false);
    float Previous=0.f;
    for (int Gear=1;Gear<=5;++Gear)
    {
        Plane->SetTouchDrive(false,Gear);
        Run(Plane,12,1);
        TestTrue(TEXT("Each gear increases cruise speed"),Plane->SpeedKmh()>Previous);
        if (Gear==2) TestTrue(TEXT("Gear 2 preserves original cruise"),FMath::IsNearlyEqual(Plane->SpeedKmh(),237.6f,.01f));
        Previous=Plane->SpeedKmh();
    }
    const float Height=Plane->GetHeightMeters();
    Plane->SetTouchDrive(true,5);
    Run(Plane,5,0);
    TestTrue(TEXT("Trigger adds thrust without ground nitro"),Plane->SpeedKmh()>Previous*1.2f && !Plane->IsNitroActive());
    TestTrue(TEXT("Thrust does not change altitude"),FMath::IsNearlyEqual(Plane->GetHeightMeters(),Height,.01f));
    Plane->SetTouchDrive(false,2);
    Run(Plane,14,0);
    TestEqual(TEXT("Release returns aircraft to hover"),Plane->SpeedKmh(),0.f);
    Plane->Dismount(true);
    return true;
}

#endif
