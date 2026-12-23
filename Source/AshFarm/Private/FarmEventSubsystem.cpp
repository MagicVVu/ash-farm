#include "FarmEventSubsystem.h"
#include "AshFarmInventorySubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

namespace FarmEvents
{
    FGameplayTag CropMatured()
    {
        static const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(TEXT("Farm.Event.Crop.Matured"));
        return Tag;
    }

    FGameplayTag PumpWaterChanged()
    {
        static const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(TEXT("Farm.Event.Pump.WaterChanged"));
        return Tag;
    }

    FGameplayTag PumpWaterLow()
    {
        static const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(TEXT("Farm.Event.Pump.WaterLow"));
        return Tag;
    }

    FGameplayTag PumpDurabilityChanged()
    {
        static const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(TEXT("Farm.Event.Pump.DurabilityChanged"));
        return Tag;
    }

    FGameplayTag PumpDurabilityLow()
    {
        static const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(TEXT("Farm.Event.Pump.DurabilityLow"));
        return Tag;
    }

    FGameplayTag PumpBroken()
    {
        static const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(TEXT("Farm.Event.Pump.Broken"));
        return Tag;
    }

    FGameplayTag StockChanged()
    {
        static const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(TEXT("Farm.Event.Inventory.StockChanged"));
        return Tag;
    }

    FGameplayTag StockLow()
    {
        static const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(TEXT("Farm.Event.Inventory.StockLow"));
        return Tag;
    }

    FGameplayTag CapacityChanged()
    {
        static const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(TEXT("Farm.Event.Inventory.CapacityChanged"));
        return Tag;
    }

    FGameplayTag DisasterStarted()
    {
        static const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(TEXT("Farm.Event.Disaster.Started"));
        return Tag;
    }

    FGameplayTag DisasterEnded()
    {
        static const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(TEXT("Farm.Event.Disaster.Ended"));
        return Tag;
    }

    FGameplayTag FacilityDurabilityChanged()
    {
        static const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(TEXT("Farm.Event.Facility.DurabilityChanged"));
        return Tag;
    }
}

bool UFarmEventSubsystem::DoesSupportWorldType(EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

UFarmEventChannel* UFarmEventSubsystem::GetChannel(FGameplayTag Tag)
{
    static const FGameplayTag Root = FGameplayTag::RequestGameplayTag(TEXT("Farm.Event"));
    if (bShuttingDown || Tag == Root || !Tag.MatchesTag(Root)) return nullptr;
    TObjectPtr<UFarmEventChannel>& Channel = Channels.FindOrAdd(Tag);
    if (!Channel) Channel = NewObject<UFarmEventChannel>(this);
    return Channel;
}

void UFarmEventSubsystem::Publish(const FFarmEvent& Event, FGameplayTag FollowupTag)
{
    if (bShuttingDown) return;
    if (Event.Source && (!IsValid(Event.Source) || Event.Source->GetWorld() != GetWorld())) return;

    if (Channels.Contains(Event.Tag)) PendingEvents.Add(Event);
    if (FollowupTag.IsValid() && Channels.Contains(FollowupTag))
    {
        PendingEvents.Add_GetRef(Event).Tag = FollowupTag;
    }
    if (bDispatching) return;
    TGuardValue<bool> Guard(bDispatching, true);
    for (int32 Index = 0; !bShuttingDown && Index < PendingEvents.Num(); ++Index)
    {
        // A callback can append new events and reallocate the array.
        const FFarmEvent Current = PendingEvents[Index];
        if (Current.Source && !IsValid(Current.Source)) continue;
        if (UFarmEventChannel* Channel = Channels.FindRef(Current.Tag)) Channel->OnEvent.Broadcast(Current);
    }
    PendingEvents.Reset();
}

bool UFarmEventSubsystem::GetStockLowThreshold(FName ResourceId, int32& OutThreshold) const
{
    const int32* Configured = LowStockThresholds.Find(ResourceId);
    OutThreshold = Configured ? *Configured : INDEX_NONE;
    return OutThreshold >= 0;
}

void UFarmEventSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
    Super::OnWorldBeginPlay(InWorld);
    if (auto* Stock = UGameInstance::GetSubsystem<UAshFarmInventorySubsystem>(InWorld.GetGameInstance()))
    {
        BoundInventory = Stock;
        LastCapacity = Stock->GetCapacity();
        Stock->OnStockChanged.AddUniqueDynamic(this, &UFarmEventSubsystem::HandleStockChanged);
        Stock->OnCapacityChanged.AddUniqueDynamic(this, &UFarmEventSubsystem::HandleCapacityChanged);
    }
}

void UFarmEventSubsystem::HandleStockChanged(FName ResourceId, int32 NewQuantity, int32 Delta)
{
    auto* Stock = BoundInventory.Get();
    if (!Stock || Stock->GetQuantity(ResourceId) != NewQuantity) return;
    FFarmEvent Event;
    Event.Tag = FarmEvents::StockChanged();
    Event.Source = BoundInventory.Get();
    Event.ItemId = ResourceId;
    Event.PreviousValue = NewQuantity - Delta;
    Event.Value = NewQuantity;
    int32 Threshold;
    const bool bEnteredLow = GetStockLowThreshold(ResourceId, Threshold)
        && Event.PreviousValue > Threshold && NewQuantity <= Threshold;
    Publish(Event, bEnteredLow ? FarmEvents::StockLow() : FGameplayTag());
}

void UFarmEventSubsystem::HandleCapacityChanged(int32 NewCapacity)
{
    auto* Stock = BoundInventory.Get();
    if (!Stock || NewCapacity != Stock->GetCapacity() || NewCapacity == LastCapacity) return;
    FFarmEvent Event;
    Event.Tag = FarmEvents::CapacityChanged();
    Event.Source = BoundInventory.Get();
    Event.PreviousValue = LastCapacity;
    Event.Value = NewCapacity;
    LastCapacity = NewCapacity;
    Publish(Event);
}

void UFarmEventSubsystem::UnbindInventory()
{
    if (auto* Stock = BoundInventory.Get())
    {
        Stock->OnStockChanged.RemoveDynamic(this, &UFarmEventSubsystem::HandleStockChanged);
        Stock->OnCapacityChanged.RemoveDynamic(this, &UFarmEventSubsystem::HandleCapacityChanged);
        BoundInventory.Reset();
    }
}

void UFarmEventSubsystem::OnWorldEndPlay(UWorld& InWorld)
{
    bShuttingDown = true;
    UnbindInventory();
    Super::OnWorldEndPlay(InWorld);
}

void UFarmEventSubsystem::Deinitialize()
{
    bShuttingDown = true;
    UnbindInventory();
    for (const auto& Pair : Channels)
    {
        Pair.Value->OnEvent.Clear();
    }
    Channels.Empty();
    Super::Deinitialize();
}
