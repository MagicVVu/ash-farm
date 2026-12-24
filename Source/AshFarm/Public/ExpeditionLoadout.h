#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CombatTypes.h"
#include "WeaponFoley.h"
#include "PlayerFoley.h"
#include "ExpeditionLoadout.generated.h"

class UAshFarmInventorySubsystem;
class UStaticMeshComponent;
class UMaterialInterface;

UCLASS(ClassGroup=(Combat), meta=(BlueprintSpawnableComponent))
class ASHFARM_API UExpeditionLoadoutComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UExpeditionLoadoutComponent();
    virtual void BeginPlay() override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;

    /** Speed and gravity use UE units (cm/s and cm/s^2). */
    static float FallDamage(float DownSpeed, float GravityZ);
    bool IsStaggered() const { return LandingTime > 0.f; }
    float LandingKick() const;
    bool Fire(FHitResult* OutHit=nullptr, bool bRepeat=false);
    UFUNCTION(BlueprintCallable, Category="Combat") bool TakeHit(float Damage, AActor* InstigatorActor=nullptr);
    // Infected resolve range, elevation and line of sight at impact.
    bool TakeInfectedHit(float Damage, AActor* Source);
    UFUNCTION(BlueprintCallable, Category="Combat") bool Equip(EFieldWeapon Slot);
    UFUNCTION(BlueprintCallable, Category="Combat") bool Cycle(int32 Step);
    UFUNCTION(BlueprintCallable, Category="Combat") bool Reload();
    UFUNCTION(BlueprintCallable, Category="Combat") bool UseMedkit();
    // Both gauges measure reserves. A full stomach and full hydration read 100.
    static constexpr float LowNeed = 25.f;
    static constexpr float CriticalNeed = 10.f;
    UFUNCTION(BlueprintPure, Category="Survival") float GetHunger() const { return float(Hunger); }
    UFUNCTION(BlueprintPure, Category="Survival") float GetThirst() const { return float(Thirst); }
    UFUNCTION(BlueprintPure, Category="Survival") float GetStamina() const { return Stamina; }
    UFUNCTION(BlueprintPure, Category="Survival") float GetMaxStamina() const;
    UFUNCTION(BlueprintPure, Category="Survival") bool IsExhausted() const { return bExhausted; }
    UFUNCTION(BlueprintPure, Category="Survival") bool CanConsumeProvision(FName ResourceId) const;
    UFUNCTION(BlueprintCallable, Category="Survival") bool ConsumeProvision(FName ResourceId);
    // Keep the item ID even after the last portion leaves the hand or pack.
    int32 GetConsumedSerial() const { return ConsumedSerial; }
    FName GetLastConsumed() const { return LastConsumed; }
    UFUNCTION(BlueprintPure, Category="Pack") FName GetHeldItem() const { return HeldItem; }
    UFUNCTION(BlueprintPure, Category="Pack") int32 GetHeldCount() const { return HeldCount; }
    UFUNCTION(BlueprintCallable, Category="Pack") bool TakeInHand(FName ResourceId, int32 Quantity);
    UFUNCTION(BlueprintCallable, Category="Pack") bool PressSlot(int32 Slot);
    UFUNCTION(BlueprintCallable, Category="Pack") bool AssignSlot(int32 Slot, EFieldWeapon Weapon);
    UFUNCTION(BlueprintPure, Category="Pack") EFieldWeapon GetSlotWeapon(int32 Slot) const { return Slots[Slot==1?1:0]; }
    UFUNCTION(BlueprintPure, Category="Pack") bool IsHolstered() const { return bHolstered; }
    bool SpendBottle();
    void ExertForClimb(bool bVault);
    bool PackProvision(UAshFarmInventorySubsystem* Stock,FName ResourceId);
    bool ReceiveCare();
    int32 Loot(FName ResourceId, int32 Quantity);
    int32 Deposit(UAshFarmInventorySubsystem* Inventory, FName ResourceId);
    int32 DepositAll(UAshFarmInventorySubsystem* Inventory);
    void AttachWeapon();
    void SetWeaponHidden(bool bHide);

    UFUNCTION(BlueprintPure, Category="Combat") bool Owns(EFieldWeapon Slot) const;
    UFUNCTION(BlueprintPure, Category="Combat") bool HasRifle() const { return Owns(EFieldWeapon::Rifle); }
    UFUNCTION(BlueprintPure, Category="Combat") EFieldWeapon GetWeapon() const { return Equipped; }
    UFUNCTION(BlueprintPure, Category="Combat") FString GetWeaponName() const;
    UFUNCTION(BlueprintPure, Category="Combat") int32 GetCarryQuantity(FName ResourceId) const;
    // Legacy callers need the total count of rifle cartridges, even with another slot active.
    UFUNCTION(BlueprintPure, Category="Combat") int32 GetAmmo() const { return RifleRounds + RifleStock; }
    UFUNCTION(BlueprintPure, Category="Combat") int32 GetCapacity() const;
    UFUNCTION(BlueprintPure, Category="Combat") int32 GetMagazine() const;
    UFUNCTION(BlueprintPure, Category="Combat") int32 GetReserve() const;
    UFUNCTION(BlueprintPure, Category="Combat") int32 GetShotSerial() const { return ShotSerial; }
    UFUNCTION(BlueprintPure, Category="Combat") bool HasRocketInFlight() const { return FlightTime > 0.f; }
    UFUNCTION(BlueprintPure, Category="Combat") bool IsReloading() const { return ReloadTime > 0.f; }
    UFUNCTION(BlueprintPure, Category="Combat") float GetReloadProgress() const;
    // Includes the automatic vent while the laser is thermally locked.
    UFUNCTION(BlueprintPure, Category="Combat") float GetServiceProgress() const;
    UFUNCTION(BlueprintPure, Category="Combat") bool IsOverheated() const { return bOverheated; }
    UFUNCTION(BlueprintPure, Category="Combat") float GetHeat() const { return Heat; }
    UFUNCTION(BlueprintPure, Category="Combat") float GetHealth() const { return Health; }
    UFUNCTION(BlueprintPure, Category="Combat") int32 GetMedkits() const { return Medkits; }
    UFUNCTION(BlueprintPure, Category="Combat") bool IsDowned() const { return Health <= 0.f; }
    UFUNCTION(BlueprintPure, Category="Combat") float GetDownedRemaining() const { return DownTime; }
    static constexpr float DownDuration = 4.f;
    float GetRecoveryFade() const { return RecoveryFade; }
    UFUNCTION(BlueprintPure, Category="Combat") float GetHitFlash() const { return HitFlash; }
    UFUNCTION(BlueprintPure, Category="Combat") float GetDamageFlash() const { return DamageFlash; }

