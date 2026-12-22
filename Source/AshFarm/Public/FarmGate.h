#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FarmInteractable.h"
#include "FarmGate.generated.h"

class UAudioComponent;
class UBoxComponent;
class UInstancedStaticMeshComponent;
class UMaterialInterface;

/** The two sliding leaves share one motor and one repair bill per entrance. */
UCLASS(Transient, NotBlueprintable)
class ASHFARM_API AFarmGate : public AActor, public IFarmInteractable
{
    GENERATED_BODY()
public:
    AFarmGate();
    static AFarmGate* Install(UWorld* W, bool bNorth);
    virtual void Tick(float DeltaSeconds) override;
    virtual void OnFarmInteracted_Implementation(APlayerController* Controller) override;
    FString GetPrompt() const;

    UFUNCTION(BlueprintPure, Category="Watch") bool IsNorthGate() const { return bNorthGate; }
    UFUNCTION(BlueprintPure, Category="Watch") float GetIntegrity() const { return Integrity; }
    UFUNCTION(BlueprintPure, Category="Watch") float GetOpenFraction() const { return Aperture; }
    UFUNCTION(BlueprintPure, Category="Watch") bool IsObstructed() const { return bBlocked; }
    UFUNCTION(BlueprintPure, Category="Watch") bool CanPass() const;
    UFUNCTION(BlueprintPure, Category="Watch") FVector GetPanelLocation(bool bInside) const;
    UFUNCTION(BlueprintCallable, Category="Watch") void Strike(float Damage);
    UFUNCTION(BlueprintCallable, Category="Watch") bool Restore();

private:
    void Assemble();
    void Pose();
    void Drive(bool bOpen);
    bool LaneOccupied() const;
    void ShowImpact(float Age);
    void UpdateSignal();
    void PlayHydraulics(bool bImpact);

    UPROPERTY() TArray<TObjectPtr<UBoxComponent>> Leaves;
    UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> Scars;
    UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Indicators;
    UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Sparks;
    UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Scraps;
    UPROPERTY() TObjectPtr<UMaterialInterface> ReadyLight;
    UPROPERTY() TObjectPtr<UMaterialInterface> WarningLight;
    UPROPERTY() TObjectPtr<UMaterialInterface> OffLight;
    UPROPERTY() TObjectPtr<UAudioComponent> Motor;
    bool bNorthGate=false, bNight=false, bOpening=true, bBlocked=false, bRepairing=false;
    float Integrity=100.f, Aperture=1.f, Hold=0.f;
    float FlashTime=0.f, ImpactTime=-1.f, MotorTime=0.f;
};
