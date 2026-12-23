#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "../RoverSound.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRoverSoundTest,"AshFarm.Audio.RoverSound",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRoverSoundTest::RunTest(const FString& Parameters)
{
    using namespace RoverSound;
    TSet<FName> Sounds;
    for (EGreylineDrive Model : {EGreylineDrive::Truck, EGreylineDrive::Bike, EGreylineDrive::Tank,
             EGreylineDrive::VTOL, EGreylineDrive::Taxi, EGreylineDrive::Police, EGreylineDrive::Sedan,
             EGreylineDrive::Bus, EGreylineDrive::Van})
    {
        const FBank& Engine = Bank(Model);
        for (const FName& Cue : {Engine.Start, Engine.Loop, Engine.Boost, Engine.Stop})
        {
            TestFalse(TEXT("Vehicle cue assigned"),Cue.IsNone());
            Sounds.Add(Cue);
        }
        TestTrue(TEXT("Loop has pitch and amplitude headroom"),
            Engine.Idle>0.f && Engine.Idle<Engine.Redline && Engine.Volume>0.f && Engine.Volume<1.f);
    }
    TestEqual(TEXT("Nine distinct four-part engines"),Sounds.Num(),36);
    TestTrue(TEXT("Accelerate"),Demand(1,15,0,0,0,false,false)==1);
    TestTrue(TEXT("Reverse"),Demand(-1,-55,-40,0,0,false,false)==1);
    TestTrue(TEXT("Take off"),Demand(0,0,0,60,0,false,false)==1);
    TestTrue(TEXT("Touch nitro"),Demand(1,900,850,0,0,true,false)==2);
    TestTrue(TEXT("Quiet at constant speed"),Demand(1,900,900,0,0,false,false)==0);
    TestTrue(TEXT("Brake through forward motion"),Demand(-1,500,600,0,0,false,false)==0);
    TestTrue(TEXT("No repeated surge against wall"),Demand(1,0,0,0,0,true,false)==0);
    TestTrue(TEXT("No surge on disabled hull"),Demand(1,500,400,0,0,true,true)==0);
    TestTrue(TEXT("Ignore stick drift"),Demand(.05f,20,10,0,0,false,false)==0);
    const float Normal=Revs(1.f,1.f,0.f,false);
    TestTrue(TEXT("Cruise above coast"),Normal>Revs(1.f,0.f,0.f,false));
    TestTrue(TEXT("Boost raises cruise pitch"),Normal<Revs(1.f,1.f,0.f,true));
    TestTrue(TEXT("Loud but bounded full boost"),Revs(1.7f,1.f,0.f,true)==1.f);
    TestTrue(TEXT("Tank pivot and VTOL hover rev above idle"),Revs(0.f,0.f,.3f,false)>0.f);
    return true;
}
#endif
