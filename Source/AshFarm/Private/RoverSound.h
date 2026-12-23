#pragma once

#include "GreylineRover.h"

namespace RoverSound
{
    struct FBank
    {
        FName Start, Loop, Boost, Stop;
        float Idle, Redline, Volume;
    };

    inline const FBank& Bank(EGreylineDrive Kind)
    {
        // Indexed in EGreylineDrive order. Keep the loop pitch range narrow on heavy machinery.
        static const FBank Engines[] = {
            {TEXT("TruckStart"), TEXT("TruckLoop"), TEXT("TruckBoost"), TEXT("TruckStop"), .84f, 1.28f, .36f},
            {TEXT("BikeStart"), TEXT("BikeLoop"), TEXT("BikeBoost"), TEXT("BikeStop"), .76f, 1.55f, .32f},
            {TEXT("TankStart"), TEXT("TankLoop"), TEXT("TankBoost"), TEXT("TankStop"), .90f, 1.20f, .39f},
            {TEXT("VtolStart"), TEXT("VtolLoop"), TEXT("VtolBoost"), TEXT("VtolStop"), .86f, 1.24f, .34f},
            {TEXT("TaxiStart"), TEXT("TaxiLoop"), TEXT("TaxiBoost"), TEXT("TaxiStop"), .82f, 1.32f, .28f},
            {TEXT("PoliceStart"), TEXT("PoliceLoop"), TEXT("PoliceBoost"), TEXT("PoliceStop"), .80f, 1.42f, .35f},
            {TEXT("SedanStart"), TEXT("SedanLoop"), TEXT("SedanBoost"), TEXT("SedanStop"), .82f, 1.34f, .29f},
            {TEXT("BusStart"), TEXT("BusLoop"), TEXT("BusBoost"), TEXT("BusStop"), .89f, 1.23f, .36f},
            {TEXT("VanStart"), TEXT("VanLoop"), TEXT("VanBoost"), TEXT("VanStop"), .85f, 1.31f, .33f}
        };
        static_assert(UE_ARRAY_COUNT(Engines)==int32(EGreylineDrive::Van)+1);
        return Engines[int32(Kind)];
    }

    // Stick noise, braking and holding the pedal against a wall must not retrigger
    // the throttle burst. Vertical thrust can be heard on takeoff.
    inline uint8 Demand(float Throttle, float Speed, float PreviousSpeed, float Lift, float PreviousLift,
                        bool bBoosting, bool bDisabled)
    {
        if (bDisabled) return 0;
        const bool bPulling = FMath::Abs(Throttle)>.14f && Speed*Throttle>0.f &&
            FMath::Abs(Speed)>FMath::Abs(PreviousSpeed);
        if (!bPulling && !(Lift>0.f && Lift>PreviousLift)) return 0;
        return bBoosting ? 2 : 1;
    }

    inline float Revs(float SpeedFraction, float Throttle, float ExtraLoad, bool bBoosting)
    {
        // Keep a little pitch headroom for the Touch accelerator, even at full road speed.
        const float Road = .73f*FMath::Abs(SpeedFraction) + .15f*FMath::Abs(Throttle);
        return FMath::Clamp(FMath::Max(Road,ExtraLoad)+(bBoosting?.12f:0.f),0.f,1.f);
    }
}
