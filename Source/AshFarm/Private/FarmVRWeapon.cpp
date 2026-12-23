#include "FarmVRWeapon.h"

#include "FarmPlayerController.h"

FVector FarmVRWeapon::MuzzleOffset(EFieldWeapon Slot)
{
    // Weapon-local centimetres from Tools/Arsenal/README.md. Knife strikes start at the grip.
    switch (Slot)
    {
    case EFieldWeapon::Rifle:    return FVector(65, 0, 10);
    case EFieldWeapon::Launcher: return FVector(58, 0, 14);
    case EFieldWeapon::Laser:    return FVector(61, 0, 11);
    default:                     return FVector::ZeroVector;
    }
}

bool FarmVRWeapon::FirePose(const FTransform& Grip, EFieldWeapon Slot, FVector& OutMuzzle, FRotator& OutAim)
{
    if (!Grip.IsValid()) return false;
    OutMuzzle = Grip.TransformPositionNoScale(MuzzleOffset(Slot));
    OutAim = Grip.Rotator();
    return true;
}

bool FarmVRWeapon::FirePose(const AFarmPlayerController* PC, EFieldWeapon Slot, FVector& OutMuzzle, FRotator& OutAim)
{
    FTransform Grip;
    return PC && PC->GetVRWeaponPose(Grip) && FirePose(Grip, Slot, OutMuzzle, OutAim);
}
