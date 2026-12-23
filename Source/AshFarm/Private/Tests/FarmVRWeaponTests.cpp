#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "../FarmVRWeapon.h"
#include "FarmWeaponMotion.h"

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
    CheckPose(EFieldWeapon::DesertEagle, FVector(18, 53, 148));
    for (int32 I=0; I<=int32(EFieldWeapon::DesertEagle); ++I)
    {
        FFarmWeaponMotion Motion;
        const auto Slot = EFieldWeapon(I);
        const auto& Profile = FFarmWeaponMotion::Profile(Slot);
        Motion.Advance(I,Profile.DrawSeconds*.5f);
        const auto Draw=Motion.Offset(0.f);
        TestTrue(TEXT("Halfway out of holster"), Motion.Visible==I && !Draw.Equals(FTransform::Identity));
        Motion.Advance(I,Profile.DrawSeconds);
        TestTrue(TEXT("Grip reaches neutral"), Motion.Offset(0.f).Equals(FTransform::Identity));
        Motion.Advance(INDEX_NONE,Profile.StowSeconds*.5f);
        TestTrue(TEXT("Return follows a separate arc"), Motion.Visible==I && !Motion.Offset(0.f).Equals(Draw));
        Motion.Advance(INDEX_NONE,Profile.StowSeconds);
        TestEqual(TEXT("Holstered weapon disappears"),Motion.Visible,INDEX_NONE);
        if (Slot==EFieldWeapon::Knife) continue;
        const auto A=FFarmReload::Sample(Slot,0.f);
        const auto B=FFarmReload::Sample(Slot,.45f);
        const auto C=FFarmReload::Sample(Slot,1.f);
        TestTrue(TEXT("Hand and payload move together"),B.bVisible && B.Reach==1.f &&
            !A.Payload.Equals(B.Payload) && B.Left.IsValid() && B.Grip.IsValid());
        TestTrue(TEXT("Grip resets after loading"),C.Grip.Equals(FTransform::Identity) && C.Reach==0.f);
    }
    return true;
}

#endif
