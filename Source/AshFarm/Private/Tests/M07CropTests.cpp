#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "AshFarmInventorySubsystem.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "FarmEventSubsystem.h"
#include "FarmEventTestListener.h"
#include "PlantBase.h"
#include "PlantBed.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FM07CropMaturityLifecycle, "AshFarm.M07.CropMaturityLifecycle",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FM07CropMaturityLifecycle::RunTest(const FString& Parameters)
{
    FTestWorldWrapper Fixture;
    if (!Fixture.CreateTestWorld(EWorldType::Game)) return false;
    UWorld* World = Fixture.GetTestWorld();
    APlantBed* Bed = World->SpawnActor<APlantBed>();
    Bed->BedID = 0;
    Bed->PlantConfigTable = LoadObject<UDataTable>(nullptr, TEXT("/Game/0_/Data/DT_Plants.DT_Plants"));
    if (!Fixture.BeginPlayInTestWorld()) return false;

    UFarmEventSubsystem* Events = World->GetSubsystem<UFarmEventSubsystem>();
    UAshFarmInventorySubsystem* Inventory = World->GetGameInstance()->GetSubsystem<UAshFarmInventorySubsystem>();
    if (!TestNotNull(TEXT("World owns its event bus"), Events)
        || !TestNotNull(TEXT("Session owns its inventory"), Inventory)) return false;
    UFarmEventChannel* Matured = Events->GetChannel(FarmEvents::CropMatured());
    if (!TestNotNull(TEXT("Maturity channel is registered"), Matured)) return false;
    UFarmEventTestListener* Listener = NewObject<UFarmEventTestListener>();
    Matured->OnEvent.AddUniqueDynamic(Listener, &UFarmEventTestListener::Record);

    if (!TestTrue(TEXT("Plant first carrot"), Bed->PlantSeed(TEXT("Carrot")))) return false;
    Bed->Moisture = 0.0f;
    Bed->AdvancePlantGrowth(10000.0f);
    TestEqual(TEXT("Dry plant sends no maturity event"), Listener->Received.Num(), 0);

    Bed->DebugMatureCrop();
    if (!TestEqual(TEXT("First plant matured once"), Listener->Received.Num(), 1)) return false;
    const FFarmEvent& First = Listener->Received[0];
    TestTrue(TEXT("Identifies the source bed"), First.Source == Bed);
    TestEqual(TEXT("Carries bed ID"), First.BedId, Bed->BedID);
    TestEqual(TEXT("Carries crop row"), First.ItemId, FName(TEXT("Carrot")));
    TestEqual(TEXT("Records full progress"), First.Value, 1.0);
    TestTrue(TEXT("Water was consumed before maturity notification"), Bed->GetMoisture() < 100.0f);

    const int32 OriginalCapacity = Inventory->GetCapacity();
    TestTrue(TEXT("Limit warehouse to two free slots"), Inventory->SetCapacity(Inventory->GetUsedCapacity() + 2));
    TestFalse(TEXT("Cannot deliver three carrots"), Bed->HarvestToWarehouse());
    Bed->AdvancePlantGrowth(10000.0f);
    TestEqual(TEXT("Rejection and continued growth do not rebroadcast"), Listener->Received.Num(), 1);
    TestTrue(TEXT("Restore storage capacity"), Inventory->SetCapacity(OriginalCapacity));
    TestTrue(TEXT("Retry delivers the mature plant"), Bed->HarvestToWarehouse());
    TestEqual(TEXT("Successful retry does not announce maturity"), Listener->Received.Num(), 1);

    if (!TestTrue(TEXT("Plant another carrot on the same bed"), Bed->PlantSeed(TEXT("Carrot")))) return false;
    Bed->DebugMatureCrop();
    Bed->DebugGrowthSeconds = 10000.0f;
    Bed->DebugAdvanceGrowth();
    Bed->DebugAdvanceGrowth();
    TestEqual(TEXT("Second crop raises its own event without duplicates"), Listener->Received.Num(), 2);

    Fixture.ForwardErrorMessages(this);
    return true;
}

#endif
