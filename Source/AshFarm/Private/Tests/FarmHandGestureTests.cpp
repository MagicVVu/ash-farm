#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "CitySupplies.h"
#include "FarmHandGestures.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFarmHandGestureTest, "AshFarm.VR.HandGestures",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFarmHandGestureTest::RunTest(const FString& Parameters)
{
    TArray<FFarmHandPose> Midpoints;
    auto Check = [this,&Midpoints](FFarmHandGesture Clip, const FString& Label, FName Item)
    {
        if (!TestTrue(Label + TEXT(" starts"), Clip.Active())) return;
        TestEqual(Label + TEXT(" starts at tracked pose"), Clip.Sample().Weight, 0.f);
        FFarmHandGesture SingleStep = Clip;
        SingleStep.Advance(.4f);
        const FFarmHandPose Mid = SingleStep.Sample();
        TestTrue(Label + TEXT(" reaches both targets"), Mid.Weight > .99f);
        for (const auto& Previous : Midpoints)
            TestFalse(Label + TEXT(" has a distinct motion"),
                Previous.Left.Equals(Mid.Left,.1) && Previous.Right.Equals(Mid.Right,.1));
        Midpoints.Add(Mid);

        bool bValid = true;
        const FFarmHandPose Start = Clip.Sample();
        double LeftTravel = 0., RightTravel = 0.;
        for (int32 Frame = 0; Clip.Active() && Frame < 180; ++Frame)
        {
            const FFarmHandPose P = Clip.Sample();
            bValid &= P.Left.IsValid() && P.Right.IsValid() && P.Weight >= 0.f && P.Weight <= 1.f
                && P.Left.GetLocation().X > 22. && P.Right.GetLocation().X > 22. && Clip.Provision() == Item;
            LeftTravel = FMath::Max(LeftTravel, FVector::Dist(Start.Left.GetLocation(),P.Left.GetLocation()));
            RightTravel = FMath::Max(RightTravel, FVector::Dist(Start.Right.GetLocation(),P.Right.GetLocation()));
            if (Frame == 36)
                TestTrue(Label + TEXT(" frame independent"), Mid.Left.Equals(P.Left,.001) && Mid.Right.Equals(P.Right,.001));
            Clip.Advance(1.f/90.f);
        }
        TestTrue(Label + TEXT(" keeps pivots ahead of near plane and correct item"), bValid);
        TestTrue(Label + TEXT(" animates both hands"), LeftTravel > 1. && RightTravel > 1.);
        TestTrue(Label + TEXT(" returns control"), !Clip.Active() && Clip.Provision().IsNone() && Clip.Sample().Weight == 0.f);
    };

    FFarmHandGesture Gesture;
    for (FName Vehicle : TArray<FName>{"Truck","Bike","Tank","VTOL","Taxi","Police","Sedan","Bus","Van","Jetpack"})
    {
        Gesture.Travel(Vehicle,true);
        Check(Gesture, Vehicle.ToString() + TEXT(" board"), NAME_None);
        Gesture.Travel(Vehicle,false);
        Check(Gesture, Vehicle.ToString() + TEXT(" exit"), NAME_None);
    }
    for (int32 I = 0; I < FCitySupplyInfo::FoodSlots; ++I)
    {
        const FName Item = FCitySupplyInfo::Food(I).Id;
        Gesture.Consume(Item);
        Check(Gesture, Item.ToString(), Item);
    }

    Gesture.Consume("Water");
    TestFalse(TEXT("Bottle starts capped"), Gesture.BottleOpen());
    Gesture.Advance(.65f);
    TestTrue(TEXT("Cap removed during sip"), Gesture.BottleOpen());
    const FTransform Drink = Gesture.Sample().Right;
    TestTrue(TEXT("Tilt the bottle toward the mouth"), Drink.GetUnitAxis(EAxis::Z).X < -.9);
    // The open rim is 23 cm from the base, 2.2 cm below the top of the cap.
    TestTrue(TEXT("Bottle neck remains visible below centre"),
        Drink.TransformPosition(FVector(3,-1,18.314)).Equals(FVector(25,0,-11),.3));
    Gesture.Advance(.53f);
    TestFalse(TEXT("Bottle recapped on return"), Gesture.BottleOpen());
    Gesture.Travel("Bike", true);
    TestTrue(TEXT("Mounting interrupts the sip"), Gesture.Active() && Gesture.Provision().IsNone());
    Gesture.Consume("Medkit");
    TestFalse(TEXT("Non-food cannot start a meal"), Gesture.Active());
    Gesture.Travel(NAME_None,false);
    TestFalse(TEXT("No seat means no exit motion"), Gesture.Active());
    return true;
}

#endif
