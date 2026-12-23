#include "HandPump.h"
#include "ItemFoley.h"

#include "FarmCoolingComponent.h"
#include "FarmDisaster.h"
#include "FarmEventSubsystem.h"
#include "FarmHighlightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "PlantBed.h"
#if WITH_EDITOR
#include "UObject/UnrealType.h"
#endif

DEFINE_LOG_CATEGORY_STATIC(LogAshFarmWater, Log, All);

AHandPump::AHandPump()
{
    PrimaryActorTick.bCanEverTick = false;

    Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    SetRootComponent(Root);

    Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
    Mesh->SetupAttachment(Root);
    HighlightComponent = CreateDefaultSubobject<UFarmHighlightComponent>(TEXT("HighlightComponent"));
    CoolingComponent = CreateDefaultSubobject<UFarmCoolingComponent>(TEXT("CoolingComponent"));
    CreateDefaultSubobject<UDurabilityComponent>(TEXT("Condition"));
    CreateDefaultSubobject<UFarmProtectionComponent>(TEXT("Protection"));
}

void AHandPump::OnFarmSelected_Implementation(APlayerController* Controller)
{
    if (HighlightComponent) HighlightComponent->SetHighlighted(true);
    UE_LOG(LogAshFarmWater, Display, TEXT("Selected pump %s: %.1f water%s"),
        *GetName(), CurrentWater, bIsBroken ? TEXT(" (damaged)") : TEXT(""));
}

void AHandPump::OnFarmDeselected_Implementation(APlayerController* Controller)
{
    if (HighlightComponent) HighlightComponent->SetHighlighted(false);
}

void AHandPump::OnFarmInteracted_Implementation(APlayerController* Controller)
{
    if (!CoolingComponent || CoolingComponent->TryActivate())
    {
        ItemFoley::Pump(this);
    }
}

void AHandPump::BeginPlay()
{
    MaxWater = FMath::IsFinite(MaxWater) ? FMath::Max(0.0f, MaxWater) : 0.0f;
    CurrentWater = FMath::IsFinite(InitialWater) ? FMath::Clamp(InitialWater, 0.0f, MaxWater) : 0.0f;

    if (bIsBroken) Durability = 0.0f;
    Super::BeginPlay();
}

float AHandPump::GetCurrentWater() const
{
    return CurrentWater;
}

float AHandPump::PressPump()
{
    const TCHAR* Operation = TEXT("PressPump");
    const float WaterBefore = CurrentWater;
    if (bIsBroken)
    {
        return ReportWaterOperation(Operation, TEXT("Damaged"), WaterPerPress, 0.0f, WaterBefore);
    }
    if (!FMath::IsFinite(WaterPerPress) || WaterPerPress <= 0.0f)
    {
        return ReportWaterOperation(Operation, TEXT("InvalidAmount"), WaterPerPress, 0.0f, WaterBefore);
    }
    if (WaterBefore >= MaxWater)
    {
        return ReportWaterOperation(Operation, TEXT("Full"), WaterPerPress, 0.0f, WaterBefore);
    }

    const float Pumped = FMath::Min(WaterPerPress, MaxWater - WaterBefore);
    CurrentWater = FMath::Min(MaxWater, WaterBefore + Pumped);
    const float Actual = CurrentWater - WaterBefore;
    return ReportWaterOperation(Operation, Actual > 0.0f ? nullptr : TEXT("NoChange"), WaterPerPress, Actual, WaterBefore);
}

float AHandPump::TakeWater(float RequestedAmount)
{
    const TCHAR* Operation = TEXT("TakeWater");
    const float WaterBefore = CurrentWater;
    if (bIsBroken)
    {
        return ReportWaterOperation(Operation, TEXT("Damaged"), RequestedAmount, 0.0f, WaterBefore);
    }
    if (!FMath::IsFinite(RequestedAmount) || RequestedAmount <= 0.0f)
    {
        return ReportWaterOperation(Operation, TEXT("InvalidAmount"), RequestedAmount, 0.0f, WaterBefore);
    }
    if (WaterBefore <= 0.0f)
    {
        return ReportWaterOperation(Operation, TEXT("NoWater"), RequestedAmount, 0.0f, WaterBefore);
    }

    CurrentWater = WaterBefore - FMath::Min(RequestedAmount, WaterBefore);
    const float Actual = WaterBefore - CurrentWater;
    return ReportWaterOperation(Operation, Actual > 0.0f ? nullptr : TEXT("NoChange"), RequestedAmount, Actual, WaterBefore);
}

float AHandPump::WaterBed(APlantBed* TargetBed, float RequestedAmount)
{
    const TCHAR* Operation = TEXT("WaterBed");
    const float WaterBefore = CurrentWater;
    if (!IsValid(TargetBed) || TargetBed->IsActorBeingDestroyed() || !GetWorld() || TargetBed->GetWorld() != GetWorld())
    {
        return ReportWaterOperation(Operation, TEXT("InvalidBed"), RequestedAmount, 0.0f, WaterBefore);
    }

    const float MoistureBefore = TargetBed->GetMoisture();
    if (TargetBed->CurrentPlant)
    {
        return ReportWaterOperation(Operation, TEXT("BottledWaterOnly"), RequestedAmount, 0.f, WaterBefore, TargetBed, MoistureBefore);
    }
    if (bIsBroken)
    {
        return ReportWaterOperation(Operation, TEXT("Damaged"), RequestedAmount, 0.0f, WaterBefore, TargetBed, MoistureBefore);
    }
    if (!FMath::IsFinite(RequestedAmount) || RequestedAmount <= 0.0f)
    {
        return ReportWaterOperation(Operation, TEXT("InvalidAmount"), RequestedAmount, 0.0f, WaterBefore, TargetBed, MoistureBefore);
    }
    if (WaterBefore <= 0.0f)
    {
        return ReportWaterOperation(Operation, TEXT("NoWater"), RequestedAmount, 0.0f, WaterBefore, TargetBed, MoistureBefore);
    }

    const float BedCapacity = TargetBed->GetRemainingMoistureCapacity();
    if (BedCapacity <= 0.0f)
    {
        return ReportWaterOperation(Operation, TEXT("BedSaturated"), RequestedAmount, 0.0f, WaterBefore, TargetBed, MoistureBefore);
    }

    const float OfferedWater = FMath::Min3(RequestedAmount, WaterBefore, BedCapacity);
    const float Actual = TargetBed->ApplyWater(OfferedWater);
    CurrentWater = FMath::Max(0.0f, WaterBefore - Actual);
    return ReportWaterOperation(Operation, Actual > 0.0f ? nullptr : TEXT("NoChange"), RequestedAmount, Actual,
        WaterBefore, TargetBed, MoistureBefore);
}

