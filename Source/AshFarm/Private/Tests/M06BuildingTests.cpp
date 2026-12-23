#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "AshFarmInventorySubsystem.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "FarmBuilding.h"
#include "FarmBuildingSubsystem.h"
#include "FarmCoolingComponent.h"
#include "FarmHighlightComponent.h"
#include "GreenhouseCoverComponent.h"
#include "HandPump.h"
#include "PlantBed.h"
#include "Tests/AutomationCommon.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FM06BuildTest, "AshFarm.M06.BuildAndUpgrade", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FM06BuildTest::RunTest(const FString& Parameters)
{
    FTestWorldWrapper Fixture;
    if (!Fixture.CreateTestWorld(EWorldType::Game)) return false;
    UWorld* World = Fixture.GetTestWorld();
    AStaticMeshActor* Floor = World->SpawnActor<AStaticMeshActor>();
    if (!TestNotNull(TEXT("Floor created"), Floor)) return false;
    Floor->SetActorLabel(TEXT("Floor"));
    Floor->Tags.Add(TEXT("FarmGround"));
    UStaticMesh* FloorMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/MapTemplates/SM_Template_Map_Floor.SM_Template_Map_Floor"));
    if (!TestNotNull(TEXT("Engine floor mesh"), FloorMesh)) return false;
    Floor->GetStaticMeshComponent()->SetStaticMesh(FloorMesh);
    Floor->SetActorScale3D(FVector(2.0f, 3.0f, 1.0f));

    UAshFarmInventorySubsystem* Stock = World->GetGameInstance()->GetSubsystem<UAshFarmInventorySubsystem>();
    UFarmBuildingSubsystem* Buildings = World->GetSubsystem<UFarmBuildingSubsystem>();
    if (!TestNotNull(TEXT("Shared inventory"), Stock) || !TestNotNull(TEXT("Building subsystem"), Buildings)) return false;
    for (const FAshFarmInventoryEntry& Entry : Stock->GetEntries()) Stock->RemoveResource(Entry.ResourceId, Entry.Quantity);
    if (!Fixture.BeginPlayInTestWorld()) return false;
    const FVector Site(600.0f, 600.0f, 0.0f);
    TestFalse(TEXT("Insufficient materials rejects build"), Buildings->CanBuild(TEXT("Shelter"), Site));
    TestNull(TEXT("No building without materials"), Buildings->Build(TEXT("Shelter"), Site));
    TestEqual(TEXT("No building registered"), Buildings->GetBuildingCount(), 0);
    Stock->AddResource(TEXT("Materials"), 8);
    TestFalse(TEXT("Unknown recipe rejected"), Buildings->CanBuild(TEXT("Unknown"), Site));
    TestFalse(TEXT("Outside floor rejected"), Buildings->CanBuild(TEXT("Shelter"), FVector(8000.0f, 0.0f, 0.0f)));
    APlantBed* Bed = World->SpawnActor<APlantBed>(FVector(0.0f, 0.0f, 0.0f), FRotator::ZeroRotator);
    TestFalse(TEXT("Occupied bed site rejected"), Buildings->CanBuild(TEXT("Shelter"), FVector::ZeroVector));
    TestEqual(TEXT("Rejections leave materials untouched"), Stock->GetQuantity(TEXT("Materials")), 8);
    const bool bCanBuildAtSite = Buildings->CanBuild(TEXT("Shelter"), Site);
    TestTrue(FString::Printf(TEXT("Valid tagged floor site is buildable (materials=%d)"), Stock->GetQuantity(TEXT("Materials"))), bCanBuildAtSite);
    AFarmBuilding* Shelter = Buildings->Build(TEXT("Shelter"), Site);
    if (!TestNotNull(TEXT("Shelter created"), Shelter)) return false;
    TestTrue(TEXT("Building tag assigned"), Shelter->GetBuildingType().IsValid());
    FVector FloorCenter, FloorExtent;
    Floor->GetActorBounds(false, FloorCenter, FloorExtent);
    TestEqual(TEXT("Building center X matches confirmed site"), Shelter->GetActorLocation().X, static_cast<double>(Site.X), 0.01);
    TestEqual(TEXT("Building center Y matches confirmed site"), Shelter->GetActorLocation().Y, static_cast<double>(Site.Y), 0.01);
    TestEqual(TEXT("Building collision center sits over ground"), Shelter->GetActorLocation().Z,
        static_cast<double>(FloorCenter.Z + FloorExtent.Z + 180.0f), 0.01);
    TestTrue(TEXT("Scaled barn visual bounds are valid"), Shelter->GetComponentsBoundingBox().IsValid != 0);
    TestEqual(TEXT("Build spends four materials"), Stock->GetQuantity(TEXT("Materials")), 4);
    TestEqual(TEXT("One registered building"), Buildings->GetBuildingCount(), 1);
    TestNull(TEXT("Occupied site cannot build twice"), Buildings->Build(TEXT("Shelter"), Site));
    TestEqual(TEXT("Repeated build does not spend materials"), Stock->GetQuantity(TEXT("Materials")), 4);
    TestFalse(TEXT("New building blocks an overlapping foundation"), Buildings->CanBuild(TEXT("Shelter"), FVector(600.0f, 600.0f, 0.0f)));
    TestTrue(TEXT("Nearby clear site is buildable"), Buildings->CanBuild(TEXT("Shelter"), FVector(600.0f, 1100.0f, 0.0f)));
    TestTrue(TEXT("Bed greenhouse upgrade installs"), Buildings->InstallGreenhouse(Bed));
    UGreenhouseCoverComponent* Cover = Bed->FindComponentByClass<UGreenhouseCoverComponent>();
    if (!TestNotNull(TEXT("Greenhouse component is present"), Cover)) return false;
    TestTrue(TEXT("Registered greenhouse upgrade tag"), Cover->UpgradeTag.IsValid());
    TestEqual(TEXT("Greenhouse adds 25% growth"), Cover->GrowthMultiplier, 1.25f);
    Bed->PlantConfigTable = LoadObject<UDataTable>(nullptr, TEXT("/Game/0_/Data/DT_Plants.DT_Plants"));
    if (!TestNotNull(TEXT("Plant definitions available for greenhouse test"), Bed->PlantConfigTable.Get())) return false;
    TestEqual(TEXT("Restore one carrot seed after empty-inventory setup"), Stock->AddResource(TEXT("Seed_Carrot"), 1), 1);
    TestTrue(TEXT("Plant a crop under the greenhouse"), Bed->PlantSeed(TEXT("Carrot")));
    TestEqual(TEXT("Crop grows 25% faster"), Bed->GetGrowthSpeedMultiplier(), 1.25f);
    TestEqual(TEXT("Upgrade spends three materials"), Stock->GetQuantity(TEXT("Materials")), 1);
    TestFalse(TEXT("Duplicate greenhouse rejected"), Buildings->InstallGreenhouse(Bed));
    TestEqual(TEXT("Duplicate upgrade did not spend materials"), Stock->GetQuantity(TEXT("Materials")), 1);
    TestNotNull(TEXT("Bed has reusable highlight"), Bed->FindComponentByClass<UFarmHighlightComponent>());
    AHandPump* Pump = World->SpawnActor<AHandPump>();
    TestNotNull(TEXT("Pump has reusable highlight"), Pump->FindComponentByClass<UFarmHighlightComponent>());
    TestNotNull(TEXT("Pump has cooling"), Pump->FindComponentByClass<UFarmCoolingComponent>());
    TestNotNull(TEXT("Building has cooling"), Shelter->FindComponentByClass<UFarmCoolingComponent>());
    Shelter->Destroy();
    TestEqual(TEXT("Destroyed building not counted"), Buildings->GetBuildingCount(), 0);
    return true;
}

#endif
