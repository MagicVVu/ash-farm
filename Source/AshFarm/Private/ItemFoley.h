#pragma once

#include "CoreMinimal.h"

class AHandPump;
class APlantBed;

namespace ItemFoley
{
    struct FProfile
    {
        FName Pickup;
        FName Use;
    };

    FProfile Profile(FName Resource);
    FName FrontCue(bool Door, double Height, bool Opening);
    void Pick(const UObject* Context, FName Resource, float Gain=.63f);
    void Use(const UObject* Context, FName Resource);

    // The player interfaces share these actions. Workers call the underlying
    // operations directly and never play a close-up sound in the player's ears.
    bool Sow(APlantBed* Bed, FName Row);
    bool Harvest(APlantBed* Bed, bool Audible=true);
    float Pump(AHandPump* Well);
    bool Irrigate(APlantBed* Bed);
}
