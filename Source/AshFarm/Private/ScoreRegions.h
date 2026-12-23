#pragma once

#include "CityStreets.h"
#include "EclipseBasin.h"
#include "StreetClearance.h"

namespace AshScore
{
    struct FBlend
    {
        float City = 0.f;
        float Basin = 0.f;
    };

    // World centimetres. Use the same footprint on foot, on upper floors
    // and in flight. Only street spawning should depend on road elevation.
    inline FBlend Mix(const FVector& P)
    {
        if (P.ContainsNaN() || InfectedStreets::Protected(P)) return {};

        const FVector Local = P - AEclipseBasin::Origin;
        const FVector Flat(P.X, P.Y, 0.);
        FBlend Area;
        if (InfectedStreets::City(Flat) || StreetClearance::BlocksCrossing(Flat, 500.))
            Area.City = 1.f;
        else
            // Keep the music across the full Old Basin HUD radius, then
            // fade to the outer extent of the atmospheric layer in FarmSeason.
            Area.Basin = 1.f - FMath::SmoothStep(38600.f, 44900.f, float(Local.Size2D()));

        // Route 04 overlaps the basin rim. Follow ny_plan.APPROACH from
        // the valley floor to the Brooklyn crest, feathering the shoulders.
        const float Side = float(FMath::Abs(Local.Y + 16200.));
        if (Local.X > 17000. && Local.X < 55200. && Side < 2450.f)
        {
            const float City = FMath::SmoothStep(18000.f, 43000.f, float(Local.X));
            const float Road = 1.f - FMath::SmoothStep(1800.f, 2450.f, Side);
            Area.City = FMath::Lerp(Area.City, City, Road);
            Area.Basin = FMath::Lerp(Area.Basin, 1.f - City, Road);
        }
        return Area;
    }
}
