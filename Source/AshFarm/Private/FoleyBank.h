#pragma once

// Shared with Tools/Audio/import_foley.py. Only the nine engine beds loop.
namespace AshFoley
{
    inline constexpr const TCHAR* Names[] = {
        TEXT("TruckStart"), TEXT("TruckLoop"), TEXT("TruckBoost"), TEXT("TruckStop"),
        TEXT("BikeStart"), TEXT("BikeLoop"), TEXT("BikeBoost"), TEXT("BikeStop"),
        TEXT("TankStart"), TEXT("TankLoop"), TEXT("TankBoost"), TEXT("TankStop"),
        TEXT("VtolStart"), TEXT("VtolLoop"), TEXT("VtolBoost"), TEXT("VtolStop"),
        TEXT("TaxiStart"), TEXT("TaxiLoop"), TEXT("TaxiBoost"), TEXT("TaxiStop"),
        TEXT("PoliceStart"), TEXT("PoliceLoop"), TEXT("PoliceBoost"), TEXT("PoliceStop"),
        TEXT("SedanStart"), TEXT("SedanLoop"), TEXT("SedanBoost"), TEXT("SedanStop"),
        TEXT("BusStart"), TEXT("BusLoop"), TEXT("BusBoost"), TEXT("BusStop"),
        TEXT("VanStart"), TEXT("VanLoop"), TEXT("VanBoost"), TEXT("VanStop"),
        TEXT("KnifeDraw"), TEXT("KnifeStow"), TEXT("KnifeFire"), TEXT("KnifeHit"), TEXT("MetalCrash"),
        TEXT("CarbineDraw"), TEXT("CarbineStow"), TEXT("CarbineFire"), TEXT("CarbineReload"), TEXT("CarbineEmpty"),
        TEXT("RocketDraw"), TEXT("RocketStow"), TEXT("RocketFire"), TEXT("RocketReload"), TEXT("RocketEmpty"), TEXT("RocketBlast"),
        TEXT("LaserDraw"), TEXT("LaserStow"), TEXT("LaserFire"), TEXT("LaserEmpty"), TEXT("LaserReload"),
        TEXT("DesertEagleDraw"), TEXT("DesertEagleStow"), TEXT("DesertEagleFire"), TEXT("DesertEagleReload"), TEXT("DesertEagleEmpty"),
        TEXT("TankFire"), TEXT("VtolFire"), TEXT("TurretFire"), TEXT("TurretBeam"), TEXT("TurretMount"), TEXT("TurretPack"),
        TEXT("EatCrackers"), TEXT("EatApple"), TEXT("EatBread"), TEXT("EatRice"), TEXT("DrinkWater"), TEXT("UseMedkit"),
        TEXT("PickWater"), TEXT("PickCrackers"), TEXT("PickApple"), TEXT("PickBread"), TEXT("PickRice"), TEXT("PickMedkit"),
        TEXT("SeedCarrot"), TEXT("SeedCabbage"), TEXT("SeedPotato"), TEXT("SeedCorn"), TEXT("SeedBeet"),
        TEXT("SowCarrot"), TEXT("SowCabbage"), TEXT("SowPotato"), TEXT("SowCorn"), TEXT("SowBeet"),
        TEXT("PickCarrot"), TEXT("PickCabbage"), TEXT("PickPotato"), TEXT("PickCorn"), TEXT("PickBeet"),
        TEXT("EatCarrot"), TEXT("EatCabbage"), TEXT("EatPotato"), TEXT("EatCorn"), TEXT("EatBeet"),
        TEXT("WaterCrop"), TEXT("WaterPump"), TEXT("UseWood"), TEXT("PackItem"),
        TEXT("PickScrap"), TEXT("PickTrophy"), TEXT("PickSample"), TEXT("PickPaper"), TEXT("SeedRadio"), TEXT("PickAmmo"), TEXT("PickRocket"),
        TEXT("DrawerOpen"), TEXT("DrawerClose"), TEXT("CabinetOpen"), TEXT("CabinetClose"), TEXT("LockerOpen"), TEXT("LockerClose"), TEXT("CrateOpen"),
        TEXT("PickRifle"), TEXT("PickLauncher"), TEXT("PickLaser"),
    };
}
