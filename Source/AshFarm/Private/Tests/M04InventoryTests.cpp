#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AshFarmInventorySubsystem.h"
#include "AshFarmWarehouse.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "FarmBuilding.h"
#include "FarmBuildingSubsystem.h"
#include "FarmHighlightComponent.h"
#include "FarmPlayerController.h"
#include "PlantBase.h"
#include "PlantBed.h"
#include "PlantHarvestReceiver.h"
#include "Tests/AutomationCommon.h"

namespace M04Tests
{
    constexpr auto Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

    AAshFarmWarehouse* SpawnStation(UWorld* World, FAutomationTestBase& Test,
        FVector Position = FVector::ZeroVector, FRotator Facing = FRotator::ZeroRotator)
    {
        UClass* Class = LoadClass<AAshFarmWarehouse>(nullptr,
            TEXT("/Game/0_/Warehouse/Greyline/BP_Warehouse.BP_Warehouse_C"));
        if (!Test.TestNotNull(TEXT("Greyline station Blueprint is available"), Class)) return nullptr;
        AAshFarmWarehouse* Station = World->SpawnActor<AAshFarmWarehouse>(Class, Position, Facing);
        Test.TestNotNull(TEXT("Greyline station spawns"), Station);
        return Station;
    }

    bool CheckShelf(FAutomationTestBase& Test, const AAshFarmWarehouse& Station, FName Resource, int32 ExpectedGroups)
    {
        for (int32 Level = 1; Level <= 3; ++Level)
        {
            const FName Tag(*FString::Printf(TEXT("Stock_%s_%d"), *Resource.ToString(), Level));
            const TArray<UActorComponent*> Matches = Station.GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
            if (!Test.TestEqual(*FString::Printf(TEXT("One shelf mesh for %s"), *Tag.ToString()), Matches.Num(), 1)) return false;
            const UStaticMeshComponent* Display = CastChecked<UStaticMeshComponent>(Matches[0]);
            Test.TestTrue(TEXT("Shelf mesh asset loaded"), Display->GetStaticMesh() != nullptr);
            Test.TestEqual(*Tag.ToString(), Display->IsVisible(), Level <= ExpectedGroups);
        }
        return true;
    }

