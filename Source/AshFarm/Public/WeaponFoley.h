#pragma once

#include "CombatTypes.h"

// Runtime state belongs to the hands, shared by desktop and Touch.
struct FWeaponFoley
{
    struct FBank
    {
        FName Draw, Stow, Fire, Reload, Empty;
        float FireGain;
    };

    static const FBank& Bank(EFieldWeapon Slot)
    {
        static const FBank Voices[] = {
            {TEXT("KnifeDraw"), TEXT("KnifeStow"), TEXT("KnifeFire"), NAME_None, NAME_None, .51f},
            {TEXT("CarbineDraw"), TEXT("CarbineStow"), TEXT("CarbineFire"), TEXT("CarbineReload"), TEXT("CarbineEmpty"), .56f},
            {TEXT("RocketDraw"), TEXT("RocketStow"), TEXT("RocketFire"), TEXT("RocketReload"), TEXT("RocketEmpty"), .71f},
            {TEXT("LaserDraw"), TEXT("LaserStow"), TEXT("LaserFire"), TEXT("LaserReload"), TEXT("LaserEmpty"), .34f},
            {TEXT("DesertEagleDraw"), TEXT("DesertEagleStow"), TEXT("DesertEagleFire"),
             TEXT("DesertEagleReload"), TEXT("DesertEagleEmpty"), .64f}
        };
        static_assert(UE_ARRAY_COUNT(Voices) == int32(EFieldWeapon::DesertEagle) + 1);
        return Voices[int32(Slot)];
    }

    // Resolve once per frame. Fast slot changes can supersede a pending
    // selection. Draw only the final choice after the stow.
    FName Update(EFieldWeapon Equipped, bool bInHands, float Seconds)
    {
        DrawDelay = FMath::Max(0.f, DrawDelay - Seconds);
        if (Held.IsSet() && (!bInHands || Equipped != Held.GetValue()))
        {
            const FName Stow = Bank(Held.GetValue()).Stow;
            Held.Reset();
            DrawDelay = .12f;
            return Stow;
        }
        if (!Held.IsSet() && bInHands && DrawDelay <= 0.f)
        {
            Held = Equipped;
            return Bank(Equipped).Draw;
        }
        return NAME_None;
    }

    // Include a click if sustained fire expends the last reserve, then
    // wait for another trigger squeeze or a successful shot.
    bool DryClick(bool bRepeat)
    {
        if (bRepeat && bClicked) return false;
        bClicked = true;
        return true;
    }
    void ResetTrigger() { bClicked = false; }

private:
    TOptional<EFieldWeapon> Held;
    float DrawDelay = 0.f;
    bool bClicked = false;
};
