#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "CityStoreys.generated.h"

struct FCityInteriorScene;
class ACharacter;

UCLASS()
class ASHFARM_API UCityStoreys final : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual void OnWorldBeginPlay(UWorld& InWorld) override;
    virtual void Deinitialize() override;
    virtual TStatId GetStatId() const override;
    virtual void Tick(float Seconds) override;

    // Read the stop under the character again on acceptance. A menu must
    // never allow travel from another building, a rooftop or the street.
    bool Panel(const APawn* Pawn, FString& Name, TArray<FString>& Stops, int32& Here) const;
    FString Hint(const APawn* Pawn) const;
    bool Ride(ACharacter* Character, int32 Index);
    bool StairTarget(const FVector& Here, const APawn* Player, FVector& Target) const;

private:
    TSharedPtr<FCityInteriorScene> Scene;
};
