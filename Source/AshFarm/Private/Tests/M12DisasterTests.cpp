#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "Tests/FarmEventTestListener.h"
#include "AshFarmInventorySubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "FarmBuilding.h"
#include "FarmBuildingSubsystem.h"
#include "FarmDisaster.h"
#include "GreenhouseCoverComponent.h"
#include "HandPump.h"
#include "PlantBed.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FM12DisasterClock, "AshFarm.M12.ScheduleAndEvents",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FM12DisasterClock::RunTest(const FString& Parameters)
{
    FTestWorldWrapper Fixture;
    if (!Fixture.CreateTestWorld(EWorldType::Game) || !Fixture.BeginPlayInTestWorld()) return false;
    UWorld* World = Fixture.GetTestWorld();
    auto* Hazards = World->GetSubsystem<UFarmDisasterSubsystem>();
    auto* Bus = World->GetSubsystem<UFarmEventSubsystem>();
    auto* Bed = World->SpawnActor<APlantBed>();
    if (!Hazards || !Bus || !Bed) return false;
    Hazards->StartSeason();
    auto Listen = [Bus](FGameplayTag Tag)
    {
        auto* Listener = NewObject<UFarmEventTestListener>(Bus);
        auto* Channel = Bus->GetChannel(Tag);
        if (!Channel) return static_cast<UFarmEventTestListener*>(nullptr);
        Channel->OnEvent.AddUniqueDynamic(Listener, &UFarmEventTestListener::Record);
        return Listener;
    };
    auto* Start = Listen(FarmEvents::DisasterStarted());
    auto* Stop = Listen(FarmEvents::DisasterEnded());
    auto* Health = Listen(FarmEvents::FacilityDurabilityChanged());
    if (!Start || !Stop || !Health) return false;
    Bed->BedID = 11;
    TestFalse(TEXT("Unknown types cannot start"), Hazards->Trigger(TEXT("Unknown"), 10));
    TestFalse(TEXT("No zero duration"), Hazards->Trigger(TEXT("AcidRain"), 0));
    Hazards->AdvanceMinute(2, 719);
    TestTrue(TEXT("No opening day impact"), Hazards->GetActiveType().IsNone());
    TestEqual(TEXT("Forecast"), Hazards->GetScheduledType(2), FName(TEXT("AcidRain")));
    Hazards->AdvanceMinute(2, 725);
    TestEqual(TEXT("Skip across noon retains elapsed minutes"), Hazards->GetMinutesLeft(), 115);
    TestEqual(TEXT("First wave"), Hazards->GetActiveType(), FName(TEXT("AcidRain")));
    TestFalse(TEXT("Cannot overwrite an active wave"), Hazards->Trigger(TEXT("Radiation"), 30));
    Hazards->AdvanceMinute(2, 725);
    Hazards->AdvanceMinute(2, 720);
    TestEqual(TEXT("No replay on duplicate or stale time"), Bed->GetDurability(), 76.f);
    TestEqual(TEXT("Started once"), Start->Received.Num(), 1);
    if (!TestEqual(TEXT("One committed impact"), Health->Received.Num(), 1)) return false;
    const FFarmEvent& Change = Health->Received[0];
    TestTrue(TEXT("Damage source"), Change.Source == Bed);
    TestEqual(TEXT("Damage reason"), Change.ItemId, FName(TEXT("AcidRain")));
    TestEqual(TEXT("Bed ID"), Change.BedId, 11);
    TestEqual(TEXT("Before"), Change.PreviousValue, 100.);
    TestEqual(TEXT("After"), Change.Value, 76.);
    Hazards->AdvanceMinute(2, 840);
    Hazards->EndDisaster();
    TestTrue(TEXT("Ended on time"), Hazards->GetActiveType().IsNone());
    TestEqual(TEXT("End is idempotent"), Stop->Received.Num(), 1);
    Hazards->AdvanceMinute(4, 720);
    TestEqual(TEXT("Skipped day still settles the sandstorm"), Bed->GetDurability(), 46.f);
    TestEqual(TEXT("Three days, three starts"), Start->Received.Num(), 3);
    TestEqual(TEXT("Only the latest event remains active"), Stop->Received.Num(), 2);
    TestEqual(TEXT("Day four radiation"), Hazards->GetActiveType(), FName(TEXT("Radiation")));
    Hazards->AdvanceMinute(4, 840);
    TestEqual(TEXT("All effects ended"), Stop->Received.Num(), 3);
    Fixture.ForwardErrorMessages(this);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FM12DisasterProtection, "AshFarm.M12.GreenhouseAndShelter",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FM12DisasterProtection::RunTest(const FString& Parameters)
{
    FTestWorldWrapper Fixture;
    if (!Fixture.CreateTestWorld(EWorldType::Game) || !Fixture.BeginPlayInTestWorld()) return false;
    UWorld* World = Fixture.GetTestWorld();
    auto* Hazards = World->GetSubsystem<UFarmDisasterSubsystem>();
    auto* Buildings = World->GetSubsystem<UFarmBuildingSubsystem>();
    auto* Stock = World->GetGameInstance()->GetSubsystem<UAshFarmInventorySubsystem>();
    auto* Open = World->SpawnActor<APlantBed>(FVector(-2000, 0, 0), FRotator::ZeroRotator);
    auto* Covered = World->SpawnActor<APlantBed>(FVector(2000, 0, 0), FRotator::ZeroRotator);
    auto* Nearby = World->SpawnActor<APlantBed>(FVector(0, 600, 0), FRotator::ZeroRotator);
    auto* Shelter = World->SpawnActor<AFarmBuilding>();
    if (!Hazards || !Stock || !Buildings || !Open || !Covered || !Nearby || !Shelter) return false;
    FFarmBuildingRecipe Recipe;
    Recipe.TypeTag = FGameplayTag::RequestGameplayTag(TEXT("Farm.Building.Shelter"));
    Shelter->Configure(Recipe);
    Stock->AddResource(TEXT("Materials"), 3);
    if (!TestTrue(TEXT("Install M06 greenhouse"), Buildings->InstallGreenhouse(Covered))) return false;
    TestTrue(TEXT("Trigger acid rain"), Hazards->Trigger(TEXT("AcidRain"), 60));
    TestEqual(TEXT("Unprotected"), Open->GetDurability(), 76.f);
    TestEqual(TEXT("Greenhouse immune"), Covered->GetDurability(), 100.f);
    TestEqual(TEXT("Shelter reduces acid"), Nearby->GetDurability(), 88.f);
    TestEqual(TEXT("Shelter still exposed"), Hazards->GetDurability(Shelter), 76.f);
    Hazards->EndDisaster();
    Hazards->Trigger(TEXT("Sandstorm"), 60);
    TestEqual(TEXT("Shelter blocks sand"), Nearby->GetDurability(), 88.f);
    TestEqual(TEXT("Greenhouse reduces sand"), Covered->GetDurability(), 91.f);
    Hazards->EndDisaster();
    const float Normal = Open->GetGrowthSpeedMultiplier();
    Hazards->Trigger(TEXT("Radiation"), 60);
    TestEqual(TEXT("Open bed keeps its growth rate"), Open->GetGrowthSpeedMultiplier(), Normal);
    TestEqual(TEXT("Shelter does not change watering rhythm"), Nearby->GetGrowthSpeedMultiplier(), Normal);
    TestEqual(TEXT("Greenhouse radiation damage"), Covered->GetDurability(), 82.f);
    Covered->Destroy();
    Hazards->EndDisaster();
    TestEqual(TEXT("Exposure cleared"), Open->GetGrowthSpeedMultiplier(), Normal);
    TestEqual(TEXT("Damage remains"), Open->GetDurability(), 46.f);
    TestFalse(TEXT("Destroyed targets cannot be repaired"), Hazards->Repair(Covered));
    for (int32 N = 0; N < 2; ++N)
    {
        Hazards->Trigger(TEXT("AcidRain"), 1);
        Hazards->EndDisaster();
    }
    TestEqual(TEXT("Destroyed shelter no longer protects"), Hazards->GetDurability(Shelter), 0.f);
    TestEqual(TEXT("Same impact used pre-wave shelter status"), Nearby->GetDurability(), 58.f);
    TestEqual(TEXT("Next wave no longer shielded"), Hazards->GetDamageMultiplier(Nearby, TEXT("Sandstorm")), 1.f);
    TestTrue(TEXT("Broken bed still supports planting"), Open->AcceptsWork(TEXT("Carrot")));
    TestFalse(TEXT("Empty bed never requests a bottle"), Open->NeedsWater());
    TestFalse(TEXT("Broken bed refuses upgrade"), Buildings->InstallGreenhouse(Open));
    TestTrue(TEXT("Broken bed can be repaired"), Hazards->Repair(Open));
    TestTrue(TEXT("Repaired bed still accepts work"), Open->AcceptsWork(TEXT("Carrot")));
    Fixture.ForwardErrorMessages(this);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FM12DisasterRepair, "AshFarm.M12.PumpRepair",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FM12DisasterRepair::RunTest(const FString& Parameters)
{
    FTestWorldWrapper Fixture;
    if (!Fixture.CreateTestWorld(EWorldType::Game) || !Fixture.BeginPlayInTestWorld()) return false;
    UWorld* World = Fixture.GetTestWorld();
    auto* Hazards = World->GetSubsystem<UFarmDisasterSubsystem>();
    auto* Stock = World->GetGameInstance()->GetSubsystem<UAshFarmInventorySubsystem>();
    auto* Pump = World->SpawnActor<AHandPump>();
    if (!Hazards || !Stock || !Pump) return false;
    Stock->RemoveResource(TEXT("Materials"), Stock->GetQuantity(TEXT("Materials")));
    Pump->SetDurability(10.f);
    TestEqual(TEXT("Shared state with legacy API"), Hazards->GetDurability(Pump), 10.f);
    Hazards->Trigger(TEXT("AcidRain"), 60);
    TestEqual(TEXT("Clamped to zero"), Pump->GetDurability(), 0.f);
    TestEqual(TEXT("Broken pump disabled"), Pump->PressPump(), 0.f);
    TestFalse(TEXT("No materials rejects repair"), Hazards->Repair(Pump));
    TestEqual(TEXT("No free health"), Pump->GetDurability(), 0.f);
    Stock->AddResource(TEXT("Materials"), 4);
    auto* Bus = World->GetSubsystem<UFarmEventSubsystem>();
    auto* Listener = NewObject<UFarmEventTestListener>(Bus);
    auto* Channel = Bus->GetChannel(FarmEvents::StockChanged());
    if (!Channel) return false;
    Channel->OnEvent.AddUniqueDynamic(Listener, &UFarmEventTestListener::Record);
    Listener->AfterRecord = [this, Pump, Hazards](const FFarmEvent& Event)
    {
        TestEqual(TEXT("Materials listener sees restored pump"), Pump->GetDurability(), 40.f);
        TestFalse(TEXT("Nested repair rejected"), Hazards->Repair(Pump));
    };
    TestTrue(TEXT("Repair while hazard active"), Hazards->Repair(Pump));
    Channel->OnEvent.RemoveDynamic(Listener, &UFarmEventTestListener::Record);
    TestEqual(TEXT("One stock notification"), Listener->Received.Num(), 1);
    TestEqual(TEXT("Restored 40 health"), Pump->GetDurability(), 40.f);
    TestEqual(TEXT("Pump works again"), Pump->PressPump(), 30.f);
    Hazards->EndDisaster();
    Hazards->Repair(Pump);
    Hazards->Repair(Pump);
    TestEqual(TEXT("Healing clamped"), Pump->GetDurability(), 100.f);
    TestFalse(TEXT("No repair at full health"), Hazards->Repair(Pump));
    TestEqual(TEXT("Only three repairs charged"), Stock->GetQuantity(TEXT("Materials")), 1);
    Fixture.ForwardErrorMessages(this);
    return true;
}

#endif
