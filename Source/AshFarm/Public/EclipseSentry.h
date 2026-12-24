#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "EclipseSentry.generated.h"

class USphereComponent;
class UStaticMesh;
class UStaticMeshComponent;

/** Local animation only. The territory owner supplies the flight transform and pose time. */
UCLASS(Transient, NotBlueprintable)
class ASHFARM_API AEclipseSentry : public AActor
{
    GENERATED_BODY()

public:
    AEclipseSentry();

    /** Append the nine articulated meshes to the owner's retained asset list. */
    static void Preload(TArray<UStaticMesh*>& Out);

    /** 0 lantern moth, 1 prism medusa, 2 ember bat. Local +X is the direction of travel. */
    void Configure(int32 Kind);
    int32 GetSpeciesIndex() const { return Species; }
    void Pose(float Clock, float Alert);

private:
    UPROPERTY(Transient)
    TObjectPtr<USphereComponent> Core;
    UPROPERTY(Transient)
    TObjectPtr<UStaticMeshComponent> Torso;
    UPROPERTY(Transient)
    TArray<TObjectPtr<UStaticMeshComponent>> Fins;
    int32 Species = INDEX_NONE;
};
