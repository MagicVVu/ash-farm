#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "GameplayTagContainer.h"
#include "Templates/SubclassOf.h"
#include "FarmBuildingTypes.generated.h"

class AFarmBuilding;
class UStaticMesh;

USTRUCT(BlueprintType)
struct ASHFARM_API FFarmBuildingRecipe : public FTableRowBase
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Farm|Building")
    FGameplayTag TypeTag;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Farm|Building")
    TSubclassOf<AFarmBuilding> BuildingClass;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Farm|Building")
    TSoftObjectPtr<UStaticMesh> Mesh;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Farm|Building", meta=(ClampMin="1"))
    int32 MaterialCost = 4;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Farm|Building")
    FVector CollisionExtent = FVector(170.0f, 170.0f, 80.0f);
};
