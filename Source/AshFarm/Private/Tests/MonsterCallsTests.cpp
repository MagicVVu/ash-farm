#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "../MonsterCalls.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAshMonsterCallsTest, "AshFarm.Audio.MonsterCalls",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAshMonsterCallsTest::RunTest(const FString& Parameters)
{
    using namespace AshCalls;
    FRandomStream Random(321);
    AshCalls::FMemory Voice;
    TestTrue(TEXT("Quiet on spawn"), Voice.Update(0., false, Random)==ECue::None);
    TestTrue(TEXT("Sees player"), Voice.Update(1., true, Random)==ECue::Alert);
    TestTrue(TEXT("Break in sight"), Voice.Update(3., false, Random)==ECue::None);
    TestTrue(TEXT("Short interruption"), Voice.Update(6., true, Random)==ECue::None);
    TestTrue(TEXT("Reacquisition"), Voice.Update(13., true, Random)==ECue::Alert);
    int32 Roars=0;
    for (int32 T=14; T<=110; ++T)
    {
        const ECue Cue = Voice.Update(T,true,Random);
        TestTrue(TEXT("No repeat detection"), Cue!=ECue::Alert);
        if (Cue==ECue::Roar) ++Roars;
    }
    TestTrue(TEXT("Varied, bounded calls during pursuit"), Roars>=3 && Roars<=6);
    TestTrue(TEXT("No overdue call on waking"), Voice.Update(300.,false,Random)==ECue::None);
    FBudget Crowd;
    int32 Alerts=0;
    for (int32 I=0; I<336; ++I) Alerts += Crowd.Allow(ECue::Alert,10.) ? 1 : 0;
    TestEqual(TEXT("One warning for a crowd"), Alerts,1);
    TestFalse(TEXT("Suppress competing idle call"), Crowd.Allow(ECue::Roar,11.));
    TestTrue(TEXT("First kill audible"), Crowd.Allow(ECue::Death,11.));
    TestFalse(TEXT("Simultaneous deaths share a cry"), Crowd.Allow(ECue::Death,11.1));
    TestTrue(TEXT("Next hit after cooldown"), Crowd.Allow(ECue::Death,11.4));
    TestTrue(TEXT("Roar after warning"), Crowd.Allow(ECue::Roar,12.1));
    TestFalse(TEXT("Crowd roar cooldown"), Crowd.Allow(ECue::Roar,17.));
    return true;
}
#endif
