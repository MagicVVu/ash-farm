#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "MonsterBlood.generated.h"

class UInstancedStaticMeshComponent;

enum class EBloodTint : uint8
{
    Walker, Runner, Spitter, Brute, Railbreaker, StormSail, Viper, Maw, Veil,
    LanternMoth, PrismJelly, EmberBat, Oracle, Foundry, Warden, Count
};

// World-owned so a lethal hit can outlive a despawning creature. At most four
// draw batches, irrespective of the number of turrets, rockets or raiders.
UCLASS()
class UMonsterBlood final : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    static void Spray(AActor* Victim, EBloodTint Tint, FVector Center, FVector Source,
        float Scale, const FHitResult* Contact = nullptr);
    virtual TStatId GetStatId() const override;
    virtual void Tick(float Seconds) override;

private:
    friend class FMonsterBloodTest;
    static constexpr int32 DropCount = 18;
    struct FDrop
    {
        FVector Velocity;
        float Width, Life;
    };
    struct FBurst
    {
        TWeakObjectPtr<UInstancedStaticMeshComponent> Batch;
        FDrop Drops[DropCount];
        float Age = 0.f;
        bool bActive = false;
    };
    FBurst Bursts[4];
    TWeakObjectPtr<AActor> Host;
    int32 Next = 0;
    FRandomStream Random{7459};
    TArray<FTransform> Poses;
    bool Prepare(FBurst& Burst);
    void Advance(FBurst& Burst, float Seconds);
};
