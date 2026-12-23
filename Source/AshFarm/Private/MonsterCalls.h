#pragma once

#include "CoreMinimal.h"

namespace AshCalls
{
    enum class ECue : uint8 { Alert, Roar, Death, None };

    struct FMemory
    {
        double Seen = -100.;
        double HeardFrom = -100.;
        double NextRoar = 0.;

        ECue Update(double Now, bool bDetected, FRandomStream& Random)
        {
            // Never roar in unison on spawn or immediately after returning from sleep.
            if (Now-HeardFrom > 8.) NextRoar = Now + Random.FRandRange(9.f, 20.f);
            HeardFrom = Now;
            if (bDetected)
            {
                const bool bNew = Now-Seen > 6.;
                Seen = Now;
                if (bNew)
                {
                    NextRoar = Now + Random.FRandRange(12.f, 23.f);
                    return ECue::Alert;
                }
            }
            if (Now < NextRoar) return ECue::None;
            NextRoar = Now + Random.FRandRange(16.f, 32.f);
            return ECue::Roar;
        }
    };

    // Per family. A wave of walkers cannot consume a titan's warning or its death cue.
    struct FBudget
    {
        double Ready[3] = {};
        bool Allow(ECue Cue, double Now)
        {
            constexpr double Gap[] = { 1.45, 6.5, .32 };
            if (Cue == ECue::None || Now < Ready[int32(Cue)]) return false;
            Ready[int32(Cue)] = Now + Gap[int32(Cue)];
            if (Cue == ECue::Alert) Ready[1] = FMath::Max(Ready[1], Now + 2.);
            return true;
        }
    };
}
