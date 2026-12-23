#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Particles/ParticleSystemComponent.h"
#include "FarmWeather.generated.h"

/** World-following visual precipitation. It never changes collision or gameplay UI. */
UCLASS(NotBlueprintable, Transient)
class ASHFARM_API AFarmWeatherVisuals final : public AActor
{
    GENERATED_BODY()
public:
    AFarmWeatherVisuals();
    void SetPrecipitation(FName Weather);
    FName GetPrecipitation() const { return Current; }
    int32 GetSnowflakeCount() const { return Snow ? Snow->GetInstanceCount() : 0; }
    bool IsRainActive() const { return Current==TEXT("Rain") && Rain && Rain->IsActive(); }
protected:
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
private:
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<USceneComponent> Root;
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UInstancedStaticMeshComponent> Snow;
    UPROPERTY(Transient)
    TObjectPtr<UStaticMesh> SnowMesh;
    UPROPERTY(Transient)
    TObjectPtr<UParticleSystemComponent> Rain;
    UPROPERTY(Transient)
    TWeakObjectPtr<APawn> FollowTarget;
    FName Current=TEXT("Clear");
    float Accumulator=0.f;
    void PositionRain();
};