    UAshFarmInventorySubsystem* StartEmptyWarehouse(FTestWorldWrapper& Fixture, FAutomationTestBase& Test)
    {
        if (!Fixture.CreateTestWorld(EWorldType::Game))
        {
            Fixture.ForwardErrorMessages(&Test);
            return nullptr;
        }
        UGameInstance* Game = Fixture.GetTestWorld()->GetGameInstance();
        UAshFarmInventorySubsystem* Inventory = Game ? Game->GetSubsystem<UAshFarmInventorySubsystem>() : nullptr;
        if (Test.TestNotNull(TEXT("The running game instance owns the warehouse"), Inventory))
        {
            for (const FAshFarmInventoryEntry& Entry : Inventory->GetEntries())
            {
                Inventory->RemoveResource(Entry.ResourceId, Entry.Quantity);
            }
        }
        return Inventory;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FM04CapacityTest, "AshFarm.M04.InventoryCapacityAndQueries", M04Tests::Flags)
bool FM04CapacityTest::RunTest(const FString& Parameters)
{
    FTestWorldWrapper Fixture;
    UAshFarmInventorySubsystem* Inventory = M04Tests::StartEmptyWarehouse(Fixture, *this);
    if (!Inventory) return false;

    const FName Materials(TEXT("Materials"));
    const FName Water(TEXT("Water"));
    TestTrue(TEXT("Materials registered at game startup"), Inventory->HasResource(Materials));
    TestTrue(TEXT("Water registered at game startup"), Inventory->HasResource(Water));
    TestTrue(TEXT("Start with a 100-unit warehouse"), Inventory->SetCapacity(100));
    TestEqual(TEXT("Accept building materials"), Inventory->AddResource(Materials, 50), 50);
    TestEqual(TEXT("Materials have a separate counter"), Inventory->GetUsedCapacity(), 0);
    TestEqual(TEXT("Fill remaining warehouse slots"), Inventory->AddResource(Water, 120), 100);
    TestEqual(TEXT("Full warehouse still accepts materials"), Inventory->AddResource(Materials, 50), 50);
    TestEqual(TEXT("Spend 30 materials"), Inventory->RemoveResource(Materials, 30), 30);
    TestEqual(TEXT("70 materials remain"), Inventory->GetQuantity(Materials), 70);
    TestEqual(TEXT("No free capacity"), Inventory->GetFreeCapacity(), 0);
    TestFalse(TEXT("Cannot shrink below total stock"), Inventory->SetCapacity(99));

    const TArray<FAshFarmInventoryEntry> Matches = Inventory->FindResources(
        [](const FAshFarmInventoryEntry& Entry) { return Entry.Category == "Material" && Entry.Quantity > 50; });
    if (TestEqual(TEXT("One construction resource is above 50"), Matches.Num(), 1))
    {
        TestEqual(TEXT("Predicate returned materials"), Matches[0].ResourceId, Materials);
        TestEqual(TEXT("Query returns current stock"), Matches[0].Quantity, 70);
    }
    TestEqual(TEXT("Over-removal takes only the available materials"), Inventory->RemoveResource(Materials, 100), 70);
    TestEqual(TEXT("Materials quantity stops at zero"), Inventory->GetQuantity(Materials), 0);
    TestEqual(TEXT("Unknown ID cannot consume space"), Inventory->AddResource(TEXT("MissingTestResource"), 1), 0);
    TestEqual(TEXT("Negative withdrawal cannot create stock"), Inventory->RemoveResource(Water, -5), 0);
    TestEqual(TEXT("Warehouse still contains all 100 water"), Inventory->GetUsedCapacity(), 100);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FM04FarmCycleTest, "AshFarm.M04.PlantConsumeAndWarehouseHarvest", M04Tests::Flags)
bool FM04FarmCycleTest::RunTest(const FString& Parameters)
{
    FTestWorldWrapper Fixture;
    UAshFarmInventorySubsystem* Inventory = M04Tests::StartEmptyWarehouse(Fixture, *this);
    if (!Inventory) return false;
    UWorld* World = Fixture.GetTestWorld();
    APlantBed* Bed = World->SpawnActor<APlantBed>();
    AAshFarmWarehouse* Warehouse = M04Tests::SpawnStation(World, *this);
    AAshFarmWarehouse* SecondWarehouse = World->SpawnActor<AAshFarmWarehouse>();
    if (!TestNotNull(TEXT("Plant bed spawns"), Bed) || !TestNotNull(TEXT("Warehouse spawns"), Warehouse)
        || !TestNotNull(TEXT("Second warehouse spawns"), SecondWarehouse)) return false;

    const FName Row(TEXT("Carrot"));
    Bed->PlantConfigTable = LoadObject<UDataTable>(nullptr, TEXT("/Game/0_/Data/DT_Plants.DT_Plants"));
    if (!TestNotNull(TEXT("M03 plant data table is available"), Bed->PlantConfigTable.Get())) return false;
    const FPlantConfig* Config = Bed->PlantConfigTable->FindRow<FPlantConfig>(Row, TEXT("M04 test"));
    if (!TestNotNull(TEXT("M03 carrot row exists"), Config)) return false;
    if (!Fixture.BeginPlayInTestWorld())
    {
        Fixture.ForwardErrorMessages(this);
        return false;
    }
    TestTrue(TEXT("Both warehouse actors use the game instance's inventory"),
        Warehouse->GetInventory() == Inventory && SecondWarehouse->GetInventory() == Inventory);
    TestTrue(TEXT("M03 seed ID registered at startup"), Inventory->HasResource(Config->SeedItemId));
    TestTrue(TEXT("M03 product ID registered at startup"), Inventory->HasResource(Config->HarvestItemId));
    TestFalse(TEXT("Cannot plant without a seed"), Bed->PlantSeed(Row));
    TestNull(TEXT("Failed planting leaves the bed empty"), Bed->CurrentPlant.Get());

    TestEqual(TEXT("Restock two matching seeds"), Inventory->AddResource(Config->SeedItemId, 2), 2);
    UDataTable* TeamTable = Bed->PlantConfigTable.Get();
    UDataTable* InvalidTable = NewObject<UDataTable>();
    InvalidTable->RowStruct = FPlantConfig::StaticStruct();
    FPlantConfig InvalidProduct = *Config;
    InvalidProduct.HarvestItemId = TEXT("Materials");
    InvalidTable->AddRow(Row, InvalidProduct);
    Bed->PlantConfigTable = InvalidTable;
    TestFalse(TEXT("An invalid product category cannot leave a crop stranded at harvest"), Bed->PlantSeed(Row));
    TestEqual(TEXT("A bad product keeps both seeds"), Inventory->GetQuantity(Config->SeedItemId), 2);
    Bed->PlantConfigTable = TeamTable;
    TestFalse(TEXT("Invalid cultivar rejected"), Bed->PlantSeed(TEXT("MissingTestCultivar")));
    TestEqual(TEXT("Rejected planting keeps both seeds"), Inventory->GetQuantity(Config->SeedItemId), 2);
    if (!TestTrue(TEXT("Plant with a stocked seed"), Bed->PlantSeed(Row))) return false;
    TestEqual(TEXT("Successful planting consumes exactly one seed"), Inventory->GetQuantity(Config->SeedItemId), 1);
    TestFalse(TEXT("Planting an occupied bed fails"), Bed->PlantSeed(Row));
    TestEqual(TEXT("Occupied bed does not consume another seed"), Inventory->GetQuantity(Config->SeedItemId), 1);
    TestFalse(TEXT("An unripe crop cannot be collected"), Bed->HarvestToWarehouse());
    Bed->DebugMatureCrop();
    UPlantBase* MatureCrop = Bed->CurrentPlant.Get();
    if (!TestTrue(TEXT("The M03 crop matured"), MatureCrop && MatureCrop->IsMature())) return false;

    // The seed that remains takes one slot, leaving exactly one slot short of a full harvest.
    TestTrue(TEXT("Set capacity to one whole yield"), Inventory->SetCapacity(Config->HarvestAmount));
    const FString BeforeRejection = Warehouse->GetTerminalReadout().ToString();
    TestTrue(TEXT("Terminal reports one occupied slot out of three"), BeforeRejection.Contains(TEXT("1 / 3")));
    M04Tests::CheckShelf(*this, *Warehouse, Config->HarvestItemId, 0);
    TestFalse(TEXT("Warehouse actor refuses a batch that does not fit"), Bed->Harvest(Warehouse));
    TestTrue(TEXT("Refusal preserves the same mature crop"), Bed->CurrentPlant.Get() == MatureCrop);
    TestEqual(TEXT("No partial batch was credited"), Inventory->GetQuantity(Config->HarvestItemId), 0);
    TestEqual(TEXT("Refusal preserves space and other stock"), Inventory->GetUsedCapacity(), 1);
    TestEqual(TEXT("Refused harvest leaves the terminal unchanged"), Warehouse->GetTerminalReadout().ToString(), BeforeRejection);
    M04Tests::CheckShelf(*this, *Warehouse, Config->HarvestItemId, 0);

    Inventory->RemoveResource(Config->SeedItemId, 1);
    TestTrue(TEXT("Retry accepts the entire harvest"), Bed->HarvestToWarehouse());
    TestNull(TEXT("Accepted batch clears the bed"), Bed->CurrentPlant.Get());
    TestEqual(TEXT("The whole configured yield reached storage"), Inventory->GetQuantity(Config->HarvestItemId), Config->HarvestAmount);
    TestTrue(TEXT("Terminal reports the newly filled warehouse"), Warehouse->GetTerminalReadout().ToString().Contains(TEXT("3 / 3")));
    M04Tests::CheckShelf(*this, *Warehouse, Config->HarvestItemId, 1);
    TestFalse(TEXT("A second warehouse cannot re-collect the same bed"), Bed->Harvest(SecondWarehouse));
    TestEqual(TEXT("Repeated collection leaves stock unchanged"), Inventory->GetQuantity(Config->HarvestItemId), Config->HarvestAmount);
    Warehouse->Destroy();
    if (!TestTrue(TEXT("Another warehouse still accesses the farm inventory"), SecondWarehouse->GetInventory() == Inventory)) return false;
    TestEqual(TEXT("Removing the first warehouse preserves stock"), Inventory->GetQuantity(Config->HarvestItemId), Config->HarvestAmount);
    Inventory->RemoveResource(Config->HarvestItemId, Config->HarvestAmount);
    Inventory->AddResource(Config->SeedItemId, 1);
    if (!TestTrue(TEXT("The bed accepts another planting"), Bed->PlantSeed(Row))) return false;
    Bed->DebugMatureCrop();
    TestTrue(TEXT("The other warehouse accepts the next full harvest"), Bed->Harvest(SecondWarehouse));
    TestEqual(TEXT("Physical delivery credits the same inventory"), Inventory->GetQuantity(Config->HarvestItemId), Config->HarvestAmount);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FM04StockDisplayTest, "AshFarm.M04.GreylineStockDisplay", M04Tests::Flags)
bool FM04StockDisplayTest::RunTest(const FString& Parameters)
{
    FTestWorldWrapper Fixture;
    UAshFarmInventorySubsystem* Inventory = M04Tests::StartEmptyWarehouse(Fixture, *this);
    if (!Inventory) return false;
    UWorld* World = Fixture.GetTestWorld();
    // BeginPlay must read stock that existed before any display actor subscribed.
    const FName Water(TEXT("Water"));
    Inventory->AddResource(Water, 10);
    AAshFarmWarehouse* Station = M04Tests::SpawnStation(World, *this);
    if (!Station) return false;
    if (!Fixture.BeginPlayInTestWorld())
    {
        Fixture.ForwardErrorMessages(this);
        return false;
    }
    M04Tests::CheckShelf(*this, *Station, Water, 3);
    TestTrue(TEXT("The terminal reads existing stock on arrival"), Station->GetTerminalReadout().ToString().Contains(TEXT("10 / 100")));
    Inventory->RemoveResource(Water, 10);

    for (const FName Resource : {Water, FName(TEXT("Materials")), FName(TEXT("Seed_Carrot")), FName(TEXT("Seed_Cabbage")),
                                 FName(TEXT("Crop_Carrot")), FName(TEXT("Crop_Cabbage"))})
    {
        const TArray<FAshFarmInventoryEntry> Entries = Inventory->GetEntries(NAME_None, true);
        const FAshFarmInventoryEntry* Entry = Entries.FindByPredicate(
            [Resource](const FAshFarmInventoryEntry& Item) { return Item.ResourceId == Resource; });
        if (!TestNotNull(TEXT("Displayed resource has a catalog entry"), Entry)) return false;
        const FString Label = Entry->DisplayName.IsEmpty() ? Resource.ToString() : Entry->DisplayName.ToString();
        for (const int32 Quantity : {0, 1, 3, 4, 9, 10, 9, 3, 0})
        {
            const int32 Delta = Quantity - Inventory->GetQuantity(Resource);
            if (Delta > 0) Inventory->AddResource(Resource, Delta);
            if (Delta < 0) Inventory->RemoveResource(Resource, -Delta);
            const int32 Groups = (Quantity >= 1) + (Quantity >= 4) + (Quantity >= 10);
            M04Tests::CheckShelf(*this, *Station, Resource, Groups);
            TArray<FString> Lines;
            Station->GetTerminalReadout().ToString().ParseIntoArrayLines(Lines);
            TestTrue(TEXT("Terminal row shows the resource and its exact quantity"),
                Lines.Contains(FString::Printf(TEXT("%s   %d"), *Label, Quantity)));
            TestEqual(TEXT("Displaying goods does not credit inventory"), Inventory->GetUsedCapacity(), Resource == "Materials" ? 0 : Quantity);
        }
    }
    Inventory->SetCapacity(42);
    TestTrue(TEXT("Terminal receives capacity-only changes"), Station->GetTerminalReadout().ToString().Contains(TEXT("0 / 42")));
    const UBoxComponent* Query = Cast<UBoxComponent>(Station->GetDefaultSubobjectByName(TEXT("AccessZone")));
    if (!TestNotNull(TEXT("The registration query volume exists"), Query)) return false;
    const FVector Center = Query->GetComponentLocation();
    // Face the register from its public side at eye level, in the same axes as the real FBX.
    FHitResult Hit;
    const FVector Eye = Center + FVector(0, 95, 61);
    TestTrue(TEXT("Aiming at the terminal hits its query volume first"),
        World->LineTraceSingleByChannel(Hit, Eye, Center + FVector(0, -100, 53), ECC_Visibility,
            FCollisionQueryParams(SCENE_QUERY_STAT(GreylineAccess), true)) && Hit.GetComponent() == Query);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGreylineConstructionTest, "AshFarm.M06.GreylineInteractionAndBuilding", M04Tests::Flags)
bool FGreylineConstructionTest::RunTest(const FString& Parameters)
{
    FTestWorldWrapper Fixture;
    UAshFarmInventorySubsystem* Stock = M04Tests::StartEmptyWarehouse(Fixture, *this);
    if (!Stock) return false;
    UWorld* World = Fixture.GetTestWorld();
    AStaticMeshActor* Floor = World->SpawnActor<AStaticMeshActor>();
    UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/MapTemplates/SM_Template_Map_Floor.SM_Template_Map_Floor"));
    AFarmPlayerController* Controller = World->SpawnActor<AFarmPlayerController>();
    APlantBed* Bed = World->SpawnActor<APlantBed>();
    if (!TestNotNull(TEXT("Ground actor"), Floor) || !TestNotNull(TEXT("Ground mesh"), Mesh)
        || !TestNotNull(TEXT("Farm controller"), Controller) || !TestNotNull(TEXT("Bed"), Bed)) return false;
    Floor->Tags.Add(TEXT("FarmGround"));
    Floor->GetStaticMeshComponent()->SetStaticMesh(Mesh);
    Floor->SetActorScale3D(FVector(2, 3, 1));
    Stock->AddResource(TEXT("Materials"), 12);
    if (!Fixture.BeginPlayInTestWorld()) return false;

    const FVector Dock(600, -600, 0);
    UFarmBuildingSubsystem* Buildings = World->GetSubsystem<UFarmBuildingSubsystem>();
    if (!TestNotNull(TEXT("Building subsystem"), Buildings)) return false;
    TestTrue(TEXT("Dock location starts clear"), Buildings->CanBuild(TEXT("Shelter"), Dock));
    AAshFarmWarehouse* Station = M04Tests::SpawnStation(World, *this, FVector(1520, -1200, 16), FRotator(0, 90, 0));
    if (!Station) return false;
    UFarmHighlightComponent* Highlight = Station->FindComponentByClass<UFarmHighlightComponent>();
    if (!TestNotNull(TEXT("Station has a selection component"), Highlight)) return false;
    FHitResult Hit;
    const FVector Roof = Station->GetActorLocation() + FVector(0, 0, 1200);
    TestTrue(TEXT("Top-down cursor reaches the station"),
        World->LineTraceSingleByChannel(Hit, Roof, Roof - FVector(0, 0, 1400), ECC_Visibility,
            FCollisionQueryParams(SCENE_QUERY_STAT(GreylineSelect), true)) && Hit.GetActor() == Station);
    TestTrue(TEXT("Controller selects Greyline"), Controller->SelectFarmActor(Hit.GetActor()) && Highlight->IsHighlighted());
    TestTrue(TEXT("Warehouse interaction dispatched"), Controller->InteractWithSelected());
    TestNull(TEXT("Shelter cannot occupy the loading lane"), Controller->BuildAt(Dock, TEXT("Shelter")));
    TestEqual(TEXT("Interaction and refusal keep materials"), Stock->GetQuantity(TEXT("Materials")), 12);
    M04Tests::CheckShelf(*this, *Station, TEXT("Materials"), 3);
    TestNotNull(TEXT("Free ground accepts shelter"), Controller->BuildAt(FVector(600, 600, 0), TEXT("Shelter")));
    TestEqual(TEXT("Construction uses four materials"), Stock->GetQuantity(TEXT("Materials")), 8);
    M04Tests::CheckShelf(*this, *Station, TEXT("Materials"), 2);
    TestTrue(TEXT("Shelter does not consume warehouse space"), Station->GetTerminalReadout().ToString().Contains(TEXT("0 / 100")));
    TestTrue(TEXT("Switch to bed clears warehouse highlight"), Controller->SelectFarmActor(Bed) && !Highlight->IsHighlighted());
    TestTrue(TEXT("Selected bed receives greenhouse"), Controller->UpgradeSelectedBed());
    TestEqual(TEXT("Upgrade spends three more materials"), Stock->GetQuantity(TEXT("Materials")), 5);
    TestTrue(TEXT("Greenhouse does not consume warehouse space"), Station->GetTerminalReadout().ToString().Contains(TEXT("0 / 100")));
    M04Tests::CheckShelf(*this, *Station, TEXT("Materials"), 2);
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
