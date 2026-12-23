#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "../FarmVRWeapon.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFarmVRWeaponPoseTest,
    "AshFarm.VR.WeaponPose",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFarmVRWeaponPoseTest::RunTest(const FString& Parameters)
{
    FVector Muzzle;
    FRotator Aim;
    TestFalse(TEXT("Missing controller blocks firing"),
        FarmVRWeapon::FirePose(nullptr, EFieldWeapon::Rifle, Muzzle, Aim));

    // A right turn rotates the barrel along world +Y. Camera-only scaling
    // must not change the centimetre dimensions of any held weapon.
    const FTransform Grip(FRotator(0, 90, 0), FVector(18, 30, 140), FVector(.47));
    auto CheckPose = [&](EFieldWeapon Slot, const FVector& Expected)
    {
        if (!TestTrue(TEXT("Tracked pose"), FarmVRWeapon::FirePose(Grip, Slot, Muzzle, Aim))) return;
        TestTrue(TEXT("Shot follows hand orientation"), Aim.Vector().Equals(FVector::RightVector, .001));
        TestTrue(TEXT("World muzzle matches authored weapon"), Muzzle.Equals(Expected, .001));
    };
    CheckPose(EFieldWeapon::Knife, FVector(18, 30, 140));
    CheckPose(EFieldWeapon::Rifle, FVector(18, 95, 150));
    CheckPose(EFieldWeapon::Launcher, FVector(18, 88, 154));
    CheckPose(EFieldWeapon::Laser, FVector(18, 91, 151));
    return true;
}

#endif
