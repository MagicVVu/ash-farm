#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "FarmBuildingTypes.h"
#include "FarmBuildingSubsystem.generated.h"

class APlantBed;
class AFarmBuilding;
class UAshFarmInventorySubsystem;
class UDataTable;

/** Owns building placement, payment, registration and bed upgrades for one world. */
UCLASS()
class ASHFARM_API UFarmBuildingSubsystem : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    static constexpr int32 GreenhouseCost = 3;

    UFUNCTION(BlueprintPure, Category="Farm|Building")
    int32 GetBuildCost(FName RecipeId) const;

    UFUNCTION(BlueprintCallable, Category="Farm|Building")
    bool CanBuild(FName RecipeId, FVector Location) const;

    UFUNCTION(BlueprintCallable, Category="Farm|Building")
    AFarmBuilding* Build(FName RecipeId, FVector Location);

    UFUNCTION(BlueprintCallable, Category="Farm|Building")
    bool InstallGreenhouse(APlantBed* Bed);

    UFUNCTION(BlueprintPure, Category="Farm|Building")
    int32 GetBuildingCount() const;

    UFUNCTION(BlueprintPure, Category="Farm|Building")
    FVector GetPreviewExtent(FName RecipeId) const;

private:
    UPROPERTY(Transient)
    TObjectPtr<UDataTable> BuildingRecipes;

    UPROPERTY(Transient)
    TArray<TWeakObjectPtr<AFarmBuilding>> Buildings;
    bool bBuildInProgress = false;

    const FFarmBuildingRecipe* FindRecipe(FName RecipeId) const;
    UAshFarmInventorySubsystem* GetInventory() const;
    bool IsLocationFree(FVector Location, FVector Extent) const;
};
