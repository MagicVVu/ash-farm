#if WITH_DEV_AUTOMATION_TESTS

#include "AshFarmInventorySubsystem.h"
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

#endif
