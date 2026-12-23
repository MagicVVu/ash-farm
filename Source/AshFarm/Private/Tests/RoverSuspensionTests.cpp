#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "Camera/CameraTypes.h"
#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GreylineRover.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRoverSuspensionTest,"AshFarm.Rover.Suspension",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRoverSuspensionTest::RunTest(const FString& Parameters)
{
    FTestWorldWrapper Fixture;
    if (!Fixture.CreateTestWorld(EWorldType::Game)) return false;
    auto* World=Fixture.GetTestWorld();
    auto Road=[World](FVector Centre,FVector Extent)
    {
        auto* Actor=World->SpawnActor<AActor>();
        auto* Box=NewObject<UBoxComponent>(Actor);
        Actor->SetRootComponent(Box);
        Box->InitBoxExtent(Extent);
        Box->SetCollisionProfileName(TEXT("BlockAllDynamic"));
        Box->SetWorldLocation(Centre);
        Box->RegisterComponent();
    };
    Road({0,0,-10},{5000,1000,10});
    Road({600,0,4},{300,1000,4});
    auto* Driver=World->SpawnActor<ACharacter>(FVector(0,220,100),FRotator::ZeroRotator);
    if (!Driver || !Fixture.BeginPlayInTestWorld()) return false;
    Driver->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    auto* Car=AGreylineRover::SpawnAt(World,EGreylineDrive::Truck,FVector::ZeroVector,0);
    if (!Car || !Car->Board(Driver,true)) return false;
    bool Up=false,Down=false,Stable=true;
    double Previous=0.;
    for (int I=0;I<240;++I)
    {
        Car->Drive(1.f/90.f,1.f,0.f,false);
        const double RoadZ=Car->GetActorLocation().Z;
        const auto& Frame=Car->CabinFrame();
        const double Offset=Frame.GetLocation().Z-RoadZ;
        if (RoadZ-Previous>3.) Up|=Offset < -1.;
        if (Previous-RoadZ>3.) Down|=Offset > 1.;
        FMinimalViewInfo Cab;
        Car->CalcCamera(0.f,Cab);
        Stable&=FMath::Abs(Offset)<3.3 && Cab.Location.Equals(Frame.TransformPosition(FVector(1,-36,150)),.01);
        Previous=RoadZ;
    }
    TestTrue(TEXT("Cab compresses at kerb and extends on descent"),Up && Down);
    TestTrue(TEXT("Limited travel and stable eye socket"),Stable);
    for (int I=0;I<12;++I) Car->Drive(.1f,0.f,0.f,true);
    TestTrue(TEXT("Settles without residual displacement"),Car->CabinFrame().Equals(Car->GetActorTransform(),.001));
    return true;
}

#endif
