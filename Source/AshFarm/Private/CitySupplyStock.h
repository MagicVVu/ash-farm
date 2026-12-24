#pragma once

#include "CitySupplies.h"

// Count is the amount that can still be taken, including rounds in a found gun.
// The display keeps the gun mesh until its last round has been stripped.
struct FCitySupplyStock
{
    using E = ECitySupply;
    E Kind;
    int32 Count;
    double RefillAt = 0.;

    static FCitySupplyStock Fresh(E Item, int32 Quantity)
    {
        if (!Quantity) return {Item,0};
        switch (Item)
        {
            case E::Rifle: return {Item, 30};
            case E::DesertEagle: return {Item, 7};
            case E::Launcher: return {Item, 1};
            case E::Laser: return {Item, 2};
            default: return {Item, Quantity};
        }
    }

    const FCitySupplyInfo& Reward() const
    {
        static const FCitySupplyInfo Scrap{"Materials", TEXT("Building materials"), 0};
        switch (Kind)
        {
            case E::Rifle: return FCitySupplyInfo::Get(E::Ammo556);
            case E::DesertEagle: return FCitySupplyInfo::Get(E::Ammo50AE);
            case E::Launcher: return FCitySupplyInfo::Get(E::Rocket);
            case E::Laser: return Scrap;
            default: return FCitySupplyInfo::Get(Kind);
        }
    }

    void Take(int32 Accepted, double Now, bool Loose)
    {
        if (Accepted<=0) return;
        Count-=Accepted;
        if (Count || !Loose) return;
        switch (Kind)
        {
            case E::Medkit:
            case E::Rifle: case E::DesertEagle: case E::Launcher: case E::Laser:
            case E::Ammo556: case E::Ammo50AE: case E::Rocket:
                RefillAt=Now+60.;
                break;
            default: break;
        }
    }

    void Restock(double Now, int32 OriginalCount)
    {
        if (!RefillAt || Now<RefillAt) return;
        // Keep replacements within the authored footprint of each counter.
        switch (Kind)
        {
            case E::Rifle:       *this=Fresh(E::DesertEagle,1); break;
            case E::DesertEagle: *this=Fresh(E::Launcher,1); break;
            case E::Launcher:    *this=Fresh(E::Rifle,1); break;
            case E::Ammo556:     *this=Fresh(E::Ammo50AE,7); break;
            case E::Ammo50AE:    *this=Fresh(E::Rocket,1); break;
            case E::Rocket:      *this=Fresh(E::Ammo556,FMath::Max(12,OriginalCount)); break;
            default:             *this=Fresh(Kind,OriginalCount); break;
        }
    }
};
