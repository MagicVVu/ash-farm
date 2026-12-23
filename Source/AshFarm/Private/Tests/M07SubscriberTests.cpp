#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AshFarmInventorySubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "FarmEventHUD.h"
#include "FarmEventSubsystem.h"
#include "FarmStockRuleComponent.h"
#include "HandPump.h"
#include "PlantBed.h"
#include "Tests/AutomationCommon.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FM07SubscriberTest, "AshFarm.M07.SubscriberLifecycle",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FM07SubscriberTest::RunTest(const FString& Parameters)
{
    // Finish one world with a pending timer, then repeat the same sequence in a fresh world.
    for (int32 Session = 0; Session < 2; ++Session)
    {
        FTestWorldWrapper Fixture;
        if (!Fixture.CreateTestWorld(EWorldType::Game) || !Fixture.BeginPlayInTestWorld()) return false;
        UWorld* World = Fixture.GetTestWorld();
        AHandPump* Pump = World->SpawnActor<AHandPump>();
        APlantBed* Bed = World->SpawnActor<APlantBed>();
        UAshFarmInventorySubsystem* Stock = World->GetGameInstance()->GetSubsystem<UAshFarmInventorySubsystem>();
        if (!TestNotNull(TEXT("Pump"), Pump) || !TestNotNull(TEXT("Bed"), Bed) || !TestNotNull(TEXT("Inventory"), Stock)) return false;

        Pump->PressPump();
        Bed->BedID = 17;
        Bed->PlantConfigTable = LoadObject<UDataTable>(nullptr, TEXT("/Game/0_/Data/DT_Plants.DT_Plants"));
        if (!TestTrue(TEXT("Carrot planted before HUD opens"), Bed->PlantSeed(TEXT("Carrot")))) return false;
        Bed->DebugMatureCrop();

        AFarmEventHUD* HUD = World->SpawnActor<AFarmEventHUD>();
        if (!TestNotNull(TEXT("HUD"), HUD)) return false;
        TestTrue(TEXT("HUD opens in BeginPlay"), HUD->AreHintsOpen());
        TestTrue(TEXT("Current well carries 30 units into initial snapshot"), HUD->GetWaterText().Contains(TEXT("30")));
        TestTrue(TEXT("Previously mature bed present in initial snapshot"), HUD->GetMaturityText().Contains(TEXT("17")));
        TestEqual(TEXT("Initial snapshot does not count as notification"), HUD->GetEventCount(), 0);
        HUD->OpenHints();
        Pump->TakeWater(25.0f);
        TestEqual(TEXT("Repeated open plus one draw receives one notification"), HUD->GetEventCount(), 1);
        HUD->CloseHints();
        HUD->CloseHints();
        Pump->PressPump();
        TestEqual(TEXT("Closed HUD receives no notification"), HUD->GetEventCount(), 1);
        TestTrue(TEXT("Closing clears last displayed water reading"), HUD->GetWaterText().IsEmpty());
        HUD->OpenHints();
        TestTrue(TEXT("Reopening obtains 35 from live well"), HUD->GetWaterText().Contains(TEXT("35")));
        TestTrue(TEXT("Harvest mature plant"), Bed->HarvestToWarehouse());
        TestTrue(TEXT("Plant second carrot"), Bed->PlantSeed(TEXT("Carrot")));
        Bed->DebugMatureCrop();
        TestEqual(TEXT("Second individual maturity received once"), HUD->GetEventCount(), 2);
        TestTrue(TEXT("Second maturity carries correct row"), HUD->GetMaturityText().Contains(TEXT("Carrot")));
        Pump->Destroy();
        TestTrue(TEXT("Destroyed well removed from displayed values"), HUD->GetWaterText().IsEmpty());
        UFarmEventSubsystem* Bus = World->GetSubsystem<UFarmEventSubsystem>();
        if (!TestNotNull(TEXT("World event bus"), Bus)) return false;
        UFarmEventChannel* MatureChannel = Bus->GetChannel(FarmEvents::CropMatured());
        if (!TestNotNull(TEXT("Maturity channel"), MatureChannel)) return false;
        TestTrue(TEXT("Open HUD is bound"), MatureChannel->OnEvent.Contains(HUD, TEXT("OnMature")));
        HUD->Destroy();
        TestFalse(TEXT("Destroyed HUD is no longer bound"), MatureChannel->OnEvent.Contains(HUD, TEXT("OnMature")));

        AActor* RuleOwner = World->SpawnActor<AActor>();
        if (!TestNotNull(TEXT("Rule listener owner"), RuleOwner)) return false;
        UFarmStockRuleComponent* Rule = NewObject<UFarmStockRuleComponent>(RuleOwner);
        RuleOwner->AddInstanceComponent(Rule);
        Rule->RegisterComponent();
        TestEqual(TEXT("New rule starts without callbacks"), Rule->GetEventCount(), 0);

        const FName Materials(TEXT("Materials"));
        TestEqual(TEXT("Test starts with configured materials"), Stock->GetQuantity(Materials), 12);
        Stock->RemoveResource(Materials, 7);
        TestEqual(TEXT("Entering <=5 starts exactly one warning"), Rule->GetEventCount(), 1);
        TestEqual(TEXT("Timer defers reminder"), Rule->GetReminderCount(), 0);
        Stock->AddResource(Materials, 2);
        auto WaitForReminder = [&Fixture]()
        {
            for (int32 Frame = 0; Frame < 8; ++Frame) Fixture.TickTestWorld(0.2f);
        };
        WaitForReminder();
        TestEqual(TEXT("Recovery before deadline suppresses reminder"), Rule->GetReminderCount(), 0);
        Stock->RemoveResource(Materials, 2);
        TestEqual(TEXT("Second low crossing received"), Rule->GetEventCount(), 2);
        WaitForReminder();
        TestEqual(TEXT("Persistent shortage produces one reminder"), Rule->GetReminderCount(), 1);
        WaitForReminder();
        TestEqual(TEXT("One-shot timer never repeats"), Rule->GetReminderCount(), 1);

        // Recovering materials must leave a simultaneous carrot-seed reminder intact.
        const FName Seed(TEXT("Seed_Carrot"));
        Stock->AddResource(Seed, 1);
        Stock->AddResource(Materials, 2);
        Stock->RemoveResource(Materials, 2);
        Stock->RemoveResource(Seed, 1);
        Stock->AddResource(Materials, 2);
        WaitForReminder();
        TestEqual(TEXT("Independent shortages counted separately"), Rule->GetEventCount(), 4);
        TestEqual(TEXT("Only the seed reminder survives materials recovery"), Rule->GetReminderCount(), 2);
        Stock->RemoveResource(Materials, 2);
        if (Session == 0)
        {
            UFarmEventChannel* LowChannel = Bus->GetChannel(FarmEvents::StockLow());
            if (!TestNotNull(TEXT("Stock threshold channel"), LowChannel)) return false;
            TestTrue(TEXT("Rule is bound before destruction"), LowChannel->OnEvent.Contains(Rule, TEXT("OnStockLow")));
            RuleOwner->Destroy();
            TestFalse(TEXT("Removed rule is no longer bound"), LowChannel->OnEvent.Contains(Rule, TEXT("OnStockLow")));
            WaitForReminder();
            // A replacement listener starts with fresh state and gets only the next crossing.
            AActor* ReplacementOwner = World->SpawnActor<AActor>();
            if (!TestNotNull(TEXT("Replacement owner"), ReplacementOwner)) return false;
            Rule = NewObject<UFarmStockRuleComponent>(ReplacementOwner);
            ReplacementOwner->AddInstanceComponent(Rule);
            Rule->RegisterComponent();
            TestEqual(TEXT("Replacement has no previous-world reminders"), Rule->GetReminderCount(), 0);
            Stock->AddResource(Materials, 2);
            Stock->RemoveResource(Materials, 2);
            TestEqual(TEXT("Replacement receives new crossing once"), Rule->GetEventCount(), 1);
        }
        // Tear down with the last callback still pending.
        if (!Fixture.EndPlayInTestWorld() || !Fixture.DestroyTestWorld(false)) return false;
    }
    return true;
}

#endif
