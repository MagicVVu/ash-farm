#include "AshFarmInventorySubsystem.h"
#include "SeedLab.h"

#include "PlantBase.h"

namespace
{
    const FName ConstructionId(TEXT("Materials"));
    const FName SeedCategory(TEXT("Seed"));
    const FName HarvestCategory(TEXT("Harvest"));
}

void UAshFarmInventorySubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    ResetSeason();
}

void UAshFarmInventorySubsystem::ResetSeason()
{
    Definitions.Reset();
    Quantities.Reset();
    UsedCapacity=0;
    InstalledBays=0;
    Capacity = FMath::Max(0, StartingCapacity);
    for (const FAshFarmResourceDefinition& Definition : StartingResources)
    {
        RegisterResource(Definition);
    }
    RegisterPlantResources();
    if (HasCategory(ConstructionId, TEXT("Material")))
    {
        AddResource(ConstructionId, FMath::Max(0, StartingMaterials));
    }
    for (const FAshFarmResourceDefinition& Definition : Definitions)
    {
        if (Definition.Category == SeedCategory && !ASeedLab::IsRecoveredSeed(Definition.ResourceId))
        {
            const int32 StartingQuantity = FMath::Clamp(StartingSeedsPerType, 0, GetFreeCapacity());
            Quantities.FindChecked(Definition.ResourceId) = StartingQuantity;
            UsedCapacity += StartingQuantity;
        }
    }
}

void UAshFarmInventorySubsystem::RegisterPlantResources()
{
    const UDataTable* Table = PlantConfigTable.LoadSynchronous();
    if (!Table || Table->GetRowStruct() != FPlantConfig::StaticStruct())
    {
        UE_LOG(LogTemp, Warning, TEXT("M04 warehouse cannot read plant definitions from %s."), *PlantConfigTable.ToString());
        return;
    }

    // Stable row order also determines which seeds receive stock if starting space is limited.
    TArray<FName> RowNames = Table->GetRowNames();
    RowNames.Sort(FNameLexicalLess());
    for (const FName RowName : RowNames)
    {
        const FPlantConfig* Plant = Table->FindRow<FPlantConfig>(RowName, TEXT("M04 warehouse"));
        FString Reason;
        if (!Plant || !UPlantBase::ValidateConfig(*Plant, Reason) || Plant->SeedItemId == Plant->HarvestItemId)
        {
            UE_LOG(LogTemp, Warning, TEXT("M04 warehouse skipped invalid crop row %s (%s)."), *RowName.ToString(), *Reason);
            continue;
        }

        const bool bSeedRegistered = HasResource(Plant->SeedItemId);
        const bool bHarvestRegistered = HasResource(Plant->HarvestItemId);
        if ((bSeedRegistered && !HasCategory(Plant->SeedItemId, SeedCategory))
            || (bHarvestRegistered && !HasCategory(Plant->HarvestItemId, HarvestCategory)))
        {
            UE_LOG(LogTemp, Warning, TEXT("M04 warehouse skipped conflicting resource IDs on crop row %s."), *RowName.ToString());
            continue;
        }

        // The shipped crop table contains legacy labels. Its stable row names
        // already spell out the English names used by the lab and harvest HUD.
        const bool bFarmCrop = RowName == "Carrot" || RowName == "Cabbage" ||
            RowName == "Potato" || RowName == "Corn" || RowName == "Beet";
        const FText CropName = bFarmCrop || Plant->DisplayName.IsEmpty() ? FText::FromName(RowName) : Plant->DisplayName;
        // Shared seed/product IDs have a single entry and use the first definition.
        if (!bSeedRegistered)
        {
            FAshFarmResourceDefinition Seed;
            Seed.ResourceId = Plant->SeedItemId;
            Seed.Category = SeedCategory;
            Seed.DisplayName = FText::Format(NSLOCTEXT("AshFarm", "SeedDisplayName", "{0} Seeds"), CropName);
            RegisterResource(Seed);
        }
        if (!bHarvestRegistered)
        {
            FAshFarmResourceDefinition Harvest;
            Harvest.ResourceId = Plant->HarvestItemId;
            Harvest.Category = HarvestCategory;
            Harvest.DisplayName = CropName;
            RegisterResource(Harvest);
        }
    }
}

bool UAshFarmInventorySubsystem::RegisterResource(const FAshFarmResourceDefinition& Definition)
{
    if (Definition.ResourceId.IsNone() || Definition.Category.IsNone())
    {
        return false;
    }
    FAshFarmResourceDefinition* Existing = Definitions.FindByPredicate(
        [&](const FAshFarmResourceDefinition& Item) { return Item.ResourceId == Definition.ResourceId; });
    if (Existing)
    {
        // A growing plant holds these IDs until harvest. Keep their roles stable.
        if (Existing->Category != Definition.Category)
        {
            return false;
        }
        Existing->DisplayName = Definition.DisplayName;
    }
    else
    {
        Definitions.Add(Definition);
        Quantities.Add(Definition.ResourceId, 0);
    }
    return true;
}

