#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "AshFarmInventorySubsystem.h"
#include "AshFarmWarehouse.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "FarmBuilding.h"
#include "FarmPlayerController.h"
#include "PlantBed.h"
#include "Tests/AutomationCommon.h"
#include "Tests/FarmEventTestListener.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FM07InventoryEvents, "AshFarm.M07.InventoryConstructionEvents", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FM07InventoryEvents::RunTest(const FString& Parameters)
{
    FTestWorldWrapper Fixture;
    if (!Fixture.CreateTestWorld(EWorldType::Game)) return false;
    UWorld* World = Fixture.GetTestWorld();
    auto* Stock = UGameInstance::GetSubsystem<UAshFarmInventorySubsystem>(World->GetGameInstance());
    auto* Bus = World->GetSubsystem<UFarmEventSubsystem>();
    if (!TestNotNull(TEXT("Shared stock"), Stock) || !TestNotNull(TEXT("World bus"), Bus)) return false;

    auto* Ground = World->SpawnActor<AStaticMeshActor>();
    auto* Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/MapTemplates/SM_Template_Map_Floor.SM_Template_Map_Floor"));
    if (!Ground || !Mesh) return false;
    Ground->Tags.Add(TEXT("FarmGround"));
    Ground->GetStaticMeshComponent()->SetStaticMesh(Mesh);
    Ground->SetActorScale3D(FVector(2, 3, 1));
    auto* StationClass = LoadClass<AAshFarmWarehouse>(nullptr, TEXT("/Game/0_/Warehouse/Greyline/BP_Warehouse.BP_Warehouse_C"));
    if (!StationClass) return false;
    auto* Station = World->SpawnActor<AAshFarmWarehouse>(StationClass, FVector(1520, -1200, 16), FRotator(0, 90, 0));
    auto* Controller = World->SpawnActor<AFarmPlayerController>();
    auto* Bed = World->SpawnActor<APlantBed>();
    if (!Station || !Controller || !Bed || !Fixture.BeginPlayInTestWorld()) return false;
    auto* Quantity = NewObject<UFarmEventTestListener>(Bus);
    auto* Low = NewObject<UFarmEventTestListener>(Bus);
    auto* Capacity = NewObject<UFarmEventTestListener>(Bus);
    auto* ChangedChannel = Bus->GetChannel(FarmEvents::StockChanged());
    auto* LowChannel = Bus->GetChannel(FarmEvents::StockLow());
    auto* CapacityChannel = Bus->GetChannel(FarmEvents::CapacityChanged());
    if (!TestNotNull(TEXT("Quantity tag"), ChangedChannel) || !TestNotNull(TEXT("Low tag"), LowChannel)
        || !TestNotNull(TEXT("Capacity tag"), CapacityChannel)) return false;
    ChangedChannel->OnEvent.AddUniqueDynamic(Quantity, &UFarmEventTestListener::Record);
    LowChannel->OnEvent.AddUniqueDynamic(Low, &UFarmEventTestListener::Record);
    CapacityChannel->OnEvent.AddUniqueDynamic(Capacity, &UFarmEventTestListener::Record);

    const FName Materials(TEXT("Materials"));
    int32 Threshold;
    TestTrue(TEXT("Configured materials threshold"), Bus->GetStockLowThreshold(Materials, Threshold));
    TestEqual(TEXT("Threshold for this scenario"), Threshold, 5);
    TestEqual(TEXT("Initial materials snapshot"), Stock->GetQuantity(Materials), 12);
    TestNull(TEXT("Reject loading dock"), Controller->BuildAt(FVector(600, -600, 0), TEXT("Shelter")));
    TestEqual(TEXT("Refusal produces no quantity event"), Quantity->Received.Num(), 0);
    TestNotNull(TEXT("Build on clear ground"), Controller->BuildAt(FVector(600, 600, 0), TEXT("Shelter")));
    TestEqual(TEXT("Build cost"), Stock->GetQuantity(Materials), 8);
    TestEqual(TEXT("No early warning"), Low->Received.Num(), 0);
    TestTrue(TEXT("Select bed and install cover"), Controller->SelectFarmActor(Bed) && Controller->UpgradeSelectedBed());
    TestEqual(TEXT("Upgrade cost"), Stock->GetQuantity(Materials), 5);
    TestFalse(TEXT("Reject duplicate"), Controller->UpgradeSelectedBed());
    TestEqual(TEXT("Exactly two quantity changes"), Quantity->Received.Num(), 2);
    if (!TestEqual(TEXT("Only one threshold crossing"), Low->Received.Num(), 1)) return false;
    const FFarmEvent& Crossing = Low->Received[0];
    TestEqual(TEXT("Exact resource"), Crossing.ItemId, Materials);
    TestEqual(TEXT("Pre-upgrade quantity"), Crossing.PreviousValue, 8.0);
    TestEqual(TEXT("Post-upgrade quantity"), Crossing.Value, 5.0);

    Stock->RemoveResource(Materials, 1);
    TestEqual(TEXT("Within low range"), Low->Received.Num(), 1);
    Stock->AddResource(Materials, 2);
    Stock->RemoveResource(Materials, 1);
    TestEqual(TEXT("Recovery rearms warning"), Low->Received.Num(), 2);
    const int32 QuantityCount = Quantity->Received.Num();
    const int32 OldCapacity = Stock->GetCapacity();
    Stock->SetCapacity(OldCapacity + 10);
    Stock->SetCapacity(OldCapacity + 10);
    TestEqual(TEXT("Capacity does not change quantity"), Quantity->Received.Num(), QuantityCount);
    TestEqual(TEXT("Capacity does not trigger low stock"), Low->Received.Num(), 2);
    if (!TestEqual(TEXT("Single capacity callback"), Capacity->Received.Num(), 1)) return false;
    TestEqual(TEXT("Old capacity snapshot"), Capacity->Received[0].PreviousValue, static_cast<double>(OldCapacity));
    TestEqual(TEXT("New capacity"), Capacity->Received[0].Value, static_cast<double>(OldCapacity + 10));

    Stock->AddResource(Materials, 1);
    auto* Timeline = NewObject<UFarmEventTestListener>(Bus);
    ChangedChannel->OnEvent.AddUniqueDynamic(Timeline, &UFarmEventTestListener::Record);
    LowChannel->OnEvent.AddUniqueDynamic(Timeline, &UFarmEventTestListener::Record);
    Quantity->AfterRecord = [Stock, Materials](const FFarmEvent& Event)
    {
        if (Event.ItemId == Materials && Event.Value == 5) Stock->AddResource(Materials, 2);
    };
    Stock->RemoveResource(Materials, 1);
    Quantity->AfterRecord = nullptr;
    if (!TestEqual(TEXT("Crossing and immediate restock deliver three events"), Timeline->Received.Num(), 3)) return false;
    TestTrue(TEXT("Debit precedes its warning"), Timeline->Received[0].Tag == FarmEvents::StockChanged()
        && Timeline->Received[1].Tag == FarmEvents::StockLow());
    TestEqual(TEXT("Restock reaches observers last"), Timeline->Received.Last().Value, 7.0);
    return true;
}
#endif
