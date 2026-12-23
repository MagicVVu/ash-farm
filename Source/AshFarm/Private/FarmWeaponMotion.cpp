#include "FarmWeaponMotion.h"

const FFieldGunPose& FFarmWeaponMotion::Profile(EFieldWeapon Weapon)
{
    // Grip sockets, eye relief / raise time, support hand, draw and return arcs,
    // then degrees of rise, rearward travel, settling time and Touch pulse.
    static const FFieldGunPose Poses[] = {
        {{0,0,0}, {0,0,0}, 0,0,0, .21f,.18f, {-13,18,-30}, {18,42,66}, 0,0,0,0,0},
        {{65,0,10}, {5,0,17}, 33,.22f,27, .32f,.24f, {-8,11,-39}, {-35,5,24}, 2.2f,1.85f,.138f,.40f,.045f},
        {{58,0,14}, {5,-11,16}, 31,.33f,30, .46f,.37f, {-10,28,-34}, {21,28,31}, 3.5f,3.1f,.245f,.79f,.095f},
        {{61,0,11}, {3.96,0,20}, 36,.26f,28, .37f,.31f, {-16,-14,-35}, {-14,-25,-33}, .87f,.79f,.085f,.22f,.03f},
        {{23,0,8}, {0,0,12}, 43,.17f,0, .255f,.20f, {-20,19,-42}, {-62,18,-17}, 5.4f,2.45f,.215f,.68f,.072f},
    };
    static_assert(UE_ARRAY_COUNT(Poses) == int32(EFieldWeapon::DesertEagle)+1);
    return Poses[int32(Weapon)];
}

void FFarmWeaponMotion::Advance(int32 Requested, float Dt)
{
    Age = FMath::Min(1.f, Age + Dt);
    if (Visible != INDEX_NONE && Visible != Requested)
    {
        bLowering = true;
        const float Duration = Profile(EFieldWeapon(Visible)).StowSeconds;
        const float Remaining = Raised * Duration - Dt;
        Raised = FMath::Max(0.f, Remaining / Duration);
        if (Remaining > 0.f) return;
        Dt = -Remaining;
        Visible = INDEX_NONE;
        Age = 1.f;
    }
    bLowering = false;
    if (Requested == INDEX_NONE) return;
    Visible = Requested;
    Raised = FMath::Min(1.f, Raised + Dt / Profile(EFieldWeapon(Visible)).DrawSeconds);
}

void FFarmWeaponMotion::Fired(EFieldWeapon Weapon)
{
    // A quick trigger press finishes the presentation immediately. Never play
    // a new weapon's flash on the one being returned to the sling.
    Visible = int32(Weapon);
    Raised = 1.f;
    bLowering = false;
    Age = 0.f;
}

float FFarmWeaponMotion::Kick() const
{
    if (Visible == INDEX_NONE) return 0.f;
    const float Duration = Profile(EFieldWeapon(Visible)).Recovery;
    if (Age >= Duration) return 0.f;
    const float Phase = Age / Duration;
    return FMath::Square(1.f-Phase) * (.84f + .16f*FMath::Cos(Phase*2.f*UE_PI));
}

FTransform FFarmWeaponMotion::Offset(float SightAlpha) const
{
    if (Visible == INDEX_NONE) return FTransform::Identity;
    const auto& P = Profile(EFieldWeapon(Visible));
    const float Down = 1.f - FMath::SmoothStep(0.f,1.f,Raised);
    const float Arc = 4.f*Down*(1.f-Down);
    FVector Position = P.Stowed*Down;
    FRotator Rotation = P.Cant*Down;
    // Clear the holster before swinging in. Relax the wrist first on return.
    Position.X += Arc*(bLowering ? -4. : 5.);
    Position.Z += Arc*(bLowering ? -3. : 2.);
    Rotation.Roll += Arc*(bLowering ? -11. : 8.);
    const float Impulse = Kick();
    Position.X -= P.Travel*Impulse*(1.f-.6f*SightAlpha);
    Rotation.Pitch += P.Rise*Impulse*(1.f-.86f*SightAlpha);
    Rotation.Roll += P.Rise*Impulse*.22f;
    if (Visible == int32(EFieldWeapon::Knife) && Age < .44f)
    {
        const float Cut = FMath::Square(FMath::Sin(UE_PI*FMath::Pow(Age/.44f,.67f)));
        Position += FVector(16,-24,5)*Cut;
        Rotation += FRotator(-39,-28,61)*Cut;
    }
    return FTransform(Rotation,Position);
}

