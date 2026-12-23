#pragma once

#include "CoreMinimal.h"
#include "PlantTypes.h"
#include "UObject/Object.h"
#include "PlantBase.generated.h"

UCLASS(Abstract, BlueprintType, Blueprintable, EditInlineNew, DefaultToInstanced)
class ASHFARM_API UPlantBase : public UObject
{
    GENERATED_BODY()

public:
    static bool ValidateConfig(const FPlantConfig& Config, FString& Reason);
    bool Initialize(FName InRow, const FPlantConfig& InConfig);

    /** A single bottle covers half a crop cycle, regardless of variety or growth speed. */
    static constexpr int32 WateringsPerCrop = 2;
    void Grow(float DeltaSeconds, int32 Waterings);

    UFUNCTION(BlueprintPure, Category = "作物")
    float GetProgress() const { return Progress; }
    UFUNCTION(BlueprintPure, Category = "作物")
    bool IsMature() const { return bInitialized && Progress >= 1.0f; }
    UFUNCTION(BlueprintPure, Category = "作物")
    FPlantYield GetYield() const;
    const FPlantConfig& GetConfig() const { return Config; }
    int32 GetVisualStage() const;
    TSoftObjectPtr<UStaticMesh> GetStageMesh() const;

private:
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "作物", meta = (AllowPrivateAccess = "true"))
    FName CropRow;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "作物", meta = (AllowPrivateAccess = "true"))
    FPlantConfig Config;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "作物", meta = (AllowPrivateAccess = "true"))
    float Progress = 0.0f;
    bool bInitialized = false;
};

/** Keep asset class paths stable for existing crop tables. */
UCLASS(BlueprintType, Blueprintable)
class ASHFARM_API UCarrotPlant : public UPlantBase
{
    GENERATED_BODY()
};

UCLASS(BlueprintType, Blueprintable)
class ASHFARM_API UCabbagePlant : public UPlantBase
{
    GENERATED_BODY()
};
