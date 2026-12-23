#pragma once

#include "CoreMinimal.h"
#include "Components/StaticMeshComponent.h"
#include "GameplayTagContainer.h"
#include "GreenhouseCoverComponent.generated.h"

/** Optional greenhouse shell that shortens both watering intervals. */
UCLASS(ClassGroup=(AshFarm), meta=(BlueprintSpawnableComponent))
class ASHFARM_API UGreenhouseCoverComponent : public UStaticMeshComponent
{
    GENERATED_BODY()

public:
    UGreenhouseCoverComponent();

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Farm|Greenhouse")
    FGameplayTag UpgradeTag;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Farm|Greenhouse", meta=(ClampMin="1.0"))
    float GrowthMultiplier = 1.25f;
};
