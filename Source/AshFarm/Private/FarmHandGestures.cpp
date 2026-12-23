#include "FarmHandGestures.h"

#include "CitySupplies.h"

struct FFarmHandClip
{
    struct FKey
    {
        double X, Y, Z, Pitch, Yaw, Roll;
        FTransform Pose() const { return FTransform(FRotator(Pitch,Yaw,Roll), FVector(X,Y,Z)); }
    };
    struct FTrack
    {
        FKey A, B, C, D;

        static FTransform Between(const FKey& From, const FKey& To, float Start, float End, float T)
        {
            FTransform Pose;
            Pose.Blend(From.Pose(), To.Pose(), FMath::SmoothStep(Start,End,T));
            return Pose;
        }

        FTransform Travel(float T, bool bBoard) const
        {
            // A is the outside handhold, C the controls. Pulling into the seat
            // loads the wrists differently from pushing back up out of it.
            if (bBoard)
                return T < .44f ? Between(A,B,.18f,.44f,T) : Between(B,C,.44f,.75f,T);
            return T < .5f ? Between(C,D,.18f,.5f,T) : Between(D,A,.5f,.77f,T);
        }

        FTransform Consume(float T) const
        {
            // Lift from the preparation pose, then work the portion at the
            // mouth. The weight envelope handles both pickup and return.
            if (T < .43f) return Between(A,B,.19f,.43f,T);
            if (T < .58f) return Between(B,C,.43f,.58f,T);
            return Between(C,D,.58f,.76f,T);
        }
    };

    FName Id;
    float Seconds;
    float Lead; // Fraction of a clip by which the left hand leads the right.
    FTrack Left, Right;
};

void FFarmHandGesture::Travel(FName Vehicle, bool bBoard)
{
    // Each row is a wrist track in camera space (X,Y,Z, pitch,yaw,roll).
    // The first track is RestL, the second is RestR. Positions refer to the
    // cuff pivot, about 8 cm behind the fingers on the controls.
    static const FFarmHandClip Trips[] = {
        // Truck 06. Pull down on the pillar, then reach across for the wheel.
        {"Truck", .95f, .13f,
            {{36,-30,  2, 25, -9,-19}, {30,-28,-14, 10,  8,-37}, {39,-16,-25,  4, 14,-12}, {43,-25,-11, 21,  2,-30}},
            {{30, 18,-19,  8,-22, 27}, {43,  7,-17, 13,-28, 12}, {39, 16,-25,  4,-14, 12}, {37, 10,-18,-11,-20, 31}}},
        // Bike. Brace on the inside bar and roll the throttle wrist over it.
        {"Bike", .76f, .10f,
            {{42,-23,-14, -9, 15,-34}, {39,-24,-25,-17, 10,-39}, {45,-24,-24, -9, 12,-27}, {36,-21,-14, 17, 15,-21}},
            {{29, 26,-28,  3,-19,  7}, {43, 25,-15, -4,-12, 40}, {45, 24,-24,-12,-12, 23}, {39, 31, -8, 23, -8, 37}}},
        // Tank. Alternate hands along the hatch rim, drop onto the levers.
        {"Tank", 1.09f, -.12f,
            {{35,-16,  4, 17, 12,-22}, {38,-20,-11,-10, 12,-35}, {37,-15,-15, 12,  8, -7}, {35,-24, -4, 24, 13,-28}},
            {{38, 21,  6, 22, -7, 18}, {36, 18,-12, -8,-12, 31}, {37, 15,-15, 12, -8,  7}, {45, 18, -8, 16,-18, 36}}},
        // VTOL. Draw the restraint down and separate onto throttle and stick.
        {"VTOL", 1.02f, .09f,
            {{31,-23,  4, 26, 23,-29}, {34,-13,-12,  5, 30,-40}, {41,-18,-15,  4, 12,-14}, {30,-11,-13, 17, 33,-35}},
            {{31, 24, -3, 22,-23, 29}, {35, 11,-14, -5,-32, 26}, {43, 10,-13, 11,-12,  7}, {32, 11,-19,  7,-28, 22}}},
        // Taxi. Right hand checks the meter before returning to the rim.
        {"Taxi", .89f, .10f,
            {{35,-28, -8, 10,-12,-10}, {32,-25,-21,  5, 18,-16}, {40,-16,-23,  6, 15,-13}, {33,-29,-19,  4, -8,-28}},
            {{33, 18,-22, 11,-23, 29}, {46, 26, -9,  0,  6, 12}, {41, 13,-21, 10,-13, 10}, {46, 21,-12, -6,  2, 18}}},
        // Police car. Keep one hand planted and pull the radio side inward.
        {"Police", .79f, -.12f,
            {{36,-27,-13,  6, -7,-24}, {43, -9,-16,  8, 21,-21}, {40,-14,-22,  8, 11,-15}, {39,-27, -8, 14, -4,-30}},
            {{39, 15,-15,  1,-20, 16}, {28, 13,-11, 24,-31,  8}, {39, 17,-24,  5,-10, 17}, {32,  9,-10, 13,-29, 14}}},
        // Sedan. A low door pull and a short sweep across the lap.
        {"Sedan", .84f, .13f,
            {{34,-30,-21, -3, -8,-33}, {29,-23,-13, 18, 11,-25}, {39,-17,-24,  6, 14,-16}, {31,-27,-25, -6, -7,-17}},
            {{38, 18,-17, 11,-19,  8}, {30,  3,-23,  0,-35, 31}, {40, 15,-23,  8,-14, 17}, {29, 10,-26,-12,-26, 29}}},
        // Bus. Climb the rail hand over hand, then span the larger wheel.
        {"Bus", 1.1f, -.17f,
            {{40,-14, -9, 12, 14,-10}, {35,-19,  4, 28, 17,-19}, {43,-18,-29,  0, 13,-24}, {39,-11,-17,  5, 22,-34}},
            {{37, 27,  5, 19, -6, 11}, {32, 25,-18,  6,-12, 21}, {43, 18,-29,  0,-13, 24}, {38, 24, -7, 17, -7, 19}}},
        // Van. Brace across the footboard and haul on the driver's grab loop.
        {"Van", .98f, .14f,
            {{30,-29, -2, 30,  3,-13}, {31,-22,-20, 13, 13,-26}, {42,-16,-30,  2, 14,-20}, {37,-28, -9, 23,  4,-21}},
            {{37, 14,-27, -7,-21, 35}, {40,  4,-12,  9,-23, 31}, {42, 16,-30,  2,-14, 20}, {34,  7,-17, -8,-20, 40}}},
        // J7. Cinch the harness, sweep out to balance, brace on touchdown.
        {"Jetpack", .74f, .05f,
            {{28,-17, -8, 24, 22,-28}, {28,-13,-25,  2, 19,-25}, {39,-25,-13, -8, 13,-32}, {46,-18,-12, 10, 20,-34}},
            {{28, 17, -8, 24,-22, 28}, {28, 13,-25,  2,-19, 25}, {39, 25,-13, -8,-13, 32}, {46, 18,-12, 10,-20, 34}}}
    };
    *this = {};
    for (const auto& Trip : Trips)
        if (Trip.Id == Vehicle)
        {
            Clip = &Trip;
            Action = bBoard ? EAction::Board : EAction::Leave;
            break;
        }
}

