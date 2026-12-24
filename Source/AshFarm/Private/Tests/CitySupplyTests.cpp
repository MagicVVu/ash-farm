#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "../CitySupplyStock.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAshCitySupplyTest, "AshFarm.Combat.CitySupplies",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAshCitySupplyTest::RunTest(const FString& Parameters)
{
    using E=ECitySupply;
    auto Gun=FCitySupplyStock::Fresh(E::Rifle,1);
    TestEqual(TEXT("Carbine magazine"),Gun.Count,30);
    TestEqual(TEXT("Carbine reward"),Gun.Reward().Id,FName("Ammo_556"));
    Gun.Take(0,2.,true);
    TestEqual(TEXT("Full reserve leaves weapon"),Gun.Count,30);
    Gun.Take(5,3.,true);
    Gun.Restock(100.,1);
    TestEqual(TEXT("No timer on partial salvage"),Gun.Count,25);
    Gun.Take(25,101.,true);
    Gun.Restock(160.99,1);
    TestEqual(TEXT("Cooldown runs from final round"),Gun.Count,0);
    Gun.Restock(161.,1);
    TestTrue(TEXT("Desert Eagle replaces carbine"),Gun.Kind==E::DesertEagle);
    TestEqual(TEXT("Pistol reward"),Gun.Reward().Id,FName("Ammo_50AE"));
    TestEqual(TEXT("Pistol magazine"),Gun.Count,7);
    Gun.Take(7,170.,true);
    Gun.Restock(999.,1);
    TestTrue(TEXT("Returning after several minutes advances only once"),Gun.Kind==E::Launcher);
    TestEqual(TEXT("Launcher reward"),Gun.Reward().Id,FName("Ammo_Rocket"));
    Gun.Take(1,999.,true);
    Gun.Restock(1059.,1);
    TestTrue(TEXT("Carbine returns"),Gun.Kind==E::Rifle && Gun.Count==30);

    auto Ammo=FCitySupplyStock::Fresh(E::Ammo556,18);
    Ammo.Take(18,0.,true);
    Ammo.Restock(60.,18);
    TestTrue(TEXT("Pistol box"),Ammo.Kind==E::Ammo50AE && Ammo.Count==7);
    Ammo.Take(7,60.,true);
    Ammo.Restock(120.,18);
    TestTrue(TEXT("Rocket box"),Ammo.Kind==E::Rocket && Ammo.Count==1);
    Ammo.Take(1,120.,true);
    Ammo.Restock(180.,18);
    TestTrue(TEXT("Original rifle box quantity"),Ammo.Kind==E::Ammo556 && Ammo.Count==18);

    auto Laser=FCitySupplyStock::Fresh(E::Laser,1);
    TestEqual(TEXT("Laser salvage"),Laser.Reward().Id,FName("Materials"));
    Laser.Take(2,0.,true);
    Laser.Restock(60.,1);
    TestTrue(TEXT("Laser stands stay dedicated"),Laser.Kind==E::Laser && Laser.Count==2);
    for (const bool Loose : {false,true})
    {
        auto Aid=FCitySupplyStock::Fresh(E::Medkit,1);
        Aid.Take(1,0.,Loose);
        Aid.Restock(60.,1);
        TestEqual(TEXT("Only loose aid refills"),Aid.Count,Loose?1:0);
    }
    auto Water=FCitySupplyStock::Fresh(E::Water,3);
    Water.Take(3,0.,true);
    Water.Restock(999.,3);
    TestEqual(TEXT("Provisions stay collected"),Water.Count,0);
    return true;
}

#endif
