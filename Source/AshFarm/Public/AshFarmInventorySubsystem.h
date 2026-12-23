#pragma once

#include "CoreMinimal.h"
#include "PlantHarvestReceiver.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Templates/Function.h"
#include "AshFarmInventorySubsystem.generated.h"

USTRUCT(BlueprintType)
struct ASHFARM_API FAshFarmResourceDefinition
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "仓库")
    FName ResourceId;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "仓库")
    FName Category;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "仓库")
    FText DisplayName;
};

USTRUCT(BlueprintType)
struct ASHFARM_API FAshFarmInventoryEntry : public FAshFarmResourceDefinition
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "仓库")
    int32 Quantity = 0;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FAshFarmStockChanged,
    FName, ResourceId, int32, NewQuantity, int32, Delta);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FAshFarmCapacityChanged, int32, NewCapacity);

/** One warehouse per game instance. Building materials are carried independently of shelf space. */
UCLASS(Config = Game, BlueprintType)
class ASHFARM_API UAshFarmInventorySubsystem : public UGameInstanceSubsystem, public IPlantHarvestReceiver
{
    GENERATED_BODY()

public:
    void ResetSeason();
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual bool TryReceiveHarvest_Implementation(const FPlantYield& Yield) override;

    /** A registered ID keeps its role; re-registering it can update its display name. */
    UFUNCTION(BlueprintCallable, Category = "仓库")
    bool RegisterResource(const FAshFarmResourceDefinition& Definition);

    /** Ordinary deliveries accept as much as fits; plant harvests must fit in full. */
    UFUNCTION(BlueprintCallable, Category = "仓库")
    int32 AddResource(FName ResourceId, int32 RequestedQuantity);

    UFUNCTION(BlueprintCallable, Category = "仓库")
    int32 RemoveResource(FName ResourceId, int32 RequestedQuantity);

    UFUNCTION(BlueprintPure, Category = "仓库")
    int32 GetQuantity(FName ResourceId) const;

    FString ResourceLabel(FName ResourceId) const;

    UFUNCTION(BlueprintPure, Category = "仓库")
    bool HasResource(FName ResourceId) const { return Quantities.Contains(ResourceId); }

    UFUNCTION(BlueprintPure, Category = "仓库")
    bool HasCategory(FName ResourceId, FName Category) const;

    UFUNCTION(BlueprintPure, Category = "仓库")
    int32 GetCapacity() const { return Capacity; }

    UFUNCTION(BlueprintPure, Category = "仓库")
    int32 GetUsedCapacity() const { return UsedCapacity; }

    UFUNCTION(BlueprintPure, Category = "仓库")
    int32 GetFreeCapacity() const { return Capacity - UsedCapacity; }

    /** Includes the integer limit for the independent construction counter. */
    int32 GetRoomFor(FName ResourceId) const;

    UFUNCTION(BlueprintCallable, Category = "仓库")
    bool SetCapacity(int32 NewCapacity);

    // Each bay belongs to this season and the same stock as the original station.
    static constexpr int32 MaxBays = 2;
    static constexpr int32 SlotsPerBay = 50;
    int32 GetInstalledBays() const { return InstalledBays; }
    int32 NextBayCost() const { return 4 + 2 * InstalledBays; }
    bool FitBay();

    /** NAME_None selects all categories. Entries follow their registration order. */
    UFUNCTION(BlueprintPure, Category = "仓库")
    TArray<FAshFarmInventoryEntry> GetEntries(FName Category = NAME_None, bool bIncludeEmpty = false) const;

    TArray<FAshFarmInventoryEntry> FindResources(TFunctionRef<bool(const FAshFarmInventoryEntry&)> Predicate) const;

    UPROPERTY(BlueprintAssignable, Category = "仓库")
    FAshFarmStockChanged OnStockChanged;

    UPROPERTY(BlueprintAssignable, Category = "仓库")
    FAshFarmCapacityChanged OnCapacityChanged;

private:
    UPROPERTY(Config)
    int32 StartingCapacity = 100;

    UPROPERTY(Config)
    int32 StartingSeedsPerType = 3;

    UPROPERTY(Config)
    int32 StartingMaterials = 0;

    UPROPERTY(Config)
    TSoftObjectPtr<UDataTable> PlantConfigTable;

    UPROPERTY(Config)
    TArray<FAshFarmResourceDefinition> StartingResources;

    UPROPERTY(Transient)
    TArray<FAshFarmResourceDefinition> Definitions;

    TMap<FName, int32> Quantities;
    int32 Capacity = 100;
    int32 InstalledBays = 0;
    int32 UsedCapacity = 0;

    void RegisterPlantResources();
    void ApplyStockDelta(FName ResourceId, int32 Delta);
};
