#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GreylineJetpack.generated.h"

class ACharacter;
class UPointLightComponent;
class UStaticMeshComponent;

/** Follows the character's upper spine. Movement stays with the player's controller. */
UCLASS(Transient, NotBlueprintable)
class ASHFARM_API AGreylineJetpack : public AActor
{
    GENERATED_BODY()

public:
    AGreylineJetpack();
    static AGreylineJetpack* Install(ACharacter* Character);

    void SetFlying(bool bEnabled, bool bLanded=false);
    void SetFirstPerson(bool bEnabled);
    void SetThrust(float Vertical, bool bFast);
    virtual void Tick(float DeltaSeconds) override;

private:
    void RefreshVisibility();
    void AnimateExhaust(float DeltaSeconds);

    UPROPERTY(Transient)
    TObjectPtr<UStaticMeshComponent> Frame;
    UPROPERTY(Transient)
    TArray<TObjectPtr<UStaticMeshComponent>> Plumes;
    UPROPERTY(Transient)
    TArray<TObjectPtr<UPointLightComponent>> Lights;

    bool bFlying = false;
    bool bFirstPerson = false;
    float Thrust = 0.f;
    float Demand = .67f;
    float Phase = 0.f;
};
