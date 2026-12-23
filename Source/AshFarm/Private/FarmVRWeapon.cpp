#include "FarmVRWeapon.h"

#include "FarmPlayerController.h"
#include "FarmGlazing.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"

FVector FarmVRWeapon::MuzzleOffset(EFieldWeapon Slot)
{
    return FFarmWeaponMotion::Profile(Slot).Muzzle;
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
    if (!PC || !PC->GetVRWeaponPose(Grip) || !FirePose(Grip,Slot,OutMuzzle,OutAim)) return false;
    if (Slot==EFieldWeapon::Knife || PC->AimFraction()<=.95f) return true;

    // Converge at the first surface under the sight, including intact glass.
    // The physical shot still starts at the muzzle with its own cover sweep.
    const auto& Gun = FFarmWeaponMotion::Profile(Slot);
    const FVector Eye = Grip.TransformPositionNoScale(FVector(-Gun.EyeRelief,Gun.Sight.Y,Gun.Sight.Z));
    const FVector End = Eye + OutAim.Vector()*16000.;
    FHitResult Sight;
    auto* World = PC->GetWorld();
    World->LineTraceSingleByChannel(Sight,Eye,End,ECC_Visibility,
        FCollisionQueryParams(SCENE_QUERY_STAT(FarmVRSight),false,PC->GetPawn()));
    if (auto* Windows=World->GetSubsystem<UFarmWindowSystem>()) Windows->Intercept(Eye,End,Sight,true);
    const FVector Ray = (Sight.bBlockingHit ? Sight.ImpactPoint : End) - OutMuzzle;
    if (FVector::DotProduct(Ray,OutAim.Vector())>0.) OutAim = Ray.Rotation();
    return true;
}
