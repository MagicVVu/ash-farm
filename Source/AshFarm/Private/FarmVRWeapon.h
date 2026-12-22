#pragma once

#include "CombatTypes.h"

class AFarmPlayerController;

namespace FarmVRWeapon
{
    // Shared by the grip-mounted mesh, its flash and the weapon trace.
    FVector MuzzleOffset(EFieldWeapon Slot);
    bool FirePose(const FTransform& Grip, EFieldWeapon Slot, FVector& OutMuzzle, FRotator& OutAim);
    bool FirePose(const AFarmPlayerController* PC, EFieldWeapon Slot, FVector& OutMuzzle, FRotator& OutAim);
}
