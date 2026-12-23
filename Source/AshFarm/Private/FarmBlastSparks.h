#pragma once

#include "CoreMinimal.h"

class AActor;
class UInstancedStaticMeshComponent;

// Cosmetic only. One reusable batch for the launcher's single in-flight round.
class FFarmBlastSparks
{
public:
    explicit FFarmBlastSparks(AActor* Owner);
    void Ignite(FVector Origin, float Radius);
    void Advance(float Dt);

private:
    struct FArc
    {
        FVector End;
        float Life, Lift, Stop, Width;
        FVector Point(float T) const;
    };
    static constexpr int32 Trails = 24;
    static constexpr int32 Pieces = 3;
    FArc Arcs[Trails];
    TWeakObjectPtr<UInstancedStaticMeshComponent> Batch;
    TArray<FTransform> Transforms;
    FRandomStream Random{9173};
    float Age = 0.f;
    float Lifetime = 0.f;
};
