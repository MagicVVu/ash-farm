#include "FarmDisaster.h"
#include "Farmstead.h"

#include "AshFarmInventorySubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FarmBuilding.h"
#include "FarmEventSubsystem.h"
#include "FarmSeason.h"
#include "GreenhouseCoverComponent.h"
#include "HandPump.h"
#include "PlantBed.h"

namespace FarmDisasters
{
    const FName AcidRain(TEXT("AcidRain"));
    const FName Sandstorm(TEXT("Sandstorm"));
    const FName Radiation(TEXT("Radiation"));

    // Effects are values. Facilities only know how to handle an impact and an exposure.
    struct FEffect
    {
        float Damage;
        float GrowthPenalty;
        const TCHAR* Name;

        static TOptional<FEffect> Create(FName Type, float Acid, float Sand, float Rays)
        {
            if (Type == AcidRain) return FEffect{Acid, 0.f, TEXT("Acid Rain")};
            if (Type == Sandstorm) return FEffect{Sand, 0.f, TEXT("Sandstorm")};
            if (Type == Radiation) return FEffect{Rays, .5f, TEXT("Radiation")};
            return {};
        }
    };

    void Publish(UObject* Source, FGameplayTag Tag, FName Type, float Before, float After)
    {
        if (!IsValid(Source) || !Source->GetWorld()) return;
        if (auto* Bus = Source->GetWorld()->GetSubsystem<UFarmEventSubsystem>())
        {
            FFarmEvent Event;
            Event.Tag = Tag;
            Event.Source = Source;
            Event.ItemId = Type;
            Event.PreviousValue = Before;
            Event.Value = After;
            if (const auto* Bed = Cast<APlantBed>(Source)) Event.BedId = Bed->BedID;
            Bus->Publish(Event);
        }
    }

    TArray<FVector> ShelterSites(UWorld* World)
    {
        const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(TEXT("Farm.Building.Shelter"));
        TArray<FVector> Sites;
        for (TActorIterator<AFarmBuilding> It(World); It; ++It)
        {
            const auto* Health = It->FindComponentByClass<UDurabilityComponent>();
            if (!It->IsActorBeingDestroyed() && It->GetBuildingType().MatchesTag(Tag)
                && Health && Health->GetDurability() > 0.f)
                Sites.Add(It->GetActorLocation());
        }
        return Sites;
    }

    float Exposure(AActor* Target, FName Type, const TArray<FVector>& Shelters, float Radius)
    {
        const auto* Protection = Target->FindComponentByClass<UFarmProtectionComponent>();
        if (!Protection) return 1.f;
        const bool bCovered = !Target->IsA<AFarmBuilding>() && Radius > 0.f &&
            Shelters.ContainsByPredicate([Target, Radius](const FVector& Location)
            {
                FVector Delta=(Location-Target->GetActorLocation()).GetAbs();
                if (Target->ActorHasTag("ProductionField"))
                    Delta=(Delta-Farmstead::WorkingExtent(Target)).ComponentMax(FVector::ZeroVector);
                return Delta.SizeSquared2D() <= FMath::Square(Radius);
            });
        return Protection->Multiplier(Type, bCovered);
    }
}

float UDurabilityComponent::GetDurability() const
{
    if (const auto* Pump = Cast<AHandPump>(GetOwner())) return Pump->GetDurability();
    return Health;
}

bool UDurabilityComponent::SetHealth(float Value, FName Reason, UAshFarmInventorySubsystem* RepairStock)
{
    const float Before = GetDurability();
    const float After = FMath::Clamp(Value, 0.f, 100.f);
    if (Before == After) return false;
    AActor* Owner = GetOwner();
    auto* Pump = Cast<AHandPump>(Owner);
    auto Assign = [this, Pump](float Amount)
    {
        if (Pump) Pump->AssignDurability(Amount);
        else Health = Amount;
    };
    // Inventory broadcasts synchronously. Listeners must see the final health and
    // charge together. A failed single-unit removal emits nothing, so revert silently.
    Assign(After);
    if (RepairStock && RepairStock->RemoveResource(TEXT("Materials"), 1) != 1)
    {
        Assign(Before);
        return false;
    }
    if (IsValid(Pump)) Pump->AnnounceDurability(Before, After);
    if (IsValid(Owner) && !Owner->IsActorBeingDestroyed())
        FarmDisasters::Publish(Owner, FarmEvents::FacilityDurabilityChanged(), Reason, Before, After);
    return true;
}

