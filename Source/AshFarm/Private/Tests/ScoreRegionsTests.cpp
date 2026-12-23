#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "../ScoreRegions.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAshScoreRegionsTest, "AshFarm.Audio.ScoreRegions",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAshScoreRegionsTest::RunTest(const FString& Parameters)
{
    const auto Check = [this](const TCHAR* Name, FVector Place, float City, float Basin)
    {
        const AshScore::FBlend Weights = AshScore::Mix(Place);
        TestTrue(Name, FMath::IsNearlyEqual(Weights.City, City, .0001f) &&
            FMath::IsNearlyEqual(Weights.Basin, Basin, .0001f));
    };
    Check(TEXT("Farm inside Brooklyn"), {0,0,100}, 0,0);
    Check(TEXT("Flight above protected driveway"), {-11000,0,9000}, 0,0);
    Check(TEXT("Downtown crossing"), {58000,-52800,103}, 1,0);
    Check(TEXT("Above Downtown"), {58000,-52800,25000}, 1,0);
    Check(TEXT("Brooklyn upper landing"), {60906,18076,458}, 1,0);
    Check(TEXT("Queens"), {82000,57600,100}, 1,0);
    Check(TEXT("Bronx"), {170000,0,100}, 1,0);
    Check(TEXT("Brooklyn Bridge"), {50000,-21600,580}, 1,0);
    Check(TEXT("Battery Tunnel"), {46000,-21600,-820}, 1,0);
    Check(TEXT("Old Basin sanctuary"), {-58000,8400,-9320}, 0,1);
    Check(TEXT("Regent from the air"), {-72709,21329,25000}, 0,1);
    Check(TEXT("Basin rim"), {-114750,21000,10}, 0,.5f);
    Check(TEXT("Beyond the city"), {260000,-62400,0}, 0,0);

    Check(TEXT("04 crest"), {-30000,4800,0}, 1,0);
    Check(TEXT("04 midpoint"), {-42500,4800,-4500}, .5f,.5f);
    Check(TEXT("04 foot"), {-55000,4800,-9309}, 0,1);
    float Previous = 0.f;
    for (int32 X=-56000; X<=-18000; X+=250)
    {
        const auto W = AshScore::Mix(FVector(X,4800,0));
        if (W.City < Previous || W.City > 1.f || !FMath::IsNearlyEqual(W.City + W.Basin, 1.f, .0001f))
        {
            AddError(FString::Printf(TEXT("Route 04 discontinuity at X=%d"), X));
            return false;
        }
        Previous = W.City;
    }
    return true;
}
#endif