FFarmReload FFarmReload::Sample(EFieldWeapon Weapon, float T)
{
    FFarmReload Pose;
    const auto Ramp = [T](float A, float B) { return FMath::SmoothStep(A,B,T); };
    const float Hold = Ramp(0,.2f) - Ramp(.79f,1);
    const float Pull = Ramp(.18f,.43f) - Ramp(.52f,.73f);
    const float Tap = Ramp(.70f,.76f) - Ramp(.76f,.84f);
    Pose.Reach = Ramp(0,.16f) - Ramp(.82f,1);
    FVector Hand;
    switch (Weapon)
    {
    case EFieldWeapon::Rifle:
    case EFieldWeapon::DesertEagle:
    {
        const bool Pistol = Weapon == EFieldWeapon::DesertEagle;
        Pose.Grip = FTransform(FRotator(Pistol?20:12,-16,Pistol?48:35)*Hold,
            FVector(2,-5,10)*Hold + FVector(-1,0,1.4)*Tap);
        const FVector Well = Pistol ? FVector(0,0,-1.6) : FVector(13,0,-.5);
        const FVector Out = Pistol ? FVector(-3,-10,-14) : FVector(4,-10,-19);
        const FVector Magazine = Well + Out*Pull;
        Pose.Payload = FTransform(FRotator(-11,0,-14)*Pull,Magazine);
        Hand = Magazine + FVector(0,-1,Pistol?-5:-4);
        Pose.bVisible = true;
        // Push the base home, then rack the slide / charge the receiver.
        const float Rack = Ramp(.75f,.82f)-Ramp(.88f,.96f);
        const float Back = Ramp(.82f,.865f)-Ramp(.865f,.915f);
        Hand = FMath::Lerp(Hand,FVector((Pistol?1.:10.)-5.*Back,-5,Pistol?8:10),Rack);
        Pose.Reach = Ramp(0,.16f) - Ramp(.9f,1);
        break;
    }
    case EFieldWeapon::Launcher:
    {
        // Move the breech clear of the shoulder. Bring a round up on the
        // left, line up with the tube, then feed it axially into the bore.
        Pose.Grip = FTransform(FRotator(-8,28,14)*Hold,FVector(20,-9,5)*Hold);
        const float Lift = Ramp(.19f,.51f);
        const float Feed = Ramp(.53f,.81f);
        const FVector Round = FMath::Lerp(FVector(-17,-20,-17),FVector(-29,0,14),Lift)
            + FVector(27,0,0)*Feed;
        Pose.Payload = FTransform(FRotator(40,-18,0)*(1.f-Lift),Round);
        Pose.bVisible = T>.18f && T<.81f;
        Hand = Round + FVector(-6.-14.*Feed,-4,-3);
        break;
    }
    case EFieldWeapon::Laser:
    {
        Pose.Grip = FTransform(FRotator(6,9,-29)*Hold,FVector(-1,-6,4)*Hold);
        const FVector Cell(12,-9.*Pull,7.8-14.*Pull);
        Pose.Payload = FTransform(FRotator(0,0,90*Pull),Cell);
        Pose.bVisible = true;
        Hand = Cell + FVector(0,-3,-1);
        break;
    }
    default: return {};
    }
    Pose.Left = FTransform(Pose.Payload.GetRotation(),Hand);
    return Pose;
}