UFarmProtectionComponent::UFarmProtectionComponent()
{
    GreenhouseFactors.Add(FarmDisasters::AcidRain, 0.f);
    GreenhouseFactors.Add(FarmDisasters::Sandstorm, .5f);
    GreenhouseFactors.Add(FarmDisasters::Radiation, .75f);
    ShelterFactors.Add(FarmDisasters::AcidRain, .5f);
    ShelterFactors.Add(FarmDisasters::Sandstorm, 0.f);
    ShelterFactors.Add(FarmDisasters::Radiation, .5f);
}

float UFarmProtectionComponent::Multiplier(FName Type, bool bInShelter) const
{
    auto Factor = [Type](const TMap<FName, float>& Rules)
    {
        const float* Value = Rules.Find(Type);
        return Value && FMath::IsFinite(*Value) ? FMath::Clamp(*Value, 0.f, 1.f) : 1.f;
    };
    float Result = bInShelter ? Factor(ShelterFactors) : 1.f;
    const auto* Cover = GetOwner()->FindComponentByClass<UGreenhouseCoverComponent>();
    if (IsValid(Cover) && Cover->IsRegistered() && Cover->IsActive() &&
        Cover->UpgradeTag.MatchesTag(FGameplayTag::RequestGameplayTag(TEXT("Farm.Upgrade.Greenhouse"))))
        Result = FMath::Min(Result, Factor(GreenhouseFactors));
    return Result;
}

UDurabilityComponent* UFarmDisasterSubsystem::Facility(AActor* Target) const
{
    if (!IsValid(Target) || Target->IsActorBeingDestroyed() || Target->GetWorld() != GetWorld()) return nullptr;
    return Target->FindComponentByClass<UDurabilityComponent>();
}

bool UFarmDisasterSubsystem::ApplyRaidDamage(AActor* Target,float Amount)
{
    if (!IsValid(Target) || !(Target->IsA<APlantBed>() || Target->IsA<AHandPump>()) ||
        !FMath::IsFinite(Amount) || Amount<=0.f) return false;
    auto* Health=Facility(Target);
    return Health && Health->GetDurability()>0.f &&
        Health->SetHealth(FMath::Max(0.f,Health->GetDurability()-Amount),TEXT("Breach"));
}

float UFarmDisasterSubsystem::GetDurability(AActor* Target) const
{
    const auto* Component = Facility(Target);
    return Component ? Component->GetDurability() : -1.f;
}

float UFarmDisasterSubsystem::GetDamageMultiplier(AActor* Target, FName Type) const
{
    if (!Facility(Target)) return 1.f;
    return FarmDisasters::Exposure(Target, Type, FarmDisasters::ShelterSites(GetWorld()), ShelterRadius);
}

bool UFarmDisasterSubsystem::SeasonOver() const
{
    const auto* Calendar = GetWorld()->GetGameState<AFarmSeason>();
    return Calendar && !Calendar->Result.IsNone();
}

void UFarmDisasterSubsystem::StartSeason()
{
    ClearEffects();
    LastMessage.Reset();
    const auto* Calendar = GetWorld()->GetGameState<AFarmSeason>();
    Now = Calendar ? (int64(Calendar->Day) - 1) * 1440 + Calendar->Minute : 360;
}

FName UFarmDisasterSubsystem::GetScheduledType(int32 Day) const
{
    if (Day < FirstDay || FirstDay < 1 || Duration < 1) return NAME_None;
    const FName Cycle[] = { FarmDisasters::AcidRain, FarmDisasters::Sandstorm, FarmDisasters::Radiation };
    return Cycle[(Day - FirstDay) % UE_ARRAY_COUNT(Cycle)];
}

int32 UFarmDisasterSubsystem::GetMinutesLeft() const
{
    return Active.IsNone() ? 0 : int32(FMath::Max<int64>(0, EndsAt - Now));
}

void UFarmDisasterSubsystem::MoveClock(int64 Time)
{
    Now = Time;
    if (Active.IsNone()) return;
    if (Now >= EndsAt) EndDisaster();
    else Changed.Broadcast();
}

void UFarmDisasterSubsystem::AdvanceMinute(int32 Day, int32 Minute)
{
    // The season is at most 365 days. Skip duplicate clock notifications and rewinds.
    if (Day < 1 || Day > 366 || Minute < 0 || Minute >= 1440 || bApplying || SeasonOver()) return;
    const int64 Target = (int64(Day) - 1) * 1440 + Minute;
    if (Target <= Now) return;
    // A fast clock can skip noon or even a day. Visit crossed boundaries once, in order.
    int64 Next = Now / 1440 * 1440 + GetStartMinute();
    if (Next <= Now) Next += 1440;
    for (; Next <= Target; Next += 1440)
    {
        MoveClock(Next);
        const FName Type = GetScheduledType(int32(Next / 1440) + 1);
        if (!Type.IsNone() && Active.IsNone()) Trigger(Type, Duration);
    }
    if (Now != Target) MoveClock(Target);
}

