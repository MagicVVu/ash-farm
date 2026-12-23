#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Subsystems/WorldSubsystem.h"
#include "FarmEventSubsystem.generated.h"

class UAshFarmInventorySubsystem;

namespace FarmEvents
{
    ASHFARM_API FGameplayTag CropMatured();
    ASHFARM_API FGameplayTag PumpWaterChanged();
    ASHFARM_API FGameplayTag PumpWaterLow();
    ASHFARM_API FGameplayTag PumpDurabilityChanged();
    ASHFARM_API FGameplayTag PumpDurabilityLow();
    ASHFARM_API FGameplayTag PumpBroken();
    ASHFARM_API FGameplayTag StockChanged();
    ASHFARM_API FGameplayTag StockLow();
    ASHFARM_API FGameplayTag CapacityChanged();
    ASHFARM_API FGameplayTag DisasterStarted();
    ASHFARM_API FGameplayTag DisasterEnded();
    ASHFARM_API FGameplayTag FacilityDurabilityChanged();
}

USTRUCT(BlueprintType)
struct ASHFARM_API FFarmEvent
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="Farm|Events")
    FGameplayTag Tag;

    UPROPERTY(BlueprintReadOnly, Category="Farm|Events")
    TObjectPtr<UObject> Source = nullptr;

    UPROPERTY(BlueprintReadOnly, Category="Farm|Events")
    int32 BedId = INDEX_NONE;

    /** Crop row, stored resource ID, or the disaster type. */
    UPROPERTY(BlueprintReadOnly, Category="Farm|Events")
    FName ItemId;

    UPROPERTY(BlueprintReadOnly, Category="Farm|Events")
    double PreviousValue = 0.0;

    UPROPERTY(BlueprintReadOnly, Category="Farm|Events")
    double Value = 0.0;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FFarmEventNotification, const FFarmEvent&, Event);

UCLASS(BlueprintType)
class ASHFARM_API UFarmEventChannel : public UObject
{
    GENERATED_BODY()
public:
    UPROPERTY(BlueprintAssignable, Category="Farm|Events")
    FFarmEventNotification OnEvent;
};

UCLASS(BlueprintType, Config=Game)
class ASHFARM_API UFarmEventSubsystem : public UWorldSubsystem
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintCallable, Category="Farm|Events")
    UFarmEventChannel* GetChannel(FGameplayTag Tag);

    /** Deliver committed transitions in order, including changes made by listeners. */
    void Publish(const FFarmEvent& Event, FGameplayTag FollowupTag = FGameplayTag());
    UFUNCTION(BlueprintPure, Category="Farm|Events")
    bool GetStockLowThreshold(FName ResourceId, int32& OutThreshold) const;
    virtual void OnWorldBeginPlay(UWorld& InWorld) override;
    virtual void OnWorldEndPlay(UWorld& InWorld) override;
    virtual void Deinitialize() override;

protected:
    virtual bool DoesSupportWorldType(EWorldType::Type WorldType) const override;

private:
    UPROPERTY(Transient)
    TMap<FGameplayTag, TObjectPtr<UFarmEventChannel>> Channels;
    UPROPERTY(Transient)
    TArray<FFarmEvent> PendingEvents;
    bool bDispatching = false;
    bool bShuttingDown = false;

    /** Only configured resource IDs produce low-stock transitions. */
    UPROPERTY(Config)
    TMap<FName, int32> LowStockThresholds;
    TWeakObjectPtr<UAshFarmInventorySubsystem> BoundInventory;
    int32 LastCapacity = 0;

    UFUNCTION()
    void HandleStockChanged(FName ResourceId, int32 NewQuantity, int32 Delta);
    UFUNCTION()
    void HandleCapacityChanged(int32 NewCapacity);
    void UnbindInventory();
};
