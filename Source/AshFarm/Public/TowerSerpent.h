#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TowerSerpent.generated.h"

class AFarmPlayerController;
class UStaticMeshComponent;

/** Spire Viper in Main. The stationary coils, neck and skull share one health pool. */
UCLASS(Transient, NotBlueprintable)
class ASHFARM_API ATowerSerpent : public AActor
{
    GENERATED_BODY()
public:
    ATowerSerpent();
    static ATowerSerpent* Install(UWorld* World);
    virtual void Tick(float DeltaSeconds) override;
    virtual float TakeDamage(float Amount,const FDamageEvent& Event,AController* InstigatorController,AActor* Causer) override;
    bool ApplyCombatHit(float Damage, APawn* Shooter, const FHitResult* Contact=nullptr);
    FString GetWarning() const;

    UFUNCTION(BlueprintPure,Category="Tower Serpent") FVector GetAimPoint() const;
    UFUNCTION(BlueprintPure,Category="Tower Serpent") FVector GetTargetPoint() const { return Locked; }
    UFUNCTION(BlueprintPure,Category="Tower Serpent") float GetHealth() const { return Health; }
    UFUNCTION(BlueprintPure,Category="Tower Serpent") float GetMaxHealth() const { return 1400.f; }
    UFUNCTION(BlueprintPure,Category="Tower Serpent") FName GetAction() const;
    UFUNCTION(BlueprintPure,Category="Tower Serpent") bool IsRepelled() const { return Health<=0.f; }
    UFUNCTION(BlueprintPure,Category="Tower Serpent") bool IsPoisoned() const { return PoisonTicks>0; }

private:
    enum class EPhase : uint8 { Dormant, Watch, Windup, Spit, Recover, Repelled };
    EPhase Phase=EPhase::Dormant;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Head;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Jaw;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Hood;
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Neck;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Spit;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Warning;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Impact;

    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Mist;
    FVector Locked=FVector::ZeroVector;
    FVector Launch=FVector::ZeroVector;
    FVector Splash=FVector::ZeroVector;
    float Health=0.f;
    float Age=0.f;
    float Time=0.f;
    float Flight=0.f;
    float Recoil=0.f;
    float PoisonDelay=0.f;
    int32 PoisonTicks=0;
    bool bExposed=false;

    void BindTargets();
    void Pose(float Dt,FVector Target);
    bool CanStrike(const AFarmPlayerController& Player,FVector Target) const;
    void WindUp(const AFarmPlayerController& Player,FVector Target);
    void Fly();
    void Venom(float Dt,AFarmPlayerController& Player);
    void Sleep();
};
