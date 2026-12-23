#if WITH_DEV_AUTOMATION_TESTS

#include "PlayerFoley.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAshBootRhythm, "AshFarm.Audio.BootRhythm",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAshBootRhythm::RunTest(const FString& Parameters)
{
    auto Steps = [](float Speed, bool Sprint, bool Crouch, int32 Frames)
    {
        FBootRhythm Rhythm;
        int32 Count = 0;
        for (int32 Frame=0; Frame<Frames*10; ++Frame)
            Count += Rhythm.Contact(1.f/Frames,Speed,Sprint,Crouch);
        return Count;
    };
    TestEqual(TEXT("No drift"),Steps(4,false,false,60),0);
    TestEqual(TEXT("Walk"),Steps(320,false,false,60),22);
    TestEqual(TEXT("Sprint"),Steps(900,true,false,60),34);
    TestEqual(TEXT("Crouch"),Steps(155,false,true,60),14);
    TestEqual(TEXT("Frame independence"),Steps(320,false,false,30),Steps(320,false,false,120));
    TestTrue(TEXT("VR sprint quicker than walking"),Steps(425,true,false,72)>Steps(185,false,false,72));
    FBootRhythm Rhythm;
    TestTrue(TEXT("Long frame plays one contact"),Rhythm.Contact(1.f,900,true,false));
    TestFalse(TEXT("No delayed burst"),Rhythm.Contact(.02f,900,true,false));
    TestFalse(TEXT("A pause never advances the step"),Rhythm.Contact(0.f,900,true,false));
    int32 Previous = -1;
    TSet<int32> Variants;
    for (int32 i=0; i<32; ++i)
    {
        const int32 Next = Rhythm.NextTake();
        TestTrue(TEXT("No repeated foot"),Next != Previous);
        Variants.Add(Next);
        Previous = Next;
    }
    TestEqual(TEXT("Three boot takes"),Variants.Num(),3);
    return true;
}
#endif
