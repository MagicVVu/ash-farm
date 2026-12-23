#pragma once

#include "CoreMinimal.h"

struct FFarmHandClip;

// Mesh pivots in camera space, in centimetres. Use RestL and RestR for
// travel, RestL and GripR (with its provision attached) for meals.
struct FFarmHandPose
{
    FTransform Left = FTransform::Identity;
    FTransform Right = FTransform::Identity;
    float Weight = 0.f;
};

// Cosmetic playback only. Start after the corresponding gameplay action succeeds.
struct ASHFARM_API FFarmHandGesture
{
    void Travel(FName Vehicle, bool bBoard); // GetVehicleType() or Jetpack
    void Consume(FName Item);
    void Advance(float Seconds);
    bool Active() const { return Clip != nullptr; }
    FName Provision() const;
    bool BottleOpen() const { return Provision()=="Water" && Phase>.18f && Phase<.84f; }
    FFarmHandPose Sample() const;

private:
    enum class EAction : uint8 { Board, Leave, Consume };
    EAction Action = EAction::Board;
    const FFarmHandClip* Clip = nullptr;
    float Phase = 0.f;
};
