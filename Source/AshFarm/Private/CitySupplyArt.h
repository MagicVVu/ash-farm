#pragma once

#include "CoreMinimal.h"

class AActor;
class UStaticMeshComponent;
enum class ECitySupply : uint8;

namespace CitySupplyArt
{
// The supporting surface is at local Z=0. Return full dimensions in cm.
FVector Build(AActor* Item, ECitySupply Kind);
void InHand(UStaticMeshComponent* Part,FName Id,bool bOpenBottle=false);
void AddCase(AActor* Stand);
}
