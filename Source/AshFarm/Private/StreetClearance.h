#pragma once

#include "CoreMinimal.h"

namespace StreetClearance
{
    // Broadway cuts diagonally across the grid. Bridge and tunnel approaches
    // also cross kerbs without a matching segment in the parcel street graph.
    inline bool BlocksCrossing(const FVector& Point, double Radius)
    {
        struct FLink { int32 X, Y, EndX, EndY; };
        static constexpr FLink Links[] = {
#include "CityCrossings.inl"
        };
        const double Limit = FMath::Square(Radius + 320.);
        const FVector P(Point.X, Point.Y, 0);
        for (const FLink& Link : Links)
        {
            const FVector A(Link.X, Link.Y, 0), B(Link.EndX, Link.EndY, 0);
            if (FMath::PointDistToSegmentSquared(P, A, B) < Limit) return true;
        }
        return false;
    }
}
