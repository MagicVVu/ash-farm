#pragma once

#include "CoreMinimal.h"
#include "FarmInteractable.h"
#include "GameFramework/Actor.h"
#include "TradeStation.generated.h"

/** Radio desk for replacing depleted starter seed varieties. */
UCLASS(Blueprintable)
class ASHFARM_API ATradeStation : public AActor, public IFarmInteractable
{
    GENERATED_BODY()

public:
    ATradeStation();
    static ATradeStation* Find(UWorld* World);
    static void InstallAtWarehouse(UWorld* World);

    /** Both depot interfaces can request a seed even when the physical radio is absent. */
    static bool RequestStarterSeed(UWorld* World, FName ResourceId);

    UFUNCTION(BlueprintCallable, Category="Seeds")
    bool RequestSeed(FName ResourceId);

    virtual void OnFarmInteracted_Implementation(APlayerController* Controller) override;
};
