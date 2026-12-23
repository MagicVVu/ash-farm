#pragma once

#include "CombatTypes.h"

namespace FieldWeapons
{
    struct FInfo
    {
        const TCHAR* Key;       // Slate action
        const TCHAR* Asset;     // SM_FP_ and S_ suffix
        const TCHAR* Label;
        const TCHAR* Belt;
        const TCHAR* Type;
    };

    inline constexpr FInfo List[] = {
        {TEXT("Knife"),       TEXT("Knife"),       TEXT("Field knife"),     TEXT("Knife"),        TEXT("Melee")},
        {TEXT("Rifle"),       TEXT("Rifle"),       TEXT("Carbine"),         TEXT("Carbine"),      TEXT("5.56 mm")},
        {TEXT("Launcher"),    TEXT("Rocket"),      TEXT("Rocket launcher"), TEXT("Launcher"),     TEXT("Rockets")},
        {TEXT("Laser"),       TEXT("Laser"),       TEXT("Laser cannon"),    TEXT("Laser"),        TEXT("Thermal")},
        {TEXT("DesertEagle"), TEXT("DesertEagle"), TEXT("Desert Eagle"),    TEXT("Desert Eagle"), TEXT(".50 AE")}
    };
    inline constexpr int32 Count = UE_ARRAY_COUNT(List);
    static_assert(Count == int32(EFieldWeapon::DesertEagle) + 1);

    inline const FInfo& Get(EFieldWeapon Weapon) { return List[int32(Weapon)]; }
}
