#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PlantTypes.h"
#include "FarmInteractable.h"
#include "NPCWork.h"
#include "PlantBed.generated.h"

class UBoxComponent;
class UFarmHighlightComponent;
class UGreenhouseCoverComponent;
class USceneComponent;
class UStaticMeshComponent;
class UDataTable;
class UPlantBase;
class UDurabilityComponent;

UENUM(BlueprintType)
enum class ESoilQuality : uint8
{
    Poor UMETA(DisplayName = "贫瘠"),
    Normal UMETA(DisplayName = "普通"),
    Fertile UMETA(DisplayName = "肥沃")
};

UCLASS(Blueprintable, ClassGroup = "AshFarm|种植系统")
class ASHFARM_API APlantBed : public AActor, public IFarmInteractable, public INPCWorkable
{
    GENERATED_BODY()

public:
    virtual bool AcceptsWork(FName Kind) const override;
    UFUNCTION(BlueprintPure, Category="Farm|Disaster")
    float GetDurability() const;

    UFUNCTION(BlueprintPure, Category="Farm|Disaster")
    bool IsOperational() const { return GetDurability() > 0.f; }

    APlantBed();
    ~APlantBed();

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "种植床|身份", meta = (ClampMin = "0", DisplayName = "床位编号"))
    int32 BedID = 0;

    FSimpleMulticastDelegate OnDisplayChanged;
    int32 LastReading = INDEX_NONE;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "种植床|土壤", meta = (ClampMin = "0.0", DisplayName = "土壤肥力"))
    float SoilFertility = 50.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "种植床|土壤", meta = (ClampMin = "1.0", DisplayName = "最大肥力"))
    float MaxFertility = 100.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "种植床|土壤", meta = (ClampMin = "0.0", DisplayName = "水分含量"))
    float Moisture = 50.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "种植床|土壤", meta = (ClampMin = "1.0", DisplayName = "最大水分"))
    float MaxMoisture = 100.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "种植床|土壤", meta = (DisplayName = "土壤温度"))
    float Temperature = 20.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "种植床|环境", meta = (ClampMin = "0.0", DisplayName = "辐射值"))
    float RadiationLevel = 0.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "种植床|环境", meta = (ClampMin = "0.0", DisplayName = "毒素值"))
    float Toxicity = 0.0f;

    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "种植床|土壤", meta = (DisplayName = "土壤品质"))
    ESoilQuality SoilQuality = ESoilQuality::Normal;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "种植床|规则", meta = (ClampMin = "0.0", DisplayName = "肥力每秒流失"))
    float FertilityLossPerSecond = 0.05f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "种植床|规则", meta = (ClampMin = "0.0", DisplayName = "生长演示每秒进度"))
    float BaseGrowthPerSecond = 1.0f;

    UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "种植床|规则", meta = (DisplayName = "启用生长演示"))
    bool bSimulateGrowth = false;

    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "种植床|规则", meta = (DisplayName = "生长演示进度"))
    float GrowthProgress = 0.0f;

    UFUNCTION(BlueprintPure, Category = "种植床|土壤", meta = (DisplayName = "获取土壤肥力"))
    float GetSoilFertility() const;

    UFUNCTION(BlueprintCallable, Category = "种植床|土壤", meta = (DisplayName = "设置土壤肥力"))
    void SetSoilFertility(float Fertility);

    UFUNCTION(BlueprintPure, Category = "种植床|土壤", meta = (DisplayName = "获取土壤湿度"))
    float GetMoisture() const;

    UFUNCTION(BlueprintPure, Category = "种植床|土壤", meta = (DisplayName = "获取剩余湿度容量"))
    float GetRemainingMoistureCapacity() const;

    // Only for rinsing empty soil. This cannot advance a crop or prepay its first watering.
    UFUNCTION(BlueprintCallable, Category = "种植床|土壤", meta = (DisplayName = "冲洗空床"))
    float ApplyWater(float Amount);

    UFUNCTION(BlueprintPure, Category = "种植床|土壤", meta = (DisplayName = "获取土壤生长倍率"))
    float GetGrowthSpeedMultiplier() const;

    UFUNCTION(BlueprintPure, Category = "种植床|土壤", meta = (DisplayName = "获取土壤品质文字"))
    FText GetSoilQualityText() const;

    UFUNCTION(CallInEditor, BlueprintCallable, Category = "种植床|土壤", meta = (DisplayName = "刷新土壤品质"))
    void RefreshSoilState();

    UFUNCTION(BlueprintPure, Category = "种植床|统计", meta = (DisplayName = "获取运行中的种植床数量"))
    static int32 GetTotalCount();

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "种植床|作物", meta = (DisplayName = "作物配置表", RequiredAssetDataTags = "RowStructure=/Script/AshFarm.PlantConfig"))
    TObjectPtr<UDataTable> PlantConfigTable;

    UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "种植床|作物", meta = (DisplayName = "测试种子行名"))
    FName SeedRow = TEXT("Carrot");

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "种植床|作物", meta = (DisplayName = "运行时自动种植测试种子"))
    bool bPlantOnBeginPlay = false;

    UPROPERTY(Transient, Instanced, VisibleInstanceOnly, BlueprintReadOnly, Category = "种植床|作物", meta = (DisplayName = "当前作物"))
    TObjectPtr<UPlantBase> CurrentPlant;

    virtual void OnFarmSelected_Implementation(APlayerController* Controller) override;
    virtual void OnFarmDeselected_Implementation(APlayerController* Controller) override;
    virtual void OnFarmInteracted_Implementation(APlayerController* Controller) override;

    UFUNCTION(BlueprintCallable, Category = "种植床|作物", meta = (DisplayName = "按配置行种植"))
    bool PlantSeed(FName RowName);
    void PlantEstateCrop(FName RowName);

    UFUNCTION(BlueprintPure, Category = "种植床|作物")
    int32 GetWaterings() const { return Waterings; }

    UFUNCTION(BlueprintPure, Category = "种植床|作物")
    bool NeedsWater() const;

    UFUNCTION(BlueprintCallable, Category = "种植床|作物")
    bool WaterFromPack();

    UFUNCTION(BlueprintCallable, Category = "种植床|作物")
    bool HarvestToHand();

    UFUNCTION(BlueprintCallable, Category = "种植床|作物", meta = (DisplayName = "收获并交付整批产物"))
    bool Harvest(UObject* Receiver);

    UFUNCTION(BlueprintCallable, Category = "种植床|仓库", meta = (DisplayName = "收获至农场仓库"))
    bool HarvestToWarehouse();

    UFUNCTION(CallInEditor, Category = "种植床|仓库", meta = (DisplayName = "收获至农场仓库"))
    void DebugHarvestToWarehouse();

    void AdvancePlantGrowth(float DeltaSeconds);
