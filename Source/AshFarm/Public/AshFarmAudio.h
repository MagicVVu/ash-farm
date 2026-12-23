#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "AshFarmAudio.generated.h"

class USoundAttenuation;
struct FAshSoundscape;
enum class EMonsterVoice : uint8 { Infected, Beast, Colossus };

UCLASS()
class ASHFARM_API UAshFarmAudio final : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual void OnWorldBeginPlay(UWorld& World) override;
    virtual void Deinitialize() override;
    virtual TStatId GetStatId() const override;
    virtual void Tick(float Seconds) override;

    // Called from existing AI updates. Offset is a world-space vector from the actor to its mouth.
    static void Observe(AActor* Source, EMonsterVoice Kind, bool bDetected, float Pitch=1.f, FVector Offset=FVector::ZeroVector);
    static void Death(AActor* Source, EMonsterVoice Kind, float Pitch=1.f, FVector Offset=FVector::ZeroVector);

    UFUNCTION(BlueprintPure, Category="Audio")
    FString GetMixSnapshot() const;

private:
    TSharedPtr<FAshSoundscape> Mix;
    UPROPERTY(Transient) TArray<TObjectPtr<USoundAttenuation>> Falloff;
    static void Emit(AActor* Source, EMonsterVoice Kind, bool bDetected, bool bDied, float Pitch, FVector Offset);
};
