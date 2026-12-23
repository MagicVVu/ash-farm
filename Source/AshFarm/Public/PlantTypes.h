#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "Templates/SubclassOf.h"
#include "PlantTypes.generated.h"

class UPlantBase;
class UStaticMesh;

/** CSV/DataTable owns cultivar data; beds never switch on crop names. */
USTRUCT(BlueprintType)
struct ASHFARM_API FPlantConfig : public FTableRowBase
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plant")
    FText DisplayName;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plant")
    FName SeedItemId;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plant")
    TSubclassOf<UPlantBase> PlantClass;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plant", meta = (ClampMin = "0.01"))
    float GrowthSeconds = 60.0f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plant")
    FName HarvestItemId;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plant", meta = (ClampMin = "1"))
    int32 HarvestAmount = 3;
    // Retain the older columns for binary and CSV imports. Growth now depends on bottled water alone.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plant", meta = (ClampMin = "0.01", ClampMax = "1.0"))
    float IdealMoistureRatio = 0.5f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plant")
    float MinTemperature = 0.0f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plant")
    float IdealTemperature = 20.0f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plant")
    float MaxTemperature = 40.0f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plant", meta = (ClampMin = "0.01"))
    float RadiationTolerance = 100.0f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plant", meta = (ClampMin = "0.01"))
    float ToxicityTolerance = 100.0f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plant", meta = (ClampMin = "0.0"))
    float WaterUsePerGrowthSecond = 0.25f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plant")
    TSoftObjectPtr<UStaticMesh> SeedlingMesh;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plant")
    TSoftObjectPtr<UStaticMesh> GrowingMesh;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plant")
    TSoftObjectPtr<UStaticMesh> MatureMesh;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plant")
    FVector MeshScale = FVector(1.0f);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plant")
    FVector MeshOffset = FVector::ZeroVector;
};

/** A complete delivery, accepted atomically by the future M04 inventory. */
USTRUCT(BlueprintType)
struct ASHFARM_API FPlantYield
{
    GENERATED_BODY()

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Plant")
    FName CropRow;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Plant")
    FName ItemId;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Plant")
    int32 Amount = 0;
};
