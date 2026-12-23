#include "ItemFoley.h"
#include "AshFarmFoley.h"
#include "HandPump.h"
#include "PlantBase.h"
#include "PlantBed.h"

namespace ItemFoley
{
    FProfile Profile(FName Resource)
    {
        static const TMap<FName,FProfile> Items = {
            {"Water",           {"PickWater",   "DrinkWater"}},
            {"Food_Crackers",   {"PickCrackers","EatCrackers"}},
            {"Food_Apple",      {"PickApple",   "EatApple"}},
            {"Food_Bread",      {"PickBread",   "EatBread"}},
            {"Food_Rice",       {"PickRice",    "EatRice"}},
            {"Medkit",          {"PickMedkit",  "UseMedkit"}},
            {"Materials",       {"PickScrap",   "UseWood"}},
            {"Maw_Trophy",      {"PickTrophy",  NAME_None}},
            {"Weapon_Rifle",    {"PickRifle",   NAME_None}},
            {"Weapon_Launcher", {"PickLauncher",NAME_None}},
            {"Weapon_Laser",    {"PickLaser",   NAME_None}},
            {"Ammo_556",        {"PickAmmo",    NAME_None}},
            {"Ammo_50AE",       {"PickAmmo",    NAME_None}},
            {"Ammo_Rocket",     {"PickRocket",  NAME_None}},
            {"Seed_Carrot",     {"SeedCarrot",  "SowCarrot"}},
            {"Seed_Cabbage",    {"SeedCabbage", "SowCabbage"}},
            {"Seed_Potato",     {"SeedPotato",  "SowPotato"}},
            {"Seed_Corn",       {"SeedCorn",    "SowCorn"}},
            {"Seed_Beet",       {"SeedBeet",    "SowBeet"}},
            {"Crop_Carrot",     {"PickCarrot",  "EatCarrot"}},
            {"Crop_Cabbage",    {"PickCabbage", "EatCabbage"}},
            {"Crop_Potato",     {"PickPotato",  "EatPotato"}},
            {"Crop_Corn",       {"PickCorn",    "EatCorn"}},
            {"Crop_Beet",       {"PickBeet",    "EatBeet"}}
        };
        if (const auto* Item=Items.Find(Resource)) return *Item;
        return {};
    }

    FName FrontCue(bool Door, double Height, bool Opening)
    {
        if (!Door) return Opening ? TEXT("DrawerOpen") : TEXT("DrawerClose");
        if (Height>=150.) return Opening ? TEXT("LockerOpen") : TEXT("LockerClose");
        return Opening ? TEXT("CabinetOpen") : TEXT("CabinetClose");
    }

    void Pick(const UObject* Context, FName Resource, float Gain)
    {
        const FProfile Item=Profile(Resource);
        if (!Item.Pickup.IsNone()) UAshFarmFoley::Play(Context,Item.Pickup,Gain);
    }

    void Use(const UObject* Context, FName Resource)
    {
        const FProfile Item=Profile(Resource);
        if (!Item.Use.IsNone()) UAshFarmFoley::Play(Context,Item.Use,.63f);
    }

    bool Sow(APlantBed* Bed, FName Row)
    {
        if (!Bed->PlantSeed(Row)) return false;
        if (IsValid(Bed->CurrentPlant)) Use(Bed,Bed->CurrentPlant->GetConfig().SeedItemId);
        return true;
    }

    bool Harvest(APlantBed* Bed, bool Audible)
    {
        const FName Id=IsValid(Bed->CurrentPlant) ? Bed->CurrentPlant->GetYield().ItemId : NAME_None;
        if (!Bed->HarvestToWarehouse()) return false;
        if (Audible) Pick(Bed,Id);
        return true;
    }

    float Pump(AHandPump* Well)
    {
        const float Added=Well->PressPump();
        if (Added>0.f) UAshFarmFoley::Play(Well,"WaterPump",.62f);
        return Added;
    }

    bool Irrigate(APlantBed* Bed)
    {
        if (!Bed->WaterFromPack()) return false;
        UAshFarmFoley::Play(Bed,"WaterCrop",.57f);
        return true;
    }
}
