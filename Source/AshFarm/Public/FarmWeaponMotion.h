#pragma once

#include "CombatTypes.h"

// All offsets are centimetres in the authored +X weapon frame.
struct FFieldGunPose
{
    FVector Muzzle, Sight;
    float EyeRelief, AimSeconds, SupportX;
    float DrawSeconds, StowSeconds;
    FVector Stowed;
    FRotator Cant;
    float Rise, Travel, Recovery, Vibration, Pulse;
};

struct FFarmReload
{
    FTransform Grip = FTransform::Identity;
    FTransform Payload = FTransform::Identity;
    FTransform Left = FTransform::Identity;
    float Reach = 0.f;
    bool bVisible = false;

    static FFarmReload Sample(EFieldWeapon Weapon, float Progress);
};

struct FFarmWeaponMotion
{
    static const FFieldGunPose& Profile(EFieldWeapon Weapon);

    int32 Visible = INDEX_NONE;
    float Raised = 0.f;
    float Age = 1.f;
    bool bLowering = false;
    void Advance(int32 Requested, float Dt);
    void Fired(EFieldWeapon Weapon);
    float Kick() const;
    FTransform Offset(float SightAlpha) const;
};
