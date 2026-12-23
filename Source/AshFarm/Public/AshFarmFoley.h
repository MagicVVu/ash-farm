#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "AshFarmFoley.generated.h"

class UAudioComponent;
class USoundAttenuation;
class USoundWave;
struct FStreamableHandle;

/** Local, world-owned gameplay sounds. No persistent actors or input bindings. */
UCLASS()
class ASHFARM_API UAshFarmFoley final : public UWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual void OnWorldBeginPlay(UWorld& World) override;
    virtual void Deinitialize() override;

    static UAudioComponent* Play(const UObject* Context, FName Cue, float Gain=1.f, float Pitch=1.f);
    static UAudioComponent* At(const UObject* Context, FName Cue, FVector Position, float Gain=1.f, float Pitch=1.f);
    static void Engine(AActor* Vehicle, FName Loop, float Gain, float Pitch);

    UFUNCTION(BlueprintPure, Category="Audio") bool IsReady() const;
    UFUNCTION(BlueprintPure, Category="Audio") int32 GetPlayCount(FName Cue) const { return Counts.FindRef(Cue); }
    UFUNCTION(BlueprintPure, Category="Audio") FName GetEngineCue() const;

private:
    static UAshFarmFoley* Find(const UObject* Context);
    void Resolve();
    UAudioComponent* Trigger(FName Cue, const FVector* Position, float Gain, float Pitch);
    TSharedPtr<FStreamableHandle> Library;
    UPROPERTY(Transient) TMap<FName,TObjectPtr<USoundWave>> Sounds;
    UPROPERTY(Transient) TArray<TObjectPtr<USoundAttenuation>> Profiles;
    TMap<FName,int32> Counts;
    TWeakObjectPtr<AActor> DriverVehicle;
    TWeakObjectPtr<UAudioComponent> Motor;
    FName EngineCue;
    TArray<TWeakObjectPtr<UAudioComponent>> Turrets;
    double LastTurret[2] = {-1.,-1.};
};
