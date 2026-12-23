#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PlantHarvestReceiver.h"
#include "FarmInteractable.h"
#include "AshFarmWarehouse.generated.h"

class UAshFarmInventorySubsystem;
class UFarmHighlightComponent;
class UBoxComponent;
class UStaticMeshComponent;
class UStaticMesh;
class UWidgetComponent;
class STextBlock;

USTRUCT(BlueprintType)
struct FAshFarmStationPart
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere)
    FName PartId;

    UPROPERTY(EditAnywhere)
    TObjectPtr<UStaticMesh> Mesh = nullptr;

    UPROPERTY(EditAnywhere)
    FVector Location = FVector::ZeroVector;
};

USTRUCT(BlueprintType)
struct FAshFarmStationBlocker
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere)
    FName PartId;

    UPROPERTY(EditAnywhere)
    FVector Center = FVector::ZeroVector;

    UPROPERTY(EditAnywhere)
    FVector Extent = FVector::ZeroVector;
};

/** A placeable access point to this farm's shared inventory. */
UCLASS(Blueprintable, ClassGroup = "AshFarm")
class ASHFARM_API AAshFarmWarehouse : public AActor, public IPlantHarvestReceiver, public IFarmInteractable
{
    GENERATED_BODY()

public:
    AAshFarmWarehouse();

    virtual void OnFarmSelected_Implementation(APlayerController* Controller) override;
    virtual void OnFarmDeselected_Implementation(APlayerController* Controller) override;
    virtual void OnFarmInteracted_Implementation(APlayerController* Controller) override;

    UFUNCTION(BlueprintPure, Category = "仓库", meta = (DisplayName = "获取农场库存"))
    UAshFarmInventorySubsystem* GetInventory() const;

    /** Blueprint markers remain in local centimetres even if cooking omits their scene components. */
    const FVector* GetStationMarker(FName Id) const { return StationMarkers.Find(Id); }

    /** The text actually shown on the physical terminal, including zero-quantity rows. */
    UFUNCTION(BlueprintPure, Category = "仓库")
    FText GetTerminalReadout() const;

    UFUNCTION(BlueprintCallable, CallInEditor, Category = "仓库|设施")
    void RebuildStationLayout();

    virtual bool TryReceiveHarvest_Implementation(const FPlantYield& Yield) override;

    UFUNCTION(CallInEditor, Category = "仓库|调试", meta = (DisplayName = "输出库存清单"))
    void PrintInventory();

    UPROPERTY(EditInstanceOnly, Category = "仓库|调试", meta = (ClampMin = "0", DisplayName = "测试总容量"))
    int32 DebugCapacity = 100;

    UFUNCTION(CallInEditor, Category = "仓库|调试", meta = (DisplayName = "应用测试总容量"))
    void ApplyDebugCapacity();

protected:
    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    /** Set on the station Blueprint. All positions are in actor-local centimetres. */
    UPROPERTY(EditDefaultsOnly, Category = "仓库|设施")
    TArray<FAshFarmStationPart> StationParts;

    UPROPERTY(EditDefaultsOnly, Category = "仓库|设施")
    TArray<FAshFarmStationBlocker> StationBlockers;

    UPROPERTY(EditDefaultsOnly, Category = "仓库|设施")
    TMap<FName, FVector> StationMarkers;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "仓库|组件", meta = (DisplayName = "仓库模型"))
    TObjectPtr<UStaticMeshComponent> WarehouseMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "仓库|组件", meta = (DisplayName = "入口查询区"))
    TObjectPtr<UBoxComponent> AccessZone;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "仓库|组件")
    TObjectPtr<UFarmHighlightComponent> HighlightComponent;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "仓库|组件")
    TObjectPtr<UWidgetComponent> TerminalScreen;

private:
    TWeakObjectPtr<UAshFarmInventorySubsystem> BoundInventory;
    TSharedPtr<STextBlock> ReadoutBlock;

    UFUNCTION()
    void OnStationStockChanged(FName ResourceId, int32 NewQuantity, int32 Delta);

    UFUNCTION()
    void OnStationCapacityChanged(int32 NewCapacity);

    void RefreshStationDisplay();
};
