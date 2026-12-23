#include "PlayerFoley.h"

#include "AshFarmFoley.h"
#include "Components/AudioComponent.h"
#include "FarmPlayerController.h"
#include "FootSurface.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"

void FBootRhythm::Stop()
{
    Phase = .56f;
}

bool FBootRhythm::Contact(float Seconds, float Speed, bool Sprinting, bool Crouched)
{
    if (Seconds <= 0.f) return false;
    Quiet = FMath::Max(0.f, Quiet - Seconds);
    if (Speed < 12.f)
    {
        Stop();
        return false;
    }
    // A full first-person stride takes two contacts. At 320 and 900 cm/s
    // these rates follow the existing walk and sprint hand-sway cycles.
    const float Length = Crouched ? 110.f : Sprinting
        ? FMath::GetMappedRangeValueClamped(FVector2f(320,900), FVector2f(145,268), Speed)
        : FMath::Clamp(62.f + Speed * .26f, 85.f, 200.f);
    Phase += Speed * Seconds / Length;
    if (Phase < 1.f || Quiet > 0.f) return false;
    // Do not catch up missed audio frames as a burst after a stall.
    Phase = FMath::Frac(Phase);
    Quiet = .18f;
    return true;
}

int32 FBootRhythm::NextTake()
{
    static constexpr int32 Pattern[] = {0,1,2,0,2,1,0,1,2,1};
    const int32 Result = Pattern[Step];
    Step = (Step + 1) % UE_ARRAY_COUNT(Pattern);
    return Result;
}

void FPlayerFoley::Hush()
{
    if (auto* Active = Voice.Get()) Active->FadeOut(.06f,0.f);
    Voice.Reset();
}

void FPlayerFoley::Reset()
{
    Hush();
    Boots = {};
    Effort = Rest = 0.f;
    Low = false;
}

void FPlayerFoley::TakeOff(const UObject* Context, bool Vault)
{
    Hush();
    Boots.Stop();
    Rest = 1.f;
    UAshFarmFoley::Play(Context, Vault ? "VaultGrip" : "JumpOff", Vault ? .52f : .40f);
}

void FPlayerFoley::Injured(const UObject* Context, float Damage, bool Down, bool Physical)
{
    Hush();
    Rest = 1.6f;
    if (Down)
    {
        Effort = 0.f;
        Voice = UAshFarmFoley::Play(Context,"Downed",.62f);
        return;
    }
    // The impact comes from the actual attack or fall. Hunger and thirst
    // produce a quieter vocal reaction without a simulated strike.
    const bool Heavy = Physical && Damage >= 25.f;
    const FName Cue = Heavy ? "HurtHeavy" : AlternatePain ? "HurtB" : "HurtA";
    if (!Heavy) AlternatePain = !AlternatePain;
    Voice = UAshFarmFoley::Play(Context,Cue,Physical ? .54f : .26f);
}

void FPlayerFoley::Update(const AFarmPlayerController& PC, float Seconds, float StaminaFraction)
{
    Rest = FMath::Max(0.f,Rest-Seconds);
    const auto* Character = PC.GetCharacter();
    const auto* Move = Character ? Character->GetCharacterMovement() : nullptr;
    if (!Move || PC.IsDriving() || PC.IsJetpackActive() || PC.IsVaulting())
    {
        if (Effort > 0.f && Rest > 2.f) Hush();
        Boots.Stop();
        Low = false;
        Effort = 0.f;
        return;
    }
    if (!Move->IsMovingOnGround())
    {
        Boots.Stop();
        return;
    }

    // Actual capsule state prevents stand-up sounds under low ceilings.
    const bool Crouching = Move->IsCrouching();
    if (Low != Crouching)
    {
        Low = Crouching;
        UAshFarmFoley::Play(&PC,Low ? "CrouchDown" : "StandUp",.25f);
    }

    // Head tracking, camera bob, respawns and moving platforms do not count.
    const float Speed = float(Move->Velocity.Size2D());
    const bool Fast = !Low && PC.IsSprinting() && Speed > 155.f;
    if (Boots.Contact(Seconds,Speed,Fast,Low))
    {
        static const TCHAR* Surfaces[] = {TEXT("Hard"),TEXT("Dirt"),TEXT("Wood"),TEXT("Metal")};
        const auto Floor = AshFoot::Surface(Move->CurrentFloor.HitResult);
        const int32 Take = Boots.NextTake();
        const TCHAR* Gait = Low ? TEXT("Sneak") : Fast ? TEXT("Run") : TEXT("Walk");
        const FName Cue(*FString::Printf(TEXT("%s%s%c"),Gait,Surfaces[int32(Floor)],'A'+Take));
        const float Intensity = FMath::Clamp(Speed / 180.f,.55f,1.f);
        UAshFarmFoley::Play(&PC,Cue,(Low ? .21f : Fast ? .46f : .35f)*Intensity);
    }

    Effort = FMath::Clamp(Effort + (Fast ? Seconds : -2.f * Seconds),0.f,7.f);
    if (Rest <= 0.f && (Effort >= 4.5f || (StaminaFraction < .22f && Effort > 0.f)))
    {
        Voice = UAshFarmFoley::Play(&PC,AlternateBreath ? "WindedB" : "WindedA",
            FMath::Lerp(.36f,.18f,StaminaFraction));
        AlternateBreath = !AlternateBreath;
        Rest = 2.8f + StaminaFraction * 2.f;
    }
}