bool UFarmDisasterSubsystem::Trigger(FName Type, int32 DurationMinutes)
{
    if (bApplying) return false;
    const auto Effect = FarmDisasters::FEffect::Create(Type, AcidRainDamage, SandstormDamage, RadiationDamage);
    if (!Effect || !FMath::IsFinite(Effect->Damage) || Effect->Damage < 0.f || DurationMinutes <= 0 || SeasonOver())
    {
        LastMessage = TEXT("Invalid hazard or season over");
        return false;
    }
    if (!Active.IsNone())
    {
        LastMessage = TEXT("A hazard is already active");
        return false;
    }
    TGuardValue<bool> Guard(bApplying, true);
    // Snapshot defenses first. A shelter destroyed by this wave still shields its neighbors.
    const auto Shelters = FarmDisasters::ShelterSites(GetWorld());
    struct FImpact { TWeakObjectPtr<UDurabilityComponent> Part; float Factor; };
    TArray<FImpact> Impacts;
    for (TActorIterator<AActor> It(GetWorld()); It; ++It)
    {
        if (auto* Part = Facility(*It))
            Impacts.Add({Part, FarmDisasters::Exposure(*It, Type, Shelters, ShelterRadius)});
    }

    Active = Type;
    EndsAt = Now + DurationMinutes;
    LastMessage = FString::Printf(TEXT("%s incoming for %d min"), Effect->Name, DurationMinutes);
    FarmDisasters::Publish(this, FarmEvents::DisasterStarted(), Type, 0, DurationMinutes);
    for (const FImpact& Impact : Impacts)
    {
        auto* Part = Impact.Part.Get();
        if (!Part || !IsValid(Part->GetOwner()) || Part->GetOwner()->IsActorBeingDestroyed()) continue;
        if (Effect->GrowthPenalty > 0.f && Impact.Factor > 0.f && Part->GetOwner()->IsA<APlantBed>())
        {
            Part->GrowthMultiplier = 1.f - Effect->GrowthPenalty * Impact.Factor;
            Exposed.Add(Part);
        }
        Part->SetHealth(Part->GetDurability() - Effect->Damage * Impact.Factor, Type);
    }
    Changed.Broadcast();
    return true;
}

void UFarmDisasterSubsystem::ClearEffects()
{
    for (const auto& Part : Exposed)
        if (Part.IsValid()) Part->GrowthMultiplier = 1.f;
    Exposed.Reset();
    Active = NAME_None;
    EndsAt = 0;
}

void UFarmDisasterSubsystem::EndDisaster()
{
    if (bApplying || Active.IsNone()) return;
    TGuardValue<bool> Guard(bApplying, true);
    const FName Type = Active;
    const int32 Remaining = GetMinutesLeft();
    ClearEffects();
    LastMessage = TEXT("Hazard over. Use materials for repairs.");
    FarmDisasters::Publish(this, FarmEvents::DisasterEnded(), Type, Remaining, 0);
    Changed.Broadcast();
}

void UFarmDisasterSubsystem::OnWorldEndPlay(UWorld& InWorld)
{
    ClearEffects();
    Changed.Clear();
    Super::OnWorldEndPlay(InWorld);
}

bool UFarmDisasterSubsystem::Repair(AActor* Target)
{
    if (bApplying) return false;
    TGuardValue<bool> Guard(bApplying, true);
    auto* Health = Facility(Target);
    if (!Health || SeasonOver())
    {
        LastMessage = TEXT("No valid repair target or season over");
        return false;
    }
    if (Health->GetDurability() >= 100.f)
    {
        LastMessage = TEXT("Already at full durability");
        return false;
    }
    auto* Inventory = UGameInstance::GetSubsystem<UAshFarmInventorySubsystem>(GetWorld()->GetGameInstance());
    const float After = FMath::Min(Health->GetDurability() + 40.f, 100.f);
    if (!Inventory || !Health->SetHealth(After, TEXT("Repair"), Inventory))
    {
        LastMessage = TEXT("Repair requires 1 material");
        return false;
    }
    LastMessage = FString::Printf(TEXT("Used 1 material. Durability restored to %.0f"), After);
    Changed.Broadcast();
    return true;
}
