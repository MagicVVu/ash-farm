#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "Farmstead.h"
#include "FarmPlayerController.h"
#include "ExpeditionLoadout.h"
#include "Components/SceneComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/World.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFarmVRStationTest, "AshFarm.VR.StationAccess",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFarmVRStationTest::RunTest(const FString& Parameters)
{
    using namespace Farmstead;
    FTestWorldWrapper Fixture;
    if (!Fixture.CreateTestWorld(EWorldType::Game)) return false;
    auto* World = Fixture.GetTestWorld();
    auto* PC = World->SpawnActor<AFarmPlayerController>();
    auto* Body = World->SpawnActor<ACharacter>();
    if (!PC || !Body || !Fixture.BeginPlayInTestWorld()) return false;
    PC->Possess(Body);
    Body->GetCharacterMovement()->SetPlaneConstraintEnabled(false);
    const auto& Clinic = East[2];
    auto Stand = [&](const FVector& Pad)
    {
        Body->SetActorLocation(Pad + FVector(0,0,100),false,nullptr,ETeleportType::TeleportPhysics);
    };
    Stand(Clinic.Pad(0));
    TestTrue(TEXT("No ghost lifts in Classic Farm"), FindStation(Body).Kind == EStation::None);
    for (const auto& Building : East)
        for (int32 Floor=0; Floor<Building.Floors; ++Floor)
        {
            auto* Marker = World->SpawnActor<AActor>();
            auto* Root = NewObject<USceneComponent>(Marker);
            Marker->SetRootComponent(Root);
            Root->RegisterComponent();
            Marker->SetActorLocation(Building.Pad(Floor));
            Marker->Tags.Add("EastLift");
        }
    for (const auto& Building : East)
    {
        Stand(Building.Pad(0));
        const auto Entry = FindStation(Body);
        TestTrue(TEXT("Valid ground floor"),Entry.Kind == EStation::EastLift && Entry.Building == &Building && Entry.Floor == 0);
        TestFalse(TEXT("Reject basement"),Travel(Body,Entry,-1));
        TestFalse(TEXT("Reject missing floor"),Travel(Body,Entry,Building.Floors));
        for (int32 I=1; I<=Building.Floors; ++I)
        {
            const int32 Target = I % Building.Floors;
            TestTrue(TEXT("Transfer"),Travel(Body,FindStation(Body),Target));
            TestTrue(TEXT("Correct landing"),FindStation(Body).Floor==Target);
            if (Target) TestFalse(TEXT("Old floor cannot be reused"),Travel(Body,Entry,0));
        }
    }
    const auto Desk = Clinic.Pad(0)+FVector(270,0,0);
    Stand(Desk);
    auto* Kit = PC->GetExpeditionLoadout();
    if (!TestNotNull(TEXT("Loadout"),Kit)) return false;
    const int32 Kits = Kit->GetMedkits();
    TestTrue(TEXT("Joy reception"),FindStation(Body).Kind==EStation::Clinic);
    TestTrue(TEXT("Full health unchanged"),ClinicAction(Body,"Treat")==EClinicReply::Healthy);
    TestTrue(TEXT("Radio conversation"),ClinicAction(Body,"Radio")==EClinicReply::Radio);
    Kit->TakeHit(35.f);
    TestTrue(TEXT("Injury"),Kit->GetHealth()<100.f);
    Stand(Desk+FVector(0,0,500));
    TestTrue(TEXT("No upstairs care"),ClinicAction(Body,"Treat")==EClinicReply::Invalid && Kit->GetHealth()<100.f);
    Stand(Desk);
    TestTrue(TEXT("Care on ground floor"),ClinicAction(Body,"Treat")==EClinicReply::Treated && Kit->GetHealth()==100.f);
    TestEqual(TEXT("No medkit charge"),Kit->GetMedkits(),Kits);
    return true;
}
#endif
