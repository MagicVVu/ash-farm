#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Subsystems/WorldSubsystem.h"
#include "FarmDisaster.generated.h"

class UFarmDisasterSubsystem;
class UAshFarmInventorySubsystem;

/** Facility health for beds and buildings. Pumps keep their M02 water and M07 durability state. */
UCLASS(ClassGroup=(AshFarm), meta=(BlueprintSpawnableComponent))
class ASHFARM_API UDurabilityComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintPure, Category="Farm|Disaster")
    float GetDurability() const;

    float GetGrowthMultiplier() const { return GetDurability() > 0.f ? GrowthMultiplier : 0.f; }

private:
    friend class UFarmDisasterSubsystem;
    float Health = 100.f;
    float GrowthMultiplier = 1.f;
    bool SetHealth(float Value, FName Reason, UAshFarmInventorySubsystem* RepairStock = nullptr);
};

/** The strongest active profile wins. A value of zero prevents both damage and exposure. */
UCLASS(ClassGroup=(AshFarm), meta=(BlueprintSpawnableComponent))
class ASHFARM_API UFarmProtectionComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UFarmProtectionComponent();
    float Multiplier(FName Type, bool bInShelter) const;

private:
    UPROPERTY(EditAnywhere, Category="Farm|Disaster")
    TMap<FName, float> GreenhouseFactors;

    UPROPERTY(EditAnywhere, Category="Farm|Disaster")
    TMap<FName, float> ShelterFactors;
};

UCLASS(Config=Game, BlueprintType)
class ASHFARM_API UFarmDisasterSubsystem : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    void StartSeason();
    void AdvanceMinute(int32 Day, int32 Minute);
    virtual void OnWorldEndPlay(UWorld& InWorld) override;

    UFUNCTION(BlueprintCallable, Category="Farm|Disaster")
    bool Trigger(FName Type, int32 DurationMinutes);

    UFUNCTION(BlueprintCallable, Category="Farm|Disaster")
    void EndDisaster();

    UFUNCTION(BlueprintPure, Category="Farm|Disaster")
    FName GetActiveType() const { return Active; }

    UFUNCTION(BlueprintPure, Category="Farm|Disaster")
    int32 GetMinutesLeft() const;

    UFUNCTION(BlueprintPure, Category="Farm|Disaster")
    FName GetScheduledType(int32 Day) const;

    UFUNCTION(BlueprintPure, Category="Farm|Disaster")
    int32 GetStartMinute() const { return FMath::Clamp(StartMinute, 0, 1439); }

    /** Returns -1 when the target is not a facility in this world. */
    UFUNCTION(BlueprintPure, Category="Farm|Disaster")
    float GetDurability(AActor* Target) const;
    bool ApplyRaidDamage(AActor* Target, float Amount);

    UFUNCTION(BlueprintPure, Category="Farm|Disaster")
    float GetDamageMultiplier(AActor* Target, FName Type) const;

    UFUNCTION(BlueprintCallable, Category="Farm|Disaster")
    bool Repair(AActor* Target);

    UFUNCTION(BlueprintPure, Category="Farm|Disaster")
    FString GetLastMessage() const { return LastMessage; }

    FSimpleMulticastDelegate Changed;

private:
    UPROPERTY(Config)
    int32 FirstDay = 2;

    UPROPERTY(Config)
    int32 StartMinute = 720;

    UPROPERTY(Config)
    int32 Duration = 120;

    UPROPERTY(Config)
    float AcidRainDamage = 24.f;

    UPROPERTY(Config)
    float SandstormDamage = 18.f;

    UPROPERTY(Config)
    float RadiationDamage = 12.f;

    UPROPERTY(Config)
    float ShelterRadius = 850.f;

    FName Active;
    FString LastMessage;
    int64 Now = 360;
    int64 EndsAt = 0;
    bool bApplying = false;
    TArray<TWeakObjectPtr<UDurabilityComponent>> Exposed;

    UDurabilityComponent* Facility(AActor* Target) const;
    void ClearEffects();
    void MoveClock(int64 Time);
    bool SeasonOver() const;
};