private:
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> WeaponMesh;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> HeldMesh;
    UPROPERTY(Transient) TMap<FName,int32> Carry;
    // All weapons are available from the start. A and B are the two active shortcuts.
    EFieldWeapon Slots[2] = {EFieldWeapon::Rifle, EFieldWeapon::Launcher};
    bool bHolstered = true;
    FName HeldItem;
    int32 HeldCount = 0;
    FName LastConsumed;
    int32 ConsumedSerial = 0;
    void StowWeapon();
    bool RestoreNeed(FName ResourceId);
    EFieldWeapon Equipped = EFieldWeapon::Rifle;
    bool bWeaponHidden = false;
    int32 RifleRounds = 0;
    int32 RifleStock = 60;
    int32 Rockets = 0;
    int32 RocketStock = 4;
    int32 PistolRounds = 0;
    int32 PistolStock = 21;
    int32 ShotSerial = 0;
    int32 Medkits = 5;
    float Health = 100.f;
    // Fractions of a farm hour can be tiny at high frame rates.
    UPROPERTY(Transient, BlueprintReadOnly, Category="Survival", meta=(AllowPrivateAccess="true"))
    double Hunger = 100.;
    UPROPERTY(Transient, BlueprintReadOnly, Category="Survival", meta=(AllowPrivateAccess="true"))
    double Thirst = 100.;
    UPROPERTY(Transient, BlueprintReadOnly, Category="Survival", meta=(AllowPrivateAccess="true"))
    float Stamina = 100.f;
    bool bExhausted = false;
    float RestDelay = 0.f;
    float HungerDamageTime = 0.f;
    float ThirstDamageTime = 0.f;
    void UpdateSurvival(float SimSeconds, float RealSeconds);
    void SpendStamina(float Cost);
    float Invulnerability = 0.f;
    UFUNCTION() void HandleLanding(const FHitResult& Hit);
    bool ApplyCombatDamage(float Damage);
    void ApplyInjury(float Damage, bool bPhysical = true);
    float LandingTime = 0.f;
    float LandingDuration = 0.f;
    float DownTime = 0.f;
    FTransform RecoveryPoint;
    float FireDelay = 0.f;
    FWeaponFoley WeaponAudio;
    FPlayerFoley PlayerAudio;
    TWeakObjectPtr<class UAudioComponent> ReloadAudio;
    void StopReloadAudio();
    float ReloadTime = 0.f;
    static constexpr float LaserLockDelay = .55f;
    static constexpr float LaserCoolingRate = .40f;
    static constexpr float LaserRestartHeat = .2f;
    float Heat = 0.f;
    float CoolingDelay = 0.f;
    float HitFlash = 0.f;
    float DamageFlash = 0.f;
    float RecoveryFade = 0.f;
    bool bOverheated = false;

    bool CanAct() const;
    void CancelAttacks();
    void Recover();
    float ReloadDuration() const;
    void FinishReload();
    bool ApplyImpact(AActor* Target, float Damage, const FHitResult* Contact=nullptr);

    // Reuse a single rocket, tracer and burst. A rocket's maximum flight time
    // is shorter than the launcher reload, even while the weapon is stowed.
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Tracer;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Rocket;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Burst;
    TSharedPtr<class FFarmBlastSparks> BlastSparks;
    UPROPERTY(Transient) TObjectPtr<UMaterialInterface> Amber;
    UPROPERTY(Transient) TObjectPtr<UMaterialInterface> Cyan;
    float RayTime = 0.f;
    float BurstTime = 0.f;
    float FlightTime = 0.f;
    FVector RocketLocation = FVector::ZeroVector;
    FVector RocketVelocity = FVector::ZeroVector;
    void InitEffects();
    void AdvanceEffects(float Seconds);
    void Detonate(const FVector& Origin, AActor* DirectHit);
};
