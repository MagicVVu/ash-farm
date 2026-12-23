#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "CitySupplies.h"
#include "../ItemFoley.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAshItemFoleyTest, "AshFarm.Audio.Items",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAshItemFoleyTest::RunTest(const FString& Parameters)
{
    TSet<FName> FoodCues;
    for (int32 I=0; I<=int32(ECitySupply::Beet); ++I)
    {
        const auto& Item=FCitySupplyInfo::Get(ECitySupply(I));
        const auto Sounds=ItemFoley::Profile(Item.Id);
        TestFalse(TEXT("Every city supply has a pickup"),Sounds.Pickup.IsNone());
        if (FCitySupplyInfo::FindFood(Item.Id))
            TestFalse(TEXT("All provisions and harvested crops can be consumed"),Sounds.Use.IsNone());
        if (I<FCitySupplyInfo::Rations)
        {
            FoodCues.Add(Sounds.Pickup);
            FoodCues.Add(Sounds.Use);
        }
    }
    TestFalse(TEXT("Each food or drink action has a sound"),FoodCues.Contains(NAME_None));
    TestEqual(TEXT("Each ration pickup and consumption has its own sound"),FoodCues.Num(),FCitySupplyInfo::Rations*2);

    TSet<FName> Carry;
    for (FName Id : {FName("Materials"), FName("Maw_Trophy"), FName("Medkit"),
                     FName("Weapon_Rifle"), FName("Weapon_Launcher"), FName("Weapon_Laser"),
                     FName("Ammo_556"), FName("Ammo_Rocket")})
        Carry.Add(ItemFoley::Profile(Id).Pickup);
    TestFalse(TEXT("Material and equipment pickups assigned"),Carry.Contains(NAME_None));
    TestEqual(TEXT("Distinct material and equipment pickups"),Carry.Num(),8);
    TestEqual(TEXT("Construction and repair"),ItemFoley::Profile("Materials").Use,FName("UseWood"));
    TestTrue(TEXT("Unknown resource stays silent"),ItemFoley::Profile(NAME_None).Pickup.IsNone());

    for (const TCHAR* Plant : {TEXT("Carrot"),TEXT("Cabbage"),TEXT("Potato"),TEXT("Corn"),TEXT("Beet")})
    {
        const auto Seed=ItemFoley::Profile(FName(*(FString(TEXT("Seed_"))+Plant)));
        const auto Crop=ItemFoley::Profile(FName(*(FString(TEXT("Crop_"))+Plant)));
        FoodCues.Add(Seed.Pickup);
        FoodCues.Add(Seed.Use);
        FoodCues.Add(Crop.Pickup);
        FoodCues.Add(Crop.Use);
    }
    TestFalse(TEXT("Each seed and crop action has a sound"), FoodCues.Contains(NAME_None));
    TestEqual(TEXT("Unique seeds, planting, harvest and eating sounds"),FoodCues.Num(),FCitySupplyInfo::Rations*2+20);

    TSet<FName> Fronts;
    for (bool Opening : {false,true})
    {
        Fronts.Add(ItemFoley::FrontCue(false,34.5,Opening));
        Fronts.Add(ItemFoley::FrontCue(true,125.,Opening));
        Fronts.Add(ItemFoley::FrontCue(true,198.,Opening));
    }
    TestFalse(TEXT("All furniture actions assigned"),Fronts.Contains(NAME_None));
    TestEqual(TEXT("Both directions for three kinds of front"),Fronts.Num(),6);
    return true;
}
#endif
