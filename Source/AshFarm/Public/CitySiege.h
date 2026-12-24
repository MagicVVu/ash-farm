#pragma once

#include "CoreMinimal.h"
#include "FarmInteractable.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "CitySiege.generated.h"

class ACitySiegeDirector;
class ACityTitan;
class AFarmPlayerController;
class UBoxComponent;
class UInstancedStaticMeshComponent;
class UStaticMeshComponent;
class UTextRenderComponent;
class UAshFarmInventorySubsystem;
struct FStreamableHandle;

UCLASS()
class ASHFARM_API UCitySiegeRegistry : public UWorldSubsystem
{
    GENERATED_BODY()
public:
    TWeakObjectPtr<ACitySiegeDirector> Director;
};

// A permanent surveyed address. The foundation, console and salvage ledger survive all three failures.
UCLASS(Transient, NotBlueprintable)
class ASHFARM_API ACityRelay : public AActor, public IFarmInteractable
{
    GENERATED_BODY()
public:
    ACityRelay();
    virtual void OnFarmSelected_Implementation(APlayerController* Controller) override;
    virtual void OnFarmDeselected_Implementation(APlayerController* Controller) override;
    virtual void OnFarmInteracted_Implementation(APlayerController* Controller) override;
    UFUNCTION(BlueprintPure, Category="City Siege") int32 GetFloors() const { return Floors; }
    UFUNCTION(BlueprintPure, Category="City Siege") int32 GetRepairCost() const { return 2*(3-Floors); }
    UFUNCTION(BlueprintPure, Category="City Siege") bool IsMoving() const { return Layer!=INDEX_NONE; }
    UFUNCTION(BlueprintPure, Category="City Siege") FString GetPrompt() const;
    UFUNCTION(BlueprintPure, Category="City Siege") int32 GetPendingMaterials() const { return Pending; }

private:
    friend class ACitySiegeDirector;
    friend class ACityTitan;
    struct FFragment
    {
        int32 Index, Tier;
        TWeakObjectPtr<UInstancedStaticMeshComponent> Batch;
        FTransform Built, Fallen;
        float Lag;
    };
    TArray<FFragment> Pieces;
    UPROPERTY(Transient) TObjectPtr<UBoxComponent> Barrier;
    UPROPERTY(Transient) TObjectPtr<UTextRenderComponent> Panel;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Lamp;
    TWeakObjectPtr<ACityTitan> Attacker;
    FVector Road = FVector::ZeroVector;
    int32 Floors = 3;
    int32 Layer = INDEX_NONE;
    int32 Pending = 0;
    float Motion = 0.f;
    float Cooldown = 0.f;
    bool bRebuilding = false;
    bool bPaying = false;
    void Construct(FVector Street, int32 Number);
    void Step(float Seconds);
    void Collapse();
    void UpdatePanel();
    void RecoverMaterials();
    bool TryRepair(UAshFarmInventorySubsystem* Inventory);
};

UCLASS(Transient, NotBlueprintable)
class ASHFARM_API ACityTitan : public AActor
{
    GENERATED_BODY()
public:
    ACityTitan();
    UFUNCTION(BlueprintPure, Category="City Siege") FName GetVariant() const;
    UFUNCTION(BlueprintPure, Category="City Siege") float GetHealth() const { return Health; }
    UFUNCTION(BlueprintPure, Category="City Siege") float GetMaxHealth() const { return bFlying ? 1050.f : 1400.f; }
    UFUNCTION(BlueprintPure, Category="City Siege") bool IsDead() const { return Health<=0.f; }
    UFUNCTION(BlueprintPure, Category="City Siege") FVector GetAimPoint() const;
    UFUNCTION(BlueprintPure, Category="City Siege") int32 GetStrikes() const { return Strikes; }
    bool ApplyCombatHit(float Damage, APawn* Shooter, const FHitResult* Contact=nullptr);
    virtual float TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;
private:
    friend class ACitySiegeDirector;
    enum class EPhase : uint8 { Arrive, Watch, Charge, Strike, Fall };
    EPhase Phase=EPhase::Arrive;
    TWeakObjectPtr<ACityRelay> Target;
    UPROPERTY(Transient) TMap<FName,TObjectPtr<UStaticMeshComponent>> Rig;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Core;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Bolt;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Rim;
    FVector Start=FVector::ZeroVector;
    FVector Anchor=FVector::ZeroVector;
    FVector Locked=FVector::ZeroVector;
    float Age=0.f;
    float Timer=0.f;
    float Health=0.f;
    float Flash=0.f;
    int32 Strikes=0;
    bool bFlying=false;
    bool bHunting=false;
    bool Configure(ACityRelay* Site, bool bAir, FVector Arrival);
    void Step(float Dt, AFarmPlayerController* PC);
    void Pose(float Charge);
    void Strike(AFarmPlayerController* PC);
    void Warn();
    bool Exposed(APawn* Pawn) const;
    void SetPhase(EPhase Next, float Time);
};

UCLASS(Transient, NotBlueprintable)
class ASHFARM_API ACitySiegeDirector : public AActor
{
    GENERATED_BODY()
public:
    ACitySiegeDirector();
    static ACitySiegeDirector* Install(UWorld* World);
    static ACitySiegeDirector* Find(const UWorld* World);
    virtual void Tick(float DeltaSeconds) override;
    UFUNCTION(BlueprintPure, Category="City Siege") FString GetWarning() const;
    UFUNCTION(BlueprintPure, Category="City Siege") int32 GetRelayCount() const { return Relays.Num(); }
    UFUNCTION(BlueprintPure, Category="City Siege") int32 GetActiveCount() const;
#if !UE_BUILD_SHIPPING
    void Probe(const FString& Mode);
#endif

private:
    UPROPERTY(Transient) TArray<TObjectPtr<ACityRelay>> Relays;
    UPROPERTY(Transient) TArray<TObjectPtr<ACityTitan>> Titans;
    TWeakObjectPtr<ACityTitan> Closest;
    TSharedPtr<FStreamableHandle> Library;
    FRandomStream Random;
    float SurveyDelay=0.f;
    float NextRaid=0.f;
    int32 NextKind=0;
    ACityRelay* Survey(FVector Player);
    ACityTitan* Raid(ACityRelay* Site, bool bAir);
};
