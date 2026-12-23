#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "WeaponFoley.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFieldWeaponAudioTest, "AshFarm.Audio.FieldWeapons",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFieldWeaponAudioTest::RunTest(const FString& Parameters)
{
    using Slot = EFieldWeapon;
    TSet<FName> Names;
    for (const auto Kind : {Slot::Knife, Slot::Rifle, Slot::Launcher, Slot::Laser})
    {
        const auto& Bank = FWeaponFoley::Bank(Kind);
        Names.Add(Bank.Draw);
        Names.Add(Bank.Stow);
        Names.Add(Bank.Fire);
        if (Kind != Slot::Knife)
        {
            Names.Add(Bank.Reload);
            Names.Add(Bank.Empty);
        }
    }
    TestEqual(TEXT("Each applicable weapon action has a unique cue"), Names.Num(), 18);
    TestFalse(TEXT("No unassigned audible actions"), Names.Contains(NAME_None));

    FWeaponFoley Audio;
    TestTrue(TEXT("Silent at home"), Audio.Update(Slot::Knife, false, .1f).IsNone());
    TestEqual(TEXT("Enter field"), Audio.Update(Slot::Knife, true, .1f), FName("KnifeDraw"));
    TestTrue(TEXT("View changes do not redraw"), Audio.Update(Slot::Knife, true, .1f).IsNone());
    TestEqual(TEXT("Stow before draw"), Audio.Update(Slot::Launcher, true, .1f), FName("KnifeStow"));
    TestTrue(TEXT("Ignore intermediate selection"), Audio.Update(Slot::Laser, true, .05f).IsNone());
    TestEqual(TEXT("Draw final selection"), Audio.Update(Slot::Rifle, true, .08f), FName("CarbineDraw"));
    TestEqual(TEXT("Driving stows weapon"), Audio.Update(Slot::Rifle, false, .01f), FName("CarbineStow"));
    TestTrue(TEXT("Stay stowed"), Audio.Update(Slot::Rifle, false, 1.f).IsNone());
    TestEqual(TEXT("Draw on return"), Audio.Update(Slot::Rifle, true, .01f), FName("CarbineDraw"));

    TestTrue(TEXT("Last cartridge spent under held trigger"), Audio.DryClick(true));
    for (int32 Frame=0; Frame<100; ++Frame)
        TestFalse(TEXT("No automatic dry-fire chatter"), Audio.DryClick(true));
    TestTrue(TEXT("Another press produces a click"), Audio.DryClick(false));
    Audio.ResetTrigger();
    TestTrue(TEXT("A live shot re-arms the last-round click"), Audio.DryClick(true));
    return true;
}

#endif
