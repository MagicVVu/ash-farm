#if WITH_DEV_AUTOMATION_TESTS

#include "AshFarmInventorySubsystem.h"
#include "AshFarmWarehouse.h"
#include "Components/SceneComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "TradeStation.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSeedReplacement, "AshFarm.M11.ReplaceDepletedSeeds",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FSeedReplacement::RunTest(const FString& Parameters)
{
    FTestWorldWrapper Fixture;
    if (!Fixture.CreateTestWorld(EWorldType::Game)) return false;
    UWorld* World = Fixture.GetTestWorld();
    auto* Radio = World->SpawnActor<ATradeStation>();
    auto* Stock = World->GetGameInstance()->GetSubsystem<UAshFarmInventorySubsystem>();
    if (!Radio || !Stock || !Fixture.BeginPlayInTestWorld()) return false;
    const int32 Materials = Stock->GetQuantity("Materials");
    for (const FName Id : {FName("Seed_Carrot"), FName("Seed_Cabbage")})
    {
        TestFalse(TEXT("No surplus grant"), Radio->RequestSeed(Id));
        Stock->RemoveResource(Id, Stock->GetQuantity(Id));
        TestTrue(TEXT("Depleted variety receives a seed"), Radio->RequestSeed(Id));
        TestFalse(TEXT("Cannot collect twice"), Radio->RequestSeed(Id));
        TestEqual(TEXT("One replacement in storage"), Stock->GetQuantity(Id), 1);
    }
    TestFalse(TEXT("No skipping research"), Radio->RequestSeed("Seed_Potato"));
    TestFalse(TEXT("No water generation"), Radio->RequestSeed("Water"));
    TestFalse(TEXT("No construction grants"), Radio->RequestSeed("Materials"));
    Stock->RemoveResource("Seed_Carrot", 1);
    Stock->SetCapacity(Stock->GetUsedCapacity());
    TestFalse(TEXT("Respect warehouse limit"), Radio->RequestSeed("Seed_Carrot"));
    TestEqual(TEXT("Replacement costs no building materials"), Stock->GetQuantity("Materials"), Materials);
    TestEqual(TEXT("Recover to integer limit"), Stock->AddResource("Materials", MAX_int32), MAX_int32 - Materials);
    TestEqual(TEXT("No counter overflow"), Stock->AddResource("Materials", 1), 0);
    TestEqual(TEXT("No warehouse overflow"), Stock->GetFreeCapacity(), 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSeedRadioAnchor, "AshFarm.M11.RadioMarkerFallback",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FSeedRadioAnchor::RunTest(const FString& Parameters)
{
    FTestWorldWrapper Fixture;
    if (!Fixture.CreateTestWorld(EWorldType::Game)) return false;
    UWorld* World = Fixture.GetTestWorld();
    auto* Class = LoadClass<AAshFarmWarehouse>(nullptr,
        TEXT("/Game/0_/Warehouse/Greyline/BP_Warehouse.BP_Warehouse_C"));
    if (!TestNotNull(TEXT("Warehouse Blueprint"), Class)) return false;
    auto* Depot = World->SpawnActor<AAshFarmWarehouse>(Class, FVector(1520,-1200,16), FRotator(0,90,0));
    if (!Depot || !Fixture.BeginPlayInTestWorld()) return false;
    auto* Desk = Depot->FindComponentByTag<USceneComponent>(TEXT("RadioDesk"));
    if (!TestNotNull(TEXT("Desktop radio marker"), Desk)) return false;
    ATradeStation::InstallAtWarehouse(World);
    auto* Radio = ATradeStation::Find(World);
    if (!TestNotNull(TEXT("Radio installed"), Radio)) return false;
    TestTrue(TEXT("Live marker takes priority"), Radio->GetRootComponent()->GetAttachParent() == Desk);
    const FTransform Expected = Radio->GetActorTransform();
    Radio->Destroy();
    Desk->DestroyComponent();

    // Emulate a cooked warehouse where the marker component was stripped.
    TestNull(TEXT("No radio actor"), ATradeStation::Find(World));
    auto* Stock = Depot->GetInventory();
    if (!TestNotNull(TEXT("Warehouse inventory"), Stock)) return false;
    Stock->RemoveResource("Seed_Carrot", Stock->GetQuantity("Seed_Carrot"));
    TestTrue(TEXT("Depot works without a radio"), ATradeStation::RequestStarterSeed(World, "Seed_Carrot"));
    TestFalse(TEXT("Depot refuses repeat requests"), ATradeStation::RequestStarterSeed(World, "Seed_Carrot"));
    ATradeStation::InstallAtWarehouse(World);
    Radio = ATradeStation::Find(World);
    if (!TestNotNull(TEXT("Radio restored using the Blueprint marker"), Radio)) return false;
    TestTrue(TEXT("Fallback attached to warehouse"), Radio->GetRootComponent()->GetAttachParent() == Depot->GetRootComponent());
    TestTrue(TEXT("Same placement for rotated warehouse"), Radio->GetActorTransform().Equals(Expected, .01));
    ATradeStation::InstallAtWarehouse(World);
    TestTrue(TEXT("Existing radio kept"), ATradeStation::Find(World) == Radio);
    TestFalse(TEXT("Radio shares depot stock"), Radio->RequestSeed("Seed_Carrot"));
    return true;
}

#endif