void AHandPump::PublishValueEvent(const FGameplayTag& Tag, float Previous, float Current)
{
    UWorld* World = GetWorld();
    if (!World || !HasActorBegunPlay() || IsActorBeingDestroyed()) return;
    if (UFarmEventSubsystem* Events = World->GetSubsystem<UFarmEventSubsystem>())
    {
        FFarmEvent Event;
        Event.Tag = Tag;
        Event.Source = this;
        Event.PreviousValue = Previous;
        Event.Value = Current;
        Events->Publish(Event);
    }
}

void AHandPump::SetDurability(float NewDurability)
{
    if (!FMath::IsFinite(NewDurability)) return;
    const float Previous = Durability;
    const float Current = FMath::Clamp(NewDurability, 0.0f, 100.0f);
    AssignDurability(Current);
    AnnounceDurability(Previous, Current);
}

void AHandPump::AssignDurability(float Current)
{
    Durability = Current;
    bIsBroken = Current == 0.0f;
}

void AHandPump::AnnounceDurability(float Previous, float Current)
{
    if (Previous == Current) return;

    PublishValueEvent(FarmEvents::PumpDurabilityChanged(), Previous, Current);
    if (Current == 0.0f)
    {
        PublishValueEvent(FarmEvents::PumpBroken(), Previous, Current);
    }
    else if (Previous > LowDurabilityThreshold && Current <= LowDurabilityThreshold)
    {
        PublishValueEvent(FarmEvents::PumpDurabilityLow(), Previous, Current);
    }
}

void AHandPump::SetBroken(bool bBroken)
{
    // Unchecking the legacy switch repairs a broken pump without healing a working one.
    if (bBroken)
    {
        SetDurability(0.0f);
    }
    else
    {
        SetDurability(Durability == 0.0f ? 100.0f : Durability);
    }
}

#if WITH_EDITOR
void AHandPump::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
    if (PropertyChangedEvent.GetPropertyName() == GET_MEMBER_NAME_CHECKED(AHandPump, bIsBroken))
    {
        SetBroken(bIsBroken);
    }
    Super::PostEditChangeProperty(PropertyChangedEvent);
}
#endif

void AHandPump::DebugSetDurability()
{
    if (CanRunEditorTest())
    {
        SetDurability(DebugDurability);
    }
}

void AHandPump::DebugPressPump()
{
    if (CanRunEditorTest())
    {
        PressPump();
    }
}

void AHandPump::DebugTakeWater()
{
    if (CanRunEditorTest())
    {
        TakeWater(DebugAmount);
    }
}

void AHandPump::DebugWaterBed()
{
    if (CanRunEditorTest())
    {
        WaterBed(DebugTargetBed, DebugAmount);
    }
}

bool AHandPump::CanRunEditorTest() const
{
    const UWorld* World = GetWorld();
    if (World && World->IsGameWorld())
    {
        return true;
    }

    UE_LOG(LogAshFarmWater, Log, TEXT("%s editor test requires Simulate or Play In Editor"), *GetName());
    return false;
}

float AHandPump::ReportWaterOperation(const TCHAR* Operation, const TCHAR* Rejection, float Requested, float Actual,
    float WaterBefore, const APlantBed* TargetBed, float MoistureBefore)
{
    const TCHAR* Result = TEXT("Rejected");
    if (!Rejection)
    {
        Result = Actual < Requested ? TEXT("Partial") : TEXT("Success");
    }
    const TCHAR* Reason = Rejection ? Rejection : TEXT("None");
    const FString PumpName = GetName();
    if (TargetBed)
    {
        UE_LOG(LogAshFarmWater, Log, TEXT("%s %s %s reason=%s requested=%.3f actual=%.3f water=%.3f->%.3f bed=%d moisture=%.3f->%.3f"),
            *PumpName, Operation, Result, Reason, Requested, Actual, WaterBefore, CurrentWater,
            TargetBed->BedID, MoistureBefore, TargetBed->GetMoisture());
    }
    else
    {
        UE_LOG(LogAshFarmWater, Log, TEXT("%s %s %s reason=%s requested=%.3f actual=%.3f water=%.3f->%.3f"),
            *PumpName, Operation, Result, Reason, Requested, Actual, WaterBefore, CurrentWater);
    }
    if (Actual > 0.0f)
    {
        const float WaterAfter = CurrentWater;
        PublishValueEvent(FarmEvents::PumpWaterChanged(), WaterBefore, WaterAfter);
        if (WaterBefore > LowWaterThreshold && WaterAfter <= LowWaterThreshold)
        {
            PublishValueEvent(FarmEvents::PumpWaterLow(), WaterBefore, WaterAfter);
        }
    }
    return Actual;
}
