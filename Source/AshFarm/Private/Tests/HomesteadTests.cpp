#if WITH_DEV_AUTOMATION_TESTS

#include "AshFarmInventorySubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FReserveFitCheck, "AshFarm.Homestead.ReserveBays",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FReserveFitCheck::RunTest(const FString& Parameters)
{
    FTestWorldWrapper Fixture;
    if (!Fixture.CreateTestWorld(EWorldType::Game)) return false;
    auto* Inventory = Fixture.GetTestWorld()->GetGameInstance()->GetSubsystem<UAshFarmInventorySubsystem>();
    if (!TestNotNull(TEXT("Inventory"), Inventory)) return false;
    const int32 Base = Inventory->GetCapacity();
    const int32 Used = Inventory->GetUsedCapacity();
    const int32 Materials = Inventory->GetQuantity("Materials");
    Inventory->RemoveResource("Materials", Materials);
    TestFalse(TEXT("Missing material rejected"), Inventory->FitBay());
    TestEqual(TEXT("No free expansion"), Inventory->GetCapacity(), Base);
    Inventory->AddResource("Materials", 12);
    Inventory->SetCapacity(MAX_int32);
    TestFalse(TEXT("No integer overflow"), Inventory->FitBay());
    TestEqual(TEXT("Rejected expansion did not charge"), Inventory->GetQuantity("Materials"), 12);
    Inventory->SetCapacity(Base);
    TestTrue(TEXT("First bay"), Inventory->FitBay());
    TestEqual(TEXT("Capacity +50"), Inventory->GetCapacity(), Base+50);
    TestEqual(TEXT("Four units paid"), Inventory->GetQuantity("Materials"), 8);
    TestTrue(TEXT("Second bay"), Inventory->FitBay());
    TestEqual(TEXT("Capacity +100"), Inventory->GetCapacity(), Base+100);
    TestEqual(TEXT("Six units paid"), Inventory->GetQuantity("Materials"), 2);
    Inventory->AddResource("Materials", 16);
    TestFalse(TEXT("No third bay even with payment available"), Inventory->FitBay());
    TestEqual(TEXT("No duplicate charge"), Inventory->GetQuantity("Materials"), 18);
    Inventory->ResetSeason();
    TestEqual(TEXT("New season restores capacity"), Inventory->GetCapacity(), Base);
    TestEqual(TEXT("New season resets bays"), Inventory->GetInstalledBays(), 0);
    TestEqual(TEXT("New season restores initial stock"), Inventory->GetUsedCapacity(), Used);
    return true;
}

#endif
