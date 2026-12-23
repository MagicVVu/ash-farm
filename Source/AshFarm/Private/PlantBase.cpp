#include "PlantBase.h"

DEFINE_LOG_CATEGORY_STATIC(LogAshFarmPlant, Log, All);

bool UPlantBase::ValidateConfig(const FPlantConfig& C, FString& Reason)
{
    Reason.Reset();
    if (!C.PlantClass || !C.PlantClass->IsChildOf(StaticClass())
        || C.PlantClass->HasAnyClassFlags(CLASS_Abstract | CLASS_Deprecated | CLASS_NewerVersionExists))
    {
        Reason = TEXT("InvalidPlantClass");
    }
    else if (C.SeedItemId.IsNone() || C.HarvestItemId.IsNone() || C.HarvestAmount <= 0)
    {
        Reason = TEXT("InvalidItemsOrYield");
    }
    else if (!FMath::IsFinite(C.GrowthSeconds) || C.GrowthSeconds <= 0.0f)
    {
        Reason = TEXT("InvalidGrowthDuration");
    }
    else if (C.SeedlingMesh.IsNull() || C.GrowingMesh.IsNull() || C.MatureMesh.IsNull()
        || C.MeshScale.ContainsNaN() || C.MeshOffset.ContainsNaN()
        || C.MeshScale.GetMin() <= 0.0)
    {
        Reason = TEXT("InvalidPresentation");
    }
    return Reason.IsEmpty();
}

bool UPlantBase::Initialize(FName InRow, const FPlantConfig& InConfig)
{
    FString Reason;
    if (bInitialized || InRow.IsNone() || !ValidateConfig(InConfig, Reason) || !IsA(InConfig.PlantClass))
    {
        return false;
    }
    CropRow = InRow;
    Config = InConfig;
    Progress = 0.0f;
    bInitialized = true;
    return true;
}

void UPlantBase::Grow(float DeltaSeconds, int32 Waterings)
{
    if (!bInitialized || !FMath::IsFinite(DeltaSeconds) || DeltaSeconds <= 0.0f) return;
    // Clamp growth to the last watered stage.
    // Even a long frame cannot skip the second bottle, or leave a crop at 99.99%.
    const float Limit = float(FMath::Clamp(Waterings, 0, WateringsPerCrop)) / WateringsPerCrop;
    if (Progress >= Limit) return;
    Progress = FMath::Min(Limit, Progress + DeltaSeconds / Config.GrowthSeconds);
    if (IsMature())
    {
        UE_LOG(LogAshFarmPlant, Log, TEXT("%s matured: %s x%d"), *CropRow.ToString(), *Config.HarvestItemId.ToString(), Config.HarvestAmount);
    }
}

FPlantYield UPlantBase::GetYield() const
{
    FPlantYield Yield;
    if (IsMature())
    {
        Yield.CropRow = CropRow;
        Yield.ItemId = Config.HarvestItemId;
        Yield.Amount = Config.HarvestAmount;
    }
    return Yield;
}

int32 UPlantBase::GetVisualStage() const
{
    return IsMature() ? 2 : (Progress >= 0.33f ? 1 : 0);
}

TSoftObjectPtr<UStaticMesh> UPlantBase::GetStageMesh() const
{
    switch (GetVisualStage())
    {
    case 2: return Config.MatureMesh;
    case 1: return Config.GrowingMesh;
    default: return Config.SeedlingMesh;
    }
}
