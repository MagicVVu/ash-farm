#pragma once

#include "CoreMinimal.h"

class AFarmPlayerController;
class UAudioComponent;

// Advance one local player's boots using distance travelled by CharacterMovement.
// The same gait continues across camera changes, including the first-person view.
struct FBootRhythm
{
    bool Contact(float Seconds, float Speed, bool Sprinting, bool Crouched);
    void Stop();
    int32 NextTake();

private:
    float Phase = .56f;
    float Quiet = 0.f;
    int32 Step = 0;
};

struct FPlayerFoley
{
    void Update(const AFarmPlayerController& PC, float Seconds, float StaminaFraction);
    void TakeOff(const UObject* Context, bool Vault);
    void Injured(const UObject* Context, float Damage, bool Down, bool Physical);
    void Reset();

private:
    void Hush();
    FBootRhythm Boots;
    TWeakObjectPtr<UAudioComponent> Voice;
    float Effort = 0.f;
    float Rest = 0.f;
    bool Low = false;
    bool AlternatePain = false;
    bool AlternateBreath = false;
};
