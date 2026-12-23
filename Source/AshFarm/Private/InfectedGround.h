#pragma once

#include "CoreMinimal.h"

class AActor;

namespace InfectedGround
{
    // Foot coordinates in cm. On failure, Wall gives the horizontal contact
    // normal (zero for missing ground) so callers can slide along the facade.
    bool Travel(const AActor& Body, const FVector& From, const FVector& Delta,
        float Scale, FVector& To, FVector& Wall);
    FVector Slide(const FVector& Heading, const FVector& Wall, float Steering, const FVector& Previous);
}