FString UAshFarmInventorySubsystem::ResourceLabel(FName ResourceId) const
{
    const auto* Definition = Definitions.FindByPredicate(
        [ResourceId](const FAshFarmResourceDefinition& Item) { return Item.ResourceId == ResourceId; });
    return Definition && !Definition->DisplayName.IsEmpty() ? Definition->DisplayName.ToString() : ResourceId.ToString();
}

bool UAshFarmInventorySubsystem::HasCategory(FName ResourceId, FName Category) const
{
    return Definitions.ContainsByPredicate([&](const FAshFarmResourceDefinition& Definition)
    {
        return Definition.ResourceId == ResourceId && Definition.Category == Category;
    });
}

void UAshFarmInventorySubsystem::ApplyStockDelta(FName ResourceId, int32 Delta)
{
    int32& Quantity = Quantities.FindChecked(ResourceId);
    Quantity += Delta;
    if (ResourceId != ConstructionId) UsedCapacity += Delta;
    OnStockChanged.Broadcast(ResourceId, Quantity, Delta);
}

int32 UAshFarmInventorySubsystem::GetRoomFor(FName ResourceId) const
{
    if (!HasResource(ResourceId)) return 0;
    return ResourceId == ConstructionId ? MAX_int32 - GetQuantity(ResourceId) : GetFreeCapacity();
}

int32 UAshFarmInventorySubsystem::AddResource(FName ResourceId, int32 RequestedQuantity)
{
    const int32 Accepted = FMath::Min(RequestedQuantity, GetRoomFor(ResourceId));
    if (Accepted <= 0)
    {
        return 0;
    }
    ApplyStockDelta(ResourceId, Accepted);
    return Accepted;
}

int32 UAshFarmInventorySubsystem::RemoveResource(FName ResourceId, int32 RequestedQuantity)
{
    const int32 Removed = FMath::Min(RequestedQuantity, GetQuantity(ResourceId));
    if (Removed <= 0)
    {
        return 0;
    }
    ApplyStockDelta(ResourceId, -Removed);
    return Removed;
}

bool UAshFarmInventorySubsystem::TryReceiveHarvest_Implementation(const FPlantYield& Yield)
{
    if (Yield.CropRow.IsNone() || Yield.Amount <= 0 || Yield.Amount > GetFreeCapacity()
        || !HasCategory(Yield.ItemId, HarvestCategory))
    {
        return false;
    }
    ApplyStockDelta(Yield.ItemId, Yield.Amount);
    return true;
}

int32 UAshFarmInventorySubsystem::GetQuantity(FName ResourceId) const
{
    return Quantities.FindRef(ResourceId);
}

bool UAshFarmInventorySubsystem::FitBay()
{
    const int32 Cost = NextBayCost();
    if (InstalledBays >= MaxBays || Capacity > MAX_int32 - SlotsPerBay ||
        GetQuantity(ConstructionId) < Cost || !HasCategory(ConstructionId, "Material")) return false;

    // Subscribers must see the new capacity and the paid stock together.
    ++InstalledBays;
    Capacity += SlotsPerBay;
    ApplyStockDelta(ConstructionId, -Cost);
    OnCapacityChanged.Broadcast(Capacity);
    return true;
}

bool UAshFarmInventorySubsystem::SetCapacity(int32 NewCapacity)
{
    if (NewCapacity < UsedCapacity)
    {
        return false;
    }
    if (Capacity != NewCapacity)
    {
        Capacity = NewCapacity;
        OnCapacityChanged.Broadcast(NewCapacity);
    }
    return true;
}

TArray<FAshFarmInventoryEntry> UAshFarmInventorySubsystem::GetEntries(FName Category, bool bIncludeEmpty) const
{
    TArray<FAshFarmInventoryEntry> Result;
    for (const FAshFarmResourceDefinition& Definition : Definitions)
    {
        const int32 Quantity = GetQuantity(Definition.ResourceId);
        if ((Category.IsNone() || Definition.Category == Category) && (bIncludeEmpty || Quantity > 0))
        {
            FAshFarmInventoryEntry& Entry = Result.AddDefaulted_GetRef();
            static_cast<FAshFarmResourceDefinition&>(Entry) = Definition;
            Entry.Quantity = Quantity;
        }
    }
    return Result;
}

TArray<FAshFarmInventoryEntry> UAshFarmInventorySubsystem::FindResources(
    TFunctionRef<bool(const FAshFarmInventoryEntry&)> Predicate) const
{
    // A caller may register resources or change stock while evaluating its own predicate.
    const TArray<FAshFarmInventoryEntry> Snapshot = GetEntries(NAME_None, true);
    return Snapshot.FilterByPredicate(Predicate);
}