void FFarmHandGesture::Consume(FName Item)
{
    // CitySupplyArt::InHand centres the 25.2 cm bottle 39% of its half-height
    // above (3,-1,3). Pivot the two sips around the neck, clear of the near plane.
    auto Sip = [](double Pitch)
    {
        const FRotator Tilt(Pitch,4,-14);
        const FVector Neck(3,-1,3 + 12.6*1.39 - 2.2);
        const FVector Grip = FVector(25,0,-11) - Tilt.RotateVector(Neck);
        return FFarmHandClip::FKey{Grip.X,Grip.Y,Grip.Z,Tilt.Pitch,Tilt.Yaw,Tilt.Roll};
    };
    auto Food = [](ECitySupply Kind) { return FCitySupplyInfo::Get(Kind).Id; };
    static const FFarmHandClip Meals[] = {
        // Loosen the cap with the left hand, then tip twice.
        {Food(ECitySupply::Water), 1.36f, .08f,
            {{32, -5,-11,  7, 28,-18}, {33,-14,-15,  2, 15,-37}, {33,-17,-21,  8, 17,-24}, {34,-17,-20,  9, 18,-22}},
            {{39,  8,-30,  3,-12,  0}, Sip(87), Sip(76), Sip(96)}},
        // Pull the wrapper apart before flicking the packet up twice.
        {Food(ECitySupply::Crackers), .92f, .06f,
            {{32, -9,-13,  8, 23,-18}, {33,-21,-11, 17,  6,-34}, {35,-23,-18,  8, 11,-26}, {35,-20,-21, 11, 12,-16}},
            {{39, 10,-17,  4,-15, -7}, {32,  6,-16, 30,-23,-24}, {36,  8,-21,  9,-14,-15}, {32,  4,-16, 34,-32,-28}}},
        // Turn the apple to a fresh side between bites.
        {Food(ECitySupply::Apple), 1.05f, -.04f,
            {{33,-18,-21, 12, 13,-12}, {34,-16,-19, 15, 17,-16}, {35,-16,-20,  9, 19,-19}, {34,-18,-22, 11, 15,-16}},
            {{39, 14,-14,  0,-19, 13}, {32,  3,-18, 26,-13, -7}, {37,  9,-17, 14,-38,  8}, {33,  5,-18, 31,-33,-16}}},
        // Hold the loaf lengthwise at both ends and tear away from the crust.
        {Food(ECitySupply::Bread), 1.12f, .02f,
            {{31, -9,-16, 14, 24,-24}, {26,-12,-15, 11, 20,-17}, {27,-15,-16, 15, 22,-25}, {34,-18,-21,  7, 15,-29}},
            {{38,  7,-17,  5,-12, -4}, {31,  6,-17, 18,-24,  3}, {33,  9,-17, 25,-31,  7}, {39, 15,-19,  9,-11, 20}}},
        // Support the rice pouch from underneath as the top tips inward.
        {Food(ECitySupply::Rice), 1.23f, -.03f,
            {{33, -9,-23, 13, 25,-37}, {31,-11,-19, 13, 26,-29}, {31,-10,-17, 12, 23,-37}, {33,-11,-22,  8, 19,-31}},
            {{41,  8,-24,  6, -8, -5}, {39,  6,-23, 38,  2,-17}, {40,  6,-19, 61,  7,-21}, {41,  7,-23, 29, -6,-12}}},
        // Angle the greens out to the right for two short nibbles.
        {Food(ECitySupply::Carrot), .88f, .03f,
            {{34,-14,-16, 11, 18,-21}, {34,-17,-19, 12, 14,-17}, {34,-16,-20,  9, 17,-23}, {33,-18,-22, 13, 11,-19}},
            {{40,  9,-22,  4,-21, 17}, {30,  1,-17, 20,-24, 57}, {34,  6,-21, 11,-27, 42}, {30,  0,-16, 23,-19, 63}}},
        // Cup the large head with both hands and peel down on the left.
        {Food(ECitySupply::Cabbage), 1.14f, .02f,
            {{32,-10,-20, 10, 26,-24}, {26,-14,-17,  9, 22,-15}, {27,-16,-23, -5, 19,-34}, {32,-21,-25, -9, 17,-26}},
            {{40,  7,-22,  1,-16, -4}, {34,  3,-20, 21,-11, -7}, {34,  5,-20, 31,-20, 12}, {37, 11,-22, 16,-16, 24}}},
        // Roll the potato up in one palm and draw it straight down.
        {Food(ECitySupply::Potato), .84f, -.06f,
            {{33,-16,-21, 11, 11,-15}, {33,-11,-21, 10, 24,-30}, {32,-15,-22,  9, 18,-20}, {33,-18,-23,  7, 15,-16}},
            {{38, 11,-22, 10,-14,-39}, {31,  5,-17, 22,-13,-18}, {30,  2,-17, 26,-21, 11}, {34,  6,-24, 10,-24, 22}}},
        // Rotate the vertical cob horizontally and feed it across both palms.
        {Food(ECitySupply::Corn), 1.18f, 0.f,
            {{31, -8,-16,  9, 24,-16}, {26,-11,-14,  9, 21,-14}, {26,-14,-14, 11, 21,-18}, {26,-17,-15, 12, 22,-21}},
            {{39, 13,-21,  8,-16,-28}, {33, 12,-15, 21,-21,-76}, {33,  9,-14, 26,-19,-82}, {33,  6,-15, 29,-18,-79}}},
        // Turn the beet by its crown and catch it underneath with the left hand.
        {Food(ECitySupply::Beet), 1.02f, .06f,
            {{32,-10,-13, 17, 25,-26}, {29,-14,-16,  6, 23,-33}, {29,-16,-18, 14, 25,-31}, {31,-15,-22,  5, 21,-27}},
            {{39,  8,-21,  0,-15,-15}, {34,  2,-18, 25,-11, 26}, {31,  1,-17, 18,-19, 44}, {38, 10,-20,  6,-22, 37}}}
    };
    static_assert(UE_ARRAY_COUNT(Meals) == FCitySupplyInfo::FoodSlots);
    *this = {};
    for (const auto& Meal : Meals)
        if (Meal.Id == Item)
        {
            Clip = &Meal;
            Action = EAction::Consume;
            break;
        }
}

void FFarmHandGesture::Advance(float Seconds)
{
    if (!Clip || Seconds <= 0.f) return;
    const float Duration = Action == EAction::Leave ? Clip->Seconds * .91f : Clip->Seconds;
    Phase += Seconds / Duration;
    if (Phase >= 1.f) *this = {};
}

FName FFarmHandGesture::Provision() const
{
    return Clip && Action == EAction::Consume ? Clip->Id : NAME_None;
}

FFarmHandPose FFarmHandGesture::Sample() const
{
    if (!Clip) return {};
    const float Offset = Clip->Lead * (Action == EAction::Leave ? -.5f : .5f);
    auto Hand = [this](const FFarmHandClip::FTrack& Track, float T)
    {
        return Action == EAction::Consume ? Track.Consume(T) : Track.Travel(T, Action == EAction::Board);
    };
    // Return continuously to the live controller pose even if it moved during playback.
    const float Weight = FMath::SmoothStep(0.f,.22f,Phase) * (1.f-FMath::SmoothStep(.77f,1.f,Phase));
    return {Hand(Clip->Left, Phase+Offset), Hand(Clip->Right, Phase-Offset), Weight};
}
