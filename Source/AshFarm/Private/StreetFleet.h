#pragma once

#include "GreylineRover.h"

class UStaticMesh;

// One set of dimensions drives the tyre contact points, steering, hull, exit
// sweeps and camera. The origin is on the road halfway between the axles.
struct FStreetVehicleSpec
{
    EGreylineDrive Kind;
    const TCHAR* Type;
    const TCHAR* Label;
    FVector Size;
    float HalfBase, HalfTrack, Radius, TreadWidth;
    FVector Eye, Lamp;
    float Chase, TopSpeed, Acceleration, Brake, Lock;

    int32 PaintAt(const FVector& P) const
    {
        const int32 Colours=Kind==EGreylineDrive::Sedan?3:Kind==EGreylineDrive::Van?2:1;
        return HashCombineFast(GetTypeHash(FMath::RoundToInt(P.X)),GetTypeHash(FMath::RoundToInt(P.Y)))%Colours;
    }

    static constexpr double BusFront=380., BusRear=-120.;
    double DoorX(double LocalX) const
    {
        if (Kind!=EGreylineDrive::Bus) return Eye.X;
        return LocalX<(BusFront+BusRear)*.5 ? BusRear : BusFront;
    }

    FVector Patch(int32 Index) const
    {
        return {Index<2 ? HalfBase : -HalfBase, Index%2 ? HalfTrack : -HalfTrack, 0};
    }
};

namespace StreetCars
{
    const FStreetVehicleSpec* Find(EGreylineDrive Kind);
    UStaticMesh* BuildSaloon(EGreylineDrive Kind, int32 Paint);
    UStaticMesh* BuildCommercial(EGreylineDrive Kind, int32 Paint);
}