#if WITH_DEV_AUTOMATION_TESTS
    void DebugMatureCrop();
#endif

    UPROPERTY(EditInstanceOnly, Category = "种植床|M03测试", meta = (DisplayName = "收获测试接收器", MustImplement = "/Script/AshFarm.PlantHarvestReceiver"))
    TObjectPtr<AActor> DebugHarvestReceiver;

    UPROPERTY(EditInstanceOnly, Category = "种植床|M03测试", meta = (ClampMin = "0.01", DisplayName = "测试推进秒数"))
    float DebugGrowthSeconds = 10.0f;

    UFUNCTION(CallInEditor, BlueprintCallable, Category = "种植床|M03测试", meta = (DisplayName = "测试种植", DevelopmentOnly))
    void DebugPlantSeed();
    UFUNCTION(CallInEditor, BlueprintCallable, Category = "种植床|M03测试", meta = (DisplayName = "测试推进生长", DevelopmentOnly))
    void DebugAdvanceGrowth();
    UFUNCTION(CallInEditor, BlueprintCallable, Category = "种植床|M03测试", meta = (DisplayName = "测试接收器回执（不入库）", DevelopmentOnly))
    void DebugHarvest();

protected:
    UPROPERTY(VisibleDefaultsOnly, BlueprintReadOnly, Category = "种植床|组件")
    TObjectPtr<USceneComponent> Root;

    UPROPERTY(VisibleDefaultsOnly, BlueprintReadOnly, Category = "种植床|组件")
    TObjectPtr<UStaticMeshComponent> Mesh;

    UPROPERTY(VisibleDefaultsOnly, BlueprintReadOnly, Category = "种植床|组件")
    TObjectPtr<UBoxComponent> CollisionBox;

    UPROPERTY(VisibleDefaultsOnly, BlueprintReadOnly, Category = "种植床|组件")
    TObjectPtr<USceneComponent> PlantingPoint;

    UPROPERTY(VisibleDefaultsOnly, BlueprintReadOnly, Category = "种植床|组件")
    TObjectPtr<UStaticMeshComponent> CropMesh;

    UPROPERTY(VisibleDefaultsOnly, BlueprintReadOnly, Category = "种植床|组件")
    TObjectPtr<UFarmHighlightComponent> HighlightComponent;

    UPROPERTY(VisibleDefaultsOnly, BlueprintReadOnly, Category="Farm|Disaster")
    TObjectPtr<UDurabilityComponent> Condition;

    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaTime) override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
    static int32 TotalCount;
    bool bCountedInPlay = false;
    bool bCropOperationInProgress = false;
    int32 Waterings = 0;
    int32 DisplayedCropStage = INDEX_NONE;
    void UpdateCropVisual();
    bool StartCrop(FName RowName, bool bFromStock, bool bStarter = false);
    bool CanRunCropOperation() const;
};
